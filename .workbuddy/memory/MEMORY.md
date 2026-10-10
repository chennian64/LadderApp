# LadderApp 长期笔记（curated）

> 细节见各期日志与 docs/ 文档；源文件 UTF-8 noBOM、LF；只留"动手前必读"的定稿口径。

## 当前批次：CODESYS 实现度比对（2026-10-09）
- 文档 `docs/CODESYS反编译实现度比对-2026-10-09.md`。比对用"语义符号"，别按 CODESYS 字面名猜（F2/F3 曾误判）。
- 已落码：LD_BRACE/线宽三档/Above 层；写值路由、自动声明、JMP/LBL/RET、元素断点、单步 F10/F11；拖动插入三角；在线触点通电框（10-10 定稿：留缝＋深描边，见"触点符号"节）；喂腿贯通；并联通用树；**画布文字单元就地编辑 + 「…」输入助手（10-09 深夜落码，10-10 修命中优先级）**。
- 剩余缺口（10-10 更新）：①打印轻量口径（printLadder 整幅 grab 分页，EditorWindow.cpp:5753-5790）②LD 画布无单测（test/unit 29 源全 IR/VM）。③断点禁用态/入口、④并联复接竖线两档（10-10 收口，默认单线）、⑤拖声明文本建元件均已落地。
- 口径：先写完代码、最后统一验证；验收＝编译通过；测试用户接管。

## 触点符号 / 文字单元（2026-10-10 定稿，改这两处前必读）
- **触点在线能量口径＝"得电留缝通电框、失电空、杆永远中性色"（2026-10-10 按 InoProShop 原档实拍两轮定稿）**：得电 = 两杆之间一枚**通电框**——`simOn` 蓝填充 + 自身 `darker(200)` 深一档描边，与两杆之间各留 **2~3px 底色缝**（代码按画笔中线 3px，杆/框 1px 描边各吃半格、可见 ~2px）、满符号高（原档实测：内档 21px＝缝2+框16+缝3；我们杆距24−杆宽3 内档恰好也是 21px，逐像素照搬）；**不是贴杆满档实心条**（用户拍板"不能填满"）。失电 = 中间**什么都不画**（FlowNotReached 的 Light(LightGray) 板浅底近隐形，暗色等价＝不画，状态交给走线蓝/灰）；竖杆永远 `outline=def`+`fill=boxFill`（NWLContactCell.cs:219-222）。`SymbolColours` = `{outline, fill, flowFill}`。**教训：3S 反编译源 ≠ 汇川实机渲染**——:149-167 的 `Inflate(4,4)` 外扩色板在实机不存在（杆外四周全是网络底色），别再按反编译源"纠正"回外扩框。历史四段：13×20 状态方块（失电也填 slotFill＝黑洞，投诉"白底黑条"）→ 整块删＋外扩框（PaleGreen→蓝框）→ 贴杆满档实心条（投诉"不能填满"）→ 现口径。走线止于杆外侧（:298 `Left-1`/`Right+1`）。**线圈有意不动**。
- **文字单元命中两趟**：`TextCellHit` 有两个矩形 —— `r`＝宽松命中区（实例名/类型名是**整框宽**，为对齐 CODESYS `cellType` 宽），`h`＝贴身区（0/1 = 字面矩形；2/3 = 实参方块，同 `r`）。`TextCellAt` 先认 `h` 再退 `r`（密集版面上名带会压住上一级的框外实参方块，不先认贴身就会点着 A 开出 B）。**面板几何/选中高亮/探针 `cellOf` 读 `r`，别改**。
- `TextCellAt` 在 `mousePressEvent` 里**吃事件**（`m_textCellPress`+return）：点在文字单元矩形内的点击不会落到选元件/选线/拉线上。

## 并联（喂养＋通用树，2026-10-09 晚定稿，改并联前必读）
- `LdBuildBounds`（draw.cpp:1242）＝**唯一版面出处**：量宽 :3400／量高 :3436／列宽表 :476／落笔 :7609 各只调一次；旧四条内联拷贝与双算对拍 `LdReportBoundsMismatch` 已删。
- 落笔＝单条成员循环（:7587-7905）：成员带位来自规划器；**去向**定收尾——RAIL=右复接竖线（:7824）／PIN=收线进方块引脚（:7742；被喂方块最后垫上，框缘要先量）。
- 副作用契约：量宽入口保存/恢复 `m_feedLaneBase`、量高入口**不**恢复；`laneRow/pinRow`＝引脚行栅格单位（×`INSN_PIN_PITCH`=2 字符行），落笔 `legLane/legPin`＝字符行；`m_feedLegRow` 只当 `>=0` 标志；模拟态 `"+"` 特例已退役。
- 喂养唯一权威＝`ElemSubcktParallel::feedPin[]`（腿 k↔第 k 条记录）；`$wf_` 只剩装载迁移器（幂等）。问"引脚被喂着吗"只有 `IsParallelFeedMode`+`LdFeedPinsOf`/`BoxPinIsFed` 一条路（行号 vs 形参名不许取并）。
- "跨接装饰"真身＝并联括号**双线档**（`NWLBoxConnectorCell.Doubled=UseParallelLines`，BoxTreePainter.cs:3236-3248），非独立图元。**我方两档已齐（10-10 收口）：默认 `LD_BRACE=0`＝单线（OR 口径——触点/普通并联 `Mode==0`；判据 `!_bAlwaysSingleBranchLines && Mode != 0`，只有 box 并联 SCE 才双线），双线档＝`LD_BRACE=1` 观察档；改判据＝用户实机截图"垂直并行线是一条线"。**

