# LadderApp：PLC 执行流程与多语言协同架构

> 依据代码实测整理（2026-09）。所有结论均带 `文件:行号` 证据，可直接回溯。
> 配套交互演示：`docs/execution-flow.html`（浏览器直接打开）。

---

## 0. 一句话总览

**五种 IEC 语言（LD / ST / IL / SFC / FBD）全部收敛到同一套 IR（`IrOp` 数组）+ 同一张扁平变量表；
跨语言调用统一用 `OP_ST_CALL(114)` 描述，在装载期由 `StLink::ExpandStCalls` 内联展开成被调 POU 的
指令序列；运行期是单线程协作式周期扫描，没有调用栈、没有 `OP_ST_CALL` 的解释分支。**

```
编辑器(5 种语言) ──编译──> IR ops ──装载期链接──> 段(segment) 表
                                                      │
   任务调度 ──> 每拍选段 ──> IrInterpreter 解释执行 ──┘
                                  │  ↕ 扁平变量表 / 过程映像 %I %Q %M
              ┌───────────────────┼───────────────────┐
         运动控制(MC)         现场总线(EtherCAT)    上位机服务(DeviceServer/Modbus/OPC UA)
```

---

## 1. 系统分层与模块

| 模块 | 职责 | 关键文件 |
|---|---|---|
| `editor/` | Qt6 IDE：5 种语言编辑器、工程树、变量表、调试器 | `editor/EditorWindow.cpp`、`StEditor.cpp`、`IlEditor.cpp`、`SfcEditor.cpp`、`FbdEditor.cpp` |
| `common/` | 工程模型 `ProjectDoc`、IR 模型 `IrModel`、装载期链接器 `StLink`、IO 板、指令库 | `common/src/ProjectDoc.cpp`、`StLink.cpp`、`IecLib.cpp`、`IecExtLib.cpp`、`McIecLib.cpp` |
| `stengine/` | ST 编译器：Lexer → Parser → Codegen，对齐 matiec | `stengine/src/StLexer.cpp`、`StParser.cpp`、`StCodegen.cpp`、`StEngine.cpp` |
| `ieccore/` | IL 编译器、SFC 编译器、FBD 编译器 | `ieccore/src/IlEngine.cpp`、`SfcCompiler.cpp`、`FbdCompiler.cpp` |
| `irvm/` | IR 解释器（扫描执行核心、强制表、直接寻址、MC 宿主） | `irvm/src/IrInterpreter.cpp` |
| `motion/` | PLCopen 轴状态机、梯形/速度剖面、探针 | `motion/src/AxisSupervisor.cpp` |
| `runtime/` | 运行时引擎、扫描线程、任务调度、EtherCAT、上位机服务 | `runtime/RuntimeEngine.cpp`、`DeviceServer.cpp`、`ModbusServer.cpp`、`OpcUaServer.cpp` |
| `third_party/` | `ladder`（梯形图控件 + LD→IR 编译器）、`ethercat`、`open62541`、`qwindowkit` | `third_party/ladder/intcode.cpp` |

---

## 2. 装载期：`LoadAndCompile` 的完整步骤

入口 `runtime/RuntimeEngine.cpp:927`，结束 `:1942`（`loaded_ = true; return 0;`）。

| # | 步骤 | 行号 | 说明 |
|---|---|---|---|
| 1 | 清强制表、清类型表 | 928–935 | CODESYS 口径：下载即清强制 |
| 2 | `ProjectDoc::LoadFromFile` | 943–947 | 失败 → `return 1` |
| 3 | `ValidateEtherCatConfig` | 950–953 | 缩放为正、轴组合法、凸轮单调；失败 → `1` |
| 4 | 装载日志 | 954–972 | format / cycleUs / axes / ioBits / pous |
| 5 | 收集外部变量基集 | 976–992 | LD 符号 + ioBits + 轴名 + 轴状态 + 轴组 + globals + 各 POU vars |
| 6 | 工程 `TYPE` 段 `{#include}` 展开 + 解析 | 997–1034 | 内置 `AXIS_REF` 源拼在工程 TYPE **之前**，防重名冲掉内置类型 |
| 7 | **编译 FB/FUNCTION 库** | 1035–1058 | 顺序：标准库 → `McMotionLibrary()` → `IecExtensionLibrary()` → 工程 FB/FUNCTION；**工程同名覆盖库并打日志点名** |
| 8 | 逐 FB `{#include}` 展开 | 1068–1087 | 非 ST 的 FB/FUNCTION → `return 2` |
| 9 | `StEngine::CompileInDependencyOrder` | 1093–1106 | 依赖序编译，支持前向引用 |
| 10 | 建链接目录 `StLinkedPou` | 1108–1157 | ops / formals / inputs / outputs / inOuts / inOutAgg / inputAgg / outputAgg / retVar / isFunction / sharedVars |
| 11 | `registerFbInstances` | 1165–1200 | 递归登记 `<实例>_<成员>` 槽与类型，深度护栏 ≤ 8 |
| 12 | `VisibleVarDecls(project_)` | 1203–1204 | 工程可见声明表 |
| 13 | **CONFIGURATION 解析**（可选） | 1215–1366 | 见 §2.1 |
| 14 | 路径解析准备 | 1371–1434 | `fnOrdinals` 跨段共享；`structPath()` 去资源名限定 |
| 15 | PROGRAM `{#include}` 展开 | 1439–1458 | 每个 POU 只展开一次 |
| 16 | **逐段按语言编译** | 1460–1729 | 见 §2.2 |
| 17 | 跨 POU 变量重名检查 | 1737–1774 | 冲突 → `return 4` |
| 18 | RETAIN 名单 / 定位变量绑定 | 1778–1804 | `SetRetainVars`、`BindDirectAddress` |
| 19 | 槽位初值 + 类型登记 | 1807–1852 | LD 符号、globals、POU vars、ioBits、轴状态（0/1=DINT，2–5=BOOL） |
| 20 | `VAR_ACCESS` / `VAR_CONFIG` 落地 | 1855–1906 | `BindAlias` / `BindDirectAddress`；非法 → `5` |
| 21 | `net_.Setup(project_.network)` | 1909–1916 | 网络组态驱动（失败只记日志，不阻断） |
| 22 | `ApplyIoConfig()` | 1918 | 建 I/O 映射板并绑给解释器 |
| 23 | `ApplyMemoryConfig()` | 1920 | %M/%I/%Q 定容；越界 → `return 6` |
| 24 | `interp_.SetSegments(...)` | 1921 | 段表交付解释器 |
| 25 | `BuildSchedule(segmentPous)` | 1922 | 建调度表 |
| 26 | `SetCycleTimeUs(BasePeriodUs())` | 1924 | 逻辑时钟 |
| 27 | `SetTaskControl(...)` | 1928–1935 | `t.STOP/START/RESET` 回调 |
| 28 | `BuildMotionLayer()` | 1937–1939 | 建轴 supervisor + 注册 MotionHost |
| 29 | 成功 | 1940–1941 | `loaded_ = true; return 0` |

