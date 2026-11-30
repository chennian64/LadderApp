# 未完成事项与 OOP 实施计划

> 状态：PERSISTENT 与 IEC 61131-10（PLCopen XML）已完整交付（2026-10，41/41 测试通过）。
> **M1（METHOD/EXTENDS/THIS/SUPER/OVERRIDE/ABSTRACT/FINAL）已于 2026-10-01 交付**，
> 回归锚点是 `test/oop_test.cpp`（13 组用例，走"编译 → StLink 展开 → irvm 执行"整条链）。
> **POU 子对象（动作/方法/属性/转移，五类语言全开）已于 2026-06 交付**：
> 属性以"POU 外部子对象 + Get/Set 页签"形态落地（CODESYS"添加对象"风格），不是原 M2 设想的
> 源码内 `PROPERTY` 声明，见第五节与第十节。
> **M2（INTERFACE / IMPLEMENTS）已于 2026-10-14 交付** —— 纯编译期契约约束，不改运行期；
> 落地记录见第十一节。
> 本文原为实施设计，现保留并补上落地时的偏差（见第九节）。
> IEC 61131-10 的 LD/SFC 图形交换已于 2026-10-14 交付（见 `docs/IEC61131-10-LD-SFC图形交换落地记录-2026-10-14.md`、`ieccore/src/PlcOpenLd.cpp`、`ieccore/src/PlcOpenSfc.cpp`）。

---

## 一、遗留事项总览

| 项 | 状态 | 说明 |
|---|---|---|
| **OOP M1**（METHOD/EXTENDS/THIS/SUPER/OVERRIDE/ABSTRACT/FINAL） | ✅ 已交付（2026-10-01） | 落地方式与偏差见第九节；静态分派，未引入运行期对象模型 |
| **POU 子对象**（动作/方法/属性/转移） | ✅ 已交付（2026-06） | 四类成员 × 五种语言；PROGRAM/FUNCTION_BLOCK 可挂，FUNCTION 不可；落地见第十节 |
| **OOP M2**（INTERFACE/IMPLEMENTS） | ✅ 已交付（2026-10-14） | 纯编译期契约约束：接口不产码、不进装载、不可调用；报错文案点名拒绝。落地记录见第十一节。原 M2 中的 PROPERTY 已随 POU 子对象交付（形态偏差见第十节） |
| IEC 61131-10 的 LD/SFC 图形交换 | ✅ 已交付（2026-10-14） | 已落地 `PlcOpenLd` / `PlcOpenSfc` 双向导入导出（详见 `IEC61131-10-LD-SFC图形交换落地记录-2026-10-14.md`） |
| 真虚分派（运行期动态绑定） | ❌ 永不做（架构上明确放弃） | 见第六节 |

---

## 二、OOP 现状勘察（实施前必须知道的事实）

### 2.1 一句话结论

关键字全仓**零命中**；FB 的全部语义建立在 **"装载期内联 + 平坦槽名 `<实例>_<成员>`"** 之上。运行期**无对象、无实例基址、无调用栈**。这不是"加几个关键字"，是在四个层（声明表 / 类型系统 / 装载期展开 / 编辑器）上各开一层。

### 2.2 架构事实清单（全部已核实）

