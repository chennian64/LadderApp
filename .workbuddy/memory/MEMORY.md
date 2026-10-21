# LadderApp 长期笔记（2026-10-19 精简）

> 细节在 `.workbuddy/memory/YYYY-MM-DD.md` 与 `docs/`；源文件 UTF-8 noBOM、LF。

## 构建 / 判据
- 双会话共树：先暂停再写；损伤走 file-history 快照。
- 构建前 unset 大小写两组 http(s)_proxy（MSB6001）。PowerShell 侧 PATH/path/Path 三键并存会让 MSBuild 抛 ArgumentException：先合并成单一 Path 再 cmake --build；Bash 侧症状是静默 EXIT=0。
- Debug + Release 都出；`--target ladderEditor` 不重编直编 editor 源文件的测试（project_tree_test/device_manager_shot/cfc_canvas_test）→ 改 editor/common 后全量编，判据前核 mtime。
- ctest 在 build 目录带 `-C Debug`；判据串行跑；Qt 测试缺 DLL = EXIT=127。
- LNK1168：`taskkill //F //IM ladderEditor.exe`（--selftest 留常驻进程）。
- 跑 exe：`PATH="/c/Qt/6.9.1/msvc2022_64/bin:$PATH" ./x.exe args > 新名.log 2>&1; echo $?`。
- shot 基线 FAIL=16；抖动族（wire_select_vertical/pinwire keyFed/stcall_out_conn*/spot 串味/layouts 掉档）别当回归。布局缓存键含 `Circuit::StructGen`；改模型 `MarkContentDirty()`。
- `AllocLeaf()` 是 malloc：union 加字段后每个分配点显式赋值。

## i18n
- `app_en.ts`（CJK→英）/`app_zh_CN.ts`（英文源→中；CJK 源 unfinished）；新增 tr() 两个都加 + lrelease 两个 qm；lconvert 反解取证。`lrelease -idbased` 禁用。
- 探针永不按可见文本匹配：objectName/数据锚/双语 contains 或 `EditorWindow::tr()`。
- auto 语言吃 LANG：本 shell 注入 `LANG=en_US.UTF-8` → en；zh 跑 `LANG=zh_CN.UTF-8 LC_ALL=`。注册表 `ui/language` 测试后还原。
- 诊断英文化 = `DiagI18n.cpp` 词表，改词表必跑 `build/gen_diag_i18n.py`。
- 新增注释一律英文；老中文注释随邻不制造噪声 diff。
- 欠账：`app_en.ts` 落后源码 562 条（CFC 整块从未进 ts）；zh 仅 398 条（英文源口径）。

## LD / 画布
- 触点得电=留缝通电框（蓝填充+darker(200) 描边，两杆留 2~3px）；反编译源≠实机渲染，别"纠正"。
- 线圈外接框 24×26；常闭斜线 45°、`StrokeWireLine`、半跨 r=4.5（实绘 10×10）；弧带内 5.5/外 8.5；r=4.5 留白 1px 是极限。判据 `ld_canvas_test` 8..12/45°/行列无空档。
- `TextCellHit`：r=整框、h=贴身（先 h 后 r）；常量触点取反只折一次。
- 操作数留空=???+编译致命闸（Add*/GhostFillLeaf/optionalMask/编译闸六入口四处同步）；RS 族不预填。
- F9：FBD/SFC 无条件抢，LD 二态（门槛 `!IsSimulate&&!IsMonitor`）；判据用合成 ShortcutOverride。翻转实验会写脏 `artifacts/fixtures/basic_instr.ldproj`（核 `grep -c qdUndef`=0）。
- 设备断点协议零变更（只吃 seg,pc）；SFC 子图断点 key 唯一规则 `SfcBreakpointKeys()`。
- SFC 置步 = 强制 `"$SFC_<pou>_X_<step>"`（与 `SfcCompiler::xVarOf` 契约）；可能多步激活。
- 强制标记：LD `Simulate::SetForceMarks`（大小写敏感）/FBD 小写 + 画在 boundingRect 内；唯一出口 `pushForceMarks()`。
- 写值路由：EtherCatMonitor→LA1→StDebugger→画布仿真；`ld/autoDeclare` 默认关。