### 2.1 CONFIGURATION 子步骤（`1215–1366`）

- `{#include}` 失败 / `ParseConfiguration` 失败 → `5`
- 实例引用的 POU 必须存在、必须是 **PROGRAM**、必须是 **ST**（`1249–1264`）
- 配置级/资源级 `VAR_GLOBAL` 并入工程 globals，重名 → `5`
- 合并 TASK（配置级 + 资源级）覆盖 `project_.tasks`（`1344`）
- 实例没写 `WITH`：任务 > 1 → `5`；= 1 → 跟随该任务（`1322–1330`）
- 无配置时按 `project_.ProgramOrder()` 建段源（`1357–1365`）

### 2.2 按语言编译段（`1460–1729`）

| 语言 | 行号 | 编译入口 | 是否展开 ST_CALL | 失败码 |
|---|---|---|---|---|
| **LD** | 1466–1480 | 直接用保存期产物 `pou->ir.ops` | ✅ `ExpandStCalls` | 3 |
| **ST** | 1481–1624 | `expandedProgText` → `st.Compile` → `registerFbInstances` → `ExpandStCalls` → `QualifyOps` → 实例 pre/post | ✅ | 2 / 3 / 5 |
| **IL** | 1625–1665 | `BuildIlContext` + `il.Compile` | ✅ | 2 / 3 |
| **FBD** | 1666–1691 | `FbdFromJson` + `fc.Compile` | ✅ | 2 / 3 |
| **SFC** | 1692–1715 | `SfcFromJson` + `sc.Compile` | ✅ | 2 / 3 |
| 其它 | 1716–1719 | 不支持的语言 | — | 2 |

> **2026-09 补完**：FBD 与 SFC 两类段此前不调 `ExpandStCalls`，于是它们无法调用 FB/FUNCTION
> （SFC 的 IL 动作体写 `CAL` 会产 `OP_ST_CALL` 却不被展开，运行期撞"未知 Op"整段停止）。
> 现在五类段统一走同一条链接：`FBD/SFC` 段的 `FbdCompiler`/`SfcCompiler` 都拿到了
> `types` + `catalog`，装载期对它们同样调 `ExpandStCalls`。

### 2.3 返回码

| 码 | 含义 |
|---|---|
| 0 | 成功 |
| 1 | 加载工程失败 / EtherCAT 组态无效 |
| 2 | 编译失败（TYPE、include、ST/IL/FBD/SFC、语言不支持、只有声明无实现） |
| 3 | ST_CALL 链接失败（`ExpandStCalls`） |
| 4 | 跨 POU 变量重名 |
| 5 | CONFIGURATION 无效 |
| 6 | 记忆区越界（`RuntimeEngine.cpp:1920`；头文件注释 `:81–86` 未列出此码，属注释滞后） |

---

## 3. 运行期：一拍的精确时序

启动：`runtime/main.cpp:259` → `engine.StartScanThread()` → `RuntimeEngine.cpp:2205` 起线程跑 `ScanLoop`。

### 3.1 `ScanLoop`（`2256–2285`）

```cpp
period = microseconds(BasePeriodUs());
start = now;  next = start;
while (!quit_) {
    if (state_ == Running) {
        nowUs = (now - start);              // 相对扫描起点的 μs
        DoScanCycle(nowUs);                 // ← 一拍主体
        if (elapsedUs > 2 * period) LogScanOverrun(...);   // 1 秒限频
    } else if (state_ == Stopped && stopAxesPending_.exchange(false)) {
        StopAllAxes();
    }
    next += period;
    if (now - next > period) next = now;    // 落后过多重置基准，不补跑
    sleep_until(next);
}
```

### 3.2 `DoScanCycle`（`2287–2312`）—— 严格顺序

```
┌─ lock_guard(varsMtx_) ────────────────────────────────────┐
│ ① InjectFeedback()            2314–2341  轴状态变量 + ioBits 输入 → 解释器       │
│ ② interp_.CycleStart()        IrInterpreter.cpp:995–1009                        │
│      └─ RefreshInputs()                  板 → %I 映像（:563–577）               │
│ ③ RunScheduledCycle(nowUs)    853–868    按到期任务激活段（见 §4）               │
│    （无任务表时走 interp_.RunOneCycle()，全段跑一遍）                            │
│ ④ interp_.FlushOutputs()      IrInterpreter.cpp:581–595   %Q 映像 → 板           │
│ ⑤ WriteOutputs()              2440–2444  命名 ioBits 输出 → bridge_.SetIO        │
│ ⑥ actions = interp_.TakeActions()        取出伺服动作队列（锁内只取出）           │
└───────────────────────────────────────────────────────────┘
⑦ ExecuteActions(actions)       2343–2438  派发运动动作（锁外）
⑧ PumpMotion(dt)                2595–2642  运动层泵送（锁外）
⑨ 回到 ScanLoop：超限判定 → 等待下一拍
```

> **为什么要分锁内/锁外**：`bridge.Move/JogS/Home` 是同步往返，单次数十 ms 起、最坏数百 ms，
> 留在临界区会把 UI 的 `VarsSnapshot` 与上位机读写一起冻住（`RuntimeEngine.h:258–260`、`.cpp:2288–2291`）。

### 3.3 各步详解

| 步 | 内容 |
|---|---|
| ① `InjectFeedback` | 逐轴写 6 个状态变量 `_ACT_POS / _ACT_SPD / _BUSY / _DONE / _ERR / _HOMED`（`2318`）；fake 模式取 `mcFake_`，真机取 `bridge_`；随后 ioBits 输入 `interp_.SetVar(name, bridge_.GetIO(...))`（`2338–2340`） |
| ② `CycleStart` | 逻辑时钟 `timeNs_ += cycleUs_*1000`；清 `staging_/mcStI_/mcStR_`；`RefreshInputs()` |
| ③ 执行 | 有任务表 → `RunScheduledCycle`；否则 `RunOneCycle` = `CycleStart` + `RunUntilPause` |
| ④ `FlushOutputs` | %Q 映像 → 板；映像短于板时按 0 补齐（本轮没写的输出点必须断开） |
| ⑤ `WriteOutputs` | 只处理**非输入** ioBits。与 %Q 映像是**两条独立通路** |
| ⑥ `TakeActions` | move 走 `actions_` 后清空；`TakeMcActions` 的 MC 命令已由 MotionHost 直派 supervisor |