1. **FB 类型只活在 `StPouCatalog`（`vector<StPouSignature>`）里**，`StTypeTable` 完全不认识 FB——两者键空间彼此独立。`StPouKind` 只有 `Program/FunctionBlock/Function` 三个值（`stengine/include/ladderapp/st/StEngine.hpp:58,183-192,193,215-232`）。METHOD 挂哪张表是第一个设计决策（见 3.2）。
2. **成员访问在编译期就塌缩成一个字符串**：`ap.flat = base + "_" + memberCanon`（`stengine/src/StCodegen.cpp:1541-1551`）；装载期前缀化是同一个规则（`common/src/StLink.cpp:202-206` `PrefixName`）；运行期每个 `inst_member` 就是一条独立槽，名字即键（`irvm/src/IrInterpreter.cpp:653-666` `VarRef`、`runtime/RuntimeEngine.cpp:1503-1511`）。**没有实例自我指针**，且实例整体不可取址（`StCodegen.cpp:5950-5951` 明确拒绝）。
3. **跨 POU 调用 = `OP_ST_CALL`（114）**：`name1`=被调名、`name2`=实例前缀、`name3`=`"形参=实参,..."`，**实参只能是变量名**（`common/include/ladderapp/common/StLink.hpp:7-22`）。展开器把它铺成"体前逐槽拷贝 → 内联体 → 体后拷回"（`common/src/StLink.cpp:298` 起的 `ExpandStCalls`，逐遍直到段内无 ST_CALL），**运行期没有调用栈**（`StLink.hpp:110` 自注）。
4. **字面量实参的既有解法**：表达式位的 FUNCTION 调用先把实参 `EmitCopy` 进临时槽再传槽名（`StCodegen.cpp:2967-3009`，注释 `:2988`"实参必须是变量名（StLink 的 IsIdent 契约）"）。方法调用照抄这条路。
5. **`inst.Method(args)` 目前没有任何语法产生式**：语句位落进赋值分支报"期望 ':='"（`StParser.cpp:1220-1252`，其中 `:1220-1242` 是任务服务 `T1.STOP()` 的硬编码白名单——**新方法调用产生式必须与它共存，白名单优先**）；表达式位报"意外的符号 '('"（`:2213-2286`，裸标识符后跟 `(` 才建 Call，`inst.Method(` 不满足）；后缀链只有 `Member/Index/Deref/Bit` 四种，**没有"调用后缀"**（`stengine/src/StAst.hpp:31-38`、`StParser.cpp:1910-1954`）。
6. **前端关键字表只有 IEC 词**（`StParser.cpp:11-26`）；`{attribute ...}` 的未知属性一律静默丢弃（`ConsumePragmas`，`StParser.cpp:619-637`）。**编辑器侧有三张平行词表要同步**：`editor/StHighlighter.cpp:82`、`editor/StEditor.cpp:19`、`editor/VarScope.cpp:16`。
7. **形参别名通道是双路径的**：codegen 侧 `EmitCallStmt` 的 `findParam` 显式调 `ladderapp::StFormalAlias`（`StCodegen.cpp:5405-5420`），装载期 `StFindFormal` 是另一条（`StLink.cpp:144-150`）。**给方法加任何形参处理时两条路径必须一起改**，这是仓库已有的"双路径一致性"先例。
8. **待验证的疑点**（M1 第一件事）：嵌套实例链 `outer.inner.Q` 疑似被拒——`ResolveAccess` 的后缀循环只有**第一段**成员按 FB 实例折叠（`StCodegen.cpp:1544-1552`），循环内的成员分支要求 `k == Struct`（`:1651-1653`），没有 `IsFbInstance` 分支；而 `FbMemberType` 的注释（`:2906`）宣称能再折一层。仓库内无测试佐证。**EXTENDS 依赖嵌套前缀语义，先补一个 `outer.inner.Q` 的用例再动工。**
9. **环检测**：`ExpandStCalls` 对 A→B→A 直接失败（`StLink.hpp:110-113`）。方法递归/方法互递归会被它拒绝——M1 接受这个限制（与 FB 现状一致），文档写明。

---

## 三、设计决策：静态去虚化（devirtualization）

### 3.1 核心思路

IEC 61131-3 Ed.3 的 OOP 语义里，**调用点的接收者类型在 PLC 工程里绝大多数是编译期可知的**。既然装载期本来就按 `name2` 实例前缀把被调体展开进平坦槽，那么：

> **方法调用 `inst.M(a, b)` 直接发射成 `OP_ST_CALL(name1="类型_M", name2="inst", name3="形参=实参,...")`。**

