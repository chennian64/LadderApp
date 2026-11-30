#pragma once
// 内置离线帮助系统与 IEC 61131-3 参考手册（对齐 CODESYS 帮助系统，盘点文档 §4.5）：
//   · 离线可用，零外部浏览器/网络依赖；
//   · 覆盖快速入门、IEC 61131-3 编程语言与快捷键、标准库/运动控制指令速查、
//     设备管理与通信协议、在线调试/Trace/报警/配方/可视化、静态分析/单元测试/工程保护；
//   · 支持按标题、关键字与正文全文实时检索过滤，并高亮命中条目。
#include <QDialog>
#include <QString>
#include <QStringList>
#include <QVector>

class QLabel;
class QLineEdit;
class QListWidget;
class QTextBrowser;

struct HelpTopic {
    QString id;
    QString category;
    QString title;
    QStringList keywords;
    QString htmlBody;
};

// 返回全部内置离线帮助主题（纯函数，自检与对话框共用）
const QVector<HelpTopic>& BuiltinHelpTopics();

// 按关键字过滤主题下标（空关键字返回全部；大小写不敏感匹配标题/分类/关键字/正文）
QVector<int> FilterHelpTopics(const QString& query);

class HelpManualDialog : public QDialog
{
    Q_OBJECT
public:
    explicit HelpManualDialog(const QString& initialTopicId = QString(),
                              QWidget* parent = nullptr);

    void SelectTopic(const QString& topicId);
    void SetSearchQuery(const QString& query);

private:
    void rebuildTopicList();
    void showTopicRow(int row);

    QLineEdit* m_search{nullptr};
    QLabel* m_countLabel{nullptr};
    QListWidget* m_topicList{nullptr};
    QTextBrowser* m_browser{nullptr};
    QVector<int> m_visibleIndices;
};
