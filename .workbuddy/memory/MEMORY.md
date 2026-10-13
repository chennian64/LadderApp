# LadderApp 长期笔记（curated）

> 细节见 `.workbuddy/memory/` 各期日志与 docs/ 文档；源文件 UTF-8 noBOM、LF。只留"动手前必读"的定稿口径，行号细节去日志查。

## 工作方式铁律
- 双会话共树＝先暂停再写（乱码/吞行损伤；恢复走 file-history 快照，编译器为 oracle）。
- 构建：先 unset 大小写两套 http(s)_proxy（MSB6001）；Debug 自检 + Release 收尾必补；**跑判定前核 exe/dll mtime 晚于源码**（假绿防线；LNK1168=exe 被占用；幂等生成器会重写源 mtime——内容一致可扫二进制锚定）。
- 跑 exe：`PATH="/c/Qt/6.9.1/msvc2022_64/bin:$PATH" ./x.exe args > 新名.log 2>&1; echo $?`；cmd 包装重定向落 D:\tmp 假成功；`$?` 取的是 tail 的码。
- shot 判定＝PASS|FAIL 名单与基线 join diff（**FAIL 基线 16**；10-13 P3 后双语复跑＝逐名状态映射 103 名 0 mismatch 零回归；en7 基线早于 dbg_freerun 用例加入，勿当差异；提取器 `.workbuddy/tmp/review1013/shot_join.py`）；抖动族（wire_select_vertical/pinwire keyFed/stcall_out_conn*/spot 串味/box_bool_to_wire_pinwire/layouts 掉档）别当回归；探针往共享画布插元件必须自己填值。
- 布局缓存键必须含 `Circuit::StructGen`（装载/撤销后同地址换血，只跑一次不足以判定）；改模型必须 MarkContentDirty()；裸 repaint() 只许覆盖层刷新。FBD 编辑器独立世界，别与 LD 合并。
- 行尾取证用 `git ls-files --eol`；判色取像素不靠肉眼；别跨帧对账。
- `AllocLeaf()` 是 malloc：union 加字段后每个分配点显式赋值；大对象不当局部量（栈 /STACK:33554432 已根治）。

## i18n 双语（2026-10-12 定稿）
- 双文件：`app_en.ts`（CJK 源→英 2799 条）/`app_zh_CN.ts`（英文源→中 398 条；CJK 源 zh 直显）；`LD_I18N_CHECK=1` 自检；切换重启生效；注册表 `HKCU\...\LadderEditor\ui\language`（缺省 auto，**测试后必还原**）。cn.qm 已退役（ldmicro.qrc 移除；原由 MVision Inspector 配置 `language=="chisim"` 触发，曾抢占 zh 译文+en 泄漏）。
- **探针/测试锚点铁律：永不按可见文本匹配**——objectName（被样式占用改 `probeAnchor` 属性）、设备树 RoleCategory 数据锚（UserRole+1=kCat*；机架=ecattopo+RoleSlave==-1）、跨语言判据双语 contains。已落锚：ldLocalSimMenu / iaFoundLabel / frNextBtn / frReplAllBtn / ewOptionsAct / ewGlobalsAct / ewTbEmptyBox / mcAddAxis / mcApply / ntAddDev / ntAddAxis / ntApply / ntDelSlave。
- **诊断英文化＝方案 B（10-12 落地）**：`editor/DiagI18n.cpp` 词表（206 短语，频次挖掘 ~89% 片段覆盖）在 `MessagePanel::AddMessage` 显示端替换；译文在 app_en.ts "Diag" context（zh 模式查不到＝恒等直通）；词表与 ts 由 `build/gen_diag_i18n.py` **同源生成，改词表必须跑它同步两处**。方案 A（语义级模板化，2268 行）未做，词表可复用为素材。
- qm 坑：验证中文译文用 `lconvert qm -o ts` 反解（二进制扫描不可靠）；`lrelease -idbased` 清空无 ID 条目（**禁用**）。
- **auto 语言解析吃 LANG/LC_ALL（Qt 在 Windows 同样读）**：本工具 shell 注入 `LANG=en_US.UTF-8` → auto 解析成 **en**、装 app_en.qm，一切 uitest/shot 从本 shell 启动＝英文 UI；要 zh 跑就 `LANG=zh_CN.UTF-8 LC_ALL= ...`。闸门 uitest 已**语言无关化**（10-13：GateBot 的"未声明"三选框识别改 `EditorWindow::tr()` 对照 + 按钮按 Role 挑；旧版按中文串匹配，en 下 14 条全红——还因落"别的 QMessageBox"分支点默认钮=添加变量…把变量静默声明掉，污染全部断言）。
- 双语 shot：zh ~6min / en 全程 ~11.5min；两基线各 FAIL=16 逐名一致。
- **注释语言**：新增注释一律英文（10-13 全树清毕，含并行会话 4 文件——处理前先核静止 >1h、备份到 `.workbuddy/tmp/review1013/backup/`）；允许例外＝英文注释内引用 zh UI 字面量（写成 `"添加变量…" / "Add Variable…"` 双语对照，与 tr() 源串同形，防 grep 失配）。清理方法＝`.workbuddy/tmp/review1013/{scan_lines,apply_tr}.py`（git diff 扫 NEW/KEEP-EDIT 配对 + 行号校验写回）。