方法体本身编译成一个**普通 FUNCTION POU**（名字展平为 `<类型>_<方法名>`），方法体内的裸成员访问 `cv` 在编译期重写为本类实例前缀（伪变量 `__self` 前缀，见 3.4）。装载期展开器**一行都不用改**——它只看到一条带前缀的普通调用。

这样得到的语义是"**按接收者的静态类型分派**"：
- `b.M()`，`b : Derived`（Derived EXTENDS Base，Derived 重写 M）→ 调 `Derived_M` ✓
- 把 Derived 实例赋给 `Base` 类型变量**本来就不允许**（FB 实例不是值，不能赋值/传参——`TypeInfo::K::FbInstance` 不可复制），所以"运行期才知道类型"的场景在现有类型系统里**不存在**。静态解算因此是**语义完备**的，不是近似。

### 3.2 METHOD 挂哪张表

新增 `StPouKind::Function` 的**派生标记**而不是新 kind：`StPouSignature` 加字段

```cpp
// StEngine.hpp
struct StPouSignature {
    // ...现有字段...
    std::string ownerFb;      // 非空 = 本签名是 ownerFb 的 METHOD（名字已展平 <Type>_<Method>）
    std::string baseName;     // 方法原名（"M"）；展平名在 name 里
};
```

理由：方法**就是**带隐藏 this 的 FUNCTION，所有现有的调用/展开/别名机制都按 FUNCTION 走，`ownerFb` 只用于：目录查找时按继承链选最派生实现（OVERRIDE）、ABSTRACT 校验、编辑器展示。

### 3.3 各特性的实现方式

| 特性 | 实现方式 |
|---|---|
| `EXTENDS Base` | FB 头解析继承名；`FbMemberType` 查不到成员时**沿 EXTENDS 链向上查**；`StTypeTable` 加 `fbBases: map<fbName, baseName>`（FB 父子关系第一次有家）。槽名规则不变——继承只是"声明可见性"，成员槽还是 `<inst>_<member>` |
| `METHOD M : T` | FB 体内的新声明块（可多个）。编译成 FUNCTION POU（展平名 `<Type>_M`），体前注入隐藏形参：方法体内的**裸成员访问**在编译期改写为 `__self_<member>`（见 3.4） |
| 方法调用 `inst.M(a)` | 发射 `OP_ST_CALL("<Type>_M", "inst", ...)`；`<Type>` 取自 `inst` 的静态 FB 类型，**沿 EXTENDS 链找该方法的最派生实现**（OVERRIDE 语义在这里兑现）；实参走临时槽（事实 4 的既有解法） |
| `THIS` | 伪变量：方法体内解析成"本类实例前缀基名" `__self`。`THIS.cv` ≡ `cv`（同一次改写）；`ADR(THIS)` 本期**点名拒绝**（实例不可取址是既有语义，`StCodegen.cpp:5950-5951`） |
| `SUPER.M()` | 解析成 `OP_ST_CALL("<BaseType>_M", <当前实例前缀>, ...)`——编译期直接查父类实现 |
| `OVERRIDE` | 校验父类有同名 METHOD 且签名兼容；不写 OVERRIDE 而父类有同名方法 → 报错（IEC 语义） |
| `ABSTRACT` | FB 头标记：声明实例变量时报错（`StCodegen.cpp:5077-5093` 的 FB 分支加检查）；抽象方法无体，调用点解析时**沿继承链找不到具体实现**就报错（编译期兜住，不留给 StLink） |
| `FINAL` | FB/方法标记：被 EXTENDS/OVERRIDE 时报错 |
| `INTERFACE` / `IMPLEMENTS`（M2） | 纯编译期约束：接口=方法签名集合；IMPLEMENTS 时检查实现方沿继承链有全部方法。不做运行期表示 |
| `PROPERTY`（M2） | 语法糖：`PROPERTY P : T` → 编译 `GetP/SetP` 两个方法；`x := inst.P` 调 Get，`inst.P := v` 调 Set。PROPERTY 不占槽 |

### 3.4 方法体的 `__self` 改写（关键机制）

