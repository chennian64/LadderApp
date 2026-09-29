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
    note->setText(tr("功能块与函数（v1）仅支持 ST 语言；\n"
                     "梯形图（LD）仅用于程序（PROGRAM），新建后双击设备树条目打开。"));
    form->addRow(note);
    auto updateLangLock = [this] {
        const bool isProgram = m_kind->currentData().toInt() ==
                               int(ladderapp::PouKind::Program);
        // 非 PROGRAM 类型锁定为 ST；LD 仅 PROGRAM 可选
        if (!isProgram) {
            m_lang->setCurrentIndex(
                m_lang->findData(int(ladderapp::PouLanguage::St)));
            m_lang->setEnabled(false);
        } else {
            m_lang->setEnabled(true);
        }
    };
    connect(m_kind, &QComboBox::currentIndexChanged, this, updateLangLock);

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

ladderapp::PouDoc NewPouDialog::Result() const
{
    ladderapp::PouDoc p;
    p.name = m_name->text().trimmed().toStdString();
    p.kind = ladderapp::PouKind(m_kind->currentData().toInt());
    p.language = m_lang->isEnabled()
                     ? ladderapp::PouLanguage(m_lang->currentData().toInt())
                     : ladderapp::PouLanguage::St;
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