## EN/ENO 与灰显
- noEN 七族＝数学/比较/RANGE/MOVE/RES/RS/LUT：`Add*` 读 `IsInsertWithoutEn()`；菜单 0x13A；稀疏键 `"NoEN":1`。恒带族＝定时器/计数/移位/伺服/ST_CALL。工具箱勾选框只构造时读一次。
- EN=FALSE 灰显：只灰"引脚名+实参文本"；判据 `BoxEnPinIsGate`；门控 `LiveView() && !poweredBefore`；色 `simOff`；探针 `box_en_inactive`。

## 断点 / 自动声明 / 写值路由（B 批定稿）
- 断点两层：梯级 `ElemSubcktSeries::breakpoint`＋元素 `ElemLeaf::breakpoint`（稀疏键），F9 元素优先；画在 Below 层（LightCoral 底板／Yellow 命中）；不进指纹；重绘走覆盖版 `repaint()`。
- 自动声明 `ld/autoDeclare`（默认开）：开→静默落声明（NUM→INT 余 BOOL）；关→三选一。JMP/LBL 走 ShowSimpleDialog 不进闸（尾部三参 before2/optionalMask/typeHint，9 调用点 16 实参）。
- 写值路由：在线 EtherCatMonitor→远程 LA1→本机 StDebugger→画布仿真；判据 `Simulate::IsInSimulateMode()`（别加 IsRuning()）。

## 绘制管线（P0–P7）
- 规划 `docs/LadderApp绘制管线改造规划-2026-10-08.md`（§10＝P5c+B3，§11＝并联通用树）。已验：P0–P5、P6、P7-1/2（`LD_BRACE` 10-10 起默认 0＝单线/OR 口径）、F1、F2、G1–G9；未做：P7-3 字体驱动行高、G11。
- 缓存铁律：改模型必须 `MarkContentDirty()`；缓存键＝梯级指针+`LayoutEpoch()`；**纪元必须含结构世代 `Circuit::StructGen`** —— 装载（`FreeEntireProgram`）/撤销换栈（`PopProgramStack`）会释放重建全部 rung，分配器把同尺寸块复用回**同一地址**时"rung 指针比较 + 内容深度指纹"双双看不出变化，缓存误命中、落笔期解引用悬垂 `cell.leaf/cell.parallel`（症状：`--shot` 报 `ld_layout_active … advMismatch=1` 点名 `which=0x03`，约 10% 偶发，2026-10-10 修）；裸 `repaint()/update()` 只许"内容没变"的覆盖层刷新；浅指纹兜不住"占位符替换"、**深度指纹兜不住"同地址换血"**。FBD 编辑器独立世界，别合并。

## 交互层 vs CODESYS
- 文档 `docs/CODESYS交互层对照-拖拽与连线-2026-10-08.md`。连接件族可点选/部分可 Del/引脚可拖；"点一下变粉的宽线片"＝加宽的主输出连接件。g6 探针要自插带 EN 的干净 RS。
- 插入点刻线、落点菱形按住即显＝我方增强（CODESYS 无/时机不同），别当差异去补。