方法 POU 编译时，体内出现**裸标识符** `x`：
1. 先按 FUNCTION 的常规解析（方法局部变量 → 形参 → 全局）；
2. 解析不到、且名字是**所属 FB（含继承链）的成员**时 → 改写为 `__self_x`；
3. 方法局部/形参与成员同名时：**形参/局部胜出**（与 matiec 的作用域一致），同名冲突给警告。

装载期展开 `OP_ST_CALL(name2="inst")` 时，`__self_x` 前缀化为 `inst___self_x`？——**不行**，会多一层。处理：方法 POU 的签名把 `__self` 登记为**透传前缀**（`StLinkedPou` 加 `selfVar` 字段，展开器遇到 `__self_` 开头的槽直接用 `inst_x` 拼法，剥掉 `__self`）。这是 `StLink.cpp` 唯一需要动的地方（约 10 行），语义：`__self` 就是 `name2` 的别名。

---

## 四、M1 实施步骤（EXTENDS + METHOD + THIS + SUPER + OVERRIDE + ABSTRACT/FINAL）

按依赖序，每步保持可编译：

1. **前置验证**（半天）：补 `outer.inner.Q` 嵌套前缀用例（事实 8）。若确为缺陷，先修（`ResolveAccess` 循环加 `IsFbInstance` 分支）。
2. **词法/关键字**：`StParser.cpp:11-26` 加 `METHOD EXTENDS ABSTRACT OVERRIDE FINAL THIS SUPER`；**编辑器三张词表同步**（事实 6 的三处）。
3. **AST**：`StAst.hpp` 加 `StMethodDecl{name, retType, retStrLen, decls, body, isAbstract, isOverride, isFinal, pos}`；`StProgram` 加 `std::vector<StMethodDecl> methods`。
4. **Parser**：
   - `ParseProgram` 头（`:543-546`）解析 `EXTENDS <名>` / `ABSTRACT` / `FINAL`；
   - 体循环（`:562-573`）认 `METHOD` 块（`METHOD 名 [: 类型] [OVERRIDE] ... VAR ... 体 END_METHOD`），**顶层第二个 POU 关键字的"只允许一个 POU"检查（`:577-580`）要给 METHOD 开例外**；
   - 方法调用产生式：语句位在任务服务白名单**之后**、赋值分支**之前**插入"`inst.名(` 且名不是任务服务 → 方法调用"；表达式位 `ParseAtom`（`:2213-2248`）给 `Var(.Member)+(` 开 `MethodCall` 表达式（赋值目标侧 `inst.P := v` 是 M2 的事，M1 只做右值）。
5. **签名与目录**：`SignatureOf`（`StEngine.cpp:385-396`）为方法生成展平名签名；`StPouCatalog` 自然收录。
6. **Codegen**：
   - FB 声明分支查 ABSTRACT（`:5077-5093`）；
   - `FbMemberType` 沿 `fbBases` 链查（`:2885-2927`）；
   - 方法 POU 编译：`__self` 改写（3.4）；
   - 方法调用发射：静态类型解析 + 临时槽实参 + `OP_ST_CALL`。
7. **StLink**：`StLinkedPou` 加 `selfVar`；展开器剥 `__self` 前缀（3.4）。
8. **IL / FBD**：`IlEngine.cpp:1897` `EmitFbCall` 与 `FbdCompiler.cpp:384` 的引脚表对"目录里的方法"开放（方法 = 单入多出的 FUNCTION）。
9. **测试**：新建 `test/oop_test.cpp`（链 `stengine irvm`，参照 `fbd_test` 的 CMake 挂法，进 `_unit_tests`）。用例清单：
   - 基类 + 派生 + 重写：`b.M()` 走派生实现（最派生选择）
   - 未重写：沿链调到基类实现
   - `THIS` / `SUPER.M()` / 方法局部变量每调用重建
   - 方法内读写继承成员
   - ABSTRACT：实例化报错（点名）；调用无具体实现的抽象方法报错（点名）
   - FINAL：EXTENDS/OVERRIDE 报错（点名）
   - 方法递归 → StLink 环检测报错（写明这是既有限制）
   - IL 侧 `CAL inst.M(...)`

