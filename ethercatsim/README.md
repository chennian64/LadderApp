# ethercatSim —— 协议级 EtherCAT 虚拟从站（虚拟伺服 + 虚拟 IO 控制器）

给主站（本项目 `ladderRuntime` / `ethercatlib` 里的 SOEM 主站）当"假现场"用的：
**它不产生假的 API 返回值，而是真的在网卡上收发 EtherCAT 帧**——主站的枚举、SII
读取、CoE 邮箱 SDO、PDO 周期交换、CiA402 状态机，走的是和真机一模一样的字节流程。

与 runtime 里 `--fake`（Bridge 层的内存模拟）的区别：

| | `--fake`（进程内） | `ethercatSim`（本目录） |
|---|---|---|
| 层次 | `EtherCatBridge` 内部假实现 | 真 EtherCAT 报文 + 虚拟 ESC 硬件行为 |
| 能测到的 | 业务逻辑、扫描周期、故障注入 | **主站栈本身**：枚举/SII/CoE/ mailbox/FMMU/WKC/DC 配置 |
| 要不要网卡 | 不要 | 要（一块给模拟器，另一块给主站） |

---

## 1. 接线

EtherCAT 帧的设计是"从主站出来，绕从站一圈，再回到主站"。所以模拟器收到帧后，
**就地把这一条段该改的地方改完，再从同一块网卡发回去**。因此：

```
[ladderRuntime 主站]──网卡 A ──── 网线直连 ──── 网卡 B──[ethercatSim]
```

- 两块网卡必须在同一台机器上（或两台机器各一块），Auto-MDIX 普及，直连线/交叉线都行。
- **不能用同一块网卡自收自发**：Npcap 不会把本机注入的帧回环给本机。
- 需要安装 Npcap（勾 "Install Npcap in WinPcap API-compatible Mode"）。

## 2. 编译与跑起来

```bat
cmake --build build --config Debug --target ethercatSim

:: 看网卡（挑一块给模拟器，剩下那块留给主站）
build\ethercatsim\Debug\ethercatSim.exe --list

:: 起模拟器（缺省拓扑：1 台伺服 + 1 个 16DI/16DO）
build\ethercatsim\Debug\ethercatSim.exe --adapter "\Device\NPF_{...}"

:: 另一块网卡上跑真实运行时
build\runtime\Debug\ladderRuntime.exe --project e2e_sample.ldproj --adapter "\Device\NPF_{另一个}"
```

面板按键（和 `ladderRuntime` 那套手感一致）：

| 键 | 作用 |
|---|---|
| `0`-`9` | 翻转第一个 IO 端子第 n 路输入（相当于现场拨传感器） |
| `p` | 打印现场：每台从站的 AL 状态 / 伺服 mode·状态字·位置·速度 / IO 的 DI·DO 字 |
| `f` / `c` | 给第一台伺服注入故障（0x2340）/ 清除故障 |
| `q` | 退出 |

`--no-panel` 可以关掉面板纯转发（给脚本/自动化用）。

## 3. 拓扑文件

`--topology` 指定，每行一台从站，**顺序就是拓扑顺序**（离主站最近的排最前）：

```
# 两台伺服 + 一个 32 点输入模块 + 一个 16DI/16DO
motor name=Axis1 product=0x000C0112
motor name=Axis2 product=0x000C010D
io    name=IO1   slots=0x620,0x626
```

- `motor`：`vendor`(默认 `0x00100000`)、`product`（默认 `0x000C0112`）——这两个值必须
  落在 `EtherCatManager::IsMotorHC` 的白名单里，否则主站根本不把它当马达。
- `io`：`slots` 是模块代号：`0x620`=16DI/16DO、`0x626`=32DI、`0x622`=32DO
  （来自 `EtherCatManager::ConfigIO` 的 switch，名字就是它自己写的 1616A/3200A/0032A）。

## 4. 与主站对接的契约（改这里 = 改现场设备）

| 主站行为（源码依据） | 模拟器对应实现 |
|---|---|
| `ec_config_init`：`BRD(TYPE)` 数从站 | 广播命令每站 +1 → WKC = 从站数 |
| 站地址 `APWR(ADP=-(k-1), 0x0010)` | 自增寻址：每过一个从站 ADP+1，`ADP==0` 的处理 |
| SII：`FPWR(0x0502){cmd,addr}` → `FPRD(0x0508)` | SII 映像（小端字序），一次给两个字 |
| 识别：`eep_man/eep_id`（字 0x0008/0x000A） | `VirtualDrive`=0x00100000/0x000C0112，`VirtualIo`=0x00884443/0x000B6 |
| 邮箱：`FPWR` 整段写 SM0、轮询 SM1 状态 bit3、`FPRD` 取应答 | `CoeServer`（快速/分段 SDO + abort），应答后自动置 bit3，取走即清 |
| 运行时写 PDO 映射（`PO2SOConfig`） | 对象字典里 0x1C12/0x1C13 与 0x16xx/0x1Axx 可写、可读回，**并据此动态重建过程映像** |
| `EtherCatOutput/EtherCatInput` packed 结构 | RxPDO 23 字节、TxPDO 12 字节，逐字段对齐（单测断言了这两个尺寸） |
| `ScanOp` 按 `state & 0x6F` 决定控制字 | 标准 CiA402 状态字：0x40→0x31→0x33→0x37（非标准值会让主站不停重启总线） |
| `GetIO/SetIO` 跳过过程映像前 2 字节 | TxPDO 开头是 0xF100 状态字，其后才是 0x6000+n\*16 的 DI 字；DO 对应 0x7000+n\*16 |
| `ConfigIO` 读 0xF050 / 回写 0xF030 | 槽位对象（模块代号表） |

