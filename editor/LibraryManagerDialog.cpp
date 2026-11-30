// 库管理器实现：主对话框（导入/删除/更新 + 库清单表 + 内容树 + 合一详情面板）
// 与导出对话框。
// 详情面板对齐 CODESYS 库管理器的"图形的 / 输入／输出 / 文档"三个视图，但不做
// 分页 —— 按用户要求合成一屏自上而下滚动：调用盒图形（FB/FUNCTION）→ 接口表
// → 文档正文。TYPE 条目（ENUM/STRUCT/别名）与库全局变量表（VAR_GLOBAL）用同
// 一面板的表格形态展示。
#include "LibraryManagerDialog.h"

#include "AppIcons.h"
#include "StandardLibrary.h"

#include <QCheckBox>
#include <QColor>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPainter>
#include <QPushButton>
#include <QRegularExpression>
#include <QScrollArea>
#include <QSplitter>
#include <QStringList>
#include <QTableWidget>
#include <QTreeWidget>
#include <QVBoxLayout>

#include <QFontDatabase>

#include "ladderapp/common/StDecl.hpp"
#include "ladderapp/common/LibraryVersion.hpp"
#include "ladderapp/common/LibraryRepository.hpp"
#include "ladderapp/st/StEngine.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace {

// 库清单表列。「版本」是台账里实际装载的版本，「版本约束」是工程对它的要求
// （CODESYS 列表里那列叫"有效的版本"，我方拆成两列：一个是事实，一个是要求，
// 合成一列就没法回答"装的是 1.2，但要求 >=2.0"这种状态）。
enum Col { ColName = 0, ColVersion, ColConstraint, ColVendor, ColLevel, ColFile,
           ColPous, ColTypes, ColCount };

// 内容树节点角色与类别
const int RoleKind = Qt::UserRole + 11;
const int RoleName = Qt::UserRole + 12;
const char kKindLibrary[] = "library";
const char kKindPou[] = "pou";
const char kKindType[] = "type";
const char kKindGvl[] = "gvl";
const char kKindParams[] = "params";

// 确认导入：列出库内容，让用户决定是否合入工程
bool ConfirmImport(const ladderapp::LibraryDoc& lib, const QString& file, QWidget* parent)
{
    const QString gv = lib.globals.empty()
                           ? QString()
                           : QObject::tr("、全局变量 %1 个").arg(int(lib.globals.size()));
    return QMessageBox::question(
               parent, QObject::tr("添加库"),
               QObject::tr("库「%1」%2\n\n功能块/函数 %3 个，类型 %4 个%5。\n"
                           "来源：%6\n\n导入内容将拷贝进本工程。")
                   .arg(QString::fromStdString(lib.name))
                   .arg(lib.version.empty()
                            ? QString()
                            : QObject::tr("（版本 %1）").arg(QString::fromStdString(lib.version)))
                   .arg(int(lib.pous.size()))
                   .arg(int(ladderapp::DeclaredTypeNames(lib.stTypes).size()))
                   .arg(gv)
                   .arg(file),
               QMessageBox::Ok | QMessageBox::Cancel)
           == QMessageBox::Ok;
}

//-----------------------------------------------------------------------------
// 小工具
//-----------------------------------------------------------------------------

QLabel* MakeCaption(const QString& text, QWidget* parent)
{
    auto* lbl = new QLabel(text, parent);
    QFont f = lbl->font();
    f.setBold(true);
    lbl->setFont(f);
    return lbl;
}

// 灰底头条（对齐 CODESYS 详情面板顶部的 "FUNCTION_BLOCK XXX" 条）
QWidget* MakeStrip(const QString& text, QWidget* parent)
{
    auto* w = new QWidget(parent);
    w->setAutoFillBackground(true);
    QPalette p = w->palette();
    p.setColor(QPalette::Window, p.color(QPalette::AlternateBase));
    w->setPalette(p);
    auto* lay = new QHBoxLayout(w);
    lay->setContentsMargins(8, 4, 8, 4);
    auto* lbl = new QLabel(text, w);
    QFont f = lbl->font();
    f.setBold(true);
    f.setPointSizeF(f.pointSizeF() + 1.0);
    lbl->setFont(f);
    lay->addWidget(lbl);
    lay->addStretch(1);
    return w;
}

QString DimsText(const std::vector<std::pair<long long, long long>>& dims)
{
    QString s;
    for (const auto& d : dims) {
        s += (s.isEmpty() ? QStringLiteral("[") : QStringLiteral(", "));
        s += QStringLiteral("%1..%2").arg(d.first).arg(d.second);
    }
    return s + QStringLiteral("]");
}

// StStructMember -> 类型显示文本（数组/定长串展开）
QString MemberTypeText(const ladderapp::StStructMember& m)
{
    if (!m.dims.empty())
        return QStringLiteral("ARRAY") + DimsText(m.dims) +
               QStringLiteral(" OF ") + QString::fromStdString(m.type);
    if (m.strLen > 0)
        return QStringLiteral("STRING[%1]").arg(m.strLen);
    return QString::fromStdString(m.type);
}

// StTypeAlias -> 类型显示文本（别名目标）
QString AliasTypeText(const ladderapp::StTypeAlias& a)
{
    if (!a.dims.empty())
        return QStringLiteral("ARRAY") + DimsText(a.dims) +
               QStringLiteral(" OF ") + QString::fromStdString(a.type);
    if (a.strLen > 0)
        return QStringLiteral("STRING[%1]").arg(a.strLen);
    QString t = QString::fromStdString(a.type);
    if (a.hasSub)
        t += QStringLiteral("(%1..%2)").arg(a.subLo).arg(a.subHi);
    return t;
}

// 行内注释剥离（(* *) 块注释带跨行状态 + // 行注释），供头行/成员注释扫描用
QString StripLineComment(const QString& raw, bool* inComment)
{
    QString out;
    const int n = raw.size();
    for (int i = 0; i < n; ++i) {
        const QChar c = raw[i];
        if (!*inComment && c == QLatin1Char('(') && i + 1 < n &&
            raw[i + 1] == QLatin1Char('*')) {
            *inComment = true;
            ++i;
            continue;
        }
        if (*inComment && c == QLatin1Char('*') && i + 1 < n &&
            raw[i + 1] == QLatin1Char(')')) {
            *inComment = false;
            ++i;
            continue;
        }
        if (!*inComment && c == QLatin1Char('/') && i + 1 < n &&
            raw[i + 1] == QLatin1Char('/'))
            break;
        if (!*inComment)
            out += c;
    }
    return out;
}

// TYPE 块的头部文档：TYPE 关键字行之前的独立注释（LeadingCommentToDoc 不认识
// TYPE 关键字，直接喂整块会把声明原文当文档收进去）
QString LeadingTypeComment(const std::string& block)
{
    const QStringList lines = QString::fromStdString(block).split(QLatin1Char('\n'));
    bool inComment = false;
    int codeLine = lines.size();
    for (int i = 0; i < lines.size(); ++i) {
        if (!StripLineComment(lines[i], &inComment).trimmed().isEmpty()) {
            codeLine = i;   // 首条代码行（= TYPE 关键字行）
            break;
        }
    }
    return LeadingCommentToDoc(lines.mid(0, codeLine).join(QLatin1Char('\n')));
}

// ST FUNCTION 头行返回类型：FUNCTION <名> : <类型>；取不到（非 ST/无返回）为空
QString StFunctionReturnType(const std::string& text)
{
    static const QRegularExpression re(
        QStringLiteral("^\\s*FUNCTION\\s+\\w+\\s*:\\s*(\\w+)"),
        QRegularExpression::CaseInsensitiveOption);
    const QStringList lines = QString::fromStdString(text).split(QLatin1Char('\n'));
    bool inComment = false;
    for (const QString& raw : lines) {
        const QString line = StripLineComment(raw, &inComment);
        if (!line.trimmed().isEmpty()) {
            const auto m = re.match(line);
            return m.hasMatch() ? m.captured(1) : QString();
        }
    }
    return {};
}

// TYPE 块内"行首标识符 -> 行尾注释"（ENUM 值 / STRUCT 成员注释列的兜底，
// 尽力而为：单行多名字只取第一个，跨行注释不追溯）
QHash<QString, QString> BlockMemberComments(const std::string& block)
{
    QHash<QString, QString> out;
    static const QRegularExpression headIdent(QStringLiteral("^\\s*([A-Za-z_]\\w*)"));
    const QStringList lines = QString::fromStdString(block).split(QLatin1Char('\n'));
    bool inComment = false;
    for (const QString& raw : lines) {
        QString code = raw;
        QString trail;
        if (inComment) {
            const int e = code.indexOf(QStringLiteral("*)"));
            if (e < 0) continue;
            code = code.mid(e + 2);
            inComment = false;
        }
        const int cs = code.indexOf(QStringLiteral("(*"));
        if (cs >= 0) {
            int ce = code.indexOf(QStringLiteral("*)"), cs);
            if (ce < 0) {
                inComment = true;
                ce = code.size();
            }
            trail = code.mid(cs + 2, ce - cs - 2);
            code = code.left(cs);
        } else {
            const int ls = code.indexOf(QStringLiteral("//"));
            if (ls >= 0) {
                trail = code.mid(ls + 2);
                code = code.left(ls);
            }
        }
        const auto m = headIdent.match(code);
        if (!m.hasMatch()) continue;
        const QString key = m.captured(1).toUpper();
        const QString c = trail.trimmed();
        if (!c.isEmpty() && !out.contains(key)) out.insert(key, c);
    }
    return out;
}