## 五、M2（INTERFACE / IMPLEMENTS / PROPERTY）

M1 落地后做，均为编译期约束，不改运行时。工作量约为 M1 的 1/3。

> **2026-06 更新**：M2 中的 **PROPERTY 已交付**，但形态与原设想不同 —— 不是源码内的
> `PROPERTY P : T` 声明，而是 CODESYS"添加对象 → 属性…"的 **POU 外部子对象**：
> 属性在设备树里挂在宿主 POU 下，打开是一个含 Get/Set 两个子页签的页签组，Get/Set
> 各可独立选择五种语言。语义仍等价于编译 `_Get/_Set` 两个展平 FUNCTION（见第十节）。
> **INTERFACE / IMPLEMENTS 已于 2026-10-14 交付**（落地记录见第十一节）。

## 六、明确不做：真虚分派（M3）

把 Derived 实例"当 Base 用"需要 FB 实例可赋值/可传参——这与"实例不是值、状态是前缀槽组"的存储模型根本冲突（事实 2/3）。引入运行期类型标签 + 虚表 + 间接调用 = 放弃"装载期铺平、无调用栈"的执行模型，等于重写运行时。**决定：不做，报错文案点名**（`inst` 静态类型找不到方法实现时，提示"本实现的 OOP 为静态分派，请检查接收者类型"）。

## 七、验收标准

- [x] 第四节全部用例通过 —— `test/oop_test.cpp`：重写/未重写、THIS/SUPER/局部量、
      方法内读写继承成员、ABSTRACT（实例化 + 无实现 + 补上实现三条）、OVERRIDE
      （不写/无配对/签名不一致）、FINAL（类 + 方法）、递归环检测、嵌套实例链、
      三层继承、有状态方法、IL `CAL inst.M(...)`
- [x] 既有测试零回归 —— `ctest -C Debug -L unit` 28/29 通过（唯一红的
      `fake_bridge_test` 是运动仿真侧的时序敏感断言，与 stengine/common 无关：
      它只链 `ethercatlib motion`，单独跑通过）
- [x] 编辑器：关键字高亮 / 补全 / 词表同步（三张表）；**折叠与缩进未做** ——
      编辑器里本来就没有任何折行折叠/缩进实现（全仓 `Folding`/缩进相关命中都在
      树控件上），所以这一项不属于 OOP 的落地范围；`StPouEditor::SplitText` 的
      头/尾切分对 METHOD 块是安全的（首个 METHOD 行即视为"实现区开始"）
- [x] `stengine/README.md` 与 `StEngine.hpp` 头部注释的"未实现"清单更新
- [x] IL 侧 `CAL inst.M(...)` 有用例；FBD 侧方法在目录里就是一条 FUNCTION 签名，
      可由 `FbdPinsFromIface` 直接出引脚（详见第九节第 6 条的限制说明）

## 九、落地偏差（实现完成后补记）

1. **`__self` 只动了 `common/StLink` 的 `renamed`**（计划 3.4 的估计正确），但多了一层
   计划里没写的机制：**方法的形参/返回槽/临时量按"调用点序号"前缀化**（复用 FUNCTION
   省略实例名时的 `fnOrdinals` 自动前缀）。理由：这些槽既不能与类的成员同名撞在同一个
   槽上（成员 `x` 与方法局部 `x` 会互相覆盖），也必须每次调用一份 —— 只有 `__self*`
   才是实例状态。`oop_test` 的 `TestLocalShadowsMember` 锚定这一条。
2. **FB 父子关系放在 `StPouSignature`（`extendsName` / `members` / `methods`）而不是
   `StTypeTable::fbBases`**。原因：派生 FB 编译时需要的不是"基类叫什么"，而是基类的
   **完整声明段（含初值）**；而"FB 类型有家"的地方本来就是调用目录。
   `StFbMember` 因此进了公共头（与 `st::StVarDecl` 一一对应，`ToFbMember/FromFbMember`
   是唯一搬运处）。
