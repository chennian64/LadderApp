#include "HelpManualDialog.h"

#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QSplitter>
#include <QTextBrowser>
#include <QTextDocument>
#include <QVBoxLayout>

namespace {

QString StripHtml(const QString& html)
{
    QTextDocument doc;
    doc.setHtml(html);
    return doc.toPlainText();
}

} // namespace

const QVector<HelpTopic>& BuiltinHelpTopics()
{
    static const QVector<HelpTopic> kTopics = {
        {
            QStringLiteral("getting_started"),
            QStringLiteral("入门"),
            QStringLiteral("1. 快速入门与工程结构"),
            {QStringLiteral("ldproj"), QStringLiteral("POU"), QStringLiteral("虚拟PLC"),
             QStringLiteral("下载"), QStringLiteral("任务")},
            QStringLiteral(
                "<h2>快速入门与工程结构</h2>"
                "<p>LadderApp 工程保存为 <code>.ldproj</code>（JSON 格式，支持口令加密保护），"
                "包含设备组态、全局变量表（GVL）、数据类型（TYPE）、POU（PROGRAM / FUNCTION_BLOCK / FUNCTION）、"
                "任务配置（TASK）、可视化、报警、配方与 Trace 定义。</p>"
                "<h3>基本工作流</h3>"
                "<ol>"
                "<li><b>新建或打开工程</b>：文件 → 新建工程（<code>Ctrl+N</code>）或打开工程（<code>Ctrl+O</code>）。</li>"
                "<li><b>编写控制逻辑</b>：在左侧设备树「Application」下新建 LD / ST / FBD / SFC / CFC / IL POU。</li>"
                "<li><b>编译语法检查</b>：按 <code>F7</code> 执行全工程语法与类型检查，诊断结果输出至底部「消息」面板。</li>"
                "<li><b>启动虚拟 PLC 或连接硬件</b>：菜单「在线 → 启动虚拟 PLC」或在「设备管理器 → 通信设置」填入目标 IP:Port。</li>"
                "<li><b>下载与运行</b>：点击「下载」（全量重装 / 在线修改 Online Change），在「状态」页或工具栏启动 RUN。</li>"
                "</ol>")
        },
        {
            QStringLiteral("languages"),
            QStringLiteral("语言"),
            QStringLiteral("2. IEC 61131-3 编程语言与快捷键"),
            {QStringLiteral("LD"), QStringLiteral("ST"), QStringLiteral("FBD"),
             QStringLiteral("SFC"), QStringLiteral("CFC"), QStringLiteral("IL"),
             QStringLiteral("快捷键")},
            QStringLiteral(
                "<h2>IEC 61131-3 编程语言与快捷键</h2>"
                "<ul>"
                "<li><b>LD（梯形图）</b>：支持触点、线圈、功能块盒、分支并联、网络注释、阶梯/元素断点与在线能流高亮。</li>"
                "<li><b>ST（结构化文本）</b>：支持语法高亮、成员补全（<code>.</code> 触发）、悬停变量摘要、跨文件 <code>{#include}</code> 与单步调试。</li>"
                "<li><b>FBD（功能块图）</b>：支持引脚连线、EN/ENO 入口、在线数值气泡与「单步到此」。</li>"
                "<li><b>SFC（顺序功能图）</b>：支持步（Step）、转移（Transition）、IEC 动作限定符（N/S/R/P/L/D/P0/P1）与 SFC 标志变量。</li>"
                "<li><b>CFC（连续功能图）</b>：自由布局功能块与执行顺序编号，支持自动路由与干路合并。</li>"
                "<li><b>IL（指令表）</b>：完整支持标准累加器指令集（LD/ST/AND/OR/JMP/CAL/RET 等）。</li>"
                "</ul>"
                "<h3>常用快捷键</h3>"
                "<table border='1' cellspacing='0' cellpadding='4'>"
                "<tr><th>快捷键</th><th>功能</th></tr>"
                "<tr><td><code>F1</code></td><td>打开内置帮助手册</td></tr>"
                "<tr><td><code>F7</code></td><td>工程编译与语法检查</td></tr>"
                "<tr><td><code>F5 / F10 / F11</code></td><td>继续运行 / 单步 / 单周期</td></tr>"
                "<tr><td><code>F9</code></td><td>切换断点</td></tr>"
                "<tr><td><code>Ctrl+F / Ctrl+H</code></td><td>查找 / 替换</td></tr>"
                "<tr><td><code>Ctrl+0</code></td><td>恢复画布 100% 缩放</td></tr>"
                "</table>")
        },
        {
            QStringLiteral("stdlib"),
            QStringLiteral("指令库"),
            QStringLiteral("3. 标准库功能块与常用函数速查"),
            {QStringLiteral("TON"), QStringLiteral("TOF"), QStringLiteral("TP"),
             QStringLiteral("CTU"), QStringLiteral("CTD"), QStringLiteral("R_TRIG"),
             QStringLiteral("F_TRIG"), QStringLiteral("PID"), QStringLiteral("STRING")},
            QStringLiteral(
                "<h2>标准库功能块与常用函数速查</h2>"
                "<h3>定时器与计数器</h3>"
                "<ul>"
                "<li><code>TON(IN, PT) → Q, ET</code>：通电延时定时器。</li>"
                "<li><code>TOF(IN, PT) → Q, ET</code>：断电延时定时器。</li>"
                "<li><code>TP(IN, PT) → Q, ET</code>：脉冲定时器。</li>"
                "<li><code>CTU(CU, R, PV) → Q, CV</code>：加计数器；<code>CTD</code> 减计数器；<code>CTUD</code> 加减计数器。</li>"
                "<li><code>R_TRIG(CLK) → Q</code> / <code>F_TRIG(CLK) → Q</code>：上升沿 / 下降沿检测。</li>"
                "<li><code>SR(S1, R)</code> / <code>RS(S, R1)</code>：置位优先 / 复位优先双稳态触发器。</li>"
                "</ul>"
                "<h3>常用标准函数</h3>"
                "<ul>"
                "<li><b>数值与选择</b>：<code>ABS, SQRT, TRUNC, ROUND, SIN, COS, TAN, MIN, MAX, LIMIT, SEL, MUX</code>。</li>"
                "<li><b>位运算</b>：<code>SHL, SHR, ROL, ROR, AND, OR, XOR, NOT</code>。</li>"
                "<li><b>字符串</b>：<code>LEN, FIND, CONCAT, LEFT, RIGHT, MID, INSERT, DELETE, REPLACE</code>。</li>"
                "<li><b>类型转换</b>：<code>INT_TO_REAL, REAL_TO_DINT, ANY_TO_STRING, BCD_TO_INT</code> 等。</li>"
                "</ul>")
        },
        {
            QStringLiteral("motion"),
            QStringLiteral("运动控制"),
            QStringLiteral("4. PLCopen 运动控制（MC_*）与 EtherCAT"),
            {QStringLiteral("MC_Power"), QStringLiteral("MC_Home"), QStringLiteral("MC_MoveAbsolute"),
             QStringLiteral("MC_MoveRelative"), QStringLiteral("MC_MoveVelocity"), QStringLiteral("EtherCAT")},
            QStringLiteral(
                "<h2>PLCopen 运动控制（MC_*）与 EtherCAT</h2>"
                "<p>内置 13 个点对点 PLCopen 运动功能块，配合「轴组态」与 EtherCAT 从站（或虚拟 Fake 模式）运行：</p>"
                "<ul>"
                "<li><code>MC_Power</code>：轴使能与伺服上电。</li>"
                "<li><code>MC_Reset</code>：复位轴错误状态。</li>"
                "<li><code>MC_Home</code>：按轴组态回零方式执行回原点。</li>"
                "<li><code>MC_MoveAbsolute / MC_MoveRelative / MC_MoveAdditive</code>：绝对/相对/叠加定位。</li>"
                "<li><code>MC_MoveVelocity / MC_Jog</code>：速度模式与点动。</li>"
                "<li><code>MC_Stop / MC_Halt</code>：受控停机与暂停。</li>"
                "<li><code>MC_ReadActualPosition / MC_ReadActualVelocity / MC_ReadStatus</code>：读取轴实时位置、速度与状态机。</li>"
                "</ul>")
        },
        {
            QStringLiteral("device_comm"),
            QStringLiteral("设备与通信"),
            QStringLiteral("5. 设备管理器、OPC UA 与 Modbus TCP"),
            {QStringLiteral("LA1"), QStringLiteral("OPC UA"), QStringLiteral("Modbus"),
             QStringLiteral("符号配置"), QStringLiteral("任务")},
            QStringLiteral(
                "<h2>设备管理器、OPC UA 与 Modbus TCP</h2>"
                "<ul>"
                "<li><b>LA1 设备协议</b>：负责工程下载、在线修改、源码上载、变量读写/强制、日志/诊断缓冲与 Trace 采样。</li>"
                "<li><b>OPC UA</b>：运行时内置 OPC UA 服务器，结合「符号配置」控制逐符号导出、四档访问权限（按类型/读写/只写/只读）与结构体层级展开。</li>"
                "<li><b>Modbus TCP</b>：按地址映射表暴露线圈与寄存器，支持在设备管理器「Modbus TCP」页直连测试读写。</li>"
                "<li><b>任务配置</b>：支持 Cyclic / Freewheeling / Event / ExternalEvent / Status 五种任务类型、看门狗使能与灵敏度，以及「状态」页实时任务监视。</li>"
                "</ul>")
        },
        {
            QStringLiteral("debug_hmi"),
            QStringLiteral("调试与 HMI"),
            QStringLiteral("6. 调试、Trace、可视化、报警与配方"),
            {QStringLiteral("Trace"), QStringLiteral("可视化"), QStringLiteral("报警"),
             QStringLiteral("配方"), QStringLiteral("强制"), QStringLiteral("监视表")},
            QStringLiteral(
                "<h2>调试、Trace、可视化、报警与配方</h2>"
                "<ul>"
                "<li><b>监视表与强制</b>：支持任意 IEC 表达式求值（含数组下标与标准函数）；「强制」会锁死目标槽位直至手动撤除。</li>"
                "<li><b>Trace 采样记录</b>：支持多命名 Trace 对象、绑定任务独立采样率、边沿/值/回差触发、双游标测量与 CSV 导出。</li>"
                "<li><b>可视化（Visualization）</b>：多画面编辑、图元与基本几何图形（矩形/椭圆/直线）、动态可见/颜色/禁用/位移、数值格式串、趋势窗、报警表与在线 500 ms 预览。</li>"
                "<li><b>报警管理</b>：报警类（优先级/归档/五种确认方式）、报警组容器、纹波抑制、多语言文本列表与报警历史落盘/CSV 导出。</li>"
                "<li><b>配方管理</b>：配方组参数定义、最小/最大值越界策略、字符串/数组值与矩阵 CSV 导入导出。</li>"
                "</ul>")
        },
        {
            QStringLiteral("quality_security"),
            QStringLiteral("质量与安全"),
            QStringLiteral("7. 静态分析、PLC 单元测试与安全保护"),
            {QStringLiteral("静态分析"), QStringLiteral("单元测试"), QStringLiteral("Test Manager"),
             QStringLiteral("用户和组"), QStringLiteral("口令策略"), QStringLiteral("工程加密"),
             QStringLiteral("审计日志")},
            QStringLiteral(
                "<h2>静态分析、PLC 单元测试与安全保护</h2>"
                "<ul>"
                "<li><b>静态分析与代码度量</b>（工程 → 静态分析与代码度量…）：执行 SA001–SA006 规则检查并统计全工程 POU/梯级/ST 代码行/变量度量，支持 CSV 导出与双击定位。</li>"
                "<li><b>PLC 单元测试管理器</b>（工程 → PLC 单元测试管理器…）：编写输入赋值、扫描周期与输出断言用例，在进程内隔离虚拟运行时中批量执行，支持 JSON 套件导入/导出。</li>"
                "<li><b>设备用户与口令策略</b>（设备管理器 → 用户和组）：支持固定四档角色（管理员/开发者/操作员/访客）、PBKDF2-HMAC-SHA256 口令存储、可配置口令复杂度策略与运行时 <code>[审计]</code> 安全日志流。</li>"
                "<li><b>工程口令保护</b>（文件 → 工程保护（口令加密）…）：使用 PBKDF2-HMAC-SHA256 + PRF-CTR + Encrypt-then-MAC 认证加密保存 <code>.ldproj</code>，防止未授权打开与文件篡改。</li>"
                "</ul>")
        },
    };
    return kTopics;
}