// VarDecl 初始化列：初值原文本优先，数值非 0 时退回数值
QString InitTextOf(const ladderapp::VarDecl& v)
{
    if (!v.initText.empty()) return QString::fromStdString(v.initText);
    return v.init != 0 ? QString::number(v.init) : QString();
}

//-----------------------------------------------------------------------------
// POU 调用盒（CODESYS "图形的"视图）：标题栏 + 左输入/右输出引脚，变量类型
// 灰字随名字之后。VAR_IN_OUT 两侧都画引脚。
//-----------------------------------------------------------------------------
class PouInterfaceBox : public QWidget
{
public:
    struct Pin {
        QString name;
        QString type;
        bool inout = false;
    };

    explicit PouInterfaceBox(QWidget* parent = nullptr) : QWidget(parent)
    {
        setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    }

    void SetTitle(const QString& t) { m_title = t; }
    void AddLeft(const QString& name, const QString& type, bool inout = false)
    {
        m_left.push_back({name, type, inout});
    }
    void AddRight(const QString& name, const QString& type, bool inout = false)
    {
        m_right.push_back({name, type, inout});
    }

    QSize sizeHint() const override
    {
        const QFontMetricsF fm(font());
        const QFont bf = BoldFont();
        const QFontMetricsF bfm(bf);
        qreal content = 0;
        const auto rowW = [&](const Pin& p) {
            return fm.horizontalAdvance(p.name) + 12 + fm.horizontalAdvance(p.type) + 44;
        };
        for (const auto& p : m_left) content = qMax(content, rowW(p));
        for (const auto& p : m_right) content = qMax(content, rowW(p));
        qreal w = qMax(qMax(bfm.horizontalAdvance(m_title) + 56.0, 2 * content), 240.0);
        const int rows = qMax(int(m_left.size()), int(m_right.size()));
        const qreal h = kTitleH + rows * kRowH + 14;
        return QSize(int(std::ceil(w)) + 10, int(std::ceil(h)) + 10);
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter pt(this);
        const QPalette pal = palette();
        const QRectF box(2, 2, width() - 12, height() - 8);

        QColor shadow = pal.color(QPalette::Shadow);
        shadow.setAlpha(60);
        pt.fillRect(box.translated(4, 4), shadow);

        pt.fillRect(box, pal.color(QPalette::Base));
        QPen pen(pal.color(QPalette::WindowText), 1.2);
        pt.setPen(pen);
        pt.drawRect(box);

        // 标题栏
        const QRectF titleBox(box.left(), box.top(), box.width(), kTitleH);
        pt.fillRect(titleBox, pal.color(QPalette::Button));
        pt.drawLine(QPointF(box.left(), box.top() + kTitleH),
                    QPointF(box.right(), box.top() + kTitleH));
        pt.setFont(BoldFont());
        pt.drawText(titleBox, Qt::AlignCenter, m_title);

        // 引脚行
        QFont f = font();
        QColor dim = pal.color(QPalette::WindowText);
        dim.setAlpha(150);
        const int rows = qMax(int(m_left.size()), int(m_right.size()));
        const QFontMetricsF fm(f);
        for (int i = 0; i < rows; ++i) {
            const qreal cy = box.top() + kTitleH + i * kRowH + kRowH / 2.0;
            pt.setPen(pen);
            if (i < int(m_left.size()))
                pt.drawLine(QPointF(box.left() - 7, cy), QPointF(box.left(), cy));
            if (i < int(m_right.size()))
                pt.drawLine(QPointF(box.right(), cy), QPointF(box.right() + 7, cy));
            pt.setFont(f);
            if (i < int(m_left.size())) {
                const Pin& p = m_left[size_t(i)];
                pt.setPen(pen);
                pt.drawText(QRectF(box.left() + 8, cy - kRowH / 2.0, box.width() / 2.0, kRowH),
                            Qt::AlignLeft | Qt::AlignVCenter, p.name);
                pt.setPen(QPen(dim));
                pt.drawText(QRectF(box.left() + 8 + fm.horizontalAdvance(p.name) + 12,
                                   cy - kRowH / 2.0, box.width() / 2.0, kRowH),
                            Qt::AlignLeft | Qt::AlignVCenter, p.type);
            }
            if (i < int(m_right.size())) {
                const Pin& p = m_right[size_t(i)];
                pt.setPen(pen);
                pt.drawText(QRectF(box.left() + box.width() / 2.0, cy - kRowH / 2.0,
                                   box.width() / 2.0 - 8, kRowH),
                            Qt::AlignLeft | Qt::AlignVCenter, p.name);
                pt.setPen(QPen(dim));
                pt.drawText(QRectF(box.left() + box.width() / 2.0 + fm.horizontalAdvance(p.name) + 12,
                                   cy - kRowH / 2.0, box.width() / 2.0 - 20, kRowH),
                            Qt::AlignLeft | Qt::AlignVCenter, p.type);
            }
        }
    }

private:
    QFont BoldFont() const
    {
        QFont f = font();
        f.setBold(true);
        return f;
    }

    static constexpr qreal kTitleH = 26.0;
    static constexpr qreal kRowH = 22.0;
    QString m_title;
    std::vector<Pin> m_left;
    std::vector<Pin> m_right;
};

// 接口表：名称/类型/段/地址/初始化/注释（名字列加粗，对齐 CODESYS 的粗体名字列）
QTableWidget* MakeIfaceTable(QWidget* parent)
{
    auto* t = new QTableWidget(parent);
    t->setColumnCount(6);
    t->setHorizontalHeaderLabels({QObject::tr("名称"), QObject::tr("类型"),
                                  QObject::tr("段"), QObject::tr("地址"),
                                  QObject::tr("初始化"), QObject::tr("注释")});
    t->setSelectionBehavior(QAbstractItemView::SelectRows);
    t->setSelectionMode(QAbstractItemView::SingleSelection);
    t->setEditTriggers(QAbstractItemView::NoEditTriggers);
    t->setShowGrid(true);
    t->verticalHeader()->setVisible(false);
    t->verticalHeader()->setDefaultSectionSize(28);   // 显示前取不到真实行高，直接定死
    t->horizontalHeader()->setStretchLastSection(true);
    t->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    t->setMaximumHeight(220);
    return t;
}

// 行数已知后按内容放开高度上限（行少不露滚动条，行多限高滚动）
void FinishIfaceTable(QTableWidget* t)
{
    const int need = t->horizontalHeader()->height() + t->rowCount() * 28 + 8;
    t->setMaximumHeight(qMin(380, qMax(need, 80)));
}

void AddIfaceRow(QTableWidget* t, const QString& name, const QString& type,
                 const QString& cls, const QString& addr, const QString& init,
                 const QString& comment, bool boldName = true)
{
    const int r = t->rowCount();
    t->insertRow(r);
    auto put = [&](int col, const QString& text) {
        t->setItem(r, col, new QTableWidgetItem(text));
    };
    put(0, name);
    put(1, type);
    put(2, cls);
    put(3, addr);
    put(4, init);
    put(5, comment);
    if (boldName) {
        QFont f = t->item(r, 0)->font();
        f.setBold(true);
        t->item(r, 0)->setFont(f);
    }
    if (!cls.isEmpty())
        t->item(r, 2)->setToolTip(cls);
}

// POU 声明表 -> 接口行（ST 从源码声明段抽，IL/FBD/SFC 用自带声明表）
std::vector<ladderapp::VarDecl> PouInterfaceVars(const ladderapp::PouDoc& p)
{
    if (p.language == ladderapp::PouLanguage::St) {
        std::vector<ladderapp::VarDecl> vars;
        for (auto& v : ladderapp::ParseStDecls(p.text).vars) vars.push_back(v);
        return vars;
    }
    return p.vars;
}

} // namespace