---

## 4. 任务调度

单线程协作式：基周期 = `min(扫描周期, 最快任务周期)`，同一拍里到期的任务按 **优先级降序、声明序升序** 依次激活。**没有真抢占**。

| 机制 | 位置 | 要点 |
|---|---|---|
| `BasePeriodUs()` | 634–641 | `min(EffectiveCycleUs(), 最快任务 intervalUs)` |
| `BuildSchedule()` | 643–707 | 任务名 → 段下标；任务引用的 POU 找不到段 → 告警忽略；**未挂任何任务的 PROGRAM 会被点名告警**（679–693） |
| `TakeDueTasks(nowUs)` | 816–851 | 先 `ApplyTaskRequests()`；`SINGLE` 看 `pending`，周期任务看 `nextDueUs`；落后重置基准、**不补跑** |
| `RunScheduledCycle` | 853–868 | 逐到期任务 `interp_.RunActivation(t.segIds)` |
| `AccountActivation` | 709–718 | 超过看门狗线 → `inError = true`，**事后判**：拦不住正在跑的这一拍，只保证下一拍不再激活 |
| `WatchdogLimit()` | `RuntimeEngine.h:63–66` | 显式 `watchdogUs` 优先，否则 `2 × intervalUs` |
| STOP/START/RESET | 736–792 | 只写原子位图，由扫描线程在每拍开头落地。STOP = **当前激活跑完后**不再激活；RESET 只复位任务状态、**不动变量** |

> **输入/输出采样口径**：`RunActivation` 只清暂存、**不动过程映像**（`IrInterpreter.cpp:1030–1047`）。
> 输入在**基周期头**采一次，输出在**基周期末**推一次，同一基周期内多个任务读同一份输入快照。

---

## 5. 过程映像 I/O（%I / %Q / %M）

**只有一条通路**（2026-09 统一）：

装载期给每个命名 `ioBit` 定一个映像字节/位，并把变量名 `BindDirectAddress` 绑上去；
此后读写全部落在 `%I/%Q` 映像上，由周期头 `RefreshInputs()`、周期尾 `FlushOutputs()`
统一搬运（`IrInterpreter.cpp:563–595`）。

| 项 | 统一前 | 统一后 |
|---|---|---|
| 输入 | 周期头 `bridge_.GetIO(slave, idx)` 直接写变量（`InjectFeedback`） | 周期头板 → `%I` 映像 → ioBit 变量（同一格） |
| 输出 | 周期尾 `bridge_.SetIO(slave, idx, GetVar(name))` 直连（`WriteOutputs`） | 周期尾 ioBit 变量 → `%Q` 映像 → 板（同一格） |
| 排查 | "输出没出去"要分两条路查 | 只看"映像 → 板"一处 |
| 诊断 | ioBit 不进映像，越界/定容/通道表都管不到它 | 与 `%I/%Q` 同一套越界、定容、通道表、映射板 |

**定址顺序**（尽量不挪动既有地址，`RuntimeEngine::ApplyIoConfig`）：

1. 已有通道表能路由到 `(slave, chanByte)` 的 → 用表里的映像字节；
2. 从站 0 且表是空表语义（直线 1:1）→ 映像字节 = 通道字节；
3. 都不行 → 在该方向尾部新开一格，并补一条通道表条目。

补两条实现细节：

- 空表语义下必须**补 catch-all**：`derived` 一旦非空，映射板对"表外字节"就返回未绑定，
  原本 1:1 的字节会全变成读 0 / 写丢弃 —— 显式补回 0 号通道的直线条目。
- `ioPanelSlave_` 取**输入映像第 0 字节**所路由的从站（不是"第一条输入条目"）：
  ioBit 顶进来的条目可能排在前面，取错会把面板键顶到另一路去。

**强制表要压住输入注入**：`RefreshInputs()` 是一次整体搬运，不走 `SetVar` 的
`ForcedBlocks` 闸门 —— 而 ioBit 现在住在映像里。所以周期头灌完 `%I` 之后按强制表把被
强制的那些输入格**写回强制值**（`IrInterpreter::ReapplyForcedInputs`），否则"强制 IN0 := 0"
下一拍就被现场值覆盖，强制形同虚设。

回归：`test/runtime_io_test.cpp`（含 `TestIoBitsShareImageWithDirectAddress`：
写 `Y0_0` 与写 `%QX16.0` 落在同一格、双向可见）。


三种模式（`ApplyIoConfig()`，`481–561`）：

| 模式 | `IoChannelSource` | 语义 |
|---|---|---|
| `virtual` | `virtCh_[slave]` 内存位数组 | 内存虚拟通道顶替现场总线；面板/上位机/测试可直接预置输入、回读输出 |
| `ethercat` | `EtherCatChannels` → `bridge_.GetIO/SetIO` | 打到真实从站，`idx = 字节*8 + 位，LSB 在前`；面板键与上位机写的虚拟通道**不进映像** |
| `off` | 不建板（`ioBoard_.reset()`） | `%I` 不从外灌、`%Q` 不外推，直接寻址只在解释器内部自洽 |

- 映射表 `Route()`：`common/src/IoBoard.cpp:96–114` —— 表空 = 直线 1:1；表非空但没覆盖到 = 未绑定（读 0 / 写丢弃）
- 越界：读回 0、写忽略、`++overflowCount_` 并记 `lastOverflow_`（`IrInterpreter.cpp:472`、`756–775`、`796–811`）
- ethercat 模式的通道表越界检查 `CheckIoMapBounds()`（`599–628`）在 `StartEtherCat` 末尾调用（位数只有主站运行后才问得到）

---

## 6. 运动控制与 PLC 周期的协同

**MC 指令库是 ST 源码写的 FB**，走与普通 ST 库完全相同的编译 + 链接路径（`common/src/McIecLib.cpp`）。

```
ST 源码 MC_MoveAbsolute        (McIecLib.cpp:46)
  → StCodegen Emit(kMcCmd, …)  (StCodegen.cpp:4021/4061/…)
  → IR: OP_MC_STAGE_I(260) / OP_MC_STAGE_R(261) / OP_MC_CMD(262) / OP_MC_GET_I(263) / OP_MC_GET_R(264)
       (IrModel.hpp:334–342，McCmdKind 子码枚举 :346)
  → 解释器分派 DoMcStage / DoMcCommand / DoMcGet  (IrInterpreter.cpp:1487–1501、2185–2274)
  → MotionHost.command 回调                       (RuntimeEngine.cpp:2466–2580)
  → AxisSupervisor::Submit / Update
```