## 触点/文字单元（10-10 定稿，改前必读）
- 触点得电＝**留缝通电框**：simOn 蓝填充+darker(200) 描边，与两杆各留 2~3px 底色缝、满符号高；失电＝中间不画；杆永远中性（outline=def+fill=boxFill）。**反编译源 ≠ 实机渲染**（Inflate 外扩色板实机不存在，别"纠正"回去）。线圈有意不动。
- TextCellHit 两矩形：`r`=整框宽（面板/高亮/cellOf 用），`h`=贴身（先认 h 再退 r）；TextCellAt 在 mousePressEvent 吃事件。
- 常量触点：取反只折一次（两处折＝相抵被吞）；`CheckWriteTargetText` 拦 TRUE/FALSE 作写入目标（触点豁免）。
- 操作数留空：除 RS 全族不预填；空＝画布 ???+编译致命闸（Add* / GhostFillLeaf / 对话框 optionalMask / 编译闸+simulate 六入口 四处同步）；JMP/LBL 例外必填。

## 并联 / EN/ENO / 断点（10-10~11 定稿）
- `LdBuildBounds`＝唯一版面出处；喂养唯一权威 `ElemSubcktParallel::feedPin[]`；问"被喂吗"只有 IsParallelFeedMode+LdFeedPinsOf 一条路。`LD_BRACE` 默认 0＝单线（OR 口径）。
- noEN 七族＝数学/比较/RANGE/MOVE/RES/RS/LUT（`IsInsertWithoutEn()`）；EN=FALSE 只灰"引脚名+实参文本"（BoxEnPinIsGate+LiveView+!poweredBefore）。
- 断点两层（梯级+元素稀疏键，F9 元素优先）；**F9 定稿（10-13 P3-3-A 落定，决策 A 画布统一断点）**：三画布都抢——FBD/SFC 保持无条件抢（选中 block/out/步/转换→三态；未选中改 `hintMessage` 信号→宿主状态栏提示，模态框已拆）；LD 补抢（门槛 `!IsSimulate()&&!IsMonitor()`，`case F9` 死码复活；**LD 是二态 ON/CLEAR/ON**，breakpointOff 走"禁用/启用断点"菜单；FBD/SFC 才是三态）；窗口「连接运行」F9 只在画布外/仿真态生效。判据铁律：**抢键用合成 ShortcutOverride 直判**（真键受窗口激活/动作使能摆布，判不了）；工装 `.workbuddy/tmp/f9probe plain|claim|plain-off`（不抢→ACTION-FIRED；抢→WIDGET-KEY；**动作置灰→按键直落控件**）。测试副作用：翻转实验让 F9 落"连接运行"会**保存工程→把 `artifacts/fixtures/basic_instr.ldproj` 写脏**（artifacts/ 在 .gitignore 无回退）→ undeclared/inlcell 连锁假红；跑闸门前后核 `grep -c qdUndef`=0，复活＝带 Qt PATH 跑 `build/test/Debug/basic_instr_sample.exe`（cwd=仓库根，生成物无时间戳=确定性）。自动声明 `ld/autoDeclare` **默认关**（未声明名先弹三选一：添加变量…/仍使用这个名字/回去改名；OptionsDialog 可开＝静默建声明）；写值路由 在线 EtherCatMonitor→远程 LA1→StDebugger→画布仿真（判据 `Simulate::IsInSimulateMode()`）。
- **设备调试断点＝协议零变更（10-13 ④-3 定稿）**：设备侧只吃 `{seg,pc}`（`DeviceServer::SvcSetBreakpoints` 明写不解析身份；`RuntimeEngine::DebugSetBreakpoints` 只存 pair）→ 行/元素身份映射**全留编辑器侧**换算。共享查表 `ElementBreakpointOps` / `ElementOwnerAt`（`editor/StDebugger.h`，本地 StDebugger 与设备路 EditorWindow `sendBreakpointsToDevice`/`applyRemoteDebugStatus` 共用）；设备下发批＝行断点+元素断点合流去重（`m_devDbgSentCount` 记本地下发数）；「清除全部」必含画布标记（FbdEditor/SfcEditor::ClearBreakpoints）。**LD 段无 elementSpans → LD 断点不可下发**（梯级标记归 LD 画布仿真器）。回归：`--devdbg` 门 59 PASS/0 FAIL（夹具 `artifacts/fixtures/debug_ui.ldproj` 含 FBD POU DebugFbd、生成器参数是文件路径不是目录、跑门不写脏夹具）。