QVector<int> FilterHelpTopics(const QString& query)
{
    const auto& topics = BuiltinHelpTopics();
    const QString q = query.trimmed();
    QVector<int> out;
    out.reserve(topics.size());
    for (int i = 0; i < topics.size(); ++i) {
        if (q.isEmpty()) {
            out.push_back(i);
            continue;
        }
        const auto& t = topics[i];
        bool match = t.title.contains(q, Qt::CaseInsensitive) ||
                     t.category.contains(q, Qt::CaseInsensitive) ||
                     StripHtml(t.htmlBody).contains(q, Qt::CaseInsensitive);
        if (!match) {
            for (const QString& kw : t.keywords) {
                if (kw.contains(q, Qt::CaseInsensitive)) {
                    match = true;
                    break;
                }
            }
        }
        if (match) out.push_back(i);
    }
    return out;
}

HelpManualDialog::HelpManualDialog(const QString& initialTopicId, QWidget* parent)
    : QDialog(parent)
{
    setWindowTitle(tr("LadderApp 帮助手册与 IEC 61131-3 参考"));
    resize(880, 580);

    auto* root = new QVBoxLayout(this);

    auto* searchRow = new QHBoxLayout;
    searchRow->addWidget(new QLabel(tr("检索:"), this));
    m_search = new QLineEdit(this);
    m_search->setObjectName(QStringLiteral("helpSearchEdit"));
    m_search->setPlaceholderText(tr("输入关键字过滤主题（如 TON、MC_Power、Trace、加密、单元测试）…"));
    m_search->setClearButtonEnabled(true);
    searchRow->addWidget(m_search, 1);

    m_countLabel = new QLabel(this);
    m_countLabel->setObjectName(QStringLiteral("helpCountLabel"));
    searchRow->addWidget(m_countLabel);
    root->addLayout(searchRow);

    auto* split = new QSplitter(Qt::Horizontal, this);
    m_topicList = new QListWidget(split);
    m_topicList->setObjectName(QStringLiteral("helpTopicList"));
    m_topicList->setMinimumWidth(240);

    m_browser = new QTextBrowser(split);
    m_browser->setObjectName(QStringLiteral("helpBrowser"));
    m_browser->setOpenExternalLinks(false);

    split->setStretchFactor(0, 1);
    split->setStretchFactor(1, 3);
    root->addWidget(split, 1);

    auto* btns = new QDialogButtonBox(QDialogButtonBox::Close, this);
    connect(btns, &QDialogButtonBox::rejected, this, &QDialog::accept);
    root->addWidget(btns);

    connect(m_search, &QLineEdit::textChanged, this, [this](const QString&) {
        rebuildTopicList();
    });
    connect(m_topicList, &QListWidget::currentRowChanged, this,
            &HelpManualDialog::showTopicRow);

    rebuildTopicList();
    if (!initialTopicId.isEmpty()) {
        SelectTopic(initialTopicId);
    }
}

