#ifndef DIFFVIEW_H
#define DIFFVIEW_H

#include <QDialog>
#include <QStringList>

#include <functional>

#include "DiffCore.h"

class QLabel;
class QPushButton;
class QTableWidget;

// Side-by-side diff view (CODESYS IEmbeddedDiffViewer / NWLEmbeddedDiffViewer:
// a two-pane control plus NextDiff/PrevDiff and per-slot accept/reject).
//
// The widget is deliberately generic: it renders an already-computed
// diffcore::Result plus one display string per item on each side, so the LD
// (and later FBD/SFC) adapters only have to produce keys and labels.
class DiffView : public QDialog
{
    Q_OBJECT
public:
    DiffView(const diffcore::Result &result,
             const QStringList &leftTexts,
             const QStringList &rightTexts,
             const QString &leftLabel,
             const QString &rightLabel,
             QWidget *parent = nullptr);

    int diffCount() const { return m_result.diffCount(); }
    int rowCount() const { return static_cast<int>(m_result.rows.size()); }
    int stateOfRow(int row) const;
    int currentRow() const;
    void selectRow(int row);
    void acceptRow(int row);
    void rejectRow(int row);
    QString summaryText() const;

    // Optional drill-down: once a provider is set, the "详情" button opens the
    // detail for the current row (the project compare uses it to open the
    // per-POU diff). The provider returns nullptr when the row has none.
    void setDetailProvider(std::function<QDialog *(int row)> fn);

    // 探针锚点（objectName：diffTable / diffSummary / diffNext / diffPrev）
    QTableWidget *table() const { return m_table; }
    QLabel *summary() const { return m_summary; }

public slots:
    bool goNextDiff();
    bool goPrevDiff();

private:
    void refreshRow(int row);
    void refreshSummary();

    diffcore::Result m_result;
    QStringList m_leftTexts;
    QStringList m_rightTexts;
    QString m_leftLabel;
    QString m_rightLabel;
    QTableWidget *m_table{nullptr};
    QLabel *m_summary{nullptr};
    QPushButton *m_prev{nullptr};
    QPushButton *m_next{nullptr};
    QPushButton *m_detail{nullptr};
    std::function<QDialog *(int row)> m_detailProvider;
};

#endif // DIFFVIEW_H
