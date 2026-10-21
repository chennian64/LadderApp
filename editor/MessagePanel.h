#pragma once
// 消息输出面板：编译/检查诊断列表（严重性图标 + 消息 + 定位）。
// 双击带定位的消息可跳转到对应编辑器行（ST/IL），SFC 则按 element 定位到画布图元
//（SFC 没有"源码行"，行号恒 0）。
//
// 与 CODESYS「消息」视图的对齐口径（E8：2026-10-17 实机截图 + 反编译底账，
// 详见 docs/CODESYS日志系统对齐总计划 §11）：
//   · 版面：类别**不是表格列**，是筛选条左上角的下拉框（编译 / 预检）；
//     表格列 = 描述｜工程｜对象｜位置，严重性图标嵌在「描述」单元格左缘
//     （实心圆 + 白色字形：红✕ / 黄! / 蓝ℹ，与筛选按钮同款）。
//   · 筛选条：类别下拉 + 三个**带条数**的严重性按钮（N 个错误 / N 个警告 /
//     N 个消息，点亮=该档可见）+ 两个 ✕（清空消息 / 重置筛选）。
//   · 视图标题格式：「消息 - N个错误，M警告，K条消息」——面板只出文案，
//     由 summaryChanged 信号交给宿主渲染（停靠页标题）。
//   · 严重度四档：Info / Warning / **Error** / **CriticalError**
//     —— 反编译底账里 `Error` 与 `CriticalError` 是两个成员（Attrs.cs:32-34），
//        并给了各自的画布配色（Error=浅粉底、CriticalError=红底）。我方原来只有三档，
//        缺的这一档不是猜的。**数值归属（1 还是 2）未取证**，这里不映射，只补档位。
//   · 类别（IMessageCategory）：底账里明确有**两类**（MessageIndicationController.cs 的
//     GUID_COMPILEMESSAGECATEGORY / GUID_PRECOMPILEMESSAGECATEGORY），且 `Precompile`
//     这个布尔位是由类别推出来的，不是消息自带的。我方编辑器同样分两个阶段：
//     F7「检查」（checkSyntax）= Precompile，真正编译/装载 = Compile。
//   · 画布标记口径（Attrs.cs:118-122）：Error = 黑字/LightPink 底，CriticalError =
//     黑字/Red 底 —— 已用于本面板两档错误的底色。
//   · 已知取舍（截图内不可证或我方无对应物，写进文档不装对齐）：
//     对侧"生成代码…"这类进度消息与"构建完成"汇总行**无图标**，我方没有独立的
//     "进度/无严重性"档（加一档要动 40 处调用点），汇总行沿用信息档蓝ℹ；
//     对侧第二颗 ✕（带斜刺）的确切语义单张截图定不了，按"重置筛选"实现。
#include <QWidget>

class QTreeWidget;
class QTreeWidgetItem;
class QComboBox;
class QHBoxLayout;
class QToolButton;

class MessagePanel : public QWidget
{
    Q_OBJECT
public:
    enum Severity { Info, Warning, Error, CriticalError };

    // 消息类别：对侧底账里就两类，且与严重度正交（同类里能出错误也能出警告）
    enum Category { Compile, Precompile };

    explicit MessagePanel(QWidget* parent = nullptr);

    // element：SFC 画布元素 id（步 id/步名、转换 id）；其它语言恒空
    // category：= Compile（真正编译/装载）/ Precompile（F7 检查这类跑之前能拦住的）
    void AddMessage(Severity sev, const QString& text, const QString& pou = QString(),
                    int line = 0, const QString& element = QString(),
                    Category category = Compile);
    void Clear();

    // CODESYS 的"后一个消息 F4 / 前一个消息 Shift+F4"：把选中项移到下一个
    // （backward=false）/ 上一个（true）可定位消息并发出 jumpRequested。
    // 游标环形走，所以按到底还会回到第一条；无可定位消息时返回 false。
    // 被筛选隐藏的条目跳过（看不见的东西不该被 F4 捞出来）。
    bool StepToNext(bool backward);

    // 按严重度统计条数（"编译完成：N 条错误"这类汇总用）
    int CountBySeverity(Severity sev) const;
    // 按类别统计条数（"预检拦下 N 条"这类汇总用）
    int CountByCategory(Category cat) const;
    // 类别显示名（对侧类别名取不到资源字符串，用我方说法，见 .cpp 注释）
    static QString CategoryName(Category cat);

    // 总条数（含被筛选隐藏的）/ 第 i 条（物理序）的描述文字 —— 工具与
    // --shot 断言用（面板内部树不再直接暴露，QTreeWidget 的 API 不外漏）
    int MessageCount() const;
    QString MessageTextAt(int i) const;
    // 对侧视图标题口径：「消息 - N个错误，M警告，K条消息」（统计全部条目，
    // 不受当前筛选影响）；CriticalError 计入"错误"
    QString SummaryText() const;

    // 「工程」列的数据源（对侧该列显示工程名；单工程编辑器也要有这名）
    void SetProjectName(const QString& name);

  signals:
    // pou 非空且（line>0 或 element 非空）时请求跳转
    void jumpRequested(const QString& pou, int line, const QString& element);
    // 汇总文案变化（增删消息时发），宿主拿去更新停靠页标题
    void summaryChanged(const QString& summary);

private:
    void buildFilterBar();
    void applyFilters();
    void refreshFilterButtons();
    void emitSummary();
    QIcon severityIcon(Severity sev);
    bool navigable(QTreeWidgetItem* it) const;

    QTreeWidget* m_tree{nullptr};
    QHBoxLayout* m_filterLayout{nullptr};  // buildFilterBar 产出，构造器收编
    QComboBox* m_catFilter{nullptr};      // 全部 / 编译 / 预检
    QToolButton* m_btnError{nullptr};     // 带条数：N 个错误（红✕）
    QToolButton* m_btnWarning{nullptr};   // 带条数：N 个警告（黄!）
    QToolButton* m_btnInfo{nullptr};      // 带条数：N 个消息（蓝ℹ）
    QToolButton* m_btnClear{nullptr};     // ✕ 清空消息
    QToolButton* m_btnReset{nullptr};     // ✕ 重置筛选
    bool m_showError{true};
    bool m_showWarning{true};
    bool m_showInfo{true};
    QString m_projectName;
    QIcon m_icons[4];                     // 四个严重度各一枚圆徽章，懒画
    int m_navRow{-1};                     // F4 游标；-1 = 还没开始走，下一次从首/末条起
};