void HelpManualDialog::SelectTopic(const QString& topicId)
{
    const auto& topics = BuiltinHelpTopics();
    for (int row = 0; row < m_visibleIndices.size(); ++row) {
        if (topics[m_visibleIndices[row]].id == topicId) {
            m_topicList->setCurrentRow(row);
            return;
        }
    }
}

void HelpManualDialog::SetSearchQuery(const QString& query)
{
    m_search->setText(query);
}

void HelpManualDialog::rebuildTopicList()
{
    const auto& topics = BuiltinHelpTopics();
    m_visibleIndices = FilterHelpTopics(m_search->text());
    m_topicList->clear();
    for (int idx : m_visibleIndices) {
        const auto& t = topics[idx];
        m_topicList->addItem(QStringLiteral("[%1] %2").arg(t.category, t.title));
    }
    m_countLabel->setText(tr("共 %1 / %2 篇").arg(m_visibleIndices.size()).arg(topics.size()));
    if (!m_visibleIndices.isEmpty()) {
        m_topicList->setCurrentRow(0);
    } else {
        m_browser->setHtml(
            tr("<h3>未找到匹配的帮助主题</h3><p>请尝试更短的关键词，例如 <code>TON</code>、"
               "<code>OPC UA</code>、<code>Trace</code> 或清空检索框查看全部目录。</p>"));
    }
}

void HelpManualDialog::showTopicRow(int row)
{
    if (row < 0 || row >= m_visibleIndices.size()) return;
    const auto& t = BuiltinHelpTopics()[m_visibleIndices[row]];
    m_browser->setHtml(t.htmlBody);
}
