#include "AlarmTextListDialog.h"

#include <QBrush>
#include <QColor>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSignalBlocker>
#include <QTableWidget>
#include <QVBoxLayout>

#include <algorithm>

using ladderapp::AlarmTextList;
using ladderapp::AlarmTextListRow;

namespace {

constexpr int kColId = 0;
constexpr int kColDefault = 1;
constexpr int kFirstLanguage = 2;

bool SameCode(const QString& a, const QString& b)
{
    return a.trimmed().compare(b.trimmed(), Qt::CaseInsensitive) == 0;
}

bool IsKnown(const QStringList& names, const QString& id)
{
    for (const QString& n : names)
        if (SameCode(n, id)) return true;
    return false;
}

bool RowHasText(const AlarmTextListRow& r)
{
    if (!QString::fromStdString(r.text).trimmed().isEmpty()) return true;
    for (const auto& t : r.texts)
        if (!QString::fromStdString(t).trimmed().isEmpty()) return true;
    return false;
}

}  // namespace

AlarmTextListDialog::AlarmTextListDialog(const QString& groupName,
                                         const ladderapp::AlarmTextList& list,
                                         const QStringList& alarmNames, QWidget* parent)
    : QDialog(parent), m_list(list), m_alarmNames(alarmNames)
{
    setWindowTitle(tr("报警文本列表 — %1").arg(groupName));
    setMinimumSize(820, 500);

    auto* main = new QVBoxLayout(this);
    auto* intro = new QLabel(
        tr("组「%1」的文本列表：行按报警名索引（主消息 ID = 报警名），第一列是缺省"
           "文本，后面每种附加语言一列。设备按请求的语言取词；没有该语言的译文时"
           "回落缺省文本。")
            .arg(groupName),
        this);
    intro->setWordWrap(true);
    intro->setObjectName(QStringLiteral("hintLabel"));
    main->addWidget(intro);

    auto* langRow = new QHBoxLayout;
    langRow->addWidget(new QLabel(tr("缺省语言："), this));
    m_defaultLang = new QLineEdit(this);
    m_defaultLang->setObjectName(QStringLiteral("alarmTextDefaultLanguage"));
    m_defaultLang->setPlaceholderText(tr("例如 zh-CN"));
    m_defaultLang->setMaximumWidth(150);
    langRow->addWidget(m_defaultLang);
    langRow->addSpacing(12);
    m_language = new QComboBox(this);
    m_language->setObjectName(QStringLiteral("alarmTextLanguage"));
    m_language->setEditable(true);
    m_language->setInsertPolicy(QComboBox::NoInsert);
    m_language->setMinimumWidth(200);
    m_language->lineEdit()->setPlaceholderText(tr("附加语言代码，例如 en-US"));
    langRow->addWidget(m_language);
    auto* addLangBtn = new QPushButton(tr("添加语言"), this);
    addLangBtn->setObjectName(QStringLiteral("alarmTextAddLanguage"));
    auto* delLangBtn = new QPushButton(tr("删除语言"), this);
    delLangBtn->setObjectName(QStringLiteral("alarmTextRemoveLanguage"));
    langRow->addWidget(addLangBtn);
    langRow->addWidget(delLangBtn);
    langRow->addStretch(1);
    main->addLayout(langRow);

    auto* bar = new QHBoxLayout;
    auto* addMissingBtn = new QPushButton(tr("按报警表补齐行"), this);
    addMissingBtn->setObjectName(QStringLiteral("alarmTextAddMissing"));
    auto* pruneBtn = new QPushButton(tr("删除未使用的行"), this);
    pruneBtn->setObjectName(QStringLiteral("alarmTextPrune"));
    bar->addWidget(addMissingBtn);
    bar->addWidget(pruneBtn);
    auto* hint = new QLabel(
        tr("报警改名后旧 ID 的行会留在这里（灰显）；确认不再需要时点「删除未使用的行」。"),
        this);
    hint->setObjectName(QStringLiteral("hintLabel"));
    hint->setWordWrap(true);
    bar->addWidget(hint, 1);
    main->addLayout(bar);

    m_table = new QTableWidget(0, kFirstLanguage, this);
    m_table->setObjectName(QStringLiteral("alarmTextTable"));
    m_table->verticalHeader()->setVisible(false);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setAlternatingRowColors(true);
    m_table->horizontalHeader()->setSectionResizeMode(kColId, QHeaderView::Fixed);
    m_table->setColumnWidth(kColId, 200);
    main->addWidget(m_table, 1);

    m_status = new QLabel(this);
    m_status->setObjectName(QStringLiteral("hintLabel"));
    m_status->setWordWrap(true);
    main->addWidget(m_status);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    main->addWidget(buttons);

    connect(addLangBtn, &QPushButton::clicked, this, [this] { addLanguageClicked(); });
    connect(delLangBtn, &QPushButton::clicked, this, [this] { removeLanguageClicked(); });
    connect(addMissingBtn, &QPushButton::clicked, this, [this] {
        readTable();
        AddMissingRows();
    });
    connect(pruneBtn, &QPushButton::clicked, this, [this] {
        readTable();
        RemoveUnusedRows();
    });
    connect(buttons, &QDialogButtonBox::accepted, this, [this] { collectAndAccept(); });
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    // 已有行先摆好；报警表里有、列表里还没有的报警补成空行（取消不会写回工程）。
    m_list.defaultLanguage = QString::fromStdString(m_list.defaultLanguage).trimmed().toStdString();
    for (auto& r : m_list.rows) r.texts.resize(m_list.languages.size());
    for (const QString& name : m_alarmNames) {
        if (name.trimmed().isEmpty()) continue;
        if (ladderapp::FindAlarmTextRow(m_list, name.toStdString()) == nullptr) {
            AlarmTextListRow row;
            row.id = name.trimmed().toStdString();
            row.texts.assign(m_list.languages.size(), std::string());
            m_list.rows.push_back(std::move(row));
        }
    }
    m_defaultLang->setText(QString::fromStdString(m_list.defaultLanguage));
    refreshLanguageBox();
    rebuildTable();
    setStatus(tr("修改只在点「确定」后写入工程。"), false);
}

