#pragma once
// MVAIChatEmbed.h：供宿主 IDE（如 LadderApp）进程内深度嵌入 MVAIChat 的隔离门面。
// 本头不暴露 AIChatDialog.h / MVUtil / MDialog / MarkdownRender，彻底消除：
//   1) MDialog 同名类符号冲突
//   2) AIChatDialog sizeof ABI 宏同步约束
//   3) 宿主对 MVUtilAI / MarkdownRender 头文件路径的传递依赖

#include <QObject>
#include <QString>
#include "MVAIChat_global.h"
#include "IHostToolEngine.h"

class QWidget;
class AIChatDialog;

class MVAICHAT_EXPORT MVAIChatPanelHost : public QObject {
    Q_OBJECT
public:
    explicit MVAIChatPanelHost(QObject* parent = nullptr);
    ~MVAIChatPanelHost() override;

    // 注入宿主领域工具引擎（例如 LadderApp 的 EditorPlcToolEngine）
    void setHostToolEngine(IHostToolEngine* engine);

    // 创建可直接放入 QDockWidget::setWidget(...) 的嵌入式 AI 面板控件（跳过 MDialog 弹窗与模态循环）。
    // 幂等：重复调用返回已创建的常驻控件。
    QWidget* createEmbeddedWidget(QWidget* parent = nullptr,
                                  const QString& langContext = QStringLiteral("IEC 61131-3 ST"));

    // 同步宿主工程目录与深浅主题
    void setProjectDir(const QString& dir);
    void setDarkTheme(bool dark);

    // 宿主窗口关闭时调用，安全停止在途会话并持久化对话记录
    void shutdown();

Q_SIGNALS:
    void insertCodeRequested(const QString& code);

private:
    AIChatDialog* m_dlg = nullptr;
    QWidget* m_embeddedWidget = nullptr;
    IHostToolEngine* m_hostEngine = nullptr;
};
