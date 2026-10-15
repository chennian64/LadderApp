#include "PouDialogs.h"

#include "PouDeclPane.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QPushButton>
#include <QRegularExpression>
#include <QRegularExpressionValidator>
#include <QSignalBlocker>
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

bool IsIdent(const QString& s)
{
    static const QRegularExpression re(
        QStringLiteral("^[A-Za-z_][A-Za-z0-9_]*$"));
    return re.match(s).hasMatch();
}

// 六种语言下拉（IEC 61131-3 第 3 版把 CFC 列成第六种语言，与 LD/FBD/SFC 同档）
void FillLanguageCombo(QComboBox* cb)
{
    cb->addItem(QObject::tr("LD — 梯形图"), int(ladderapp::PouLanguage::Ld));
    cb->addItem(QObject::tr("ST — 结构化文本"), int(ladderapp::PouLanguage::St));
    cb->addItem(QObject::tr("IL — 指令表"), int(ladderapp::PouLanguage::Il));
    cb->addItem(QObject::tr("FBD — 功能块图"), int(ladderapp::PouLanguage::Fbd));
    cb->addItem(QObject::tr("SFC — 顺序功能图"), int(ladderapp::PouLanguage::Sfc));
    cb->addItem(QObject::tr("CFC — 连续功能图"), int(ladderapp::PouLanguage::Cfc));
}