## CODESYS 源码参考
- 反编译 `.workbuddy/refs/codesys-nwl/`（NWLEditor/＋InoControls/）。坑：类型在 `Inovance.InoPro.InoControls`，`Controls.dll` 不存在。三口径：行高字体实测；触点=线圈同类；三遍分层绘制。重做工具 ilspycmd 8.2.0.7535（11.x 装不上）。
- 画布文字编辑＝统一装置 `NWLTextCell`：`"..."`＝`ST_BUTTONTEXT`（NWLTextCell.cs:220，**仅编辑态挂上**）；「…」条件 `_context.bInputAssistant && !_bNoHelpButton`（:408）；点「…」→ `CreateInputAssistantService().Invoke(categories)`（:788-804）；7 上下文工厂 TextContextFactory；四处挂载＝框类型 :4148（宽=整框宽-3 :4273）／实例 :4164／输入引脚 VisitOperand :1899-1903／输出连接 :4420（context 于 CreateOperandCell :1489 挂）。**我方五处已落码（10-09 深夜四处；10-10 晚补第五处＝触点/线圈操作数名 kind 4）**：`DrawWidget::m_textCells` 登记表 + 面板 = `QLineEdit`+右端 `"..."` `QToolButton`，点两次进编辑、Enter 提交/Esc 取消/失焦提交、写回 `MainControl::BoxEditTextAt` → `Circuit::EditBoxText`，可编性判据唯一出处 `ldmicro.h` 的 `BoxTextCellEditable`（kind 4 字段在 `BoxTextField`：ELEM_CONTACTS→`d.contacts.name`、ELEM_COIL→`d.coil.name`；登记在 `DrawLeafBody` 的 λ `noteLeafNameCell`，与 `CenterWithSpaces` 同源几何；空名画 "???" 但登记/编辑文本＝空串）。**「…」按钮必须挂焦点代理：`m_textEditBtn->setFocusProxy(m_textEdit)`**（方向＝按钮→编辑框；挂反＝焦点真落按钮、打字全废）——否则 Qt 的点击焦点扫描把焦点交给画布（StrongFocus）→ 编辑框失焦即提交 → 面板在 release 前被拆、"…"永远点不动；**只有自发鼠标事件走那条扫描，直投 sendEvent 的探针看不出来（假绿）**。探针 `ld_textcell`：⑤ 用 `QTest::mouseClick` 真事件 + 前置"窗口激活＋画布 setFocus"（shot 环境窗口未激活时编辑框压根没焦点、`at=null` 同根因），期望 `asst=1/1 via=mouse`、`leaf=1/1/1 coil=1/1/1/1`（2026-10-10 晚全绿）。

## 坑与事故口径
- **双会话共树＝先暂停再写**：两类损伤——乱码（`encode('gbk').decode('utf-8')` 严格往返可反解）＋吞行（注释/键名被吃）；恢复源 WorkBuddy file-history 快照；修完以编译器为 oracle。
- `AllocLeaf()` 是 malloc：union 加字段后每个分配点显式赋值（AddXxx/LoadLeafFromBuffer/GhostFillLeaf）。
- 栈坑：大对象不许当局部量（0xC00000FD）；/STACK:33554432 已根治。sizeof：Circuit 8.9MB／PlcProgram 69KB／Parallel 6KB／Leaf 912B。
- `--shot` 抖动族别单列回归：`wire_select_vertical`、`pinwire keyFed`、`stcall_out_conn*`、`spot` 串味连带 SKIP、size 异常、`layouts/cells` 掉档；判定＝PASS|FAIL 排序/时序 join diff 基线。别名 `ladderEditor --shot <目录>`；Debug 前置 Qt bin；日志用 `Start-Process -RedirectStandardError` 或 bash 重定向（PowerShell 0 输出＝没跑起来）。
- 判灰显/颜色别靠肉眼：diff 定位 bbox→取变化前墨迹像素看同点位色。
- **别跨帧对账**：截图的版面和登记表/矩阵可能来自不同时刻（分幅重绘、布局随内容变化）—— 拿 step② 的图去比 step④ 的 `m_textCells` 会得出"画与登记分家"的假结论。要对比就用同一帧的印字（例：`DrawInsnBox` 里临时印 `which==ELEM_TON` 的 `cy`）。
- 抖动族补一条：`box_bool_to_wire_pinwire`（签名 `selRow=-1 selBox=0 fallback=1`），历史上反复红绿，别当回归。
- `--selftest` 有 2 条 FBD 失败（N 修饰未生成 kNot / S 修饰落在 block 输入脚应报错却通过）＝**并行会话**在改的 `ieccore/src/FbdModel.cpp`，与 LD 侧无关。
- 构建铁律：先 unset 大小写两套 http(s)_proxy（撞键 MSB6001）；Debug 供自检，Release 是用户实际运行那份、收尾必补。
- **假绿防线**：构建若 link 失败（LNK1168＝exe 被占用），post-build 部署步不跑 → 探针仍跑旧 DLL、像素 diff 全 0 像"零回归"。跑判定前先核对 `build/editor/{Debug,Release}/ladder.dll` mtime 晚于改过的源码。
- **布局缓存 vs 整批重建（2026-10-10 修）**：判据 `LdRungLayout::key` 只比 rung 指针 —— 装载/撤销后会"同地址换血"，必须叠 `Circuit::StructGen`（绘制管线文档 P3 补丁）。取证手法：`PaintCell` 失配处印 `cx/end/advC/gStart/lay.wCols/p->count`；现象谱：`expect`（布局期）与 `end`（落笔期重算）差一个量级、`p->count` "看起来合理"但载荷是别人的。**只跑一次不足以判定修复**（~10% 偶发）：加临时早退开关把单次压到 ~2 分钟（停在失配段之后）、连跑多次。