| 环节 | 位置 | 要点 |
|---|---|---|
| 装载期建层 | `BuildMotionLayer()` 2448–2593 | 每轴一个 `AxisSupervisor`；`host.command` 按 `McCmdKind` 分派；`host.getI/getR` 读状态 |
| 后端挂载 | 2181–2193 | fake → `FakeMotionBackend`；真机 → `EtherCatMotionBackend`；都包一层 `DeferredMotionBackend` |
| 锁内 | `host.command` | supervisor **只做台账/状态机更新**；总线阻塞动作入队 `DeferredMotionBackend`（`DeferredMotionBackend.cpp:6–99`，读类动作 SDO/探针直接穿透） |
| 锁外 | `PumpMotion(dt)` 2595–2642 | ① `Drain()` 排空延迟总线动作 ② fake 积分 `mcFake_->Step(dt)` ③ 逐轴 `SetExternalFeedback` ④ `sup.Update(dt)` 推进剖面/仲裁/探针 |
| 旧梯形图伺服元件 | `ExecuteActions()` 2343–2438 | `ELEM_SERVO_*`（IR 105–109）统一适配到同一套 `AxisSupervisor`；**两轮遍历**：先派发所有 `Enable` 再派发其余 |

> 无后端（selftest / 未 `StartEtherCat`）时跳过 ①②，supervisor 用内部理想剖面自行积分，位置同样推进。
> `host.getI/getR` 读到的是**上一拍** `PumpMotion` 后的快照。

---

## 7. IR 解释器执行模型

### 7.1 段（segment）

- 段表 `segments_` 由 `SetSegments()` 装载期一次装入（`IrInterpreter.cpp:418`）
- **一个 PROGRAM = 一个段**；有 CONFIGURATION 时**一个实例 = 一个段**
- FB / FUNCTION **不作为独立执行段** —— 它们已被内联进调用方
- 段 [0] 通常是梯形图 IR；`JMP(111–113)` 的 literal 是段内绝对下标

### 7.2 一拍的三种跑法

| 入口 | 行号 | 行为 |
|---|---|---|
| `CycleStart()` | 995–1009 | 逻辑时钟推进、清暂存、`RefreshInputs()` |
| `RunUntilPause()` | 1011–1023 | 逐段 `RunSegmentFrom`；**周期跑完才 `FlushOutputs()`**（断点中途暂停不往外推） |
| `RunOneCycle()` | 1025–1028 | `CycleStart()` + `RunUntilPause()` |
| `RunActivation(segIds)` | 1030–1047 | 只清暂存，**不动过程映像**；逐段从 pc=0 跑 |

### 7.3 主循环 `RunSegmentFrom`（`1052–2119`）

```
for (; pc < n; pc++) {
    if (断点命中) { paused_ = true; return; }   // 停在该 Op 执行前
    switch (a.op) { … }                         // 巨型 switch，1000+ 行
}
case OP_END_OF_PROGRAM: pc = n; return;
default: Fault(a.op, "未知 Op，停止执行本段"); return;   // 只告警停止本段，不崩溃
```

- IF 组**非递归化**：`IfTrue` 只 `ifDepth_++`；`IfFalse` 前扫到 `ELSE`/`END_IF` 并跳过，断点不跨越递归帧
- **`OP_ST_CALL` 在解释器里没有 case** —— 必须在装载期被 `ExpandStCalls` 消掉，否则落到 `default` 触发 `Fault`，整段停止（调用点静默失效）

### 7.4 故障与 ENO（`Fault`，`2294–2304`）

1. `WarnOnce(op, msg)` —— 按 **op 号**去重，避免刷爆日志
2. `for (slot : enoStack_) SetVar(slot, 0)` —— 整条调用链的 ENO 全置 0
3. `enoStack_.clear()` —— 否则脏上下文留给下一段/下一拍

> ENO=FALSE 之后本 POU 余下语句仍会跑完。IEC 的"停在这一网络"是图形语言概念，文本语言里等价于
> 程序员自己写 `IF ENO THEN`（见 `stengine/README.md` P4 段）。

### 7.5 强制表（force）

- 判定点唯一：`ForcedBlocks(name)`（617–630）——所有落到存储的写入先问它，命中就**吞掉这次写**
- 只强制**已存在**的槽（`KnownVar`），不凭空造变量
- 形态判据：非 REAL 槽拒绝浮点（避免"表里 2.5、槽里 2"两份真相）
- 撤除后**不主动恢复原值**：下一拍注入与程序执行自然带回（`IrInterpreter.h:157–158`）

### 7.6 程序下载 / 在线修改（LA1 Download，0x0017）

对应 CODESYS 的 Download 与 Online Change。协议字段见 `DeviceProtocol.hpp` 的
`Service::Download`，两侧分工：

- 上位机（已实现）：DeviceManager"程序"页，整包 `.ldproj` 文本
  （`ProjectDoc::SaveToString`）按 `mode:"full"|"change"` 下发，超时 60s
  —— 整包编译在 runtime 侧做，不能按普通请求的 4s 算。
- 运行时（待实现）：`RuntimeEngine::OnlineChange(text)`，分两阶段：

| 阶段 | 在哪里做 | 允许碰什么 |
|---|---|---|
| 编译 | `varsMtx_` **之外**（DeviceServer 线程） | 临时 plan：`ProjectDoc`、全部段的 `IrOp`、`ScheduledTask`、类型表；不碰 `interp_`/`net_`/IO/EtherCAT |
| 换入 | `varsMtx_` **之内** | `interp_.SetSegments()`、`schedTasks_`/`taskScheduled_`、新变量初始化 |

换入点就是扫描线程的周期边界：`DoScanCycle` 的持锁区间只到 `TakeActions()` 为止
（动作派发与 `PumpMotion` 在锁外），所以等一把锁最多等一个基周期，切换本身是几次
赋值（µs 级）。这就是"完整传输而不打断运行"的全部含义——编译在运行之外，换入只占一拍。

保留与清零：

- `change`：同名槽**保留现值**（`SlotOf` 只对首次见到的名字追加分配，老名字不会换号，
  所以原生代码重建后寻址依然正确）；**强制表保留**；新变量按声明初始化；消失的变量
  静默丢弃（槽留着无害）。
- `full`：走既有 `LoadAndCompile`（停机 → 装载 → 恢复运行），装载前清强制表。

必须拒绝 `change` 的情形（装载期定容、起驱动、绑通道，运行中重连与扫描线程竞争）：
`io` / `memory` / `network` / `ethercat` 段、任务表与当前装载不一致。拒绝时**不换入**，
旧程序原样继续跑，诊断逐条带回 `diags`。

