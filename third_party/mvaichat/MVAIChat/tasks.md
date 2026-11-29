# MVAIChat Goal 模式修复 — Tasks

> 依据：`MV/MVAIChat/spec.md`。按文件顺序落盘，每个文件改完即核对 diff。

## T1 修复评估器状态字符串与裁决解析（`GoalEvaluator.cpp`）

- [x] `onSessionFinished()`：`status == "success"` → `status == "completed"`；保留 timeout / 其它状态兜底。
- [x] `parseVerdict()`：JSON 成功只认 `verdict` 字段；JSON 失败才做关键词兜底，且只扫最后一行非空文本。
- [x] 关键词兜底前做否定过滤（`not done` / `incomplete` / `not yet` / `未完成` / `尚未` → Continue），补中文 Done/Blocked 关键词。
- [x] 需要时补 `#include <QStringList>`。
- [x] 更新 `GoalEvaluator.h` 的 `isConfigured()` 注释（仅表示工厂已注入）。

## T2 修复控制器状态与自报模式提示词（`GoalModeController.cpp`）

- [x] `start()` 增加 `_lastEvaluatorOutput.clear()`。
- [x] `buildStartPrompt()`：`!_useExternalEvaluator` 时追加 Self-Report Mode 段（允许 `<goal-complete>`）。
- [x] `buildContinuePrompt()`：`!_useExternalEvaluator` 用内联自报模板；外部评估器路径模板不变。
- [x] 必要时更新 `GoalModeController.h` 注释（不改接口）。

## T3 修复主代理侧上下文、启用条件与恢复路径（`AIChatDialog.cpp`）

- [x] `buildGoalTranscript()`：跳过 `displayType=="subagent"` 消息。
- [x] `executeGoal()`：评估器启用条件改为 `goal-evaluator` 模型名非空；未配置走自报标记。
- [x] `handleGoalLifecycle("resume")`：先校验 `_goalSession` 归属，不匹配则提示并 return；通过后 `setStopRequested(false)` 再 `continueGoalLoop()`（注意执行顺序：resume → 清停止位 → 续流）。
- [x] `continueGoalLoop()`：入口增加 `isSending()` 守卫，禁止双开流。

## T4 修复停止路径与评估器回调归属（`AIChatDialogUiBinder.cpp`）

- [x] `stopMessageRequested`：条件补 `goalEvalInProgress()`；停止后对归属会话的 Pursuing 目标调用 `handleGoalLifecycle("pause")`。
- [x] `GoalEvaluator::finished`：owner 优先 `goalSession()`，为空回落 `activeSession()`；owner 为空/不匹配时只清评估标志，不推进状态。
- [x] `GoalEvaluator::failed`：同上归属处理，保留 `"aborted"` 早退。

## T5 编译验证

- [x] 用 `Desktop_Qt_6_9_1_MSVC2022_64bit-Release` 套件构建 MVAIChat，确认无错误。
  （2026-10-31 实际执行：4 个改动 .cpp 全部编译通过，MVAIChat.dll 链接成功；仅出现既有告警。）

## T6 场景验证（静态路径核对）

> 以下为代码路径复核结论；实机 UI 联调需在宿主 MVisionAIAgent 中运行（本环境无模型端点，未执行运行时操作）。

- [x] 停止 → 暂停 → resume / 新目标覆盖：stop 处理器现调用 `handleGoalLifecycle("pause")`（归属会话校验），resume 清 `stopRequested` 后走 `continueGoalLoop`。
- [x] `goal-evaluator` 留空 → 自报模式结束，无额外评估子代理：`executeGoal` 仅按模型名非空启用外部评估，`buildStartPrompt/buildContinuePrompt` 在自报模式下允许 `<goal-complete>`。
- [x] 配置评估器 → transcript 不含 subagent 消息，Done/Blocked 正常：`buildGoalTranscript` 过滤 `displayType=="subagent"`；`onSessionFinished` 改判 `"completed"`。
- [x] 评估期间发消息 → 无双开流：`continueGoalLoop` 增加 `isSending()` 守卫。
- [x] 非归属会话 `/goal resume` → 明确提示：resume 前校验 `_goalSession` 并 return。
- [x] 新目标首轮无旧评估反馈：`start()` 清 `_lastEvaluatorOutput`。