// 常用 IEC 类型（可编辑，允许自定义结构/枚举类型名）
const QStringList& CommonTypes()
{
    static const QStringList t = {
        QStringLiteral("INT"),  QStringLiteral("DINT"), QStringLiteral("REAL"),
        QStringLiteral("LREAL"), QStringLiteral("BOOL"), QStringLiteral("TIME"),
        QStringLiteral("STRING"), QStringLiteral("WORD"), QStringLiteral("DWORD")};
    return t;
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
    m_kind->addItem(tr("接口（INTERFACE）"), int(ladderapp::PouKind::Interface));
    form->addRow(tr("类型"), m_kind);

    m_lang = new QComboBox(this);
    m_lang->addItem(tr("LD — 梯形图"), int(ladderapp::PouLanguage::Ld));
    m_lang->addItem(tr("ST — 结构化文本"), int(ladderapp::PouLanguage::St));
    m_lang->addItem(tr("IL — 指令表"), int(ladderapp::PouLanguage::Il));
    m_lang->addItem(tr("FBD — 功能块图"), int(ladderapp::PouLanguage::Fbd));
    m_lang->addItem(tr("SFC — 顺序功能图"), int(ladderapp::PouLanguage::Sfc));
    m_lang->addItem(tr("CFC — 连续功能图"), int(ladderapp::PouLanguage::Cfc));
    form->addRow(tr("语言"), m_lang);

    auto* note = new QLabel(this);
    note->setObjectName(QStringLiteral("hintLabel"));
    note->setText(tr("六种语言（LD/ST/IL/FBD/SFC/CFC）都能写程序、功能块与函数。\n"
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
        const bool isItf = kind == int(ladderapp::PouKind::Interface);
        // INTERFACE 的语言固定为 ST：方法签名只有 ST 语法写得出（METHOD…END_METHOD），
        // 图形语言没有"只有声明、没有体"的表示。这里把语言锁到 ST —— 否则会生成一个
        // 语言与类型矛盾的工程对象，装载期又会被归一，用户看到的和存下的不是一回事。
        if (isItf) {
            const int stIdx = m_lang->findData(int(ladderapp::PouLanguage::St));
            if (stIdx >= 0 && m_lang->currentIndex() != stIdx) {
                const QSignalBlocker block(m_lang);
                m_lang->setCurrentIndex(stIdx);
            }
        }
        m_lang->setEnabled(!isItf);
        const bool isSt = m_lang->currentData().toInt() == int(ladderapp::PouLanguage::St);
        if (isItf)
            note->setText(tr("接口（INTERFACE）：只有方法签名、没有实现（不产生代码、不能实例化、\n"
                             "不能被调用）。语言固定 ST，方法写在声明体里：\n"
                             "INTERFACE 名字 … METHOD M : INT VAR_INPUT … END_VAR END_METHOD …\n"
                             "END_INTERFACE；功能块用 IMPLEMENTS 声明实现它，编译器核对签名。"));
        else if (isFn && !isSt)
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
            note->setText(tr("六种语言（LD/ST/IL/FBD/SFC/CFC）都能写程序、功能块与函数。\n"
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
        if (p.kind == ladderapp::PouKind::Interface) {
            // 接口模板：方法签名以注释形式给出示例（生成即能编过，同时把语法摆出来）。
            // 不预置一个真方法：那会立刻让每个 IMPLEMENTS 它的功能块都要实现该方法。
            p.text = "INTERFACE " + p.name + "\n" +
                     "  (* 接口只有方法签名、没有实现：不产生代码、不能实例化、不能被调用。\n" +
                     "     方法写在声明体里，例：\n" +
                     "       METHOD Add : INT\n" +
                     "       VAR_INPUT\n" +
                     "         A : INT;\n" +
                     "         B : INT;\n" +
                     "       END_VAR\n" +
                     "       END_METHOD\n" +
                     "     功能块用 IMPLEMENTS " + p.name +
                     " 声明实现，编译器核对签名是否一致。 *)\n" +
                     "END_INTERFACE";
        } else {
            p.text = std::string(ladderapp::PouKindName(p.kind)) + " " + p.name + "\n" +
                     (p.kind == ladderapp::PouKind::Program
                          ? "  (* 在此编写程序，变量与其它 POU 共享 *)\nEND_PROGRAM"
                          : "  (* 在此编写逻辑 *)\nEND_" +
                                std::string(ladderapp::PouKindName(p.kind)));
        }
    }
    return p;
}

// ============================= 添加 POU 子对象 =============================

NewMemberDialog::NewMemberDialog(ladderapp::PouMemberKind kind,
                                 const ladderapp::ProjectDoc& doc,
                                 const QString& ownerName,
                                 QWidget* parent)
    : QDialog(parent), m_kind(kind), m_doc(doc), m_owner(ownerName)
{
    QString title;
    switch (kind) {
    case ladderapp::PouMemberKind::Action:     title = tr("添加动作"); break;
    case ladderapp::PouMemberKind::Method:     title = tr("添加方法"); break;
    case ladderapp::PouMemberKind::Property:   title = tr("添加属性"); break;
    case ladderapp::PouMemberKind::Transition: title = tr("添加转移"); break;
    }
    setWindowTitle(title);
    setModal(true);

    auto* lay = new QVBoxLayout(this);
    auto* form = new QFormLayout;
    lay->addLayout(form);

    m_name = new QLineEdit(this);
    m_name->setValidator(IdentValidator());
    m_name->setPlaceholderText(tr("如 Reset、Speed"));
    form->addRow(tr("名称"), m_name);

    if (kind != ladderapp::PouMemberKind::Property) {
        m_lang = new QComboBox(this);
        FillLanguageCombo(m_lang);
        form->addRow(tr("实现语言"), m_lang);
    }

    if (kind == ladderapp::PouMemberKind::Method) {
        m_returnType = new QComboBox(this);
        m_returnType->setEditable(true);
        m_returnType->addItem(tr("（无返回值）"), QString());
        for (const QString& t : CommonTypes()) m_returnType->addItem(t, t);
        m_returnType->setCurrentIndex(2);   // 默认 INT（CODESYS 同默认）
        form->addRow(tr("返回类型"), m_returnType);

        m_abstract = new QCheckBox(QStringLiteral("ABSTRACT"), this);
        m_final = new QCheckBox(QStringLiteral("FINAL"), this);
        m_override = new QCheckBox(QStringLiteral("OVERRIDE"), this);
        auto* flags = new QWidget(this);
        auto* fl = new QHBoxLayout(flags);
        fl->setContentsMargins(0, 0, 0, 0);
        fl->addWidget(m_abstract);
        fl->addWidget(m_final);
        fl->addWidget(m_override);
        fl->addStretch();
        form->addRow(tr("标记"), flags);

        // 形参表（头由模型生成：五语言统一在此声明，不用在 ST 体内另写 VAR_INPUT）
        auto* plabel = new QLabel(tr("形参表"), this);
        lay->addWidget(plabel);
        m_params = new PouDeclPane(this);
        m_params->SetTitle(tr("方法形参（VAR_INPUT / VAR_OUTPUT / VAR_IN_OUT）"));
        m_params->LoadDecl(QString());
        m_params->SetDeclView(0);
        lay->addWidget(m_params, 1);
    } else if (kind == ladderapp::PouMemberKind::Property) {
        m_propType = new QComboBox(this);
        m_propType->setEditable(true);
        for (const QString& t : CommonTypes()) m_propType->addItem(t, t);
        m_propType->setCurrentIndex(0);   // 默认 INT
        form->addRow(tr("类型"), m_propType);

        m_hasGet = new QCheckBox(tr("Get（读取访问器）"), this);
        m_hasGet->setChecked(true);
        m_getLang = new QComboBox(this);
        FillLanguageCombo(m_getLang);
        auto* getRow = new QWidget(this);
        auto* gl = new QHBoxLayout(getRow);
        gl->setContentsMargins(0, 0, 0, 0);
        gl->addWidget(m_hasGet);
        gl->addWidget(m_getLang, 1);
        form->addRow(tr("读取"), getRow);

        m_hasSet = new QCheckBox(tr("Set（写入访问器）"), this);
        m_setLang = new QComboBox(this);
        FillLanguageCombo(m_setLang);
        auto* setRow = new QWidget(this);
        auto* sl = new QHBoxLayout(setRow);
        sl->setContentsMargins(0, 0, 0, 0);
        sl->addWidget(m_hasSet);
        sl->addWidget(m_setLang, 1);
        form->addRow(tr("写入"), setRow);

        connect(m_hasGet, &QCheckBox::toggled, this, &NewMemberDialog::refreshOk);
        connect(m_hasSet, &QCheckBox::toggled, this, &NewMemberDialog::refreshOk);
    }

    m_warn = new QLabel(this);
    m_warn->setStyleSheet(QStringLiteral("color:#e5534b"));
    m_warn->setWordWrap(true);
    lay->addWidget(m_warn);

    auto* buttons = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    m_okBtn = buttons->button(QDialogButtonBox::Ok);
    m_okBtn->setEnabled(false);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    lay->addWidget(buttons);

    connect(m_name, &QLineEdit::textChanged, this, &NewMemberDialog::refreshOk);
    refreshOk();

    if (kind == ladderapp::PouMemberKind::Method)
        resize(440, 520);
    else if (kind == ladderapp::PouMemberKind::Property)
        resize(420, 280);
    else
        resize(380, 210);
}

void NewMemberDialog::refreshOk()
{
    QString err;
    const QString name = m_name->text().trimmed();
    if (name.isEmpty()) {
        err = tr("请输入名称。");
    } else if (!IsIdent(name)) {
        err = tr("名称必须是合法 IEC 标识符（字母或下划线开头）。");
    } else {
        // 宿主内成员名唯一
        if (const auto* owner = m_doc.FindPou(m_owner.toStdString())) {
            for (const auto& m : owner->members) {
                if (m.name == name.toStdString()) {
                    err = tr("宿主 %1 下已存在同名成员。").arg(m_owner);
                    break;
                }
            }
        }
        // 展平名 <宿主>_<成员> 不与现有 POU 冲突
        if (err.isEmpty()) {
            const std::string flat = ladderapp::FlatMemberName(
                m_owner.toStdString(), name.toStdString());
            for (const auto& p : m_doc.pous) {
                if (p.name == flat) {
                    err = tr("内部展平名 %1 与现有 POU 冲突，请换个名字。")
                              .arg(QString::fromStdString(flat));
                    break;
                }
            }
        }
    }
    if (m_kind == ladderapp::PouMemberKind::Property) {
        m_getLang->setEnabled(m_hasGet->isChecked());
        m_setLang->setEnabled(m_hasSet->isChecked());
        if (err.isEmpty() && !m_hasGet->isChecked() && !m_hasSet->isChecked())
            err = tr("属性至少需要一个访问器（Get 或 Set）。");
    }
    m_warn->setText(err);
    m_okBtn->setEnabled(err.isEmpty());
}

ladderapp::PouMemberDoc NewMemberDialog::Result() const
{
    ladderapp::PouMemberDoc m;
    m.name = m_name->text().trimmed().toStdString();
    m.kind = m_kind;
    if (m_kind == ladderapp::PouMemberKind::Property) {
        m.propType = m_propType->currentText().trimmed().toStdString();
        const bool get = m_hasGet->isChecked();
        const bool set = m_hasSet->isChecked();
        m.language = ladderapp::PouLanguage(
            (get ? m_getLang : m_setLang)->currentData().toInt());
        m.getter.present = get;
        if (get)
            m.getter.language = ladderapp::PouLanguage(
                m_getLang->currentData().toInt());
        m.setter.present = set;
        if (set)
            m.setter.language = ladderapp::PouLanguage(
                m_setLang->currentData().toInt());
        return m;
    }
    m.language = ladderapp::PouLanguage(m_lang->currentData().toInt());
    if (m_kind == ladderapp::PouMemberKind::Method) {
        const QVariant data = m_returnType->currentData();
        m.returnType = (data.isValid() ? data.toString()
                                       : m_returnType->currentText().trimmed())
                           .toStdString();
        m.isAbstract = m_abstract->isChecked();
        m.isFinal = m_final->isChecked();
        m.isOverride = m_override->isChecked();
        m.vars = m_params->Vars();
    }
    return m;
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
