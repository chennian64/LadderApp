#include "PouDialogs.h"

#include "PouDeclPane.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QPushButton>
#include <QRegularExpression>
#include <QRegularExpressionValidator>
#include <QVBoxLayout>

#include "ladderapp/common/StDecl.hpp"

namespace {
// IEC 标识符
const QRegularExpressionValidator* IdentValidator()
{
    static const QRegularExpressionValidator v(
        QRegularExpression(QStringLiteral("[A-Za-z_][A-Za-z0-9_]*")));
    return &v;
}
} // namespace

NewPouDialog::NewPouDialog(QWidget* parent) : QDialog(parent)
{
    setWindowTitle(tr("新建 POU"));
    setModal(true);
    auto* form = new QFormLayout;
    m_name = new QLineEdit(this);
    m_name->setValidator(IdentValidator());
    m_name->setPlaceholderText(tr("如 MOTOR_CTRL"));
    form->addRow(tr("名称"), m_name);

    // 目标分组（文件夹）：从树上"在此新建 POU…"进来时有值
    m_folderHint = new QLabel(this);
    m_folderHint->setObjectName(QStringLiteral("hintLabel"));
    m_folderHint->setVisible(false);
    form->addRow(tr("分组"), m_folderHint);

    m_kind = new QComboBox(this);
    m_kind->addItem(tr("程序（PROGRAM）"), int(ladderapp::PouKind::Program));
    m_kind->addItem(tr("功能块（FUNCTION_BLOCK）"), int(ladderapp::PouKind::FunctionBlock));
    m_kind->addItem(tr("函数（FUNCTION）"), int(ladderapp::PouKind::Function));
    form->addRow(tr("类型"), m_kind);

    m_lang = new QComboBox(this);
    m_lang->addItem(tr("LD — 梯形图"), int(ladderapp::PouLanguage::Ld));
    m_lang->addItem(tr("ST — 结构化文本"), int(ladderapp::PouLanguage::St));
    m_lang->addItem(tr("IL — 指令表"), int(ladderapp::PouLanguage::Il));
    m_lang->addItem(tr("FBD — 功能块图"), int(ladderapp::PouLanguage::Fbd));
    m_lang->addItem(tr("SFC — 顺序功能图"), int(ladderapp::PouLanguage::Sfc));
    form->addRow(tr("语言"), m_lang);

    auto* note = new QLabel(this);
    note->setObjectName(QStringLiteral("hintLabel"));
    note->setText(tr("五种语言（LD/ST/IL/FBD/SFC）都能写程序、功能块与函数。\n"
                     "非 ST 的接口由变量表的「类别」列决定：INPUT / OUTPUT / IN_OUT；\n"
                     "函数（FUNCTION）另需一个与 POU 同名的 OUTPUT 变量当返回值。"));
    note->setWordWrap(true);
    form->addRow(note);
    // 语言不再随 POU 类型锁定：FB/FUNCTION 也能用 LD/IL/FBD/SFC 写（装载期同样
    // 内联进调用方）。唯一要提醒的是"接口从变量表派生"，所以下面写清声明约定。
    auto updateLangHint = [this, note] {
        const int kind = m_kind->currentData().toInt();
        const bool isFn = kind == int(ladderapp::PouKind::Function);
        const bool isFb = kind == int(ladderapp::PouKind::FunctionBlock);
        const bool isSt = m_lang->currentData().toInt() == int(ladderapp::PouLanguage::St);
        if (isFn && !isSt)
            note->setText(tr("函数（FUNCTION，%1 写）：接口取变量表的 INPUT/IN_OUT，\n"
                             "返回值取「与 POU 同名的那个 OUTPUT 变量」。\n"
                             "没写同名变量 = 无返回值（按 VOID 处理）。")
                              .arg(m_lang->currentText()));
        else if ((isFn || isFb) && isSt)
            note->setText(tr("ST 写：FUNCTION_BLOCK / FUNCTION 的形参写在 VAR_INPUT / "
                             "VAR_OUTPUT / VAR_IN_OUT 段里，\n"
                             "函数返回值写在 POU 声明头上（FUNCTION f : INT）。"));
        else if (isFn || isFb)
            note->setText(tr("功能块（FUNCTION_BLOCK，%1 写）：接口取变量表的 INPUT / "
                             "OUTPUT / IN_OUT 行，\n"
                             "体内可用实例状态（跨扫描周期保持）。")
                              .arg(m_lang->currentText()));
        else
            note->setText(tr("五种语言（LD/ST/IL/FBD/SFC）都能写程序、功能块与函数。\n"
                             "非 ST 的接口由变量表的「类别」列决定。"));
    };
    connect(m_kind, &QComboBox::currentIndexChanged, this, updateLangHint);
    connect(m_lang, &QComboBox::currentIndexChanged, this, updateLangHint);
    updateLangHint();   // 初值也要提示（默认 程序 + LD）

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel,
                                         this);
    // 名称非法时确定按钮置灰（原实现"点了没反应且无提示"）
    QPushButton* okBtn = buttons->button(QDialogButtonBox::Ok);
    okBtn->setEnabled(false);
    connect(m_name, &QLineEdit::textChanged, this, [okBtn](const QString& text) {
        okBtn->setEnabled(!text.trimmed().isEmpty());
    });
    connect(buttons, &QDialogButtonBox::accepted, this, [this] {
        if (!m_name->text().trimmed().isEmpty())
            accept();
    });
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto* lay = new QVBoxLayout(this);
    lay->addLayout(form);
    lay->addWidget(buttons);
    resize(380, 220);
}