//-----------------------------------------------------------------------------
// 主对话框
//-----------------------------------------------------------------------------
LibraryManagerDialog::LibraryManagerDialog(ladderapp::ProjectDoc& doc, QWidget* parent)
    : MDialog(parent), m_doc(doc)
{
    setWindowTitle(tr("库管理器"));
    setModal(true);
    resize(1040, 700);

    auto* root = new QVBoxLayout(this);
    m_table = new QTableWidget(this);
    m_table->setColumnCount(ColCount);
    m_table->setHorizontalHeaderLabels(
        {tr("名称"), tr("版本"), tr("版本约束"), tr("供应商"), tr("级别"), tr("来源文件"),
         tr("功能块/函数"), tr("类型")});
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->horizontalHeader()->setStretchLastSection(false);
    m_table->horizontalHeader()->setSectionResizeMode(ColFile, QHeaderView::Stretch);
    m_table->verticalHeader()->setVisible(false);
    root->addWidget(m_table, 1);

    // ---- 内容树 | 合一详情面板（图形 + 输入/输出表 + 文档）----
    auto* panes = new QSplitter(Qt::Horizontal, this);
    m_tree = new QTreeWidget(panes);
    m_tree->setHeaderHidden(true);
    m_tree->setUniformRowHeights(true);

    m_detailScroll = new QScrollArea(panes);
    m_detailScroll->setWidgetResizable(true);
    m_detailScroll->setFrameShape(QFrame::NoFrame);
    m_detailHost = new QWidget(m_detailScroll);
    m_detailLay = new QVBoxLayout(m_detailHost);
    m_detailLay->setContentsMargins(10, 8, 10, 8);
    m_detailLay->setSpacing(8);
    m_detailScroll->setWidget(m_detailHost);

    panes->addWidget(m_tree);
    panes->addWidget(m_detailScroll);
    panes->setStretchFactor(0, 1);
    panes->setStretchFactor(1, 3);
    panes->setSizes({230, 640});
    root->addWidget(panes, 2);

    auto* btns = new QHBoxLayout;
    auto* addBtn = new QPushButton(tr("添加库…"), this);
    auto* repoAddBtn = new QPushButton(tr("从存储库添加…"), this);
    auto* delBtn = new QPushButton(tr("删除库"), this);
    auto* updBtn = new QPushButton(tr("更新库…"), this);
    auto* paramsBtn = new QPushButton(tr("库参数…"), this);
    paramsBtn->setObjectName(QStringLiteral("libParamsBtn"));
    auto* mkBtn = new QPushButton(tr("创建库…"), this);
    auto* repoInstallBtn = new QPushButton(tr("安装到存储库…"), this);
    auto* repoDelBtn = new QPushButton(tr("从存储库卸载…"), this);
    btns->addWidget(addBtn);
    btns->addWidget(repoAddBtn);
    btns->addWidget(delBtn);
    btns->addWidget(updBtn);
    btns->addWidget(paramsBtn);
    btns->addStretch(1);
    btns->addWidget(repoInstallBtn);
    btns->addWidget(repoDelBtn);
    btns->addWidget(mkBtn);
    root->addLayout(btns);

    // 依赖环告警：导入期拦不住（入库那一刻环还没闭合），只能在台账上点名。
    // 依赖环没有"加载顺序"可言，是工程自身的病，不该等到编译报一串未定义才被发现。
    m_cycleWarn = new QLabel(this);
    m_cycleWarn->setWordWrap(true);
    m_cycleWarn->setStyleSheet(QStringLiteral("color:#d9534f;"));
    m_cycleWarn->hide();
    root->addWidget(m_cycleWarn);

    auto* hint = new QLabel(
        tr("导入的库内容已拷贝进工程（POU、TYPE 与全局变量同工程自有对象一样参与编译）；"
           "源码级库带源码，可查看、可调试；IR 级库只有编译产物，可调用、可监视变量，"
           "但无源码、不可调试。删除库会撤掉该库带入的 POU、类型与全局变量，"
           "工程自有代码不受影响。选中库后可在下方查看条目的接口图形、输入／输出与文档。"), this);
    hint->setWordWrap(true);
    root->addWidget(hint);

    connect(addBtn, &QPushButton::clicked, this, &LibraryManagerDialog::addLibrary);
    connect(repoAddBtn, &QPushButton::clicked, this,
            &LibraryManagerDialog::addFromRepository);
    connect(repoInstallBtn, &QPushButton::clicked, this,
            &LibraryManagerDialog::installToRepository);
    connect(repoDelBtn, &QPushButton::clicked, this,
            &LibraryManagerDialog::uninstallFromRepository);
    connect(delBtn, &QPushButton::clicked, this, &LibraryManagerDialog::removeLibrary);
    connect(updBtn, &QPushButton::clicked, this, &LibraryManagerDialog::updateLibrary);
    connect(paramsBtn, &QPushButton::clicked, this, &LibraryManagerDialog::editLibraryParams);
    connect(mkBtn, &QPushButton::clicked, this, &LibraryManagerDialog::createLibrary);
    connect(m_table, &QTableWidget::itemSelectionChanged, this,
            &LibraryManagerDialog::rebuildTree);
    connect(m_tree, &QTreeWidget::currentItemChanged, this,
            [this](QTreeWidgetItem* cur, QTreeWidgetItem*) { showDetail(cur); });

    reloadTable();
}

QString LibraryManagerDialog::selectedName() const
{
    const int row = m_table->currentRow();
    if (row < 0) return {};
    const QTableWidgetItem* it = m_table->item(row, ColName);
    return it == nullptr ? QString() : it->text();
}

const ladderapp::LibraryRef* LibraryManagerDialog::selectedRef() const
{
    const QString name = selectedName();
    if (name.isEmpty()) return nullptr;
    return ladderapp::FindLibrary(m_doc, name.toStdString());
}

void LibraryManagerDialog::reloadTable()
{
    m_table->setRowCount(int(m_doc.libraries.size()));
    for (int r = 0; r < int(m_doc.libraries.size()); ++r) {
        const ladderapp::LibraryRef& l = m_doc.libraries[size_t(r)];
        auto set = [&](int col, const QString& text) {
            auto* it = new QTableWidgetItem(text);
            m_table->setItem(r, col, it);
            return it;
        };
        set(ColName, QString::fromStdString(l.name))->setTextAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        set(ColVersion, QString::fromStdString(l.version));
        // 约束空 = 任意（老工程没这个字段），显示成 "*" 而不是空白：空白会被读成
        // "这一列没做"，而"任意"本身是一条明确的约束。
        {
            auto* it = set(ColConstraint, l.constraint.empty()
                                              ? QStringLiteral("*")
                                              : QString::fromStdString(l.constraint));
            it->setToolTip(tr("工程对该库记的版本约束（* = 任意）。更新库时新版本必须"
                              "满足它，否则整笔拒绝 —— 约束不参与判定的话，"
                              "\"更新库\"可以悄悄换成一个不兼容的版本。"));
        }
        set(ColVendor, QString::fromStdString(l.vendor));
        // 级别按库里 POU 的实际语言判定（台账不存级别，删除/重导后自然跟随）
        int irCount = 0, known = 0;
        for (const auto& pn : l.pous) {
            const ladderapp::PouDoc* p = m_doc.FindPou(pn);
            if (p == nullptr) continue;
            ++known;
            if (p->language == ladderapp::PouLanguage::Ir) ++irCount;
        }
        set(ColLevel, known == 0 ? QStringLiteral("—")
                      : irCount == 0 ? tr("源码级")
                      : irCount == known ? tr("IR 级（不可调试）")
                                         : tr("混合"));
        set(ColFile, QString::fromStdString(l.file));
        set(ColPous, QString::number(l.pous.size()));
        set(ColTypes, QString::number(l.types.size()));
    }
    if (!m_doc.libraries.empty()) m_table->selectRow(0);
    m_table->resizeColumnsToContents();
    updateCycleWarning();
    rebuildTree();
}

// 依赖环只在台账层面看得见：导入那一刻环还没闭合，所以不在 ImportLibrary 里拦。
void LibraryManagerDialog::updateCycleWarning()
{
    if (m_cycleWarn == nullptr) return;
    const std::vector<std::string> cycle = ladderapp::FindLibraryDependencyCycle(m_doc);
    if (cycle.empty()) {
        m_cycleWarn->hide();
        return;
    }
    QStringList path;
    for (const auto& n : cycle) path << QString::fromStdString(n);
    m_cycleWarn->setText(tr("依赖环：%1 —— 环上的库没有加载顺序可言，请拆掉其中一条依赖。")
                             .arg(path.join(QStringLiteral(" → "))));
    m_cycleWarn->show();
}

