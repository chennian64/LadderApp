#ifndef LOCALFILESCHEMEHANDLER_H
#define LOCALFILESCHEMEHANDLER_H

#include <QWebEngineUrlSchemeHandler>

class QWebEngineProfile;

// mvimg:// 自定义 scheme：ai_chat.html 从 qrc: 加载，属于独立 origin，
// Chromium 禁止其加载 file:// 子资源（LocalContentCanAccessFileUrls 只对
// file:// origin 生效），因此落盘的聊天图片改由浏览器进程侧的 handler
// 按白名单代读并以 mvimg://img/<原始路径> 提供给页面。
class LocalFileSchemeHandler : public QWebEngineUrlSchemeHandler
{
    Q_OBJECT
public:
    explicit LocalFileSchemeHandler(QObject *parent = nullptr);
    void requestStarted(QWebEngineUrlRequestJob *job) override;

    // scheme 注册必须在 QtWebEngine 初始化（首个 QWebEngineProfile 创建）之前；
    // Q_COREAPP_STARTUP_FUNCTION 已保证，重复调用是 no-op
    static void registerScheme();
    // 每个 profile 调一次即可，重复调用是 no-op
    static void installOnProfile(QWebEngineProfile *profile);
};

#endif // LOCALFILESCHEMEHANDLER_H
