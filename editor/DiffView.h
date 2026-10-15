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
    const diffcore::Result &result() const { return m_result; }
    int stateOfRow(int row) const;
    int acceptOfRow(int row) const;
    int currentRow() const;
    void selectRow(int row);
    void acceptRow(int row);
    void rejectRow(int row);
    void acceptAll();
    void rejectAll();
    QString summaryText() const;

    // 回写出口。对侧的内嵌差异视图（NWL/CFC/SFC 三个 *EmbeddedDiffViewer）都有
    // Finish(bCommit)：对话框收尾时把"虚拟左序列"整表写回左对象。这里同形，但
    // 将"写回哪个文档"交给宿主 —— 视图本身只认行态与接受态。
    // 没设出口时“应用”按钮保持禁用：工程级比较的两份文件不是当前工程，没处可写。
    void setApplyHook(std::function<bool(const diffcore::Result &result, QString *why)> fn);
    bool hasApplyHook() const { return static_cast<bool>(m_applyHook); }
    // 走出口；成功才收起对话框（对侧 bCommit 就是这个语义）。
    bool applyNow();

    // Optional drill-down: once a provider is set, the "详情" button opens the
    // detail for the current row (the project compare uses it to open the
    // per-POU diff). The provider returns nullptr when the row has none.
    void setDetailProvider(std::function<QDialog *(int row)> fn);

    // 探针锚点（objectName：diffTable / diffSummary / diffNext / diffPrev /
    //   diffAccept / diffReject / diffAcceptAll / diffRejectAll / diffApply）
    QTableWidget *table() const { return m_table; }
    QLabel *summary() const { return m_summary; }

public slots:
    bool goNextDiff();
    bool goPrevDiff();

private:
    void refreshRow(int row);
    void refreshSummary();
    void updateButtons();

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
    QPushButton *m_accept{nullptr};
    QPushButton *m_reject{nullptr};
    QPushButton *m_acceptAll{nullptr};
    QPushButton *m_rejectAll{nullptr};
    QPushButton *m_apply{nullptr};
    std::function<QDialog *(int row)> m_detailProvider;
    std::function<bool(const diffcore::Result &, QString *)> m_applyHook;
};

#endif // DIFFVIEW_H
