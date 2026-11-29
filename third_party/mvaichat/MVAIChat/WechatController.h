#ifndef WECHATCONTROLLER_H
#define WECHATCONTROLLER_H

#include <QObject>
#include <QString>
#include <QPointer>
#include "WechatBridge.h"
#include "MVAIChat_global.h"
class QTimer;

/// 包装 WechatBridge，将 12 个 onWechat* 槽、6 个 start/stop/send/login/logout
/// 转发方法、13 个 _wechat* 成员字段集中到本类，对外暴露清晰的信号接口。
class MVAICHAT_EXPORT WechatController : public QObject
{
    Q_OBJECT
public:
    explicit WechatController(QObject* parent = nullptr);
    ~WechatController() override;

    void bind(WechatBridge* bridge);

    // 状态查询
    QString status() const;
    QString lastError() const;
    QString loggedInUser() const;
    QString qrcodeData() const;

    // 联系人和回复缓冲
    QString lastContactId() const { return _wechatLastContactId; }
    void setLastContactId(const QString& id) { _wechatLastContactId = id; }
    void clearLastContactId() { _wechatLastContactId.clear(); }

    // 当前对话的 context_token（参考 TS 版本：在 deliver 闭包中捕获，确保回复时使用同一条消息的 token）
    QString currentContextToken() const { return _wechatCurrentContextToken; }
    void setCurrentContextToken(const QString& token) { _wechatCurrentContextToken = token; }
    void clearCurrentContextToken() { _wechatCurrentContextToken.clear(); }

    // 配置
    bool isEnabled() const { return _wechatEnabled; }
    void setEnabled(bool v) { _wechatEnabled = v; }
    bool autoStart() const { return _wechatAutoStart; }
    void setAutoStart(bool v) { _wechatAutoStart = v; }
    bool mode() const { return _wechatMode; }
    void setMode(bool v) { _wechatMode = v; }
    bool bashAlwaysAllow() const { return _wechatBashAlwaysAllow; }
    void setBashAlwaysAllow(bool v) { _wechatBashAlwaysAllow = v; }
    bool isPendingReply() const { return _wechatPendingReply; }
    void setPendingReply(bool v) { _wechatPendingReply = v; }

    // 操作
    void start();
    void stop();
    void login();
    void logout();
    void sendMessage(const QString& toId, const QString& text, const QString& contextToken = QString());
    void sendFile(const QString& toId, const QString& filePath, const QString& contextToken = QString());
    /// 解析 MEDIA: / [文件:] 引用后调用 sendMessage/sendFile，使用当前 contextToken。
    /// 调用前后由调用方维护 typing 指示。
    void sendReply(const QString& toId, const QString& text);
    // 打字指示器
    void startTyping(const QString& toId)  { if (_bridge) _bridge->sendTypingIndicator(toId, 1); }
    void stopTyping(const QString& toId)   { if (_bridge) _bridge->sendTypingIndicator(toId, 2); }
    /// "对方正在输入" keepalive：5s 周期重发 typing 指示。
    void startTypingKeepalive(const QString& userId);
    void stopTypingKeepalive();
    QString typingUserId() const { return _typingUserId; }

    // Bash/Outside 确认
    bool hasPendingBash() const { return !_wechatPendingBashId.isEmpty(); }
    bool hasPendingOutside() const { return !_wechatPendingOutsideId.isEmpty(); }
    QString pendingBashId() const { return _wechatPendingBashId; }
    QString pendingBashCmd() const { return _wechatPendingBashCmd; }
    QString pendingOutsideId() const { return _wechatPendingOutsideId; }
    void setPendingBash(const QString& id, const QString& cmd) {
        _wechatPendingBashId = id; _wechatPendingBashCmd = cmd;
    }
    void clearPendingBash() { _wechatPendingBashId.clear(); _wechatPendingBashCmd.clear(); }
    void clearPendingOutside() { _wechatPendingOutsideId.clear(); }
    void setPendingOutside(const QString& id) { _wechatPendingOutsideId = id; }

    // 子代理权限确认（参考 Bash/Outside 模式）
    QString pendingSubagentId() const { return _wechatPendingSubagentId; }
    void setPendingSubagent(const QString& id) { _wechatPendingSubagentId = id; }
    void clearPendingSubagent() { _wechatPendingSubagentId.clear(); }
    bool hasPendingSubagent() const { return !_wechatPendingSubagentId.isEmpty(); }

Q_SIGNALS:
    void statusChanged(const QString& s);
    void messageReceived(const QString& from, const QString& fromId,
                         const QString& text, const QString& room, const QString& roomId,
                         qint64 timestamp, const QString& contextToken);
    void messageSendFailed(const QString& to, const QString& text, const QString& error);
    void qrcodeReady(const QString& dataUrl);
    void loginSuccess(const QString& accountId);
    void errorOccurred(const QString& msg);
    void logMessage(const QString& msg);
    /// 收到附件（图片等），mediaType: 1=文件 2=图片 3=语音 4=视频
    void attachmentReceived(const QString& fromId, const QString& filePath,
                            const QString& fileName, int mediaType);
    /// 微信要求输入验证码
    void verifyCodeRequired(const QString& message);

private slots:
    void onStatusChanged(const QString& s);
    void onMessageReceived(const QString& from, const QString& fromId,
                           const QString& text, const QString& room, const QString& roomId,
                           qint64 timestamp, const QString& contextToken);
    void onError(const QString& message);
    void onLoginSuccess(const QString& accountId);
    void onQrcodeReady(const QString& dataUrl);
    void onLogMessage(const QString& message);
    void onAttachmentReceived(const QString& fromId, const QString& filePath,
                              const QString& fileName, int mediaType);

private:
    QPointer<WechatBridge> _bridge;
    QString _wechatLastContactId;
    QString _wechatCurrentContextToken;  // 当前对话绑定的 context_token
    bool _wechatEnabled{false};
    bool _wechatAutoStart{false};
    bool _wechatPendingReply{false};
    bool _wechatMode{false};
    bool _wechatBashAlwaysAllow{false};
    QString _wechatPendingBashId;
    QString _wechatPendingBashCmd;
    QString _wechatPendingOutsideId;
    QString _wechatPendingSubagentId;  // 子代理权限确认 ID
    QTimer* _typingTimer{nullptr};
    QString _typingUserId;
};

#endif // WECHATCONTROLLER_H