// 按当前选中的库行重建内容树：库根 → POU / 数据类型 / 全局变量表
void LibraryManagerDialog::rebuildTree()
{
    m_tree->blockSignals(true);
    m_tree->clear();
    const ladderapp::LibraryRef* ref = selectedRef();
    QTreeWidgetItem* select = nullptr;
    if (ref != nullptr) {
        QString title = QString::fromStdString(ref->name);
        if (!ref->version.empty()) title += QStringLiteral(", ") + QString::fromStdString(ref->version);
        if (!ref->vendor.empty()) title += QStringLiteral(" (") + QString::fromStdString(ref->vendor) + QStringLiteral(")");
        auto* rootIt = new QTreeWidgetItem(m_tree, {title});
        rootIt->setIcon(0, AppIcons::Get(QStringLiteral("library")));
        rootIt->setData(0, RoleKind, QLatin1String(kKindLibrary));
        rootIt->setData(0, RoleName, QString::fromStdString(ref->name));

        for (const auto& pn : ref->pous) {
            const ladderapp::PouDoc* p = m_doc.FindPou(pn);
            const bool isFb = p != nullptr && p->kind == ladderapp::PouKind::FunctionBlock;
            auto* it = new QTreeWidgetItem(rootIt, {QString::fromStdString(pn)});
            it->setIcon(0, AppIcons::Get(QLatin1String(isFb ? "pou_fb" : "pou_fun")));
            it->setData(0, RoleKind, QLatin1String(kKindPou));
            it->setData(0, RoleName, QString::fromStdString(pn));
            QString tip = isFb ? tr("FUNCTION_BLOCK") : tr("FUNCTION");
            if (p != nullptr && p->language == ladderapp::PouLanguage::Ir)
                tip += tr(" · IR 级（无源码，不可调试）");
            it->setToolTip(0, tip);
        }
        if (!ref->types.empty()) {
            auto* typesRoot = new QTreeWidgetItem(rootIt, {tr("数据类型")});
            typesRoot->setIcon(0, AppIcons::Get(QStringLiteral("types")));
            // 分组节点不可选中（setDisabled 会连子树一起禁掉，枚举/结构体就点不开了）
            typesRoot->setFlags(typesRoot->flags() & ~Qt::ItemIsSelectable);
            for (const auto& tn : ref->types) {
                auto* it = new QTreeWidgetItem(typesRoot, {QString::fromStdString(tn)});
                it->setIcon(0, AppIcons::Get(QStringLiteral("types")));
                it->setData(0, RoleKind, QLatin1String(kKindType));
                it->setData(0, RoleName, QString::fromStdString(tn));
            }
            typesRoot->setExpanded(true);
        }
        if (!ref->globals.empty()) {
            auto* g = new QTreeWidgetItem(rootIt, {tr("全局变量表")});
            g->setIcon(0, AppIcons::Get(QStringLiteral("globals")));
            g->setData(0, RoleKind, QLatin1String(kKindGvl));
            g->setData(0, RoleName, QString::fromStdString(ref->name));
        }
        if (!ref->params.empty()) {
            auto* pNode = new QTreeWidgetItem(
                rootIt, {tr("参数列表 (%1)").arg(int(ref->params.size()))});
            pNode->setIcon(0, AppIcons::Get(QStringLiteral("globals")));
            pNode->setData(0, RoleKind, QLatin1String(kKindParams));
            pNode->setData(0, RoleName, QString::fromStdString(ref->name));
        }
        if (!ref->dependencies.empty()) {
            auto* depRoot = new QTreeWidgetItem(rootIt, {tr("依赖（含传递闭包）")});
            depRoot->setIcon(0, AppIcons::Get(QStringLiteral("library")));
            depRoot->setFlags(depRoot->flags() & ~Qt::ItemIsSelectable);
            depRoot->setToolTip(0, tr("库文件里声明的直接依赖及已装载库的传递依赖闭包"
                                      "（导入时校验：缺失或版本不满足都会整笔拒绝）。"));
            std::function<void(QTreeWidgetItem*, const ladderapp::LibraryRef*,
                               QSet<QString>&, int)> appendDeps;
            appendDeps = [&](QTreeWidgetItem* parent, const ladderapp::LibraryRef* cur,
                             QSet<QString>& path, int depth) {
                if (cur == nullptr || depth > 8) return;
                for (const auto& d : cur->dependencies) {
                    QString text = QString::fromStdString(d.name);
                    if (!d.constraint.empty())
                        text += QStringLiteral(" (") + QString::fromStdString(d.constraint) +
                                QStringLiteral(")");
                    const QString key = QString::fromStdString(d.name).toLower();
                    const ladderapp::LibraryRef* got = ladderapp::FindLibrary(m_doc, d.name);
                    QString state;
                    bool ok = false;
                    if (path.contains(key)) {
                        state = tr("循环依赖");
                    } else if (got == nullptr) {
                        state = tr("缺少");
                    } else {
                        std::string why;
                        ok = ladderapp::IsConstraintSatisfied(d.constraint, got->version, why);
                        state = ok ? tr("已装载 %1").arg(QString::fromStdString(got->version))
                                   : tr("版本不满足（已装载 %1）")
                                         .arg(QString::fromStdString(got->version));
                    }
                    if (depth > 0) state += tr(" [间接]");
                    auto* it = new QTreeWidgetItem(parent, {text + QStringLiteral(" — ") + state});
                    it->setIcon(0, AppIcons::Get(QStringLiteral("library")));
                    it->setFlags(it->flags() & ~Qt::ItemIsSelectable);
                    it->setData(0, RoleKind, QLatin1String(kKindLibrary));
                    it->setData(0, RoleName, QString::fromStdString(d.name));
                    if (!ok) {
                        it->setForeground(0, QColor(QStringLiteral("#d9534f")));
                    }
                    if (got != nullptr && !path.contains(key) && !got->dependencies.empty()) {
                        path.insert(key);
                        appendDeps(it, got, path, depth + 1);
                        path.remove(key);
                        it->setExpanded(true);
                    }
                }
            };
            QSet<QString> visited;
            visited.insert(QString::fromStdString(ref->name).toLower());
            appendDeps(depRoot, ref, visited, 0);
            depRoot->setExpanded(true);
        }
        rootIt->setExpanded(true);
        select = rootIt;
    }
    m_tree->blockSignals(false);
    if (select != nullptr)
        m_tree->setCurrentItem(select);
    else
        showDetail(nullptr);
}

void LibraryManagerDialog::clearDetail()
{
    // 直接 delete 而非 deleteLater：详情在 currentItemChanged（同步槽）里重建，
    // 没有事件循环来派发 DeferredDelete，旧控件会带着上一条目内容赖在屏幕上
    while (QLayoutItem* it = m_detailLay->takeAt(0)) {
        if (auto* w = it->widget()) delete w;
        delete it;
    }
}