换段后 `native_` 产物作废（`IrNativeRuntime.h:83–95`：与"段集合 + 解释器实例"绑定）：
锁外重新 `TryBuildNative` 再换入，或先 `nativeReady_=false` 退回解释器；别让旧机器码跑新段号。

---

## 8. 在线监控与上位机服务

唯一互斥锁 `varsMtx_`（`RuntimeEngine.h:332`）。扫描线程持锁区间**只有** `DoScanCycle` 的 2293–2308。

| 服务 | 线程 | 取值入口 |
|---|---|---|
| `DeviceServer`（LA1 协议，上位机） | accept 线程 + 每连接一条（`DeviceServer.cpp:420/514`） | `engine_.VarsSnapshot()`（723–726）、`SetVars`（744–764）、`ForceValues`（789–805）、`MemoryReport`（1159）、`RecentLog`（1096，上限 1000） |
| Modbus TCP 从站 | `acceptThread_` + 每连接一条 | `engine_.VarValues()`（404/429/481）、写线圈 `SetVars`（468）、写保持寄存器 `SetValues`（511） |
| OPC UA 服务器 | `RunThread`（458） | `engine_.VarValues()`（196）、写 `SetValues`（229）、类型判定 `VarTypes()`（393） |

- `VarsSnapshot()` 返回整数视图；`VarValues()` 保留 `IrValue` 形态（Int/Real/Str）—— Modbus 保持寄存器、OPC UA 节点要用真实形态
- DeviceServer 在装载后立刻启动，**不依赖 EtherCAT**（`main.cpp:212–221`）
- 一致性保证：**整周期持锁换取一致性**

---

## 9. 多语言协同

### 9.1 POU 类型与语言

| 项 | 值 |
|---|---|
| POU 类型 | `PouKind { Program, FunctionBlock, Function }`（`ProjectDoc.hpp:18`） |
| 语言 | `PouLanguage { Ld, St, Il, Fbd, Sfc }`（`ProjectDoc.hpp:23`） |
| 正文分槽 | ST/IL → `text`；FBD → `fbd`(json)；SFC → `sfc`(json)；LD → `ladder`(json) + `ir`（`ProjectDoc.hpp:52–65`） |
| **LD 是"保存期编译"** | `ir` 是 `CompileLadderToIR` 产物，保存时重编（`EditorWindow.cpp:2260–2284`、`BuildPou`；LD 这条路**不产生任何文本中间表示**，见 9.2） |
| ST/IL/FBD/SFC 是"装载期编译" | `RuntimeEngine.cpp:1846/1995/2040/2066` 一带 |
| POU 类型 × 语言 | **五种语言都能写 PROGRAM / FUNCTION_BLOCK / FUNCTION**（2026-09 解除原来的"FB/FUNCTION 仅 ST"硬约束，见 9.5.1） |

### 9.2 各语言的「编辑器 → 中间产物 → IR」链路

**LD（梯形图）—— 直接生成 IR，没有"LD→IL 文本"这一步**

IEC 的 IL 助记符里也有 `LD`(Load)/`ST`(Store)，与 Ladder Diagram 无关。梯形图这条路
**不经过任何文本中间表示**：ldmicro 的中间码 `IntOp` 与运行时 IR 的 `IrOp` 是**同一套编号**
（`export.cpp` 把 `o.op` 原样写进 IR JSON；`intcode.h:47–49` 明确要求两者逐号对齐，
`intcode.h` 里的注释甚至直接写着 `ExpandStCalls`、`ST 编译器` 这些运行时侧的话）。

```
MainControl 控件 (EditorWindow.cpp:1266)
 → CompileLadderToIR(ladderJson, cycleUs)        third_party/ladder/export.cpp:338
 → Circuit::LoadProjectFromBuffer 载入电路        export.cpp:365
 → IntCodeBuilder::GenerateIntermediateCode()    intcode.cpp:425（梯级入口 :1299）
     → 产出 IntOp[]（= 运行时 IR 的 Op 集合）
     触点 → INT_IF_BIT_SET_IN_VAR(55)/…(56)      intcode.cpp:515–554
     线圈 → INT_COPY_BIT_TO_BIT(3)/SET_BIT(1)…    intcode.cpp:660–699
     数学/比较 → INT_SET_VARIABLE_ADD(7)…         intcode.cpp:1139–1198
     ST_CALL → INT_ST_CALL 分块（literal 0/1）    intcode.cpp:1101–1135
 → ResolveJumps()                                 intcode.cpp:1310
 → IrFromJson → IrProgram                         IrModel.hpp:97
```

**ST**
```
StEngine::Compile(name, src, externals, types, catalog, tasks, decls)   StEngine.cpp:210–217
 ① StLexer::Tokenize                                                    :231–238
 ② StParser::ParseProgram                                               :242–243
 ③ 非 PROGRAM 注入隐式 EN/ENO（体首 ENO:=EN; 包体 IF EN THEN）          :165–208
 ④ StCodegen::Run(prog, result.ops, rr)                                  :251–254
 产物：ops / opLines / declaredVars / inputs / outputs / inOuts / sharedVars / retVar / *AggPlans
 {#include} 由宿主在编译前展开                                            common/src/StInclude.cpp
```

**IL**
```
IlEngine::Compile(name, text, IlContext)         ieccore/src/IlEngine.cpp
 IlContext{decls, externals, types, catalog}     构造于 RuntimeEngine.cpp:896–925
 IL 是 POU 级语言，**不在 LD 网络里**（ldmicro.h 的 ELEM_* 清单里没有 IL 元件）
 IL 与 ST 共用同一套词法；IL 没有源码声明段，声明来自 PouDoc.vars + 外部可见表
 ResolveJumps()                                   IlEngine.cpp:2193–2204
```

**SFC**
```
SfcCompiler::Compile(pouName, chart, externals, &IlContext)   ieccore/src/SfcCompiler.cpp
 步      → 内部状态变量 $SFC_<POU>_X_<步名> / _P_<步名>        :166–168、:635–637
 转移条件 → 包装成临时 PROGRAM 交给 StEngine 编译               :262–269（CompileCondition）
           IF <cond> THEN t:=1; ELSE t:=0; END_IF
 fire    = 条件 AND 全部源步激活；同源转换按 priority 互斥       :341–404
 步方程  → X' = (X AND NOT out) OR in                           :406–440
 进入/离开沿 _act_/_dea_；定时限定符用 _t0_<步>、el/at/q 槽      :442–465、:585–615
 动作体  → language 字段为 "ST"（默认）或 "IL"                   SfcModel.hpp:30–34
            IL → CompileIl（同一 IlEngine、同一份声明表）        :221–239
            ST → CompileSt（包成 PROGRAM 交给 StEngine）        :202–216
 动作体包在 IF <guard> THEN … END_IF 里；段尾 kEndOfProgram     :629–631、:639
```

