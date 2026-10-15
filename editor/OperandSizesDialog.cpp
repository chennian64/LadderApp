#include "OperandSizesDialog.h"

#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>

// 库侧 C ABI（third_party/ladder/export.h）：操作数格尺寸的唯一读写入口。
// 声明在本 TU 内、不经编辑器头转嫁，免得 editor 链 ldmicro/export.h 的
// 一大团旧 C 接口。
extern "C" {
void LdSetOperandSizes(int w, int h);
void LdGetOperandSizes(int* w, int* h);
}

OperandSizesDialog::OperandSizesDialog(QWidget* parent)
    : MDialog(parent)
{
    setWindowTitle(tr("操作数尺寸"));

    auto* root = new QVBoxLayout(this);

    auto* hint = new QLabel(
        tr("梯形图按字符栅格排版：每个操作数占一格，宽按字符数、高按字符行数计。"
           "改小画布更紧凑，改大长名字放得下；改动对所有梯形图页生效，"
           "不影响程序与工程文件。"), this);
    hint->setObjectName(QStringLiteral("hintLabel"));
    hint->setWordWrap(true);
    root->addWidget(hint);

    auto* form = new QFormLayout;
    m_width = new QSpinBox(this);
    m_width->setRange(8, 40);
    m_width->setSuffix(tr(" 字符"));
    m_width->setObjectName(QStringLiteral("osdWidth"));
    m_height = new QSpinBox(this);
    m_height->setRange(2, 8);
    m_height->setSuffix(tr(" 行"));
    m_height->setObjectName(QStringLiteral("osdHeight"));
    form->addRow(tr("操作数格宽度"), m_width);
    form->addRow(tr("操作数格高度"), m_height);
    root->addLayout(form);

    auto* buttons = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    buttons->button(QDialogButtonBox::Ok)->setText(tr("确定"));
    buttons->button(QDialogButtonBox::Cancel)->setText(tr("取消"));
    connect(buttons, &QDialogButtonBox::accepted, this,
            &OperandSizesDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this,
            &OperandSizesDialog::reject);
    root->addWidget(buttons);

    // 打开时回显库内当前生效值（无 ld/operandWidth 键 = 编译期默认 17x3）
    LdGetOperandSizes(&m_initWidth, &m_initHeight);
    m_width->setValue(m_initWidth);
    m_height->setValue(m_initHeight);

    resize(400, 220);
    m_width->setFocus();
    m_width->selectAll();
}

void OperandSizesDialog::accept()
{
    const int w = m_width->value();
    const int h = m_height->value();
    if (w != m_initWidth || h != m_initHeight) {
        // 库内一并落盘 + 改内存态（钳位在库侧做）；宿主随后作废画布局缓存
        LdSetOperandSizes(w, h);
        m_changed = true;
    }
    QDialog::accept();
}