// 详情：图形（调用盒）→ 输入/输出表 → 文档，合一滚动面板
void LibraryManagerDialog::showDetail(QTreeWidgetItem* cur)
{
    clearDetail();
    if (cur == nullptr) {
        auto* hint = new QLabel(
            tr("请先在上方表格中选择一个库，再在左侧树上选择要查看的条目。"), m_detailHost);
        hint->setWordWrap(true);
        hint->setEnabled(false);
        m_detailLay->addWidget(hint, 1, Qt::AlignTop | Qt::AlignHCenter);
        return;
    }
    const QString kind = cur->data(0, RoleKind).toString();
    const QString name = cur->data(0, RoleName).toString();

    if (kind == QLatin1String(kKindLibrary)) {
        const ladderapp::LibraryRef* ref = ladderapp::FindLibrary(m_doc, name.toStdString());
        if (ref == nullptr) return;
        m_detailLay->addWidget(MakeStrip(tr("LIBRARY %1").arg(name), m_detailHost));
        QString info;
        if (!ref->version.empty()) info += tr("版本：%1\n").arg(QString::fromStdString(ref->version));
        if (!ref->vendor.empty()) info += tr("厂商：%1\n").arg(QString::fromStdString(ref->vendor));
        if (!ref->file.empty()) info += tr("来源：%1\n").arg(QString::fromStdString(ref->file));
        // 级别（与清单表同一判据：按库里 POU 的实际语言）
        int irCount = 0, known = 0;
        for (const auto& pn : ref->pous) {
            const ladderapp::PouDoc* p = m_doc.FindPou(pn);
            if (p == nullptr) continue;
            ++known;
            if (p->language == ladderapp::PouLanguage::Ir) ++irCount;
        }
        if (known > 0)
            info += tr("级别：%1\n")
                        .arg(irCount == 0 ? tr("源码级（可查看、可调试）")
                             : irCount == known ? tr("IR 级（无源码，不可调试）")
                                                : tr("混合"));
        info += tr("对象：功能块/函数 %1 个，类型 %2 个，全局变量 %3 个")
                    .arg(int(ref->pous.size()))
                    .arg(int(ref->types.size()))
                    .arg(int(ref->globals.size()));
        if (!ref->params.empty())
            info += tr("，库参数 %1 个").arg(int(ref->params.size()));
        auto* lbl = new QLabel(info, m_detailHost);
        lbl->setWordWrap(true);
        lbl->setTextInteractionFlags(Qt::TextSelectableByMouse);
        m_detailLay->addWidget(lbl);
        m_detailLay->addWidget(MakeCaption(tr("文档"), m_detailHost));
        auto* doc = new QLabel(tr("（库级说明在导出时的「说明」字段里填写；"
                                  "选中具体条目可查看其接口图形与注释。）"), m_detailHost);
        doc->setWordWrap(true);
        doc->setEnabled(false);
        m_detailLay->addWidget(doc);
        m_detailLay->addStretch(1);
        return;
    }

    if (kind == QLatin1String(kKindPou)) {
        const ladderapp::PouDoc* p = m_doc.FindPou(name.toStdString());
        if (p == nullptr) return;
        const bool isFb = p->kind == ladderapp::PouKind::FunctionBlock;
        // 返回值类型：源码级 FUNCTION 从源码头解析；IR 级没有源码，按非 ST 族
        // 的接口约定取"与 POU 同名"的声明。
        QString retType;
        if (!isFb) {
            if (p->language == ladderapp::PouLanguage::Ir) {
                for (const auto& v : p->vars)
                    if (QString::fromStdString(v.name).compare(name, Qt::CaseInsensitive) == 0) {
                        retType = QString::fromStdString(v.type);
                        break;
                    }
            } else {
                retType = StFunctionReturnType(p->text);
            }
        }

        m_detailLay->addWidget(MakeStrip(
            isFb ? tr("FUNCTION_BLOCK %1").arg(name)
                 : (retType.isEmpty() ? tr("FUNCTION %1").arg(name)
                                      : tr("FUNCTION %1 : %2").arg(name, retType)),
            m_detailHost));

        // ---- 图形：调用盒 ----
        const std::vector<ladderapp::VarDecl> vars = PouInterfaceVars(*p);
        auto* box = new PouInterfaceBox(m_detailHost);
        box->SetTitle(name);
        for (const auto& v : vars) {
            const QString cls = QString::fromStdString(ladderapp::StClassKeyword(v.cls));
            const QString vn = QString::fromStdString(v.name);
            const QString vt = QString::fromStdString(v.type);
            if (cls == QLatin1String("VAR_INPUT"))
                box->AddLeft(vn, vt);
            else if (cls == QLatin1String("VAR_OUTPUT"))
                box->AddRight(vn, vt);
            else if (cls == QLatin1String("VAR_IN_OUT")) {
                box->AddLeft(vn, vt, true);
                box->AddRight(vn, vt, true);
            } else if (!isFb && cls == QLatin1String("VAR")) {
                box->AddLeft(vn, vt);   // FUNCTION 的形参域 = VAR 声明
            }
        }
        if (!isFb && !retType.isEmpty()) box->AddRight(name, retType);
        m_detailLay->addWidget(box, 0, Qt::AlignLeft | Qt::AlignTop);

        // ---- 输入／输出表 ----
        m_detailLay->addWidget(MakeCaption(tr("输入／输出"), m_detailHost));
        auto* t = MakeIfaceTable(m_detailHost);
        if (!isFb && !retType.isEmpty())
            AddIfaceRow(t, name, retType, tr("返回值"), QString(), QString(), QString());
        for (const auto& v : vars) {
            AddIfaceRow(t, QString::fromStdString(v.name),
                        QString::fromStdString(v.type),
                        QString::fromStdString(ladderapp::StClassKeyword(v.cls)),
                        QString::fromStdString(v.address),
                        InitTextOf(v),
                        QString::fromStdString(v.comment));
        }
        FinishIfaceTable(t);
        m_detailLay->addWidget(t);

        // IR 级：点名"无源码"这件事，别让用户在文档区找不存在的实现说明
        if (p->language == ladderapp::PouLanguage::Ir) {
            auto* irNote = new QLabel(
                tr("IR 级库 POU：仅含编译产物，无源码 —— 不可编辑、不可调试；"
                   "接口与注释随库保留，可被工程 POU 正常调用。"), m_detailHost);
            irNote->setWordWrap(true);
            m_detailLay->addWidget(irNote);
        }

        // ---- 文档 ----
        m_detailLay->addWidget(MakeCaption(tr("文档"), m_detailHost));
        QString doc;
        if (p->language == ladderapp::PouLanguage::St ||
            p->language == ladderapp::PouLanguage::Il)
            doc = LeadingCommentToDoc(QString::fromStdString(p->text));
        auto* docLbl = new QLabel(doc.isEmpty()
                                      ? tr("（该 POU 没有头部注释；各变量的注释见上表。）")
                                      : doc,
                                  m_detailHost);
        docLbl->setWordWrap(true);
        docLbl->setTextInteractionFlags(Qt::TextSelectableByMouse);
        if (doc.isEmpty()) docLbl->setEnabled(false);
        m_detailLay->addWidget(docLbl);
        m_detailLay->addStretch(1);
        return;
    }

    if (kind == QLatin1String(kKindType)) {
        const std::string one = ladderapp::SelectTypeBlocks(m_doc.stTypes,
                                                            {name.toStdString()});
        ladderapp::StTypeTable tt;
        ladderapp::StEngine::ParseTypes(one, tt, nullptr);
        const auto sameName = [&](const std::string& k) {
            return QString::fromStdString(k).compare(name, Qt::CaseInsensitive) == 0;
        };

        QString head = tr("TYPE %1").arg(name);
        QString kindName;
        std::vector<ladderapp::StStructMember> members;
        std::vector<std::pair<QString, long long>> enumValues;
        QString aliasText;
        for (const auto& [k, v] : tt.structs)
            if (sameName(k)) { kindName = QStringLiteral("STRUCT"); members = v; break; }
        for (const auto& [k, v] : tt.enums)
            if (sameName(k)) {
                kindName = QStringLiteral("ENUM");
                for (const auto& [vn, val] : v) enumValues.emplace_back(QString::fromStdString(vn), val);
                break;
            }
        for (const auto& [k, v] : tt.aliases)
            if (sameName(k)) { kindName = QStringLiteral("TYPE"); aliasText = AliasTypeText(v); break; }
        if (!kindName.isEmpty()) head = tr("%1 %2").arg(kindName, name);
        m_detailLay->addWidget(MakeStrip(head, m_detailHost));

        m_detailLay->addWidget(MakeCaption(tr("输入／输出"), m_detailHost));
        auto* t = MakeIfaceTable(m_detailHost);
        const QHash<QString, QString> comments = BlockMemberComments(one);
        if (kindName == QLatin1String("ENUM")) {
            for (const auto& [vn, val] : enumValues) {
                AddIfaceRow(t, vn, QString(), QString(), QString(), QString::number(val),
                            comments.value(vn.toUpper()));
                t->item(t->rowCount() - 1, 4)->setToolTip(
                    QStringLiteral("16#") + QString::number(val, 16).toUpper());
            }
        } else if (kindName == QLatin1String("STRUCT")) {
            for (const auto& m : members) {
                AddIfaceRow(t, QString::fromStdString(m.name), MemberTypeText(m),
                            QString(), QString(), QString(),
                            comments.value(QString::fromStdString(m.name).toUpper()));
            }
        } else if (kindName == QLatin1String("TYPE")) {
            AddIfaceRow(t, name, aliasText, QString(), QString(), QString(),
                        comments.value(name.toUpper()));
        }
        if (t->rowCount() == 0) {
            // 解析不出成员（依赖其他类型/写法超出词法兜底）：退回声明原文
            auto* code = new QLabel(QString::fromStdString(one), m_detailHost);
            code->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
            code->setTextInteractionFlags(Qt::TextSelectableByMouse);
            m_detailLay->addWidget(code);
        } else {
            FinishIfaceTable(t);
            m_detailLay->addWidget(t);
        }

        m_detailLay->addWidget(MakeCaption(tr("文档"), m_detailHost));
        const QString doc = LeadingTypeComment(one);
        auto* docLbl = new QLabel(doc.isEmpty()
                                      ? tr("（该类型声明没有头部注释。）")
                                      : doc,
                                  m_detailHost);
        docLbl->setWordWrap(true);
        docLbl->setTextInteractionFlags(Qt::TextSelectableByMouse);
        if (doc.isEmpty()) docLbl->setEnabled(false);
        m_detailLay->addWidget(docLbl);
        m_detailLay->addStretch(1);
        return;
    }

    if (kind == QLatin1String(kKindGvl)) {
        const ladderapp::LibraryRef* ref = ladderapp::FindLibrary(m_doc, name.toStdString());
        if (ref == nullptr) return;
        m_detailLay->addWidget(MakeStrip(tr("VAR_GLOBAL %1").arg(name), m_detailHost));
        m_detailLay->addWidget(MakeCaption(tr("输入／输出"), m_detailHost));
        auto* t = MakeIfaceTable(m_detailHost);
        for (const auto& gn : ref->globals) {
            for (const auto& g : m_doc.globals) {
                if (g.name != gn) continue;
                AddIfaceRow(t, QString::fromStdString(g.name),
                            QString::fromStdString(g.type),
                            QStringLiteral("VAR_GLOBAL"),
                            QString::fromStdString(g.address),
                            InitTextOf(g),
                            QString::fromStdString(g.comment));
                break;
            }
        }
        FinishIfaceTable(t);
        m_detailLay->addWidget(t);
        m_detailLay->addStretch(1);
        return;
    }

    if (kind == QLatin1String(kKindParams)) {
        const ladderapp::LibraryRef* ref = ladderapp::FindLibrary(m_doc, name.toStdString());
        if (ref == nullptr) return;
        m_detailLay->addWidget(MakeStrip(tr("PARAMETER LIST %1").arg(name), m_detailHost));
        m_detailLay->addWidget(MakeCaption(tr("可配置库参数"), m_detailHost));
        auto* t = new QTableWidget(int(ref->params.size()), 6, m_detailHost);
        t->setHorizontalHeaderLabels({
            tr("参数名"), tr("类型"), tr("默认值"), tr("当前值"), tr("状态"), tr("说明")
        });
        t->verticalHeader()->setVisible(false);
        t->setEditTriggers(QAbstractItemView::NoEditTriggers);
        t->setSelectionBehavior(QAbstractItemView::SelectRows);
        t->setAlternatingRowColors(true);
        t->horizontalHeader()->setStretchLastSection(true);
        for (int r = 0; r < int(ref->params.size()); ++r) {
            const ladderapp::LibraryParam& p = ref->params[size_t(r)];
            const bool overridden = p.value != p.defaultValue;
            auto setCell = [&](int col, const QString& text) {
                auto* it = new QTableWidgetItem(text);
                if (overridden) {
                    QFont f = it->font();
                    f.setBold(true);
                    it->setFont(f);
                }
                t->setItem(r, col, it);
            };
            setCell(0, QString::fromStdString(p.name));
            setCell(1, QString::fromStdString(p.type));
            setCell(2, QString::number(p.defaultValue));
            setCell(3, QString::number(p.value));
            setCell(4, overridden ? tr("已覆写") : tr("默认"));
            setCell(5, QString::fromStdString(p.description));
        }
        t->resizeColumnsToContents();
        m_detailLay->addWidget(t);
        auto* editBtn = new QPushButton(tr("编辑库参数…"), m_detailHost);
        connect(editBtn, &QPushButton::clicked, this, &LibraryManagerDialog::editLibraryParams);
        m_detailLay->addWidget(editBtn, 0, Qt::AlignLeft);
        m_detailLay->addStretch(1);
        return;
    }
}

