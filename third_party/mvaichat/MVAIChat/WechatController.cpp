#include "WechatController.h"
#include "WechatBridge.h"
#include <QTimer>
#include <QFileInfo>
#include <QRegularExpression>

WechatController::WechatController(QObject* parent) : QObject(parent) {}

WechatController::~WechatController() {
    if (_bridge) _bridge->stop();
}

void WechatController::bind(WechatBridge* bridge) {
    if (_bridge == bridge) return;
    if (_bridge) _bridge->disconnect(this);
    _bridge = bridge;
    if (!_bridge) return;
    connect(_bridge, &WechatBridge::statusChanged, this, &WechatController::onStatusChanged);
    connect(_bridge, &WechatBridge::messageReceived, this, &WechatController::onMessageReceived);
    connect(_bridge, &WechatBridge::messageSendFailed, this, &WechatController::messageSendFailed);
    connect(_bridge, &WechatBridge::errorOccurred, this, &WechatController::onError);
    connect(_bridge, &WechatBridge::loginSuccess, this, &WechatController::onLoginSuccess);
    connect(_bridge, &WechatBridge::qrcodeReady, this, &WechatController::onQrcodeReady);
    connect(_bridge, &WechatBridge::logMessage, this, &WechatController::onLogMessage);
    connect(_bridge, &WechatBridge::attachmentReceived, this, &WechatController::onAttachmentReceived);
    connect(_bridge, &WechatBridge::verifyCodeRequired, this, &WechatController::verifyCodeRequired);
}

QString WechatController::status() const { return _bridge ? _bridge->status() : QStringLiteral("off"); }
QString WechatController::lastError() const { return _bridge ? _bridge->lastError() : QString(); }
QString WechatController::loggedInUser() const { return _bridge ? _bridge->loggedInUser() : QString(); }
QString WechatController::qrcodeData() const { return _bridge ? _bridge->qrcodeData() : QString(); }

void WechatController::start() { if (_bridge) _bridge->start(); }
void WechatController::stop() { if (_bridge) _bridge->stop(); }
void WechatController::login() { if (_bridge) _bridge->login(); }
void WechatController::logout() { if (_bridge) _bridge->logout(); }
void WechatController::sendMessage(const QString& toId, const QString& text, const QString& contextToken) {
    if (_bridge) _bridge->sendMessage(toId, text, contextToken);
}
void WechatController::sendFile(const QString& toId, const QString& filePath, const QString& contextToken) {
    if (_bridge) _bridge->sendFileMessage(toId, filePath, QString(), contextToken);
}

void WechatController::sendReply(const QString& toId, const QString& text) {
    if (!_bridge) return;
    // 按 openclaw-weixin 官方格式：独立一行的 MEDIA: 指令
    static QRegularExpression mediaRefRe(QStringLiteral("(?:^|\\n)\\s*MEDIA:\\s*(\\S+)\\s*(?:\\n|$)"));
    auto match = mediaRefRe.match(text);
    if (match.hasMatch()) {
        QString filePath = match.captured(1).trimmed();
        QFileInfo fi(filePath);
        if (fi.exists() && fi.isFile()) {
            QString cleanText = text;
            cleanText.remove(mediaRefRe);
            cleanText = cleanText.trimmed();
            sendFile(toId, filePath, _wechatCurrentContextToken);
            if (!cleanText.isEmpty())
                sendMessage(toId, cleanText, _wechatCurrentContextToken);
            return;
        }
    }
    // 向下兼容：[文件:/path] / [图片:/path] 等格式
    static QRegularExpression compatRefRe(QStringLiteral("(?:^|\\n)\\s*\\[(?:文件|图片|附件|语音|视频):\\s*(\\S+)\\]"));
    auto compatMatch = compatRefRe.match(text);
    if (compatMatch.hasMatch()) {
        QString filePath = compatMatch.captured(1).trimmed();
        QFileInfo fi(filePath);
        if (fi.exists() && fi.isFile()) {
            QString cleanText = text;
            cleanText.remove(compatRefRe);
            cleanText = cleanText.trimmed();
            sendFile(toId, filePath, _wechatCurrentContextToken);
            if (!cleanText.isEmpty())
                sendMessage(toId, cleanText, _wechatCurrentContextToken);
            return;
        }
    }
    sendMessage(toId, text, _wechatCurrentContextToken);
}

void WechatController::startTypingKeepalive(const QString& userId) {
    if (!_bridge) return;
    stopTypingKeepalive();
    _typingUserId = userId;
    startTyping(userId);
    if (!_typingTimer) {
        _typingTimer = new QTimer(this);
        _typingTimer->setInterval(5000);
        connect(_typingTimer, &QTimer::timeout, this, [this]() {
            if (!_typingUserId.isEmpty() && _bridge)
                startTyping(_typingUserId);
        });
    }
    _typingTimer->start();
}

void WechatController::stopTypingKeepalive() {
    if (_typingTimer) _typingTimer->stop();
    if (!_typingUserId.isEmpty() && _bridge)
        stopTyping(_typingUserId);
    _typingUserId.clear();
}

void WechatController::onStatusChanged(const QString& s) { Q_EMIT statusChanged(s); }
void WechatController::onMessageReceived(const QString& from, const QString& fromId,
                                         const QString& text, const QString& room, const QString& roomId,
                                         qint64 timestamp, const QString& contextToken) {
    Q_EMIT messageReceived(from, fromId, text, room, roomId, timestamp, contextToken);
}
void WechatController::onError(const QString& message) { Q_EMIT errorOccurred(message); }
void WechatController::onLoginSuccess(const QString& accountId) { Q_EMIT loginSuccess(accountId); }
void WechatController::onQrcodeReady(const QString& dataUrl) { Q_EMIT qrcodeReady(dataUrl); }
void WechatController::onLogMessage(const QString& message) { Q_EMIT logMessage(message); }
void WechatController::onAttachmentReceived(const QString& fromId, const QString& filePath,
                                            const QString& fileName, int mediaType) {
    Q_EMIT attachmentReceived(fromId, filePath, fileName, mediaType);
}
