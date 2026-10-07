// 见 PrepareValueDialog.h。
#include "PrepareValueDialog.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QRadioButton>
#include <QVBoxLayout>

PrepareValueDialog::PrepareValueDialog(QWidget* parent, const QString& expr,
                                       const QString& type, const QString& current,
                                       const QString& prepared, bool isBool, bool forced)
    : MDialog(parent), m_isBool(isBool)
{
    setWindowTitle(tr("准备值"));

    // ---- 上部只读信息：表达式 / 类型 / 当前值（CODESYS 同款三行）----
    auto* form = new QFormLayout;
    form->setLabelAlignment(Qt::AlignRight | Qt::AlignVCenter);
    auto* exprLbl = new QLabel(expr, this);
    exprLbl->setTextInteractionFlags(Qt::TextSelectableByMouse);
    form->addRow(tr("表达式:"), exprLbl);
    form->addRow(tr("类型(T):"), new QLabel(type.isEmpty() ? QStringLiteral("—") : type, this));
    form->addRow(tr("当前值:"), new QLabel(current.isEmpty() ? QStringLiteral("—") : current, this));

    // ---- 中部：希望做什么（三选一）----
    m_radPrepare = new QRadioButton(
        tr("为下一次写入值或强制值的操作准备新值 (F)"), this);
    m_radDelete = new QRadioButton(tr("删除准备值 (p)"), this);
    m_radRelease = new QRadioButton(
        tr("解除强制，并且将变量恢复为强制前的值 (x)"), this);
    m_radPrepare->setChecked(true);
    // 没被强制的变量没有"解除强制"可做（CODESYS 里这一项也是灰的）
    m_radRelease->setEnabled(forced);
    if (!prepared.isEmpty())
        m_radPrepare->setToolTip(tr("当前已有一个准备值，在这里可以修改它"));

    // ---- 下部：准备值输入。BOOL 用 TRUE/FALSE 下拉（来回切换），其余用文本框 ----
    auto* inRow = new QHBoxLayout;
    if (isBool) {
        m_boolBox = new QComboBox(this);
        m_boolBox->addItems({QStringLiteral("TRUE"), QStringLiteral("FALSE")});
        const QString seed = !prepared.isEmpty() ? prepared : current;
        if (seed.compare(QStringLiteral("FALSE"), Qt::CaseInsensitive) == 0)
            m_boolBox->setCurrentIndex(1);
        inRow->addWidget(m_boolBox, 1);
    } else {
        m_edit = new QLineEdit(this);
        m_edit->setText(!prepared.isEmpty() ? prepared : current);
        m_edit->setPlaceholderText(tr("准备值：1 / 0 / TRUE / FALSE / 数值 / 文本"));
        inRow->addWidget(m_edit, 1);
    }

    // 选"删除准备值/解除强制"时输入框无意义：跟着禁用，避免用户以为还得填值
    auto syncInput = [this] {
        const bool needValue = m_radPrepare->isChecked();
        if (m_edit != nullptr) m_edit->setEnabled(needValue);
        if (m_boolBox != nullptr) m_boolBox->setEnabled(needValue);
    };
    connect(m_radPrepare, &QRadioButton::toggled, this, syncInput);
    connect(m_radDelete, &QRadioButton::toggled, this, syncInput);
    connect(m_radRelease, &QRadioButton::toggled, this, syncInput);
    syncInput();

    // ---- 确定 / 取消 ----
    auto* bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(bb, &QDialogButtonBox::accepted, this, [this] {
        if (m_radDelete->isChecked()) m_action = DeletePrepared;
        else if (m_radRelease->isChecked()) m_action = ReleaseForce;
        else m_action = Prepare;
        accept();
    });
    connect(bb, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto* lay = new QVBoxLayout;
    lay->addLayout(form);
    lay->addSpacing(4);
    lay->addWidget(new QLabel(tr("希望做什么？"), this));
    lay->addWidget(m_radPrepare);
    lay->addWidget(m_radDelete);
    lay->addWidget(m_radRelease);
    lay->addSpacing(4);
    lay->addLayout(inRow);
    lay->addWidget(bb);
    setContentLayout(lay);
    // 宽度定 470，高度交给内容。不能写 resize(470, 0)：显式 resize 会置
    // WA_Resized，把"首次 show 按 sizeHint 自动定高"关掉，高度 0 在无边框壳下
    // 没有原生窗口的最小尺寸兜底，整窗塌成只剩标题栏（内容全被挤没）。
    // adjustSize() 立即按 sizeHint 定高，此刻布局已装好，量出来就是内容高度。
    setMinimumWidth(470);
    adjustSize();
}

QString PrepareValueDialog::ValueText() const
{
    if (m_isBool && m_boolBox != nullptr) return m_boolBox->currentText();
    if (m_edit != nullptr) return m_edit->text().trimmed();
    return QString();
}