**FBD**
```
FbdCompiler::Compile(pouName, graph, vars, catalog)   ieccore/src/FbdCompiler.cpp:72
 **直接发射 IrOp**，既不转 LD 元件也不转 ST
 节点：block / var / out / const                     FbdModel.hpp:31–45
 拓扑排序、禁止组合环（"存在反馈环…请改用 SFC/ST"）     FbdCompiler.cpp:225–251
 块库 21 个：AND/OR/XOR/NOT、ADD/SUB/MUL/DIV/MOD/MOVE、EQ/NE/GT/LT/GE/LE、
             TON/TOF、CTU/CTD、R_TRIG/F_TRIG            FbdModel.cpp:20–52
 有状态块按 label 当实例名派生内部状态槽，实例名必须唯一   FbdCompiler.cpp:156–182
 跨周期内部量经 FbdCompileResult::stateVars 报给宿主登记  FbdCompiler.hpp:24–30
```

**POU 块（`blockType` = 一个 POU 名）**：引脚规则只有一条，在 `FbdModel::FbdPinsFromIface`
（`FbdModel.cpp:81`），编译器与编辑器画布都调它 —— 两边各算一套就会出现"编译认这个块、
画布按 2 进 1 出画"的错位（工程文件存的是 POU 名，画错了编译器也不会拦）。

| POU 类型 | 输入侧引脚 | 输出侧引脚 |
|---|---|---|
| `FUNCTION_BLOCK` | `VAR_INPUT` + `VAR_IN_OUT` | `VAR_OUTPUT` + `VAR_IN_OUT` |
| `FUNCTION` | 形参域（全部 VAR） | 返回值变量（IEC 惯例 = 与 POU 同名的那个） |

`VAR_IN_OUT` 两侧各占一个引脚，且**同一个实参**（编成 `OP_ST_CALL` 时只映射一次：
映射两次会被 `StLink` 判成"形参重复映射"直接拒绝链接）。

### 9.3 统一载体：`OP_ST_CALL = 114`

```
op = 114
name1 = 被调 POU 名（FB / FUNCTION）
name2 = FB 实例名（FUNCTION 可空，空则自动 "<POU名>_<序号>"）
name3 = "形参=实参,形参=实参"（实参必须是变量名，不支持字面量）
literal = 0 描述行 / = 1 续行（装不下时按"完整对"分块，块上限 127）
```
约定文档 `common/include/ladderapp/common/StLink.hpp:7–22`；常量 `IrModel.hpp:108`。

### 9.4 `ExpandStCalls` 的展开规则（`common/src/StLink.cpp:247–765`）

```
               ┌─ OP_ENO_PUSH(188)              （被调方有 ENO 形参才发）
LD 梯级里的  ──┤─ pre：实参 → <实例>_<形参> 拷贝    :595–617
OP_ST_CALL   ──┤─ 被调 POU 体（全部名字加 <实例>_ 前缀，JMP literal += bodyBase） :619–666
               ├─ post：<实例>_<形参> → 实参 拷贝   :683–705
               └─ OP_ENO_POP(189)
```

| 机制 | 行号 |
|---|---|
| **环检测先行**（运行期无调用栈，A→B→A 会无限铺开） | 197–243、262–270 |
| 前缀 `PrefixName`：`"<前缀>_<名字>"`；直接地址 `%MW0` 豁免；`$` 临时量 → `"$<前缀>_<原名>"` | 151–155 |
| 形参分类：`pre` = 输入（体前拷入）/ `post` = 输出（体后拷出）/ `both` = VAR_IN_OUT（前后各一次） | 391–441 |
| 重复形参报错（否则后一个静默覆盖前一个） | 398–404 |
| 聚合 IN_OUT **真按引用**：体内 `sp.Id` 整串改址成 `<实参>.Id` | 447–501、532–558 |
| 聚合 INPUT/OUTPUT 按 `StLinkedAggPlan` 逐槽拷（整数 OP5 / 浮点 OP138 / 字符串 OP166） | 604–617、692–705 |
| EN 缺省注入 `EN:=1`（不写 EN = 无条件调用） | 565–577 |
| `VAR_GLOBAL`/`VAR_EXTERNAL` **不加前缀**（否则全局被拷成每次调用一份） | 508–521、`StLink.hpp:67–69` |
| 透传的 JMP 按 `inToOut` 重映射（展开会插入算子 → 下标全体后移） | 288–308、710–729 |
| 多遍到不动点（支持嵌套调用），上界 `pous.size()+2` | 742–754 |
| 行号/POU 归属数组透传（供 FB 源码行断点映射） | 636–637、664–665 |

**FB 实例状态 = 前缀变量**：`<实例>_<成员>` 跨扫描周期保持；同一实例多处调用共享同一组前缀变量（`StLink.hpp:22`）。

### 9.5 跨语言调用能力矩阵

| 宿主语言 | 能产 `OP_ST_CALL` | 装载期是否展开 | 可否调用 FB/FUNCTION |
|---|---|---|---|
| **LD** | ✅ `ELEM_ST_CALL=0x42` | ✅ `RuntimeEngine.cpp:1470` | ✅ |
| **ST** | ✅ `EmitPouCall` / `EmitCallStmt` | ✅ `:1539` | ✅ |
| **IL** | ✅ `CAL/CALC/CALCN`、隐式引脚、`S/R` 作用于 FB 实例 | ✅ `:1655` | ✅ |
| **FBD** | ✅ POU 块（`blockType` = catalog 里的 POU 名） | ✅ `:1666–1691` | ✅ |
| **SFC 动作体（ST）** | ✅（`SfcCompiler` 现在拿到 `types` + `catalog` + 带类型的外部表） | ✅ `:1692–1715` | ✅ |
| **SFC 动作体（IL）** | ✅ `CAL …` | ✅ | ✅ |

