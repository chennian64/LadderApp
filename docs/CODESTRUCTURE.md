# 目录结构

一次重组（2026-10-02）之后，仓库根只剩**源码模块**与四个约定目录：`build/`、`samples/`、
`test/`、`artifacts/`。以前散在根上的构建日志、逐帧截图、生成的被测工程、CTest 状态目录
全部收进 `artifacts/`（gitignore），手写样例工程收进 `samples/`。

## 根：源码模块

| 目录 | 内容 |
| --- | --- |
| `common/` | 与 UI/运行期共用的数据层：`.ldproj` 读写（ProjectDoc）、IR 模型、ST 声明表与链接器（StLink）、IEC 库元数据（含 MC_* 运动库 McIecLib）、LA1 设备协议、直接寻址、记忆区。含 POU 子对象（动作/方法/属性/转移）的模型（`PouDoc::members`）与收集期展平合成（`SynthesizeMemberPous`） |
| `stengine/` | ST 文本 → IR 的编译引擎（含内建类型表、产码）；成员体编译（`StEngine::CompileMember`、`MemberStubSignature`） |
| `ieccore/` | 图形语言编译器：FBD、SFC、IL，以及 PLCopen（IEC 61131-10）交换。FBD/IL 支持成员体的宿主变量前缀（ownerVars/ownerDecls），SFC 支持命名动作/命名转移 |
| `irvm/` | IR 解释器（执行段、断点、运动宿主接缝） |
| `irnative/` | IR → C → 本机机器码后端 |
| `motion/` | 运动控制层（纯 C++17，无 Qt）：单轴状态机、梯形/S 曲线规划、仲裁、后端接口 |
| `runtime/` | 虚拟/真实 PLC 运行时 `ladderRuntime`：扫描调度、EtherCAT 桥、假马达后端、Modbus 从站、OPC UA 服务器、LA1 设备服务、下载/启动工程/保持区 |
| `ethercatsim/` | EtherCAT 虚拟从站模拟器（独立 exe，真帧进 SimRing） |
| `editor/` | `ladderEditor`（Qt）：LD/FBD/SFC/IL/ST 编辑器、设备管理器、在线监控、指令测试面板。设备树（ProjectExplorer）挂 POU 子对象节点，NewMemberDialog 添加四类成员，成员/属性 Get/Set 页签 |
| `third_party/` | 供应商代码：ladder（LD 编译与画布）、ethercat、open62541、qwindowkit、nlohmann、Qt 相关 |
| `docs/` | 设计与流程文档 |

## `test/`：测试树（按 CTest 标签分层）

```
test/
├─ CMakeLists.txt   唯一的测试构建脚本（源路径带子目录前缀；../editor 的相对路径不变）
├─ unit/            不起线程、不占端口、不碰硬件的断言套件   → ctest -C Debug -L unit
├─ network/         起真监听/回环连接的跨进程套件            → -L network
├─ e2e/             图形源 → IR → 解释器整链路套件            → -L e2e
├─ fixtures/        被测工程**生成器**（产 .ldproj + 清单，本身不断言现场行为）
├─ shots/           逐页截图工装（验收靠看图，manual 标签，不进默认判定）
└─ tools/           跑门脚本、逐帧合视频、窗口探查
```

加一个新测试二进制要改两处：`add_executable`（带子目录前缀）+ 把它加进
`_unit_tests`/`_net_tests`/`_e2e_tests` 里的对应标签集，然后 `cmake -S . -B build` 重配一次。
只写第一处的表现是"能编译、ctest 里没有这个测试"。

## 产物落点

| 路径 | 内容 | 谁写 | 版本控制 |
| --- | --- | --- | --- |
| `samples/*.ldproj` | 参考工程（e2e_sample 由测试重新生成、mc_* 手写） | `e2e_sample` / 人 | 跟踪 |
| `artifacts/fixtures/` | 生成器产出的被测工程与覆盖清单 | `*_sample.exe` | 忽略 |
| `artifacts/logs/` | 构建与跑门的控制台输出 | 人/脚本 | 忽略 |
| `artifacts/shots/` | `--shot` / `--uitest` 逐帧截图 | 编辑器与 shots 工装 | 忽略 |
| `artifacts/videos/` | 截图合成的 mp4 | `test/tools/make_all_videos.py` | 忽略 |
| `artifacts/ctest/` | CTest 的 `Testing/` 状态目录 | ctest | 忽略 |
| `artifacts/legacy/` | 重组前的历史残留（归档，没删任何东西） | — | 忽略 |

相对路径按**仓库根**为基准（CTest 把 WORKING_DIRECTORY 固定到 `${CMAKE_SOURCE_DIR}`），
手工跑生成器时也要在根目录下跑，否则产物会落进 `build/` 里。

## 回归门怎么跑

```bash
cd build && ctest -C Debug -L unit            # 提交前该跑的
ctest -C Debug -LE gui                         # 全量（含 network/selftest）
test/tools/run_tests.sh                        # 老脚本，等价物
```

多配置生成器（VS）下 `-C Debug` 不能省；`-L` 筛不出东西时先怀疑漏了 `-C`，不是没注册上。
`network` 组占回环端口，**别并发跑两个门**。

## 复杂产线夹具（test/fixtures/complex_line_sample.cpp）

一条三工位分拣线的完整梯形图（82 格），两条马达通道走两套指令：转台 AX0 用 MC_* 功能块
（`ELEM_ST_CALL` 在 LD 里挂 FB），皮带与推料 AX1 用 LD 的 SERVO 元件族。消费它的三个套件
分别看不同的通路，判据口径不一样：

- `test/unit/complex_line_report_test` —— `ladderRuntime --selftest`，一圈 = 一次激活 =
  1 基周期，数拍数的量（定时器到点拍、边沿那一拍、运动 Done 那一拍）在这里有稳定值。
- `test/network/complex_line_host_test` —— 真起虚拟 PLC 子进程，只走 LA1。实时通路上才
  看得见的四件事在这里断言：轴状态量真反馈、探针由后端收口、SERVO 动作被派发、急停掉 DO。
- `artifacts/fixtures/complex_line_manifest.json` 的 `note` 字段记了两条通路的全部实测差异。
