#ifndef WECHATBRIDGE_H
#define WECHATBRIDGE_H
#include <QObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QJsonObject>
#include <QJsonArray>
#include <QTimer>
#include <QString>
#include <QMap>
#include "MVAIChat_global.h"

class MVAICHAT_EXPORT WechatBridge : public QObject
{
    Q_OBJECT
public:
    explicit WechatBridge(QObject *parent = nullptr);
    ~WechatBridge();

    void start();
    void stop();
    void login();
    void logout();
    void sendMessage(const QString &toUserId, const QString &text, const QString &contextToken = QString());
    void sendFileMessage(const QString &toUserId, const QString &filePath, const QString &fileName = QString(), const QString &contextToken = QString());

    // 获取用户配置（含 typing_ticket）
    void fetchUserConfig(const QString &ilinkUserId, const QString &contextToken);
    // 发送打字指示（status: 1=开始, 2=取消）
    void sendTypingIndicator(const QString &toUserId, int status);
    // 获取缓存的 typing_ticket
    QString typingTicketForUser(const QString &userId) const { return m_typingTicketCache.value(userId).ticket; }

    QString status() const { return m_status; }
    QString lastError() const { return m_lastError; }
    QString loggedInUser() const { return m_loggedInUser; }
    QString qrcodeData() const { return m_qrcodeData; }
    qint64 lastEventAt() const { return m_lastEventAt; }

Q_SIGNALS:
    void statusChanged(const QString &status);
    void qrcodeReady(const QString &dataUrl);
    void loginSuccess(const QString &accountId);
    void messageReceived(const QString &from, const QString &fromId,
                         const QString &text, const QString &room, const QString &roomId,
                         qint64 timestamp, const QString &contextToken);
    void attachmentReceived(const QString &fromId, const QString &filePath,
                            const QString &fileName, int mediaType);
    void messageSendFailed(const QString &to, const QString &text, const QString &error);
    void errorOccurred(const QString &message);
    void logMessage(const QString &message);
    void verifyCodeRequired(const QString &message);

private:
    void tryRestoreSession();
    void requestQRCode();
    void pollQRStatus();
    void startPolling();
    void stopPolling();
    void pollLoop();

    // 通知服务器 bot 在线/离线状态（best-effort，失败仅打日志）
    void notifyStart();
    void notifyStop();

    void requestUploadUrl(const QString &toUserId, const QString &filePath,
                          const QString &fileName, const QByteArray &fileData,
                          int mediaType, const QJsonObject &fileInfo,
                          const QString &contextToken = QString());
    void doUploadAndSendFile(const QString &toUserId, const QString &filePath,
                              const QString &fileName, const QByteArray &encryptedData,
                              const QByteArray &aesKey, int mediaType,
                              const QString &uploadFullUrl, const QString &uploadParam,
                              const QString &thumbUploadParam, int rawSize,
                              const QString &filekey,
                              const QString &contextToken = QString());
    void startCdnUploadWithRetry(const QString &cdnUrl,
                                  const QByteArray &encryptedData,
                                  const QString &toUserId, const QString &fileName,
                                  const QByteArray &aesKey, int mediaType,
                                  int rawSize, int retryCount,
                                  const QString &contextToken = QString());

    // CDN download for incoming attachments
    void processAttachmentItem(const QJsonObject &item, const QString &fromUserId,
                                const QString &fromName, const QString &roomName,
                                const QString &roomId, qint64 timestamp,
                                bool textAlreadyEmitted = false);
    void downloadCdnContent(const QString &encryptQueryParam, const QString &fullUrl,
                            const QByteArray &aesKey,
                            const QString &fileName, int mediaType,
                            const QString &fromUserId, const QString &fromName,
                            const QString &roomName, const QString &roomId, qint64 timestamp,
                            bool suppressMessageReceived = false);

    QString tempDir() const;
    QString saveAttachmentToTemp(const QByteArray &data, const QString &fileName);

    // Media type constants
    enum MediaType { MediaImage = 2, MediaVoice = 3, MediaFile = 4, MediaVideo = 5 };

