# MVAIChat Goal 模式缺陷修复 Spec

## 1. 背景

对 MVAIChat 的 `/goal` 自治模式做静态走查（GoalModeController + GoalEvaluator + 主代理宿主接线），确认存在 5 个高优先级缺陷、4 项次要缺陷。用户已确认「全部修复」。

目标：修复后 goal 循环在「停止 / 评估 / 续跑 / 跨会话 / 未配置评估器」五类路径上状态一致、无空转、无双开流、无误判。

## 2. 缺陷清单（已确认）

### 高优先级

1. **停止后 goal 卡死**
   - `AIChatDialogUiBinder.cpp` 的 `stopMessageRequested`（约 L952-978）只做 `aiStop()`，不触碰 GoalController；`AIChatDialog.cpp` 的 `AIChatStreamController::requestFinished` 在 `sc->isStopping()` 时直接 return，不调用 `handleStreamFinished` → 不触发 `maybeContinueGoal`。结果 `state=Pursuing` 但既无流也无评估，`/goal <新目标>` 被拒，下一条普通消息结束会被当成 goal 轮自动续跑，`flushPendingPrompt` 被持续压制。
   - 评估期间（`goalEvalInProgress=true`、`isSending=false`、无 runningSubagents）点击停止连外层 if 都不进，评估器无法取消。

2. **评估器 transcript 污染**
   - 评估器完成时向主历史 append `displayType=="subagent"` 的 assistant 消息（UiBinder 约 L2639-2707）。
   - `AIChatDialog::buildGoalTranscript`（约 L10101-10123）只按 `role=="assistant"` 过滤，第 2 轮起 transcript 变成 [主代理本轮总结, 评估器上一轮分析+JSON]，真实证据被挤出，并诱导评估器沿用上次裁决。

3. **评估器恒启用**
   - `executeGoal`（约 L9886-9959）用 `_goalEvaluator->isConfigured()` 判断，而 `initGoalEvaluator`（UiBinder 约 L2485-2489）无条件 `setSessionFactory`，`isConfigured()` 恒真。
   - 与 `AgentRegistry.cpp`（L180-187）"leave unset to use self-report markers" 的说明矛盾；`maybeContinueGoal` 中未配置时的兜底分支成为死代码；未配置时每轮额外跑一个只读工具子代理，成本翻倍。

4. **SubagentSession 状态字符串不匹配**
   - `GoalEvaluator::onSessionFinished` 判断 `status == "success"`，但 `SubagentSession.cpp` 成功路径实际 emit `"completed"`，全工程无 `"success"` 发射点。
   - 成功分支为死代码，永远走异常分支从 `fullHistory()` 倒序解析；解析失败时回发 "Evaluator did not complete (limit reached), assuming continue"，每轮都退化为 Continue。

5. **双开流竞态**
   - 评估期间 `isSending=false`，用户消息不入队（`AIChatDialog.cpp` 约 L5361-5376）直接开流。
   - 评估返回 Continue 时 UiBinder 的 finished 处理器直接 `continueGoalLoop()`；`continueGoalLoop`（约 L10072-10094）不检查 `isSending`，且先置 `isToolFollowUp=true` 绕过 `_startStreaming` 的 `isSending && !isToolFollowUp` 守卫。

### 次要

6. **parseVerdict 关键词兜底误判**（`GoalEvaluator.cpp` 约 L215-259）：对整段分析 `.toLower()` 找 `done` / `blocked`，"not done yet" 判成 Done；中文裁决（完成 / 受阻）永远落到 Continue。
7. **`/goal resume` 跨会话静默失败**（`handleGoalLifecycle` 约 L9961-10026）：先 `resume()` 切 Pursuing，随后 `continueGoalLoop()` 因 `_goalSession != sessionContext()` 静默 return → 空转；且停止残留的 `stopRequested=true` 会让 deferred 续流被拦。
8. **`start()` 未清 `_lastEvaluatorOutput`**：上一目标的评估反馈泄漏进新目标首轮提示词。
9. **finished/failed 处理器 owner 回落 `activeSession()`**：owner map 缺失（如 factory 返回 null）时会在错误会话推进状态，`continueGoalLoop` 因会话不匹配静默停摆。

### 已排除（原报告误差）

- 迭代上限「差一」不成立：`_iteration` 在每轮评估后自增，第 40 轮结束 `39+1>=40` 触发停止，实际正好 40 轮。**不修改轮数语义**，只保留 `start()` 清理 `_lastEvaluatorOutput`。

## 3. 变更方案

### 3.1 `MV/MVAIChat/AIChatDialog.cpp`

**A. `buildGoalTranscript()`（约 L10101-10123）**
- 在既有 `role=="assistant"` 过滤基础上，跳过 `displayType=="subagent"` 的消息（含评估器自身输出与子代理展示行）。
- 其余逻辑（最近 2 条、每条 4000 字符）保持不变。

**B. `executeGoal()`（约 L9886-9959）**
- 评估器启用条件由 `_goalEvaluator && _goalEvaluator->isConfigured()` 改为：
  `_goalEvaluator && !_configManager->agentModels().value(QStringLiteral("goal-evaluator")).toString().trimmed().isEmpty()`
- 未配置时保持 `_useExternalEvaluator=false`，走主代理自报标记路径（`<goal-complete>` / `<goal-blocked>`），与 AgentRegistry 说明一致。
- 其余（收回 pending、`aiStop()`、`_goalController->start()`、`_goalSession` 记录、append startPrompt、`setIsToolFollowUp(true)`、deferred 开流）不变。

