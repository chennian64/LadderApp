#include "AddVarDialog.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QVBoxLayout>

#include "MDialog.h"
#include "VarScope.h"
#include "ladderapp/st/StEngine.hpp"

namespace {

// 与 VarTableWidget::kClasses 同序
const char* const kClasses[] = {"VAR", "VAR_INPUT", "VAR_OUTPUT", "VAR_IN_OUT",
                                "VAR_TEMP", "VAR_GLOBAL", "VAR_EXTERNAL",
                                "VAR_STAT"};
constexpr int kClassCount = int(sizeof(kClasses) / sizeof(kClasses[0]));

QStringList BasicTypeNames()
{
    QStringList out;
    for (const auto& t : ladderapp::StBasicTypes())
        out << QString::fromLatin1(t.name);
    return out;
}

}  // namespace

AddVarDialog::AddVarDialog(const QString& name, const QString& pouName,
                           QWidget* parent, const QString& defaultType)
    : QDialog(parent)
{
    setWindowTitle(tr("添加变量"));
    setModal(true);

    auto* root = new QVBoxLayout(this);

    auto* hint = new QLabel(
        tr("标识符 <b>%1</b> 在 %2 中没有声明。是否把它加入该 POU 的变量声明表？")
            .arg(name.toHtmlEscaped(), pouName.toHtmlEscaped()), this);
    hint->setWordWrap(true);
    root->addWidget(hint);

    auto* form = new QFormLayout;
    m_name = new QLineEdit(name, this);
    m_cls = new QComboBox(this);
    for (int i = 0; i < kClassCount; ++i)
        m_cls->addItem(QLatin1String(kClasses[i]));
    m_cls->setCurrentIndex(1);   // 默认 VAR_INPUT
    m_clsName = m_cls->currentText();
    connect(m_cls, &QComboBox::currentTextChanged, this,
            [this](const QString& t) { m_clsName = t; });

    m_addr = new QLineEdit(this);
    m_addr->setPlaceholderText(tr("如 %IX0.0 / %MW100，留空表示不定位"));
    m_type = new QComboBox(this);
    m_type->addItems(BasicTypeNames());
    m_type->setEditable(true);   // 允许 ARRAY / 自定义类型名
    // 预选类型由调用点点名（B-2 的槽类型提示）；空值按历史默认 BOOL 兜底
    m_type->setCurrentText(defaultType.trimmed().isEmpty()
                               ? QStringLiteral("BOOL")
                               : defaultType.trimmed());
    m_init = new QLineEdit(this);
    m_init->setPlaceholderText(tr("如 FALSE / 0 / 'abc'"));
    m_comment = new QLineEdit(this);

    form->addRow(tr("名称"), m_name);
    form->addRow(tr("类别"), m_cls);
    form->addRow(tr("地址"), m_addr);
    form->addRow(tr("数据类型"), m_type);
    form->addRow(tr("初值"), m_init);
    form->addRow(tr("注释"), m_comment);
    root->addLayout(form);

    auto* buttons = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    buttons->button(QDialogButtonBox::Ok)->setText(tr("添加"));
    connect(buttons, &QDialogButtonBox::accepted, this, &AddVarDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &AddVarDialog::reject);
    root->addWidget(buttons);

    resize(420, 260);
    MDialog::ApplyChrome(this);
    m_name->selectAll();
    m_name->setFocus();
}

ladderapp::VarDecl AddVarDialog::Result() const
{
    ladderapp::VarDecl v;
    v.name = m_name->text().trimmed().toStdString();
    v.cls = m_clsName.toStdString();
    v.type = m_type->currentText().trimmed().toStdString();
    v.address = m_addr->text().trimmed().toStdString();
    v.initText = m_init->text().trimmed().toStdString();
    // 初值文本可能是 FALSE / 'abc' / Mode#OFF 这类非数值写法，toLongLong
    // 解析不出来时给 0，与声明表 VarTableWidget 的处理一致
    v.init = m_init->text().trimmed().toLongLong(nullptr, 0);
    v.comment = m_comment->text().trimmed().toStdString();
    if (v.type.empty()) v.type = "BOOL";
    return v;
}

void AddVarDialog::accept()
{
    const QString n = m_name->text().trimmed();
    if (n.isEmpty()) {
        QMessageBox::warning(this, tr("添加变量"), tr("变量名不能为空。"));
        m_name->setFocus();
        return;
    }
    if (!VarScope::IsIdent(n)) {
        QMessageBox::warning(
            this, tr("添加变量"),
            tr("“%1”不是合法的变量名。\n必须以字母或下划线开头，且只含字母、数字和下划线。")
                .arg(n));
        m_name->setFocus();
        m_name->selectAll();
        return;
    }
    if (m_type->currentText().trimmed().isEmpty()) {
        QMessageBox::warning(this, tr("添加变量"), tr("数据类型不能为空。"));
        m_type->setFocus();
        return;
    }
    QDialog::accept();
}