    QNetworkReply *apiPost(const QString &baseUrl, const QString &endpoint,
                           const QJsonObject &body, const QString &token, int timeout = 15000);
    QNetworkReply *apiGet(const QString &baseUrl, const QString &endpoint,
                          const QString &token, int timeout = 15000);
    QNetworkRequest buildRequest(const QUrl &url, const QString &token) const;
    QJsonObject buildBaseInfo() const;

    void saveAccount(const QString &accountId, const QJsonObject &data);
    QJsonObject loadAccount(const QString &accountId) const;
    QStringList listAccountIds() const;
    void registerAccountId(const QString &id);
    QString loadBuf(const QString &accountId) const;
    void saveBuf(const QString &accountId, const QString &buf);
    void saveContextToken(const QString &fromUserId, const QString &token);
    QString loadRouteTag() const;

    void setStatus(const QString &s);
    void appendLog(const QString &msg);
    static QString qrImageToDataUrl(const QString &text, int size = 300);

    QNetworkAccessManager *m_nam{nullptr};
    QTimer *m_pollTimer{nullptr};
    QTimer *m_qrPollTimer{nullptr};

    QString m_status{"off"};
    QString m_lastError;
    QString m_loggedInUser;
    QString m_qrcodeData;

    QString m_accountId;
    QString m_token;
    QString m_baseUrl;
    QString m_cdnBaseUrl;
    QString m_userId;
    QString m_getUpdatesBuf;

    QString m_qrcodeKey;
    QString m_verifyCode;
    bool m_qrScanned{false};
    int m_qrRefreshCount{0};

    int m_pollCount{0};
    bool m_pollRunning{false};

    QNetworkReply *m_activeReply{nullptr};

    int m_nextPollTimeoutMs{35000};

    // ── 参考 monitor.ts + session-guard.ts：连续失败计数 + 退避 + 1h 暂停 ──
    int m_consecutiveFailures{0};
    qint64 m_sessionPauseUntil{0};   // 毫秒时间戳，0=未暂停
    static constexpr int MAX_CONSECUTIVE_FAILURES = 3;
    static constexpr int BACKOFF_DELAY_MS = 30'000;
    static constexpr int RETRY_DELAY_MS = 2'000;
    static constexpr int SESSION_PAUSE_DURATION_MS = 60 * 60 * 1000;  // 1 小时

    // ── Typing ticket 缓存（参考 config-cache.ts） ──
    struct TypingTicketEntry {
        QString ticket;
        qint64 nextFetchAt = 0;        // 下次可获取的时间戳 (epoch ms)
        int retryDelayMs = 2000;       // 当前退避延迟
        bool everSucceeded = false;    // 是否曾经成功获取过
    };
    QMap<QString, TypingTicketEntry> m_typingTicketCache;
    static constexpr int CONFIG_CACHE_TTL_MS = 24 * 60 * 60 * 1000;          // 24h
    static constexpr int CONFIG_CACHE_INITIAL_RETRY_MS = 2'000;
    static constexpr int CONFIG_CACHE_MAX_RETRY_MS = 60 * 60 * 1000;         // 1h

    // ── context_token 内存缓存（参考 inbound.ts） ──
    QMap<QString, QString> m_contextTokenCache;  // userId → context_token
    void restoreContextTokens();
    QString getContextToken(const QString &userId) const;

    // ── 待重发消息队列（context_token 无效时缓存，等新 token 到达后丢弃旧消息） ──
    struct PendingMessage {
        QString toUserId;
        QString text;
    };
    QList<PendingMessage> m_pendingMessages;
    void flushPendingMessages(const QString &userId);

    // ── 最后活跃时间戳 ──
    qint64 m_lastEventAt{0};

    // SKRouteTag 缓存（参考 api.ts loadConfigRouteTag）
    QString m_routeTag;
    // ── app 标识配置（可被 app-config.json 覆盖，参考 api.ts readPackageJson） ──
    QString m_appId{QStringLiteral("bot")};
    QString m_clientVersion{QStringLiteral("132100")};
    void loadAppConfig();

    static const QString FIXED_BASE_URL;
    static const int POLL_TIMEOUT;

    QString stateDir() const;
    QString accountsDir() const;
    QString bufFilePath(const QString &accountId) const;
};
#endif // WECHATBRIDGE_H