void LibraryManagerDialog::addLibrary()
{
    const QString file = QFileDialog::getOpenFileName(
        this, tr("选择库文件"), QString(), tr("LadderApp 库 (*.ldlib)"));
    if (file.isEmpty()) return;

    ladderapp::LibraryDoc lib;
    std::string err;
    if (!ladderapp::LibraryDoc::LoadFromFile(file.toStdString(), lib, err)) {
        QMessageBox::warning(this, tr("添加库"), QString::fromStdString(err));
        return;
    }
    importLoadedLibrary(lib, file, tr("添加库"));
}

void LibraryManagerDialog::addFromRepository()
{
    std::vector<std::string> errors;
    const std::vector<ladderapp::LibraryRepoEntry> entries =
        ladderapp::ListLibraryRepository(&errors);
    if (entries.empty()) {
        QMessageBox::information(
            this, tr("从存储库添加"),
            errors.empty()
                ? tr("库存储库里还没有库。先用「安装到存储库…」把 .ldlib 装进去。\n\n目录：%1")
                      .arg(QString::fromStdString(ladderapp::LibraryRepositoryDir()))
                : tr("库存储库里没有可用的库（%1 个文件读不出来）。\n\n目录：%2")
                      .arg(int(errors.size()))
                      .arg(QString::fromStdString(ladderapp::LibraryRepositoryDir())));
        return;
    }
    QStringList labels;
    for (const auto& e : entries) labels << RepoEntryLabel(e);
    bool ok = false;
    const QString picked = QInputDialog::getItem(this, tr("从存储库添加"), tr("选择库："),
                                                 labels, 0, false, &ok);
    if (!ok || picked.isEmpty()) return;
    const int index = labels.indexOf(picked);
    if (index < 0) return;
    const ladderapp::LibraryRepoEntry& e = entries[std::size_t(index)];

    ladderapp::LibraryDoc lib;
    std::string err;
    if (!ladderapp::LibraryDoc::LoadFromFile(e.path, lib, err)) {
        QMessageBox::warning(this, tr("从存储库添加"), QString::fromStdString(err));
        return;
    }
    importLoadedLibrary(lib, QString::fromStdString(e.path), tr("从存储库添加"));
}

QString LibraryManagerDialog::RepoEntryLabel(const ladderapp::LibraryRepoEntry& e)
{
    QString label = QString::fromStdString(e.name);
    label += e.version.empty() ? tr("（未写版本）")
                               : QStringLiteral("  ") + QString::fromStdString(e.version);
    if (!e.vendor.empty())
        label += QStringLiteral("  ·  ") + QString::fromStdString(e.vendor);
    if (!e.description.empty()) {
        QString d = QString::fromStdString(e.description);
        d.replace(QLatin1Char('\n'), QLatin1Char(' '));
        if (d.size() > 60) d = d.left(57) + QStringLiteral("…");
        label += QStringLiteral("  —  ") + d;
    }
    return label;
}

void LibraryManagerDialog::uninstallFromRepository()
{
    std::vector<std::string> errors;
    const std::vector<ladderapp::LibraryRepoEntry> entries =
        ladderapp::ListLibraryRepository(&errors);
    if (entries.empty()) {
        QMessageBox::information(
            this, tr("从存储库卸载"),
            errors.empty() ? tr("库存储库里还没有库。")
                           : tr("库存储库里没有可用的库（%1 个文件读不出来）。")
                                 .arg(int(errors.size())));
        return;
    }
    QStringList labels;
    for (const auto& e : entries) labels << RepoEntryLabel(e);
    bool ok = false;
    const QString picked = QInputDialog::getItem(this, tr("从存储库卸载"),
                                                 tr("选择要卸载的库："), labels, 0, false,
                                                 &ok);
    if (!ok || picked.isEmpty()) return;
    const int index = labels.indexOf(picked);
    if (index < 0) return;
    const ladderapp::LibraryRepoEntry& e = entries[std::size_t(index)];
    const QString version =
        e.version.empty() ? tr("（未写版本）") : QString::fromStdString(e.version);
    if (QMessageBox::question(
            this, tr("从存储库卸载"),
            tr("从库存储库删除「%1 %2」？\n\n只影响本机存储库；已经导入工程的库不受影响。")
                .arg(QString::fromStdString(e.name), version)) != QMessageBox::Yes)
        return;
    std::string err;
    if (!ladderapp::UninstallLibraryFromRepository(e.name, e.version, err)) {
        QMessageBox::warning(this, tr("从存储库卸载"), QString::fromStdString(err));
        return;
    }
    QMessageBox::information(this, tr("从存储库卸载"),
                             tr("已卸载「%1 %2」。")
                                 .arg(QString::fromStdString(e.name), version));
}

void LibraryManagerDialog::installToRepository()
{
    const QString file = QFileDialog::getOpenFileName(
        this, tr("选择要安装的库文件"), QString(), tr("LadderApp 库 (*.ldlib)"));
    if (file.isEmpty()) return;
    std::string err;
    if (!ladderapp::InstallLibraryToRepository(file.toStdString(), err)) {
        QMessageBox::warning(this, tr("安装到存储库"), QString::fromStdString(err));
        return;
    }
    QMessageBox::information(
        this, tr("安装到存储库"),
        tr("已安装到库存储库。\n\n目录：%1\n\n工程要使用它，点「从存储库添加…」。")
            .arg(QString::fromStdString(ladderapp::LibraryRepositoryDir())));
}

bool LibraryManagerDialog::importLoadedLibrary(const ladderapp::LibraryDoc& lib,
                                               const QString& file, const QString& title)
{
    if (lib.pous.empty() && lib.stTypes.empty() && lib.globals.empty() && lib.params.empty()) {
        QMessageBox::warning(this, title,
                             tr("库「%1」里没有功能块/函数、类型、全局变量或库参数。")
                                 .arg(QString::fromStdString(lib.name)));
        return false;
    }
    if (!ConfirmImport(lib, file, this)) return false;

    // 版本约束：默认"任意"。填了就必须被当前版本满足 —— 记一条当下就不成立的
    // 约束，等于台账一落盘就是假账（列表上写着 >=2.0，装的却是 1.2）。
    bool ok = false;
    const QString asked = QInputDialog::getText(
        this, title,
        tr("库「%1」的版本是 %2。\n\n版本约束（* = 任意，也可写 >=1.2.0.0 / <=2.0 / =1.2.0.0）：")
            .arg(QString::fromStdString(lib.name),
                 lib.version.empty() ? tr("（未写）") : QString::fromStdString(lib.version)),
        QLineEdit::Normal, QStringLiteral("*"), &ok);
    if (!ok) return false;
    const QString trimmed = asked.trimmed();
    const std::string constraint =
        (trimmed.isEmpty() || trimmed == QLatin1String("*")) ? std::string()
                                                             : trimmed.toStdString();
    {
        std::string why;
        if (!ladderapp::IsConstraintSatisfied(constraint, lib.version, why)) {
            QMessageBox::warning(this, title,
                                 tr("约束不成立，库未导入：%1").arg(QString::fromStdString(why)));
            return false;
        }
    }

    ladderapp::LibraryImportResult rep;
    std::string err;
    if (!ladderapp::ImportLibrary(lib, file.toStdString(), m_doc, rep, err, constraint)) {
        QMessageBox::warning(this, title, QString::fromStdString(err));
        return false;
    }
    const QString gv = rep.globals.empty()
                           ? QString()
                           : tr("、%1 个全局变量").arg(int(rep.globals.size()));
    QMessageBox::information(
        this, title,
        tr("已导入库「%1」：%2 个功能块/函数、%3 个类型%4。")
            .arg(QString::fromStdString(lib.name))
            .arg(int(rep.pous.size()))
            .arg(int(rep.types.size()))
            .arg(gv));
    notifyChanged();
    return true;
}

void LibraryManagerDialog::removeLibrary()
{
    const QString name = selectedName();
    if (name.isEmpty()) {
        QMessageBox::information(this, tr("删除库"), tr("请先在表中选择一个库。"));
        return;
    }
    const ladderapp::LibraryRef* ref = ladderapp::FindLibrary(
        m_doc, name.toStdString());
    if (ref == nullptr) return;
    const QString gv = ref->globals.empty()
                           ? QString()
                           : tr("、%1 个全局变量").arg(int(ref->globals.size()));
    const auto ret = QMessageBox::question(
        this, tr("删除库"),
        tr("将从工程移除库「%1」及其带入的 %2 个 POU、%3 个类型%4。\n"
           "工程自有代码不受影响。确定？")
            .arg(name)
            .arg(int(ref->pous.size()))
            .arg(int(ref->types.size()))
            .arg(gv),
        QMessageBox::Ok | QMessageBox::Cancel);
    if (ret != QMessageBox::Ok) return;
    ladderapp::RemoveLibrary(m_doc, name.toStdString());
    notifyChanged();
}