> **2026-09 已补齐的两个缺口**（原来写在这里的"已知缺口"已消除）：
> 1. **FBD 段调用 FB/FUNCTION**：`blockType` 命中可调用目录时，块节点编成
>    `POU 名 / 实例名（label）/ 形参=实参` 的 `OP_ST_CALL`；引脚数/引脚名取签名
>    （FB：输入 = `VAR_INPUT`+`VAR_IN_OUT`，输出 = `VAR_OUTPUT`+`VAR_IN_OUT`；
>    FUNCTION：输入 = 形参域，输出 = 返回值）。装载期同一遍展开。
> 2. **SFC 段调用 FB/FUNCTION**：动作体与转移条件的编译拿到了类型表与签名表；
>    SFC POU 自己的变量表（含 `Cnt1 : Cnt` 这类 FB 实例声明）**带类型**进外部表，
>    stengine 照签名表把它认成 FB 实例（只给名字会退化成"'Cnt1' 是变量，不是 FB 实例"）。
>    段级 `ExpandStCalls` 与 LD/ST/IL 同一条路径。

### 9.5.1 FB / FUNCTION 不再限定 ST

`FB/FUNCTION 只能是 ST` 这条硬约束已解除：**IL / FBD / SFC / LD 都能写 FB/FUNCTION**。

| 环节 | 做法 |
|---|---|
| 编译 | 非 ST 的 FB/FUNCTION 走与该语言 PROGRAM 段**同一套编译器**（`IlEngine` / `FbdCompiler` / `SfcCompiler`），只多两步：① 剥掉体尾的 `INT_END_OF_PROGRAM(255)`（它是"段结束"标记，留在被内联的体里会把调用方剩下的部分整段截断）；② 从变量表的 `cls` 列派生接口（`inputs/outputs/inOuts/sharedVars`，`FUNCTION` 另取与 POU 同名的变量当返回值） |
| 签名 | 先按接口建 `StPouSignature` 进目录，**再**编译 ST 侧 —— 否则"ST 调用 IL 写的 FUNCTION"会在 ST 编译阶段就被当成未声明 POU 拒掉 |
| 链接 | 与 ST 的 FB/FUNCTION 进同一张 `linkedPous`，`ExpandStCalls` 一视同仁 |
| 编辑器 | `FillInterfaceFromVars` 用同一判据推导接口、`CheckLink` 提前跑一遍展开，保证"编辑器说能编" == "装载期能装" |

返回值约定：**与 POU 同名的那个变量**就是返回值（IEC 惯例，等价于 ST 的 `FUNCTION f : T`）。
它只当返回值用 —— 不再进 `outputs`/`formals`，否则位置实参的元数会多算一个
（`Dbl(21)` 会报"缺少实参 Dbl"）。

编辑器侧同步放开了三处（否则"编得出来却建不出/选不到"）：

- **新建 POU 对话框**不再把 FB/FUNCTION 的语言锁成 ST（`editor/PouDialogs.cpp`），
  并按选择给出声明约定提示：非 ST 的 FUNCTION 要有"与 POU 同名的 OUTPUT 变量"当返回值。
- **梯形图的 ST_CALL 候选表**不再只收 ST 的 FB/FUNCTION（`EditorWindow.cpp` 的
  `refreshStSupport`）：五语言写的可调用 POU 都进候选，接口从变量表 `cls` 列取
  （ST 仍从声明源码抽）。
- **保存时的 LD→IR 编译**对全部 LD POU 生效（不分 POU 类型），所以梯形图写的
  FB/FUNCTION 存盘时就把 `ir.ops` 备好了 —— 装载期用的是同一份产物。

回归：`test/polyglot_test.cpp`（FBD 段调 FB / SFC 的 ST 与 IL 动作体调 FB /
IL 与 **LD** 写的 FUNCTION 被 ST 调用 / 非 ST 的 FB 编不过时点名报错）。


### 9.6 统一变量层

所有语言的操作数最终落在**同一张「名字 → 槽」运行期变量表**（`IrInterpreter::vars_`）。

| 来源 | 登记点 |
|---|---|
| 全局变量 `ProjectDoc.globals` | `RuntimeEngine.cpp:1815–1818` |
| POU 局部变量（IL/FBD/SFC 用 `PouDoc.vars`；ST 在源码里声明） | `:1819–1820` |
| LD 符号（触点/线圈名即共享变量名） | `:1807–1813` |
| ioBits | `:1824–1827` |
| 轴状态变量（前 2 个 DINT、后 4 个 BOOL） | `:1828–1835` |
| 轴/轴组引用实例 `AX0.Id` / `.bSim` | `:1839–1847` |
| FB 实例状态变量 `<实例>_<成员>` | `:1165–1195` |

- 统一可见性表 `VisibleVarDecls(doc)` = LD IR 符号 + IO 位 + 轴引用 + 轴状态 + 轴组 + 全局变量 + 各 POU 声明，重名"先到先得"（`common/src/ProjectDoc.cpp:1197–1219`）
- 因为共享一张表，两个 POU 的同名"局部"会互相覆盖 → **装载期显式报错 rc=4**；LD 符号是"引用"不是"声明"，不参与归主检查
- **两套前缀约定并存，别混**：
  - ST_CALL 实例：`"实例名_成员名"`（下划线）
  - CONFIGURATION 程序实例：`"实例名.变量名"`（点号，`RuntimeEngine.cpp:1521–1524`）
  - 改名顺序必须先 `ExpandStCalls` 再 `QualifyOps`，否则 StLink 注入的 pre/post 拷贝会指到不存在的槽（`:1549–1552`）

### 9.7 编辑器侧的"平行链路"

保证「编辑器里语法检查通过」==「装载期能加载」：

| 机制 | 位置 | 与装载期的一致性 |
|---|---|---|
| `CompileFbBatch()` | `EditorWindow.cpp:334–391` | 同一库顺序、同一 `{#include}` 展开、同一 `CompileInDependencyOrder` |
| `BuildPou()` | `:430–570` | 与装载期逐语言同构的分支 |
| `CheckLink()` | `:397–419` | 提前跑一次 `ExpandStCalls`，把"未定义被调 POU / 调用环 / 重复形参 / FB 缺实例名"报进消息面板 |
| `VarScope.cpp` | `:163–359` | ST/IL/LD 共用同一份"已声明集合"；IL 助记符与 ST 关键字**分开存放**；基本类型名取自 stengine 单一事实源 `StBasicTypes()` |

---

## 10. IR 指令集概况

`common/include/ladderapp/common/IrModel.hpp`，编号与 `third_party/ladder/intcode.h` 的 `INT_*` **逐号对齐**（`IrModel.hpp:101–102`）。

