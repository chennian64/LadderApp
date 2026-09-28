#pragma once
// 消息输出面板：编译/检查诊断列表（严重度图标 + 消息 + 定位）。
// 双击带定位的消息可跳转到对应编辑器行（ST/IL）。
#include <QTreeWidget>

class MessagePanel : public QTreeWidget
{
    Q_OBJECT
public:
    enum Severity { Info, Warning, Error };

    explicit MessagePanel(QWidget* parent = nullptr);

    void AddMessage(Severity sev, const QString& text, const QString& pou = QString(),
                    int line = 0);
    void Clear();

signals:
    // pou 非空且 line>0 时请求跳转
    void jumpRequested(const QString& pou, int line);
};