void NewPouDialog::SetFolderHint(const QString& folder)
{
    if (m_folderHint == nullptr) return;
    m_folderHint->setText(folder.isEmpty() ? tr("（根目录）") : folder);
    m_folderHint->setVisible(true);
}

ladderapp::PouDoc NewPouDialog::Result() const
{
    ladderapp::PouDoc p;
    p.name = m_name->text().trimmed().toStdString();
    p.kind = ladderapp::PouKind(m_kind->currentData().toInt());
    // 语言不再随类型锁定：FB/FUNCTION 也支持 LD/IL/FBD/SFC（装载期内联展开）
    p.language = ladderapp::PouLanguage(m_lang->currentData().toInt());
    if (p.language == ladderapp::PouLanguage::St) {
        p.text = std::string(ladderapp::PouKindName(p.kind)) + " " + p.name + "\n" +
                 (p.kind == ladderapp::PouKind::Program
                      ? "  (* 在此编写程序，变量与其它 POU 共享 *)\nEND_PROGRAM"
                      : "  (* 在此编写逻辑 *)\nEND_" +
                            std::string(ladderapp::PouKindName(p.kind)));
    }
    return p;
}

GlobalsDialog::GlobalsDialog(const std::vector<ladderapp::VarDecl>& initial,
                             QWidget* parent, bool embedded)
    : QDialog(parent), m_embedded(embedded)
{
    if (!embedded) {
        setWindowTitle(tr("全局变量"));
        setModal(true);
    }
    auto* lay = new QVBoxLayout(this);
    // 与 POU 声明区同一个控件：表格 ⇄ 代码 两种形态都能编辑、都能查看，
    // 类别列在全局模式下恒为 GLOBAL（表格里隐藏该列）
    m_decl = new PouDeclPane(this, /*global=*/true);
    m_decl->SetTitle(tr("全局变量（VAR_GLOBAL）"));
    m_decl->LoadDecl(QString::fromStdString(ladderapp::GenerateStDeclText(initial)));
    m_decl->SetDeclView(0);   // 默认表格形态（与既有全局变量页签观感一致）
    lay->addWidget(m_decl);
    if (embedded) {
        // 页签模式：编辑即时生效，无按钮框
        connect(m_decl, &PouDeclPane::contentsChanged, this,
                &GlobalsDialog::changed);
    } else {
        auto* buttons = new QDialogButtonBox(
            QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
        connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
        connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
        lay->addWidget(buttons);
        resize(720, 420);
    }
}

std::vector<ladderapp::VarDecl> GlobalsDialog::Result() const
{
    return m_decl->Vars();
}

void GlobalsDialog::Reload(const std::vector<ladderapp::VarDecl>& vars)
{
    m_decl->LoadDecl(QString::fromStdString(ladderapp::GenerateStDeclText(vars)));
}