## 在线监视标记 / 子图断点（10-13 定稿）
- **SFC 子图断点 key 的拼链＝一条共享规则**：`ladderapp::SfcBreakpointKeys(const SfcChart&)`（ieccore/SfcModel，纯模型无 Qt）——走图收启用态标记（`breakpointOff` 不进表）、子图元素带图层链 `<宿主步id>/`（再深 `<a>/<b>/`）。这就是与 `SfcCompiler::SfcElementSpan::element` 的**契约**，画布侧 `EditorWindow::elementBreakpoints()` 直接调它（**不要再写第二份镜像**：两边拼法分叉＝断点打得上、调试器停不住）。回归：`sfc_test` 四层嵌套 e2e（8 条 + `comp.size()==12` 逐条对齐）；翻转去链前缀 → 8 CHECK 失败。
- **强制/准备值标记＝两条纯显示通道**（不参与求值）：LD 走 `Simulate::SetForceMarks`（F/p 徽标，名字**大小写敏感**），FBD 走 `FbdScene::setForceMarks`（红 `F` + 蓝 `<值>`，名字**统一小写**，与 `m_live` 同口径）。宿主唯一出口＝`EditorWindow::pushForceMarks()`（10-13 由 `pushLdMarks` 改名，监视帧与每次下发后各推一次；同一份 `currentForceTexts()`+`m_ldPrepared` 推两画布，撤除强制靠下一帧空表自然撤净）。FBD 角标**画在图元 boundingRect 之内**（右对齐名字行）——挂框外会被裁（LD 那张是独立层，别照搬）。标记随 `LoadGraph` 重放（同 `m_undeclared/m_errorIds`）。回归：SelfTest **5h**（6 条）+ 翻转实验（`applyForceMarks` 首行 return → 5 FAIL）。
- **输入助手词表按作用域拆（10-13 定稿）**：宿主有**两张**词表，别混——`m_stWords`＝"全量语言词表"（声明名+类型名+POU 名+关键字+符号，供 ST 补全/LD 属性框 `EditorServices::OperandWords()`），`m_globalWords`＝"全局侧变量词表"（全局表+EtherCAT I/O 位+轴/组状态+库全局，在 `refreshStSupport` 里与 `declaredNames` 同一遍收的 `globalNames`，**不含类型名/POU 名**）。各 POU 局部名按页签**现算** `EditorWindow::localVarNamesOf()`（ST 取 `CollectDeclaredVars(p.text)`、其余取 `p.vars`，再并 `declPaneOf()->Vars()`）。SFC 画布经 `SfcEditor::SetScopedOperandWords(local,global)` → `SfcScene::operandAssistantGroups()`：两侧任一非空 → 两组 `局部变量`/`全局变量`，**两侧都空 → 退回单组 `符号` 平表**（任何"忘了下发"的路径都不弄丢候选词）。**别拿 `m_stWords` 当全局侧**（会把类型名当全局变量、牵连 ST 补全）。回归：SelfTest **5i**（5 条）+ 闸门 `GateCaseSfcScopedWords`（真开 `SfcMain` 验宿主→画布这一跳；判据只比 `words` 内容、不比 `tr()` 标题）；翻转把全局侧换成 `OperandWords()` → 闸门判红 1。
- **判据别并发跑（10-13 记）**：闸门 `LD_UITEST_GATE=1 --uitest` 与 `ctest -C Debug -L unit` **并行**会互相抢 CPU，把虚拟 PLC 的**逐拍判据**（`basic_instr_selftest_test`）打红（丢拍，单独跑全过）。串行跑。

## CODESYS 比对 / 画布文字编辑
- 实现度比对（docs/ 10-09）＋ SFC/FBD 比对（10-10，§6 状态表）；对标 refs/codesys-sfc + codesys-nwl（类型在 Inovance.InoPro.InoControls）。比对用"语义符号"别按字面名。唯一剩项 C-12 画布调试件（评估不落地）。
- sfc_test 21 组（**测试输入用完即清**，START/BACK 残留 1 会误触发下一拍＝假红根因）；--selftest 全绿。
- 画布文字编辑五处落码；**「…」按钮必须 setFocusProxy(m_textEdit)**（挂反＝打字全废；sendEvent 探针假绿，须 QTest 真事件＋窗口激活）。**FBD 就地编辑的键权（10-13 修）**：覆盖层开着时画布键让位——eventFilter 画布分支 `!InlineEditing()` 守卫（Del 归 QLineEdit、F9 编辑期无操作）；编辑中的图元被别的删除路径干掉时靠 `graphChanged` 钩子 `AbortInlineEdit()` 兜底（防 `m_inlineItem` 悬垂 UAF），`LoadFrom` 开头也 Abort。回归：`LD_UITEST_GATE=1 --uitest <dir>` 闸门段 ~2min（GateCaseFbd 末尾删字符三项判据）。
- **SFC 装载自愈 / FBD 粘贴归一（10-13 定稿）**：初始步缺失自愈取**视觉首步**（topmost→leftmost，非插入序）并 `emit chartChanged()`；且 `SfcEditor::LoadFrom` 需 **Queued 延迟补发 contentChanged** 才能标脏（宿主在 createPouPage 装载后才接线，同步发必丢）。FBD 粘贴子图按 **min 角**归一（与 SFC 同法，拷贝侧 minPos 即真值）。回归：SelfTest 5c 尾 + 5d 三用例（含"未愈合不打扰"负例）。