**C. `handleGoalLifecycle("resume")`（约 L9961-10026）**
- resume 前增加会话归属校验：若 `_goalSession && sessionContext() != _goalSession`，渲染「该目标属于其他对话，请在该对话中恢复」提示并 return，不调用 `resume()`。
- 校验通过后：`resume()` → `setStopRequested(false)` → `continueGoalLoop()`，避免停止残留位拦截 deferred 续流。

**D. `continueGoalLoop()`（约 L10072-10094）**
- 入口增加 `isSending()` 守卫：正在流式时直接 return（本轮由正常 `handleStreamFinished` 链路接管），禁止双开流。
- `isToolFollowUp` 的绕过语义保留（用于评估器返回 Continue 的延后续跑），但必须在无流时才会走到这里。

### 3.2 `MV/MVAIChat/AIChatDialogUiBinder.cpp`

**A. `stopMessageRequested`（约 L952-978）**
- 停止条件补充 `goalEvalInProgress()`（评估期间 isSending=false 也能取消评估器）。
- `aiStop()` 之后：若 `_goalController && _goalController->isPursuing() && _goalController->goalSession() == sessionContext()`，调用 `handleGoalLifecycle("pause")`，复用其取消评估器、清 `goalEvalInProgress`、渲染暂停提示的逻辑。

**B. `GoalEvaluator::finished` 处理器（约 L2639-2707）**
- owner 解析改为：先取 `_host->goalSession()`（即 `_goalSession`），为空再回落 `activeSession()`；外层与 `withSessionContext` 内层均按此改。
- 若 owner 为空或与 `sessionContext()` 不匹配：仅清 `setGoalEvalInProgress(false)` / `syncRunningState()`，不 append 消息、不 `applyExternalVerdict`、不续流。

**C. `GoalEvaluator::failed` 处理器（约 L2708-2768）**
- 同 B 的 owner 解析与不匹配早退（`"aborted"` 早退保留）。

### 3.3 `MV/MVAIChat/GoalEvaluator.cpp`

**A. `onSessionFinished()`（约 L147-213）**
- 成功判断由 `status == "success"` 改为 `status == "completed"`（与 `SubagentSession.cpp` 实际发射值一致）。
- `"timeout"` → failed 分支不变；其它非 completed 状态保留异常兜底（从 display history 倒序找最后 assistant 内容再解析）。

**B. `parseVerdict()`（约 L215-259）**
- JSON 解析成功：仅使用 `verdict` 字段（空 → Continue）。
- JSON 解析失败时才走关键词兜底，且只看最后一行非空文本，而不是整段分析。
- 兜底前先做否定式过滤：命中 `not done` / `incomplete` / `not yet` / `未完成` / `尚未` 等 → Continue。
- 中文关键词补齐：完成/达成/已实现 → Done；受阻/阻塞 → Blocked；`in progress` / `继续` → Continue。
- 补充 `#include <QStringList>`（若用到）。

### 3.4 `MV/MVAIChat/GoalModeController.cpp`

**A. `start()`（约 L10-20）**
- 增加 `_lastEvaluatorOutput.clear();`。

**B. `buildStartPrompt()`（约 L119-125）**
- `!_useExternalEvaluator` 时在模板后追加「Self-Report Mode」段：说明本模式无独立评估器，满足 Stop Conditions 时允许输出 `<goal-complete>`，受阻时输出 `<goal-blocked>`（覆盖模板中"禁止输出 `<goal-complete>`"的默认约束）。

**C. `buildContinuePrompt()`（约 L127-158）**
- `!_useExternalEvaluator` 时改用内联自报版 continue 模板（允许 `<goal-complete>`，保留 `%1/%2/%3/%4` 语义；共享 feedbackSection 逻辑）；`_useExternalEvaluator=true` 时保持现有 `system_goal_continue.txt` 模板不变。
- 说明：`prompts/system_goal*.txt` 资源文件本身不改，避免影响外部评估器路径文案。

### 3.5 头文件注释

- `GoalEvaluator.h`：`isConfigured()` 注释改为「仅表示工厂已注入，不代表已配置模型」。
- 如需在 `GoalModeController.h` 标注自报模式的标记语义，仅更新注释，不改接口。

## 4. 验证

1. **编译**：使用现有 `Desktop_Qt_6_9_1_MSVC2022_64bit-Release` 套件重建 MVAIChat 模块，无新增告警/错误。
2. **停止路径**：`/goal` 跑 2 轮 → 点停止 → 状态显示暂停、无续流；再 `/goal resume` 能继续；`/goal <新目标>` 能覆盖。
3. **自报模式**：`aiAgentModels` 中 `goal-evaluator` 留空 → 主代理输出 `<goal-complete>` 能结束 goal，且不会额外跑评估子代理。
4. **外部评估**：给 `goal-evaluator` 指定模型 → 多轮后查看第 2 轮 transcript 不含 `displayType=="subagent"` 消息；评估器正常返回 Done/Blocked。
5. **双开流**：评估进行中发送用户消息 → 消息正常开流；评估返回 Continue 时不叠加第二条流（或明确延后到当前流结束）。
6. **跨会话**：在非归属会话执行 `/goal resume` → 提示不会跨会话启动，且不改变状态。
7. **反馈清理**：完成一个 goal 后 `/goal` 新目标，首轮提示词不含上一目标的评估反馈。

## 5. 范围外

- 不改迭代上限轮数（40 轮语义正确）。
- 不改 `prompts/system_goal*.txt` 资源文案。
- 不改 `SubagentSession` 状态机与 `ChatSession::aiStop` 主体逻辑。
- 不做 goal 模式 UI 交互改版。

## 6. 审批

本 spec 需用户确认后方可进入实现（修改 4 个 .cpp + 2 个头文件注释）。
