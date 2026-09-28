// 库管理器实现：主对话框（导入/删除/更新 + 库清单表）与导出对话框。
#include "LibraryManagerDialog.h"

#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QVBoxLayout>

#include <algorithm>

namespace {

// 库清单表列
enum Col { ColName = 0, ColVersion, ColVendor, ColFile, ColPous, ColTypes, ColCount };

// 确认导入：列出库内容，让用户决定是否合入工程
bool ConfirmImport(const ladderapp::LibraryDoc& lib, const QString& file, QWidget* parent)
{
    return QMessageBox::question(
               parent, QObject::tr("添加库"),
               QObject::tr("库「%1」%2\n\n功能块/函数 %3 个，类型 %4 个。\n"
                           "来源：%5\n\n导入内容将拷贝进本工程。")
                   .arg(QString::fromStdString(lib.name))
                   .arg(lib.version.empty()
                            ? QString()
                            : QObject::tr("（版本 %1）").arg(QString::fromStdString(lib.version)))
                   .arg(int(lib.pous.size()))
                   .arg(int(ladderapp::DeclaredTypeNames(lib.stTypes).size()))
                   .arg(file),
               QMessageBox::Ok | QMessageBox::Cancel)
           == QMessageBox::Ok;
}

} // namespace

LibraryManagerDialog::LibraryManagerDialog(ladderapp::ProjectDoc& doc, QWidget* parent)
    : MDialog(parent), m_doc(doc)
{
    setWindowTitle(tr("库管理器"));
    setModal(true);
    resize(760, 380);

    auto* root = new QVBoxLayout(this);
    m_table = new QTableWidget(this);
    m_table->setColumnCount(ColCount);
    m_table->setHorizontalHeaderLabels(
        {tr("名称"), tr("有效的版本"), tr("供应商"), tr("来源文件"),
         tr("功能块/函数"), tr("类型")});
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->horizontalHeader()->setStretchLastSection(false);
    m_table->horizontalHeader()->setSectionResizeMode(ColFile, QHeaderView::Stretch);
    m_table->verticalHeader()->setVisible(false);
    root->addWidget(m_table, 1);

    auto* btns = new QHBoxLayout;
    auto* addBtn = new QPushButton(tr("添加库…"), this);
    auto* delBtn = new QPushButton(tr("删除库"), this);
    auto* updBtn = new QPushButton(tr("更新库…"), this);
    auto* mkBtn = new QPushButton(tr("创建库…"), this);
    btns->addWidget(addBtn);
    btns->addWidget(delBtn);
    btns->addWidget(updBtn);
    btns->addStretch(1);
    btns->addWidget(mkBtn);
    root->addLayout(btns);

    auto* hint = new QLabel(
        tr("导入的库内容已拷贝进工程（POU 与 TYPE 同工程自有对象一样参与编译）；"
           "删除库会撤掉该库带入的 POU 与类型，工程自有代码不受影响。"), this);
    hint->setWordWrap(true);
    root->addWidget(hint);

    connect(addBtn, &QPushButton::clicked, this, &LibraryManagerDialog::addLibrary);
    connect(delBtn, &QPushButton::clicked, this, &LibraryManagerDialog::removeLibrary);
    connect(updBtn, &QPushButton::clicked, this, &LibraryManagerDialog::updateLibrary);
    connect(mkBtn, &QPushButton::clicked, this, &LibraryManagerDialog::createLibrary);

    reloadTable();
}

QString LibraryManagerDialog::selectedName() const
{
    const int row = m_table->currentRow();
    if (row < 0) return {};
    const QTableWidgetItem* it = m_table->item(row, ColName);
    return it == nullptr ? QString() : it->text();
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
        set(ColVendor, QString::fromStdString(l.vendor));
        set(ColFile, QString::fromStdString(l.file));
        set(ColPous, QString::number(l.pous.size()));
        set(ColTypes, QString::number(l.types.size()));
    }
    if (!m_doc.libraries.empty()) m_table->selectRow(0);
    m_table->resizeColumnsToContents();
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
    if (lib.pous.empty() && lib.stTypes.empty()) {
        QMessageBox::warning(this, tr("添加库"),
                             tr("库「%1」里没有功能块/函数或类型。")
                                 .arg(QString::fromStdString(lib.name)));
        return;
    }
    if (!ConfirmImport(lib, file, this)) return;

    ladderapp::LibraryImportResult rep;
    if (!ladderapp::ImportLibrary(lib, file.toStdString(), m_doc, rep, err)) {
        QMessageBox::warning(this, tr("添加库"), QString::fromStdString(err));
        return;
    }
    QMessageBox::information(
        this, tr("添加库"),
        tr("已导入库「%1」：%2 个功能块/函数、%3 个类型。")
            .arg(QString::fromStdString(lib.name))
            .arg(int(rep.pous.size()))
            .arg(int(rep.types.size())));
    notifyChanged();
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
    const auto ret = QMessageBox::question(
        this, tr("删除库"),
        tr("将从工程移除库「%1」及其带入的 %2 个 POU、%3 个类型。\n"
           "工程自有代码不受影响。确定？")
            .arg(name)
            .arg(int(ref->pous.size()))
            .arg(int(ref->types.size())),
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
    // 更新 = 先按台账撤掉旧内容，再按新文件导入（重名冲突此时已随删除清空）
    ladderapp::RemoveLibrary(m_doc, name.toStdString());
    ladderapp::LibraryImportResult rep;
    if (!ladderapp::ImportLibrary(lib, file.toStdString(), m_doc, rep, err)) {
        QMessageBox::warning(this, tr("更新库"), QString::fromStdString(err));
        return;
    }
    QMessageBox::information(this, tr("更新库"),
                             tr("库「%1」已更新到版本 %2。")
                                 .arg(QString::fromStdString(lib.name))
                                 .arg(QString::fromStdString(lib.version)));
    notifyChanged();
}

void LibraryManagerDialog::createLibrary()
{
    LibraryExportDialog dlg(m_doc, this);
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
LibraryExportDialog::LibraryExportDialog(const ladderapp::ProjectDoc& doc, QWidget* parent)
    : MDialog(parent), m_doc(doc)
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
    lists->addLayout(pouLay, 1);
    lists->addLayout(typeLay, 1);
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

    // 候选清单：FB/FUNCTION POU + 已声明的 TYPE（默认全选）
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

    connect(browse, &QPushButton::clicked, this, &LibraryExportDialog::browseSavePath);
    connect(box, &QDialogButtonBox::accepted, this, [this] {
        const ladderapp::LibraryDoc lib = Result();
        if (lib.name.empty()) {
            QMessageBox::warning(this, tr("创建库"), tr("请填写库名。"));
            return;
        }
        if (lib.pous.empty() && lib.stTypes.empty()) {
            QMessageBox::warning(this, tr("创建库"), tr("请至少勾选一个 POU 或类型。"));
            return;
        }
        accept();
    });
    connect(box, &QDialogButtonBox::rejected, this, &QDialog::reject);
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
    std::vector<std::string> pous, types;
    collect(m_pous, &pous);
    collect(m_types, &types);
    for (const auto& p : m_doc.pous) {
        if (std::find(pous.begin(), pous.end(), p.name) == pous.end()) continue;
        lib.pous.push_back(p);
    }
    lib.stTypes = ladderapp::SelectTypeBlocks(m_doc.stTypes, types);
    return lib;
}