bool AlarmTextListDialog::AddLanguage(const QString& code, QString* why)
{
    readTable();
    const QString lang = code.trimmed();
    if (lang.isEmpty()) {
        if (why) *why = tr("语言代码不能为空");
        return false;
    }
    if (SameCode(lang, QString::fromStdString(m_list.defaultLanguage))) {
        if (why) *why = tr("「%1」已经是缺省语言").arg(lang);
        return false;
    }
    for (const auto& existing : m_list.languages) {
        if (SameCode(lang, QString::fromStdString(existing))) {
            if (why) *why = tr("语言「%1」已经加过了").arg(lang);
            return false;
        }
    }
    m_list.languages.push_back(lang.toStdString());
    for (auto& r : m_list.rows) r.texts.resize(m_list.languages.size());
    refreshLanguageBox();
    rebuildTable();
    return true;
}

void AlarmTextListDialog::AddMissingRows()
{
    int added = 0;
    for (const QString& name : m_alarmNames) {
        const QString id = name.trimmed();
        if (id.isEmpty() || ladderapp::FindAlarmTextRow(m_list, id.toStdString()) != nullptr)
            continue;
        AlarmTextListRow row;
        row.id = id.toStdString();
        row.texts.assign(m_list.languages.size(), std::string());
        m_list.rows.push_back(std::move(row));
        ++added;
    }
    rebuildTable();
    setStatus(added == 0 ? tr("没有缺行。") : tr("补了 %1 行空文本。").arg(added), false);
}

void AlarmTextListDialog::RemoveUnusedRows()
{
    const std::size_t before = m_list.rows.size();
    m_list.rows.erase(
        std::remove_if(m_list.rows.begin(), m_list.rows.end(),
                       [this](const AlarmTextListRow& r) {
                           return !IsKnown(m_alarmNames, QString::fromStdString(r.id));
                       }),
        m_list.rows.end());
    rebuildTable();
    setStatus(tr("删掉了 %1 行未使用的文本（点「确定」才写入工程）。")
                  .arg(before - m_list.rows.size()),
              false);
}

void AlarmTextListDialog::readTable()
{
    m_list.defaultLanguage = m_defaultLang->text().trimmed().toStdString();
    m_list.rows.clear();
    for (int r = 0; r < m_table->rowCount(); ++r) {
        AlarmTextListRow row;
        if (auto* it = m_table->item(r, kColId)) row.id = it->text().trimmed().toStdString();
        if (auto* it = m_table->item(r, kColDefault))
            row.text = it->text().trimmed().toStdString();
        row.texts.assign(m_list.languages.size(), std::string());
        for (std::size_t i = 0; i < m_list.languages.size(); ++i) {
            if (auto* it = m_table->item(r, kFirstLanguage + int(i)))
                row.texts[i] = it->text().trimmed().toStdString();
        }
        m_list.rows.push_back(std::move(row));
    }
}