3. **方法体内的成员访问不做 AST 改写**，而是在 `StCodegen::VarType` 里加一张成员别名表
   （`selfAlias_`：小写成员名 → `<__self>_<成员>` 槽 + 类型），**排在 `canonNames_` 之后**
   —— 方法自己的局部量天然胜出（与 matiec 的作用域口径一致），命中冲突时给一条 warning
   （`StCompileResult::warnings`，运行时进装载日志、编辑器进消息面板）。
   `THIS.x` 走同一条路（`canonNames_["this"] = "__self"`）。
4. **类状态的声明初值在方法体首也补一遍**（守卫名 `__self_st_init_<类>` → 展开成
   `<实例>_st_init_<类>`，FB 自己的体与所有方法共用一格）。不补这一条，
   "只调方法、从不调 `inst(...)`"的工程里 `VAR cv : INT := 10;` 会读到 0。
5. **前置验证（第四节第 1 步）确认了事实 8 是真缺陷**：`ResolveAccess` 的后缀循环里
   成员分支只认 `K::Struct`，`outer.inner.Q` 被拒。已在循环里补 `FbInstance` 分支
   （`oop_test` 的 `TestNestedInstanceChain` 锚定）；`TypeOfExpr` 的同类分支也一起补齐，
   并且它的宿主名改用**规范槽名**（否则嵌套链会拿源码名去查接口）。
6. **IL**：`CAL inst.M(...)` 与 ST 共用同一套解算（`IlEngine::FindMethodImpl` +
   `EmitCallWithSig`），`ParseAccessFrom` 在".方法名"处停下把尾巴让给 CAL 分支。
   **FBD**：方法在目录里就是一条 FUNCTION 签名，引脚表自动可出；但 FBD 图里没有
   "接收者"的位置，按展平名调用会走 FUNCTION 的自动序号前缀 = **匿名实例**
   （各调用点一份状态）。要共享实例状态请用 ST/IL 侧调用 —— 这一条写进了
   `stengine/README.md`，不在 FBD 里假装支持。
7. **隐式 this 的方法调用不做**（`M()` 而不是 `THIS.M()`）：FUNCTION 的"函数名即返回值
   变量"约定让 `M` 同时是方法名与返回槽名，静默按隐式 this 解析要重新定义
   `M := M()` 的语义。报错文案会点名叫用户写 `THIS.M(...)`。

---

## 十、POU 子对象落地记录（2026-06）

参照 CODESYS"POU 右键 → 添加对象 → 动作…/方法…/属性…/转移…"实现。规格与任务清单见
`.trae/specs/pou-members/`。

1. **四类成员、五种语言**：动作 / 方法 / 属性 / 转移；每种成员体都可用 LD/ST/IL/FBD/SFC。
   PROGRAM 与 FUNCTION_BLOCK 可挂子对象，FUNCTION 不可。模型字段为
   `PouDoc::members`（`PouMemberDoc`，追加在结构体末尾，存量聚合初始化不受影响）。
2. **统一变形为 FUNCTION**：`ProjectDoc::SynthesizeMemberPous` 在收集期把成员展平成
   `FUNCTION <宿主>_<成员>`，属性额外产生 `_Get/_Set` 两个；方法返回槽名 = 成员原名，
   无返回成员编 `FUNCTION ... : VOID`。宿主变量经 `__self` 前缀 + StLink 折叠为
   `<实例>_<成员>`（FB）或裸名（PROGRAM）。
3. **图形语言成员接线**：IL 引擎区分局部/宿主声明表（局部优先）；FBD 编译器新增
   `ownerVars` 参数，裸名命中宿主变量时改 `__self_名`；LD 成员 IR 经
   `RewriteLdMemberIr` 改写。非 ST 成员的隐式返回槽由合成层注入（VarDecl.cls 必须
   显式置空），图形体首经 `PrependOwnerInitBlock` 补宿主变量初值（op51 守卫块必须
   以 op61 END_IF 配对收尾）。