| 区间 | 类别 |
|---|---|
| 1–31 | 位/整数基础（SET_BIT/CLEAR_BIT/COPY_BIT_TO_BIT/SET_VAR_TO_LITERAL=4/SET_VAR_TO_VARIABLE=5/ADD…XOR/移位/位操作） |
| 50–59 | IF 组（57/58/59 浮点比较）；172–173 字符串 IF；60=ELSE、61=END_IF |
| 105–110 | 伺服原语（MOVE/HOME/ENABLE/JOG/STOP/PARAM） |
| **111–114** | 跳转族 + `OP_ST_CALL` |
| 120–126 | ST 结构体/数组元素访问（ELEM_BASE/APPEND_STR/APPEND_IDX/LOAD/STORE/ISQRT/VBASE） |
| 130–138 | 浮点算术与拷贝 |
| 140–145 | 类型转换（ITOR/RTOI/ROUNDF/FABS/CEIL/FLOOR） |
| 150–159 | 浮点数学（SIN/COS/TAN/ASIN/ACOS/ATAN/EXP/LN/LOG/POW） |
| 160–162 | 指针（PTR_OF/DEREF_LOAD/DEREF_STORE），指针值 = 槽号 + 1 |
| 165–171 | 字符串（ASSIGN/LEN/CAT/LEFT/RIGHT/FIND），aux 打包容量 + 宽标记 |
| 175–186 | 串↔数互转、**`OP_TRAP_RANGE(179)`**、BCD、TIME 族 |
| 187–190 | `OP_TRAP_ENUM(187)`、`OP_ENO_PUSH(188)`/`OP_ENO_POP(189)`、`OP_TASK_CTL(190)` |
| 191–201 | 数据处理族（SEXT/ZEXT/BITS↔REAL/SWAP/POPCNT/RAND/HEX/BIT_TEST/REAL_IS_OK） |
| 202–220 | 数组批量运算（ARY_ADD…ARY_COPY/FILL/XCH/WTOB/BTOW） |
| 221–243 | 系统/字符串扩展/文件族（`__SYS_EPOCH_MS`…`__FILE_READ_VAL`） |
| 244–245 | 64 位位模式复制（BITS_TO_LREAL / LREAL_TO_BITS） |
| **260–264** | **MC 运动控制**（MC_STAGE_I/STAGE_R/CMD/GET_I/GET_R） |
| 255 | `INT_END_OF_PROGRAM` |

显式命名的 `ir::OP_*` 常量约 135 个。

---

## 11. 架构边界与已知缺口（写文档/排错必读）

1. **运行期没有调用栈** → 调用环在装载期被拒（`StLink.cpp:262–270`），不支持递归/重入。
2. **任务调度无真抢占** → 优先级只决定"谁先算"，看门狗是**事后判**，拦不住正在跑的这一拍。
3. **同一基周期内多任务读同一份输入快照**（`RunActivation` 不动过程映像）。
4. **ioBits 会顶大过程映像**：路由不到既有通道表的 ioBit 在映像尾部新开一格，
   所以 `board->InputBytes()` 可能大于工程 `io.inputBytes`（日志里写明"其中 ioBits 顶入 N 字节"）。
5. **返回码 6（记忆区越界）**在头文件注释里没列，只在 `RuntimeEngine.cpp` 落地。
6. **RESET 只复位任务状态，不动变量**：本项目是平坦槽表，"复位某任务的实例变量"会牵动别的 POU。
7. 更多语言层面的有意保留差异见 `stengine/README.md`（P3 可移植性差异、P4 未实现清单）。

### 11.1 逻辑时钟 ≠ 任务激活次数（定时器为什么不能按拍数断言）

- **逻辑时钟**（`IrInterpreter::timeNs_`）由 `CycleStart()` 每次推进 `cycleUs_`（= `BasePeriodUs()`，
  通常是 1 ms）。`DoScanCycle` 每转一圈都会调 `CycleStart()` —— **与这一圈有没有任务到期无关**。
- **任务激活**只在该圈到期时发生（`TakeDueTasks`）。扫描跑不过基周期时（本项目实测 5~11 ms/圈 vs
  基周期 1 ms），`nextDueUs` 会落后并被重置为 `nowUs + interval`，于是**时钟走得比 POU 自己的
  激活次数快**。
- 后果：库定时器 / SFC 的 L·D·SD·DS·SL 这类"按逻辑时钟到点"的量，**外部无法按扫描拍数稳定断言**
  —— 实测同一份工程里 `sfL`（L 限定符执行次数）跑出过 20 / 13 / 8 三种末值，那是测量相位差，
  不是语义差。
- 这是**有意的设计**（`SfcCompiler.cpp` 1.5 节注释：既不用编译期 `cycleUs_`，也不用墙上时钟），
  换来的是"定时器在慢任务上按真实时间到点"。代价就是上面这条可观测量差异。
- 断言策略因此分两条通道：`test/basic_instr_host_test.cpp`（真实上位机，只断言"窗口内见过 /
  窗口末尾稳定"）与 `test/basic_instr_selftest_test.cpp`（`--selftest` 逐拍注入，1 圈 = 1 次激活
  = 1 ms，数拍数的量在那里精确）。

### 11.2 本轮已消除的边界（2026-09）

| 原边界 | 现状 |
|---|---|
| FB/FUNCTION 只能是 ST | 已解除：IL / FBD / SFC / LD 都能写，接口从变量表派生 |
| SFC 段不展开 `OP_ST_CALL`（IL 动作体写 `CAL` 撞"未知 Op"） | 已修：FBD/SFC 段统一走 `ExpandStCalls` |
| FBD 段无法调用 FB/FUNCTION | 已修：POU 块编成 `OP_ST_CALL` |
| `%Q` 映像与命名 ioBits 两条独立通路 | 已统一：ioBits 绑进映像，只有一条搬运路径 |
| 强制表顶不住输入注入（ioBits 并入映像后暴露） | 已修：`RefreshInputs` 后 `ReapplyForcedInputs` |


---

## 附：关键调用速查

```
装载：  RuntimeEngine::LoadAndCompile            runtime/RuntimeEngine.cpp:927
扫描：  RuntimeEngine::ScanLoop / DoScanCycle    :2256 / :2287
调度：  BuildSchedule / TakeDueTasks / RunScheduledCycle  :643 / :816 / :853
执行：  IrInterpreter::RunSegmentFrom            irvm/src/IrInterpreter.cpp:1052
链接：  StLink::ExpandStCalls                    common/src/StLink.cpp:247
LD编译：IntCodeBuilder::GenerateIntermediateCode third_party/ladder/intcode.cpp:425
ST编译：StEngine::Compile                        stengine/src/StEngine.cpp:210
IL编译：IlEngine::Compile                        ieccore/src/IlEngine.cpp
SFC：   SfcCompiler::Compile                     ieccore/src/SfcCompiler.cpp
FBD：   FbdCompiler::Compile                     ieccore/src/FbdCompiler.cpp:72
运动：  BuildMotionLayer / PumpMotion            runtime/RuntimeEngine.cpp:2448 / :2595
```
