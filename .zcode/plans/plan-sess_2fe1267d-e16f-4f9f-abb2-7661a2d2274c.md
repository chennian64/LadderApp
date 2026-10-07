# LD 编辑器 CODESYS 风格模式（与经典模式共存）

## 一、现状结论（探索已完成）

代码已在向 CODESYS 演化，**大部分能力已存在**：点导线/空白格会落到最近元件的正确插入侧（`MoveCursorNear`"以点击处为插入点"，circuit.cpp:2259-2265）；空梯级点中后插入元件会原位替换占位符（circuit.cpp:93-105）；LD/FBD 菜单已是 CODESYS 档序；已有线→线/件→件/线→件拉线手势与拖放落格虚线框预览。

**与 CODESYS 的实际差距只有三点，全部可在绘制/交互层解决，数据模型零改动**：
1. 空梯级画成 `--`（ELEM_PLACEHOLDER，draw.cpp:2340）→ CODESYS 是贯通导线；
2. 插入点无视觉反馈（选中高亮落在元件上，看不到"将插在导线何处"）；
3. 拖放预览只有虚线格，无元件幽灵。

若让空梯级在**模型层**真为空需动约 30 个函数（AddLeafWorker/WhatCanWeDo/FindSelected/undo 光标回放/序列化/编译…），**不做**——占位符作为内部表示与"空梯级"完全等价，序列化（`{"Type":1}`）、编译闸门（Empty row 非致命提示）、撤销、仿真全部保持不变，新旧工程文件双向兼容。

## 二、方案

### 1. ladder 库：风格开关 + 空梯级渲染 + 插入点刻线
- 进程级开关照 `EditorServices::SetInsertWithoutEn` 先例：新增 `EditorServices::SetLdCursorStyle(bool codesys)`（maincontrols.h/.cpp），draw.cpp 内全局 `g_ldCursorStyle`，DrawWidget 绘制时直读（新建画布自动继承）。
- **空梯级渲染**：`DrawLeaf` 的 ELEM_PLACEHOLDER 分支按风格分流——CODESYS 风格画与 ELEM_SHORT 同款的贯通导线（宽度仍 1 格，`CountWidthOfElement`、显示矩阵登记、序列化全不动），并补 `DrawSelectedBand`（点击空段时能看到选中带）；经典风格维持 `--`。
- **插入点刻线**：`PresentOverlays` 新增一层——非仿真/监视态下，若 `Selected` 的 `selectedState` 为 LEFT/RIGHT，在选中格的左/右边缘导线上画 CODESYS 式插入刻线（短竖线+小三角，用 `SelectedPxRect` 定位）。点导线 → 光标落到最近元件正确侧 → 刻线正落在点击处，插入命令即作用于该点（现有语义，零改动）。初始/最终步强调色、ABOVE/BELOW 并联插入维持现状反馈（选中带）。

### 2. 拖放幽灵预览（两种风格都启用，属拖放体验升级）
- `dragMoveEvent` 现算 `m_dropCell` 的地方升级：由 mime 的 MNU 码生成**默认参数叶**（抽 `FillDefaultLeaf(mnu, ElemLeaf*)` 助手放 circuit.cpp，让对应 `Add*` 函数与 ghost 共用同一份默认值填充，避免两份默认值漂移；网络/注释/删段类 MNU 无叶可画，回落现有虚线格框）。
- 绘制：`DrawDropHighlight` 在落格处先画现有虚线框，再叠半透明（alpha≈120）调用 `DrawElement` 画出幽灵符号（触点/线圈/比较/TON/CTU/ST_CALL 盒等全类型自动获得）。给绘制路径加 `m_ghostDraw` 守卫：**跳过** DisplayMatrix/wireSpan 登记、选中态与 IO 副作用；scratch 叶缓存复用，拖放结束/离开即清。

### 3. 编辑器层：设置 + 选项页 + 推送
- `EditorSettings`：新增 `LdCodesysStyle()/SetLdCodesysStyle()`，键 `editor/ldCodesysStyle`，**默认 true**（稀疏落盘：只在用户选经典时写 false）；进 Load/Save/ResetAllColors 无关（纯布尔，随 Save/Reload 走既有落盘/回滚链）。
- `OptionsDialog` 编辑器页加「梯形图」组：单选「CODESYS 风格（空段为导线，显示插入点）/ 经典风格（空段显示 --）」，照 `m_wrap` 模式：`toggled` → Set + `NotifyEditors()`；Load/restoreDefaults 灌值期间 QSignalBlocker；取消回滚靠既有 `reject()` 的 Reload+广播。
- `EditorWindow`：扩展现有 `m_ldListenerId` 监听 lambda（与 ApplyLdCanvasSettings 同一处）：`EditorServices::SetLdCursorStyle(EditorSettings::LdCodesysStyle())` + 对 `findChildren<DrawWidget*>()` 逐个 `MarkContentDirty()`（版本号作废触发整幅重绘）；构造初始调用与 `applyTheme` 链各已有一跳，顺带生效。

### 4. 测试与验收
- `--selftest`：模型零改动，现有拖放插入/监视自检应原样通过；补一条轻断言（切风格后拖放插入结果不变）。
- `--shot` 新增 `ld_codesys` 段：空段 CODESYS 图（无 `--`）、点空段出插入刻线图、拖放幽灵图、切回经典对照图（`--` 回归）；沿用 `WA_DontShowOnScreen`+合成事件模式。
- 人工核对截图：默认（CODESYS）空段=贯通导线、刻线位置正确、幽灵半透明；切经典后与现状像素级一致；插入行为两模式一致（点空段拖触点 → 替换占位符）。

## 三、文件清单
- `third_party/ladder/maincontrols.h/.cpp`（EditorServices::SetLdCursorStyle）
- `third_party/ladder/draw.cpp`、`drawwindow.h`（占位符渲染分流、插入点刻线、ghost 预览与 m_ghostDraw 守卫）
- `third_party/ladder/circuit.cpp`（FillDefaultLeaf 助手，Add* 复用）
- `editor/EditorSettings.h/.cpp`（ldCodesysStyle 键）
- `editor/OptionsDialog.h/.cpp`（梯形图风格组）
- `editor/EditorWindow.cpp`（监听推送/重绘）
- `editor/main.cpp`（shot 段）；`editor/SelfTest.cpp`（一条断言）

## 四、验收标准
- 默认打开即 CODESYS 观感：空段为贯通导线、点击出现插入点刻线、拖放有幽灵元件；插入/删空/拉线/框选/撤销行为与现在完全一致。
- 选项切「经典」后空段恢复 `--`、刻线消失，其余不变；改动即时生效、取消回滚、重启保留（深浅主题无关）。
- 工程文件格式不变（旧工程照读、新工程旧版可读）；编译对空段的非致命提示保持。
- `--selftest`、`--shot` 全程 PASS。