void LibraryManagerDialog::updateLibrary()
{
    const QString name = selectedName();
    if (name.isEmpty()) {
        QMessageBox::information(this, tr("更新库"), tr("请先在表中选择一个库。"));
        return;
    }
    const ladderapp::LibraryRef* ref = ladderapp::FindLibrary(m_doc, name.toStdString());
    if (ref == nullptr) return;

    QString file = QString::fromStdString(ref->file);
    if (!QFileInfo::exists(file)) {
        file = QFileDialog::getOpenFileName(
            this, tr("选择新版库文件"), QString(), tr("LadderApp 库 (*.ldlib)"));
        if (file.isEmpty()) return;
    }
    ladderapp::LibraryDoc lib;
    std::string err;
    if (!ladderapp::LibraryDoc::LoadFromFile(file.toStdString(), lib, err)) {
        QMessageBox::warning(this, tr("更新库"), QString::fromStdString(err));
        return;
    }
    // 更新 = 删旧 + 导新，但对外必须是一笔（实现在 UpdateLibrary：副本上做，
    // 成功才写回）。否则"新版本不满足约束"这类拒绝会把工程里的旧库一起带走，
    // 用户看到的只是一句"更新被拒绝"。
    ladderapp::LibraryImportResult rep;
    if (!ladderapp::UpdateLibrary(m_doc, name.toStdString(), lib, file.toStdString(), rep, err)) {
        QMessageBox::warning(
            this, tr("更新库"),
            tr("更新被拒绝：%1\n\n工程里的旧库没有改动。").arg(QString::fromStdString(err)));
        return;
    }
    QMessageBox::information(this, tr("更新库"),
                             tr("库「%1」已更新到版本 %2。")
                                 .arg(QString::fromStdString(lib.name))
                                 .arg(QString::fromStdString(lib.version)));
    notifyChanged();
}

void LibraryManagerDialog::editLibraryParams()
{
    const QString name = selectedName();
    if (name.isEmpty()) {
        QMessageBox::information(this, tr("库参数"), tr("请先在表中选择一个库。"));
        return;
    }
    const ladderapp::LibraryRef* ref = ladderapp::FindLibrary(m_doc, name.toStdString());
    if (ref == nullptr) return;
    if (ref->params.empty()) {
        QMessageBox::information(
            this, tr("库参数"),
            tr("库「%1」未声明可配置参数（Parameter List）。").arg(name));
        return;
    }

    MDialog dlg(this);
    dlg.setWindowTitle(tr("库参数 — %1").arg(name));
    dlg.setModal(true);
    dlg.resize(640, 360);

    auto* root = new QVBoxLayout(&dlg);
    auto* hint = new QLabel(
        tr("修改当前值后点击确定，工程内对应库全局参数的初始值将同步更新；"
           "后续更新库时已修改的参数覆写会自动保留。"), &dlg);
    hint->setWordWrap(true);
    root->addWidget(hint);

    auto* table = new QTableWidget(int(ref->params.size()), 5, &dlg);
    table->setHorizontalHeaderLabels({
        tr("参数名"), tr("类型"), tr("默认值"), tr("当前值"), tr("说明")
    });
    table->verticalHeader()->setVisible(false);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setAlternatingRowColors(true);
    table->horizontalHeader()->setStretchLastSection(true);

    for (int r = 0; r < int(ref->params.size()); ++r) {
        const ladderapp::LibraryParam& p = ref->params[size_t(r)];
        auto mkRo = [&](int col, const QString& text) {
            auto* it = new QTableWidgetItem(text);
            it->setFlags(it->flags() & ~Qt::ItemIsEditable);
            table->setItem(r, col, it);
        };
        mkRo(0, QString::fromStdString(p.name));
        mkRo(1, QString::fromStdString(p.type));
        mkRo(2, QString::number(p.defaultValue));
        auto* valIt = new QTableWidgetItem(QString::number(p.value));
        table->setItem(r, 3, valIt);
        mkRo(4, QString::fromStdString(p.description));
    }
    table->resizeColumnsToContents();
    root->addWidget(table, 1);

    auto* foot = new QHBoxLayout;
    auto* resetBtn = new QPushButton(tr("恢复默认"), &dlg);
    foot->addWidget(resetBtn);
    foot->addStretch(1);
    auto* box = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    foot->addWidget(box);
    root->addLayout(foot);

    connect(resetBtn, &QPushButton::clicked, &dlg, [table, ref]() {
        for (int r = 0; r < int(ref->params.size()); ++r) {
            if (auto* it = table->item(r, 3))
                it->setText(QString::number(ref->params[size_t(r)].defaultValue));
        }
    });

    std::vector<ladderapp::LibraryParam> edited = ref->params;
    connect(box, &QDialogButtonBox::accepted, &dlg, [&]() {
        for (int r = 0; r < int(edited.size()); ++r) {
            const QString txt = table->item(r, 3) ? table->item(r, 3)->text().trimmed() : QString();
            bool ok = false;
            const long long v = txt.toLongLong(&ok);
            if (!ok) {
                QMessageBox::warning(
                    &dlg, tr("库参数"),
                    tr("参数「%1」的当前值「%2」不是有效整数。")
                        .arg(QString::fromStdString(edited[size_t(r)].name), txt));
                return;
            }
            edited[size_t(r)].value = v;
        }
        dlg.accept();
    });
    connect(box, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);

    if (MDialog::Exec(&dlg) != QDialog::Accepted) return;

    std::string err;
    if (!ladderapp::ApplyLibraryParams(m_doc, ref->name, edited, err)) {
        QMessageBox::warning(this, tr("库参数"), QString::fromStdString(err));
        return;
    }
    notifyChanged();
}

void LibraryManagerDialog::createLibrary()
{
    LibraryExportDialog dlg(m_doc, m_irCompiler, this);
    if (MDialog::Exec(&dlg) != QDialog::Accepted) return;
    const ladderapp::LibraryDoc lib = dlg.Result();

    QString file = QFileDialog::getSaveFileName(
        this, tr("保存库文件"), QString::fromStdString(lib.name) + QStringLiteral(".ldlib"),
        tr("LadderApp 库 (*.ldlib)"));
    if (file.isEmpty()) return;
    if (!file.endsWith(QLatin1String(".ldlib"), Qt::CaseInsensitive))
        file += QStringLiteral(".ldlib");

    std::string err;
    if (!lib.SaveToFile(file.toStdString(), err)) {
        QMessageBox::warning(this, tr("创建库"), QString::fromStdString(err));
        return;
    }
    QMessageBox::information(
        this, tr("创建库"),
        tr("库已保存到 %1。\n要在本工程使用，请点「添加库…」选择它。").arg(file));
}