## 5. 自动化测试（不需要网卡）

```bat
cmake --build build --config Debug --target ethercatsim_test
ctest -C Debug -R ethercatsim_test
```

`test/ethercatsim_test.cpp` 直接把帧喂进 `SimRing`、`dt` 显式给定，所以运动结果是
**确定的**，覆盖：

1. 帧/数据报切分与 WKC 规则（读 +1、写 +2、读写 +3）
2. 站地址分配 + 站点寻址 + SII 识别码 + 邮箱参数 + AL 状态机
3. CoE 邮箱：快速上传 / 分段上传 / 对象不存在时 abort / **邮箱走总线的完整收发**
4. 过程数据：CiA402 使能序列 → 新设定值握手 → 定位 → 到位；故障注入与清除
5. IO：DI 进过程映像、DO 从过程映像出来（按 `GetIO/SetIO` 的偏移断言）

## 6. 在虚拟马达上手动跑「马达指令」测试（真 EtherCAT 报文）

自动化那条路走的是 `--fake`（进程内虚拟马达 `FakeMotionBackend`）：`test/basic_instr_sample.cpp`
里的 `McMain` 程序调 MC_Power/MoveAbsolute/MoveRelative/Jog/Stop/SetPosition/Home/Reset/
ReadStatus/Read-WriteParameter，清单里的「马达指令」组逐条断言状态位与实际位置。
想在**真 EtherCAT 报文**上验同一段程序，按下面接：

1. **接线**：两块网卡网线直连，A 给主站、B 给模拟器（见第 1 节）。
2. **模拟器（B 口）**：拓扑里第 1 个从站必须是伺服 —— `basic_instr.ldproj` 的 AX0 配的就是 slave 1：
   ```bat
   build\ethercatsim\Debug\ethercatSim.exe --adapter "\Device\NPF_{B口}" ^
       --topology ethercatsim\samples\one_axis.topo
   ```
3. **主站（A 口）**：**不要加 `--fake`**，并显式给设备服务端口（面板要连它）：
   ```bat
   build\runtime\Debug\ladderRuntime.exe --project basic_instr.ldproj ^
       --adapter "\Device\NPF_{A口}" --devport 4749
   ```
   启动日志里应当看到：从站 1 被 `IsMotorHC` 认成马达（厂商/产品码来自模拟器的 SII）、
   `PO2SOConfig` 的 PDO 映射写成功、全部从站进 OP。
4. **编辑器**：打开 `basic_instr.ldproj` → 「视图 → 指令测试」→ 连接方式选**在线**，
   地址填 `127.0.0.1:4749` → 树上展开「马达指令」组 → 单条/整批跑。
5. **对照**：模拟器侧按 `p` 看现场（mode/控制字/状态字/位置/速度），与主站侧断言应当一致：

| 检查点 | 主站侧 | 模拟器侧（`p`） |
|---|---|---|
| 上电使能 | `mcPowStatus=1` | status 低字节 0x37（operation enabled） |
| MC_MoveAbsolute 到位 | `AX0_ACT_POS=10`、`mcAbsDone=1` | pos=10、target reached |
| MC_SetPosition 归零 | `AX0_ACT_POS=0` | pos=0 |
| 故障注入（面板 `f`） | `mcAbsErr`/状态字 bit3 置起 | status=0x08（Fault） |

**注意**：真总线是一拍 8ms（ethercatlib 的 RT 定时器），不是 `--fake` 的 1ms，
所以"几拍到位"会变；马达组的断言只认状态位与实际位置，不依赖拍数。

## 7. 已知边界

- 只做 CoE（邮箱）；FoE/SoE/EOE/VoE 请求会被忽略（不回应答）。
- PDO 只支持**字节对齐**的映射项（本项目主站配的都是整字节：u8/u16/i32）。
- DC 只"接收并保存"配置（0x0900 段），不做真实时钟同步/传播延时测量；主站写
  `ec_dcsync0` 能成功，但别指望硬件级时序。
- AL 状态机是**宽松**的：请求即切换，不做"PRE-OP 前必须先配好 SM0/1"这类校验。
  理由是模拟器卡住只会让调试更难，而主站真正关心的是"能不能到 OP、数据通不通"。
- 从站数上限 = 一台进程内的虚拟从站数（拓扑写几行就是几个），没有硬件延时，
  所以主站 8ms 一拍的往返会显得非常"顺"。