void AlarmTextListDialog::rebuildTable()
{
    const QString defaultCode = QString::fromStdString(m_list.defaultLanguage);
    QStringList headers;
    headers << tr("报警 / ID")
            << (defaultCode.isEmpty() ? tr("缺省文本")
                                      : tr("缺省文本（%1）").arg(defaultCode));
    for (const auto& lang : m_list.languages)
        headers << QString::fromStdString(lang);
    m_table->setColumnCount(static_cast<int>(headers.size()));
    m_table->setHorizontalHeaderLabels(headers);
    m_table->setRowCount(static_cast<int>(m_list.rows.size()));
    for (int r = 0; r < static_cast<int>(m_list.rows.size()); ++r) {
        const AlarmTextListRow& row = m_list.rows[std::size_t(r)];
        const QString id = QString::fromStdString(row.id);
        auto* idItem = new QTableWidgetItem(id);
        idItem->setFlags(idItem->flags() & ~Qt::ItemIsEditable);
        if (!IsKnown(m_alarmNames, id)) {
            idItem->setForeground(QBrush(QColor(QStringLiteral("#b08050"))));
            idItem->setToolTip(tr("报警表里没有这个 ID（报警已改名或删除的旧行）"));
        }
        m_table->setItem(r, kColId, idItem);
        m_table->setItem(r, kColDefault,
                         new QTableWidgetItem(QString::fromStdString(row.text)));
        for (std::size_t i = 0; i < m_list.languages.size(); ++i) {
            const QString text =
                i < row.texts.size() ? QString::fromStdString(row.texts[i]) : QString();
            m_table->setItem(r, kFirstLanguage + int(i), new QTableWidgetItem(text));
        }
    }
    for (int c = kColDefault; c < m_table->columnCount(); ++c)
        m_table->horizontalHeader()->setSectionResizeMode(c, QHeaderView::Stretch);
}

void AlarmTextListDialog::refreshLanguageBox()
{
    const QString typed = m_language->currentText();
    const QSignalBlocker blocker(m_language);
    m_language->clear();
    for (const auto& lang : m_list.languages)
        m_language->addItem(QString::fromStdString(lang));
    m_language->setEditText(typed);
}

void AlarmTextListDialog::addLanguageClicked()
{
    const QString code = m_language->currentText().trimmed();
    QString why;
    if (!AddLanguage(code, &why)) {
        setStatus(why, true);
        return;
    }
    m_language->setEditText(QString());
    setStatus(tr("已添加语言列「%1」。").arg(code), false);
}

void AlarmTextListDialog::removeLanguageClicked()
{
    readTable();
    const QString code = m_language->currentText().trimmed();
    for (std::size_t i = 0; i < m_list.languages.size(); ++i) {
        if (!SameCode(code, QString::fromStdString(m_list.languages[i]))) continue;
        m_list.languages.erase(m_list.languages.begin() + std::ptrdiff_t(i));
        for (auto& r : m_list.rows) {
            if (i < r.texts.size()) r.texts.erase(r.texts.begin() + std::ptrdiff_t(i));
        }
        refreshLanguageBox();
        rebuildTable();
        m_language->setEditText(QString());
        setStatus(tr("删掉了语言列「%1」（点「确定」才写入工程）。").arg(code), false);
        return;
    }
    setStatus(tr("语言「%1」不在附加语言里").arg(code), true);
}

void AlarmTextListDialog::collectAndAccept()
{
    readTable();
    // 整行都没有文字的不要落盘：打开一次再确定不该给工程加一串空 ID。
    m_list.rows.erase(std::remove_if(m_list.rows.begin(), m_list.rows.end(),
                                     [](const AlarmTextListRow& r) {
                                         return QString::fromStdString(r.id).trimmed().isEmpty() ||
                                                !RowHasText(r);
                                     }),
                      m_list.rows.end());
    std::string why;
    if (!ladderapp::ValidateAlarmTextList(m_list, why)) {
        setStatus(tr("未写入：%1").arg(QString::fromStdString(why)), true);
        return;
    }
    accept();
}

void AlarmTextListDialog::setStatus(const QString& text, bool error)
{
    m_status->setText(text);
    m_status->setStyleSheet(error ? QStringLiteral("color:#e06c6c;")
                                  : QStringLiteral("color:#6aa86a;"));
}