//-----------------------------------------------------------------------------
// 导出对话框
//-----------------------------------------------------------------------------
LibraryExportDialog::LibraryExportDialog(const ladderapp::ProjectDoc& doc,
                                         IrBodyCompiler compileIr, QWidget* parent)
    : MDialog(parent), m_compileIr(std::move(compileIr)), m_doc(doc)
{
    setWindowTitle(tr("创建库"));
    setModal(true);

    auto* root = new QVBoxLayout(this);
    auto* form = new QFormLayout;
    m_name = new QLineEdit(this);
    form->addRow(tr("库名"), m_name);
    m_version = new QLineEdit(this);
    m_version->setText(QStringLiteral("1.0.0"));
    form->addRow(tr("版本"), m_version);
    m_vendor = new QLineEdit(this);
    form->addRow(tr("供应商"), m_vendor);
    m_desc = new QLineEdit(this);
    form->addRow(tr("说明"), m_desc);
    // IR 级库：勾选后选中的 POU 全部编译成 IR 再入库（无源码，导入后不可查看、
    // 不可调试）。没有注入编译回调（理论上只有测试宿主）时不可勾。
    m_irLevel = new QCheckBox(
        tr("IR 级库（仅编译产物，无源码 —— 导入后不可查看、不可调试）"), this);
    m_irLevel->setEnabled(static_cast<bool>(m_compileIr));
    m_irLevel->setToolTip(
        tr("勾选后：POU 的实现体以编译后的 IR 形式随库分发，\n"
           "接口（变量表/注释）仍然保留，可被调用、可监视变量。"));
    form->addRow(QString(), m_irLevel);
    root->addLayout(form);

    auto* lists = new QHBoxLayout;
    auto* pouLay = new QVBoxLayout;
    pouLay->addWidget(new QLabel(tr("功能块 / 函数"), this));
    m_pous = new QListWidget(this);
    pouLay->addWidget(m_pous, 1);
    auto* typeLay = new QVBoxLayout;
    typeLay->addWidget(new QLabel(tr("数据类型（TYPE 声明）"), this));
    m_types = new QListWidget(this);
    typeLay->addWidget(m_types, 1);
    auto* gvlLay = new QVBoxLayout;
    gvlLay->addWidget(new QLabel(tr("全局变量（VAR_GLOBAL）"), this));
    m_globals = new QListWidget(this);
    gvlLay->addWidget(m_globals, 1);
    auto* paramLay = new QVBoxLayout;
    paramLay->addWidget(new QLabel(tr("库参数（Parameter List）"), this));
    m_params = new QListWidget(this);
    m_params->setObjectName(QStringLiteral("libExportParams"));
    m_params->setToolTip(tr("勾选后作为消费工程可覆写的库参数导出（默认勾选 CONSTANT 全局变量）。"));
    paramLay->addWidget(m_params, 1);
    lists->addLayout(pouLay, 1);
    lists->addLayout(typeLay, 1);
    lists->addLayout(gvlLay, 1);
    lists->addLayout(paramLay, 1);
    root->addLayout(lists, 1);

    auto* pathLay = new QHBoxLayout;
    m_path = new QLineEdit(this);
    pathLay->addWidget(new QLabel(tr("保存到"), this));
    pathLay->addWidget(m_path, 1);
    auto* browse = new QPushButton(tr("浏览…"), this);
    pathLay->addWidget(browse);
    root->addLayout(pathLay);

    auto* box = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    root->addWidget(box);

    // 候选清单：FB/FUNCTION POU + 已声明的 TYPE + 全局变量（默认全选）
    for (const auto& p : m_doc.pous) {
        if (p.kind != ladderapp::PouKind::FunctionBlock &&
            p.kind != ladderapp::PouKind::Function)
            continue;
        auto* it = new QListWidgetItem(
            QString::fromStdString(p.name) +
                (p.kind == ladderapp::PouKind::FunctionBlock
                     ? QStringLiteral("  (FUNCTION_BLOCK)")
                     : QStringLiteral("  (FUNCTION)")));
        it->setData(Qt::UserRole, QString::fromStdString(p.name));
        it->setCheckState(Qt::Checked);
        m_pous->addItem(it);
    }
    for (const auto& t : ladderapp::DeclaredTypeNames(m_doc.stTypes)) {
        auto* it = new QListWidgetItem(QString::fromStdString(t));
        it->setData(Qt::UserRole, QString::fromStdString(t));
        it->setCheckState(Qt::Checked);
        m_types->addItem(it);
    }
    for (const auto& g : m_doc.globals) {
        auto* it = new QListWidgetItem(QString::fromStdString(g.name) +
                                       QStringLiteral("  : ") +
                                       QString::fromStdString(g.type));
        it->setData(Qt::UserRole, QString::fromStdString(g.name));
        it->setCheckState(g.constant ? Qt::Unchecked : Qt::Checked);
        m_globals->addItem(it);

        auto* pit = new QListWidgetItem(QString::fromStdString(g.name) +
                                        QStringLiteral(" = ") + QString::number(g.init) +
                                        QStringLiteral("  (") + QString::fromStdString(g.type) +
                                        QStringLiteral(")"));
        pit->setData(Qt::UserRole, QString::fromStdString(g.name));
        pit->setCheckState(g.constant ? Qt::Checked : Qt::Unchecked);
        m_params->addItem(pit);
    }

    connect(browse, &QPushButton::clicked, this, &LibraryExportDialog::browseSavePath);
    connect(box, &QDialogButtonBox::accepted, this, [this] {
        // IR 级：先编译后收。编译失败（弹窗列出诊断）不接受关闭，让用户改完再试。
        if (m_irLevel->isChecked() && !buildIrBodies()) return;
        const ladderapp::LibraryDoc lib = Result();
        if (lib.name.empty()) {
            QMessageBox::warning(this, tr("创建库"), tr("请填写库名。"));
            return;
        }
        if (lib.pous.empty() && lib.stTypes.empty() && lib.globals.empty() && lib.params.empty()) {
            QMessageBox::warning(this, tr("创建库"),
                                 tr("请至少勾选一个 POU、类型、全局变量或库参数。"));
            return;
        }
        accept();
    });
    connect(box, &QDialogButtonBox::rejected, this, &QDialog::reject);
}

// IR 级导出：把勾选的 FB/FUNCTION 全部编译成 IR。产物进 m_irBodies 供 Result()
// 取用；任一 POU 编译失败都视为整体失败（库要么全源码要么全 IR，半途失败重试）。
bool LibraryExportDialog::buildIrBodies()
{
    m_irBodies.clear();
    if (!m_compileIr) return false;
    std::vector<std::string> names;
    for (int i = 0; i < m_pous->count(); ++i) {
        const QListWidgetItem* it = m_pous->item(i);
        if (it->checkState() != Qt::Checked) continue;
        names.push_back(it->data(Qt::UserRole).toString().toStdString());
    }
    if (names.empty()) return true;   // 一个 POU 都没选：交给 Result() 的空库检查
    std::vector<std::string> errs;
    if (m_compileIr(names, m_irBodies, errs)) return true;
    QString detail;
    for (const auto& e : errs) detail += QString::fromStdString(e) + QStringLiteral("\n");
    QMessageBox::warning(this, tr("创建 IR 级库"),
                         tr("以下 POU 编译失败，未能生成 IR：\n%1").arg(detail.trimmed()));
    m_irBodies.clear();
    return false;
}

void LibraryExportDialog::browseSavePath()
{
    const QString file = QFileDialog::getSaveFileName(
        this, tr("保存库文件"), m_path->text(), tr("LadderApp 库 (*.ldlib)"));
    if (!file.isEmpty()) m_path->setText(file);
}

ladderapp::LibraryDoc LibraryExportDialog::Result() const
{
    ladderapp::LibraryDoc lib;
    lib.name = m_name->text().trimmed().toStdString();
    lib.version = m_version->text().trimmed().toStdString();
    lib.vendor = m_vendor->text().trimmed().toStdString();
    lib.description = m_desc->text().trimmed().toStdString();

    auto collect = [](const QListWidget* list, std::vector<std::string>* names) {
        for (int i = 0; i < list->count(); ++i) {
            const QListWidgetItem* it = list->item(i);
            if (it->checkState() != Qt::Checked) continue;
            names->push_back(it->data(Qt::UserRole).toString().toStdString());
        }
    };
    std::vector<std::string> pous, types, globals, params;
    collect(m_pous, &pous);
    collect(m_types, &types);
    collect(m_globals, &globals);
    collect(m_params, &params);
    const bool irLevel = m_irLevel->isChecked();
    for (const auto& p : m_doc.pous) {
        if (std::find(pous.begin(), pous.end(), p.name) == pous.end()) continue;
        ladderapp::PouDoc out = p;
        if (irLevel) {
            // IR 级：接口落 vars。ST 的声明长在源码里（vars 平时为空），从声明段
            // 抽出来；其余语言的接口本来就在声明表里。接口保留 = 调用侧签名、
            // 库管理器详情、在线监视都照常工作，只是看不到实现。
            if (out.language == ladderapp::PouLanguage::St)
                out.vars = ladderapp::ParseStDecls(out.text).vars;
            // FUNCTION 的返回值写在头里（ParseStDecls 抽不到）：按编译结果补成
            // 与返回值变量同名的 VAR 声明 —— 非 ST 族的接口约定，运行时按
            // "与 POU 同名"扫描到它（retVar 恒为 POU 名，见 StCodegen）。
            const auto irIt = m_irBodies.find(out.name);
            if (irIt != m_irBodies.end()) {
                out.ir = irIt->second.ir;
                if (out.kind == ladderapp::PouKind::Function &&
                    !irIt->second.retVar.empty()) {
                    const bool hasRet = std::any_of(
                        out.vars.begin(), out.vars.end(),
                        [&](const ladderapp::VarDecl& v) {
                            return QString::fromStdString(v.name).compare(
                                       QString::fromStdString(irIt->second.retVar),
                                       Qt::CaseInsensitive) == 0;
                        });
                    if (!hasRet) {
                        ladderapp::VarDecl rv;
                        rv.name = irIt->second.retVar;
                        rv.type = irIt->second.retType.empty()
                                      ? QStringLiteral("INT").toStdString()
                                      : irIt->second.retType;
                        rv.cls = "VAR";
                        out.vars.push_back(rv);
                    }
                }
            }
            // 剥掉全部源码形态：IR 级库文件里不该有实现体，只有接口 + 编译产物
            out.language = ladderapp::PouLanguage::Ir;
            out.text.clear();
            out.fbd = nlohmann::json::object();
            out.sfc = nlohmann::json::object();
            out.ladder = nlohmann::json::object();
        }
        lib.pous.push_back(std::move(out));
    }
    lib.stTypes = ladderapp::SelectTypeBlocks(m_doc.stTypes, types);
    for (const auto& g : m_doc.globals) {
        const bool asParam = std::find(params.begin(), params.end(), g.name) != params.end();
        if (asParam) {
            ladderapp::LibraryParam lp;
            lp.name = g.name;
            lp.type = g.type.empty() ? "DINT" : g.type;
            lp.defaultValue = g.init;
            lp.value = g.init;
            lp.description = g.comment;
            lib.params.push_back(std::move(lp));
            continue;
        }
        if (std::find(globals.begin(), globals.end(), g.name) == globals.end()) continue;
        lib.globals.push_back(g);
    }
    return lib;
}