4. **SFC 命名成员**：宿主动作成员在 SFC 编译期注入为命名动作；转换条件支持命名转移
   与 `宿主.转移` 前缀，解析为对展平 FUNCTION 的 ST 调用（`SfcOwnerMembers`）。
5. **设备树 / 对话框 / 页签**：成员节点挂在宿主 POU 下（`ProjectExplorer`），
   `NewMemberDialog` 一个对话框按成员类型切换字段（方法的形参表、属性的 Get/Set
   勾选与各自语言）；属性打开为含 Get/Set 子页签的页签组。
6. **调用盒可见**：`refreshStSupport` 把成员展平 FUNCTION 一并注入 ST 调用目录，
   LD 的 ST_CALL 盒与 FBD 的 POU 块可按展平名选择，实例/块标签即接收者。
7. **回归锚点**：`oop_test.cpp`（图形成员、图形方法、外部 LD/FBD 调用）与
   `sfc_test.cpp` 第 16 节（命名转移/宿主动作）；runtime/editor `--selftest` 均输出 OK。

---

## 十一、M2 INTERFACE / IMPLEMENTS 落地记录（2026-10-14）

原设计（第五节 / 3.3 表格最后一行）就是"**纯编译期约束，不做运行期表示**"，落地时严格照此执行：
接口是**方法签名的集合**，没有体、不产码、不进装载、不可实例化、不可调用；FUNCTION_BLOCK 用
`IMPLEMENTS` 声明实现，编译器核对签名。**运行期一行没动** —— 无对象模型、无虚表、无间接调用。

### 11.1 语义口径

| 项 | 口径 |
|---|---|
| `INTERFACE I` … `END_INTERFACE` | 新 POU 种类 `StPouKind::Interface`（`PouKind::Interface`）。体内只允许 `METHOD` 声明（签名），任何语句/实现体一律编译期点名拒绝 |
| 接口方法 | 只收 `VAR_INPUT` / `VAR_OUTPUT` / `VAR_IN_OUT`；返回类型 + 形参逐项参与契约比对 |
| `FUNCTION_BLOCK B IMPLEMENTS I` | 契约**沿继承链累积**：基类声明过的 `IMPLEMENTS` 对派生类同样有效；抽象类可以把契约留给派生类 |
| 契约核对 | 沿接口 `EXTENDS` 链收方法全集 → 沿 FB 链找实现 → 返回类型与形参逐项比对；缺一项即点名报错（`FailUnresolved(..., ifaceName)`，接口不存在时点名接口名） |
| 不可调用 | 表达式位（`EmitPouCall`）与语句位（`EmitCallStmtResolved`）各一条守卫，文案统一指向"请声明一个实现了它的 FUNCTION_BLOCK 实例来调用" |
| 不进装载 | 接口编译产物是空 ops，装载期**显式跳过** `linkedPous` 并打一条装载日志。留空体条目会让"接口被调用"在装载期静默变成"什么都不做" |
| 不可作为变量类型 | 沿用既有类型系统路径点名拒绝（`不能作为变量类型`） |

### 11.2 分层接线（每层都有关键点）

1. **stengine**：`StPouKind` 加 `Interface`；`StMethodInfo` 加 `params`（契约比对用）；`StPouSignature`
   加 `implementsNames`；`StProgram` 加 `implementsNames` + `implementsPos`。关键字表加
   `INTERFACE / END_INTERFACE / IMPLEMENTS`；`ParseInterfaceMethod` 收签名、拒实现体（修饰符两处
   位置都查）。`ValidateClass` 末尾第 4 段做 IMPLEMENTS 契约核对；`Run` 开头对接口短路（不产码）。
   顺带修了 `SplitPous` 一个既有缺陷：`FUNCTION_BLOCK ABSTRACT X` 曾被登记成 `"ABSTRACT"`。