## 已定稿约定
- TaskType 数值=落盘契约，不得重排；single 已并入 type，别加并行 bool。
- 监视表达式 `common/ExprEval`（零 Qt，批 BF/§52 起**支持 IEC 标准函数调用**）：语义必须与 `stengine/StBuiltins` + irvm 的 Op 一致，别另立一套；名字/元数在 `Validate`（语法模式）就查；结果非有限数算失败；MUX 越界照 IN0（与 lowering 一致）；位宽/转换走可选 `TypeOf`，且**只对裸变量名**问类型（实参恰好一个 token），查不到按 64 位。Trace 读不到写 NaN。
- 符号配置（批 X/§18 + 批 BD/§50 + 批 BE/§51）：`symbols` 名单 = `exclude` + 权限三名单 `readOnly`/`readWrite`/`writeOnly`，**各自非空才写**（全缺省整段不写）；权限五态 `Auto`（按类型：`IsStringIecType` 只读，其余可写）/`ReadOnly`/`ReadWrite`/`WriteOnly`/`None`；声明属性 `{attribute 'symbol'}` 是上限（Maximal），成员级属性覆盖根（根 `none` 例外，整变量不发布），`SymbolAccessOf`/`SymbolRightsOf` **先完整名再根名**（第一个 `.`/`[` 之前），子符号可单独覆盖；三权限名单两两同名（大小写不敏感）= 整份拒绝。注释（Description）：`SymbolCommentOf(doc,name,typeComment)` 成员注释优先、空白按没写；`StTypeLeaf.comment` 最内层非空下传；词法 `StToken.leadComment/trailComment`，行尾注释归 `;`（`emit()` 统一挂 lead），空注释不建空属性。作用面只 OPC UA Vars/GetMap。
- 结构化符号（批 X）：叶子展开**只认** `stengine/StTypeLeaves`（运行期 `RuntimeEngine::Types()` 与符号页 `LoadProjectTypeTable` 同源）；叶子名=解释器平面槽名，顺序同 `StCodegen::EnumerateAggSlots`；聚合符号=ObjectNode，叶子 NodeId 仍 `var.<完整路径>`、BrowseName 只取片段、`NodesJson` 带 `parent`；叶子会**吃掉**同名顶层条目（轴 `AX0.Id` 双登记），否则重复 NodeId 让整份地址空间静默构建失败。联合体不展开、≤512 叶、深度 16。
- Trace 触发：沿（rain/fall/change）首拍只记电平；电平（above/below/equal）首拍即判；equal 靠 `triggerTolerance`（0=精确）；触发变量读不到传 NaN 不得当 0（否则 below 每拍误报）。
- Trace 双游标：锚**时间戳**不锚下标（轮询窗口会滚）；测量在 `editor/TraceCursor`（零 Qt），NaN/缺列 → Δ=NaN 不是 0；A/B/Δ 列头语言中立用 QStringLiteral。
- 用户与组固定四档；`kForbidden=10` ≠ `kPermission=4`；SetUsers 必须有启用管理员。
- devices 段：空=旧工程（`EffectiveDevices` 兜底）；保存**恒写第一台**；`RenameDevice` 成功才写回。
- 多设备（批 V/§16 + 批 W/§17）：`activeDevice` 存**名字**（空=第一台）；活动设备=下载目标，地址在 `params.host/port`；`ValidateDevices` 要求**至少一台 PLC** 且活动设备存在/是 PLC。
- 多应用（批 V）：`ApplicationInstance.program` 为 null=装载；切应用 = `CaptureProgram` 存回 + `ApplyProgram` 换入；`ApplyProgram` 字段清单是白名单，加应用级字段必须同步（判据：往返 `ToJson()` 逐字节相同）。同时只装载一个。
- 设备上下文（批 W/§17）：`format=6`；`DeviceInstance` + `applications`/`activeApplication`/`ioConfig`。**活动设备三者必须空**；非活动设备应用 `program` 必须是对象（null=拒绝）。写侧恒 6、读侧 2..6；三段只非活动设备写 → 单设备字节不变。
- `SetActiveDevice` = **上下文切换**（副本上存回程序+ioConfig → 取目标 `ApplyProgram`+`ApplyDeviceConfig` → `ValidateDevices` 才 move）；目标 apps 空 → 造空白快照。`ApplyDeviceConfig` **空对象=全默认**（拿 `{}` 去 FromJson 缺 format 键必挂）。
- `ReplaceDevice(doc,idx,typeId,changes,err)`：先容量校验（描述 `io.inputBytes/outputBytes` vs 实际进程映像，0=不限）→ 保 host/port → 只保仍声明且类型相符的参数 → 丢弃/夹紧进 `changes`；`SetDeviceType` 是瘦包装。
- `*.lddev` 参数表（批 W）：`params` 五型 Int/Float/Bool/Text/Choice + `io` 映像段；`host`/`port` 保留键；解析拒未知键/重键/坏 default。`ValidateDeviceParams`=结构错拒绝；`NormalizeDeviceParams`=越界夹紧进 `loadWarnings`（**老工程必须能开**）。
- 扫描（批 W）：逐地址发既有 `Hello`，**LA1 零变更**；`editor/DeviceScanner` 工作线程 24 路并发，`ParseRange` 接区间/CIDR/单地址，`kMaxHosts=4096`；三条兜底同一 `finish()`+once 防重；工作线程**别用 `deleteLater`**（不执行 + 可能删 self）→ retired 列表。
- 下载多应用时弹选择；未装载的先换入并**存盘**；回执带 `· 应用：%1`。**仍不做**：多应用并发运行/一起下载（要多个 `RuntimeEngine`）。
- `format=6`（原 5）；`activeDevice`/`applications`/`activeApplication`/`ioConfig` 只非缺省时写（单设备+单应用字节不变）；键已进 `kKnownKeys`。
- 设备存储库 `common/DeviceRepository`：内置 + 目录 `*.lddev`（`LADDERAPP_DEVICE_REPO` 覆盖）；严格拒未知键；卸载删**所有**声明该 id 的文件；内置不可卸；`builtin` 用 `Qt::UserRole` 判不按译文。
- 产品面三件（批 T，盘点 §14）：`alarms`/`recipes`/`visualizations` 只存定义（状态在设备），全缺省不落盘；报警判定只许 `AlarmEngine::Evaluate` 一处（扫描周期末尾）；配方写入=SetVars 写一次不是强制；可视化不做 WebVisu。
- 可视化画布编辑（批 BG/BH，§53/§54）：报警表显示属性与列对齐/字色全缺省不落盘；页面 `background2`+`gradient`(0..3)+`showGrid`+`gridSize`(默认 20) 全缺省不落盘，**有方向没第二色拒绝**；深色判定 `HmiBackgroundIsDark` 按两色平均亮度；元素 `z`/`rotation`(0/90/180/270)，绘制与命中共用 `HmiDrawOrder`，层级操作**先归一再换位**（老工程全 z=0）；旋转矩形即包围盒，绘制局部坐标 90/270 必须交换宽高；拖动吸附固定 4px（`gridSize` 只管参考线）。
- 可视化图片/趋势/按钮（批 BI，§55）：图片 base64 内嵌在**顶层 `visuImages`**（不把 `visualizations` 从数组改成对象），单张 ≤1.4MB / 合计 ≤8MB / ≤64 张，导入统一转 PNG，引用双向校验（页面背景图与元素图不存在即拒绝）；四档 `HmiImageMode` + `HmiImageTargetRect` 纯函数；绘制序 底色→背景图→网格→元素；`QPixmap` 缓存只在名字/数据变时清，坏图解不出也缓存空值。按钮 `buttonToggle` 缺省 true（= 点击翻转，老工程不变），false = 按下 TRUE / 释放 FALSE 且**任何释放都复位**。趋势 `trendWindow`(5..3600 秒) + min<max，采样是"看的状态"不进工程、missing 不采；`HmiTrendPolyline` 坐标用 `[left,left+width]`，不用 `right()/bottom()`（= width−1）。
- CFC 五条不变量见 `docs/CFC-CODESYS差异与对齐状态-2026-10-14.md`；盘点见 `docs/CODESYS未对齐子系统盘点-2026-10-18.md`（§8-§17）。