2. **模型层**：`PouKind` 加 `Interface`；`SynthesizeMemberPous` 跳过接口（接口不挂子对象）。
   `LoadPou` 里把接口的 `language` 归一为 **ST** —— 接口是纯声明（无体、无图形表示），归一免得下游
   按 language 分派时走进"非 ST 的 FB/FUNCTION"那条假定有体可编的路。
3. **运行时**：`SignatureOfPouDoc` 三目链补 Interface（否则静默落成 FunctionBlock）；登记循环里
   接口 `continue`（不进 linkedPous）+ 装载日志（**这是"漏跳过"唯一的外部可观测点** —— 接口编译
   产物是空 ops、不进执行段，没有日志的话漏跳过零症状）。
4. **编辑器**：`CompileFbBatch` 结果循环跳过接口（不进 linked/builds —— 留空体条目会让 LD/FBD
   画布能在 ST_CALL 候选表里选到它）；`addMember` 与 LD 成员保存期编译循环一并跳过；设备树
   `PouKindSuffix` 出 `ITF` + 虚线框 `pou_itf` 图标；`PouDialogs` 加"接口（INTERFACE）"种类并把
   语言锁到 ST；`StPouEditor::SplitText` 显式定死"接口没有定义段"（`BodyOffset()` 不漂，方法体内
   断点映射才准），`Load` 里隐藏定义面板；`StTokens.h` / `VarScope.cpp` 词表同步。
5. **ieccore**：`FbdCompiler::pouSig` 把接口当作"不存在"（否则按 FB 发一条指向空体的调用，编辑期
   看不出、装载期才以"未定义的 POU"暴露且文案对不上）；`PlcOpenXml` 不导出接口并给一条警告
   （PLCopen 交换格式里接口没有对应表示）。

### 11.3 判据

- **单元**：`test/unit/oop_test.cpp`（接口 `IMPLEMENTS` 契约、签名不一致点名、接口不可调用——
  表达式位与语句位各一条、接口不进 `linkedPous`）；`test/unit/runtime_load_test.cpp` 新增 4 组
  端到端（真 `RuntimeEngine::LoadAndCompile`：装载日志 + 契约合规跑通、契约违规致命、不可调用
  致命、不可作为变量类型致命）；`test/unit/fbd_test.cpp` 新增 FBD 块引用接口名 → 编译期点名拒绝。
- **编辑器自检**：`editor/SelfTest.cpp` 新增 case **5t** —— 接口 ST 编辑器往返（文本一致、定义面板
  隐藏、定义区内容为空、变量表为空）+ FUNCTION_BLOCK 对照。
- **灵敏度**：F1–F10 十次翻转全部精确命中（改坏生产码 → 判据必红；恢复 → 必绿）：
  `StCodegen::Run` 接口短路 / `ValidateClass` IMPLEMENTS 段 / 表达式位守卫 / 语句位守卫 /
  `ParseInterfaceMethod` 体拒绝 / runtime 接口跳过+日志 / `m_decl->setVisible` /
  `SplitText` 接口分支 / `PouKindFromName` 的 INTERFACE 映射 / `FbdCompiler::pouSig` 过滤。
  其中 F10 的判据特意钉在**点名的 `未知功能块类型` 错误**上而非笼统 `!r.ok`：过滤被拿掉后接口会
  按 FB 走引脚校验、仍然 `!r.ok`（引脚越界），只断言 `!r.ok` 翻转不会判红。

### 11.4 与 CODESYS 的差异（有意保留）

- **不做运行期多态**：接口变量/接口参数不存在（FB 实例本来就不是值），所以 `IThing` 只能出现在
  `IMPLEMENTS` 声明位。这是静态去虚化架构的直接推论（见第三节 3.1），不是遗漏。
- **接口不进 PLCopen XML 导出**：给警告而不是静默丢弃；完整工程请用 `.ldproj`。
