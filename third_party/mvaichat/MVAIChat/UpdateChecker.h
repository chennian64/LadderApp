#ifndef UPDATECHECKER_H
#define UPDATECHECKER_H

#include <QObject>
#include <QString>
#include <QJsonObject>
#include <QPointer>
#include <QDateTime>
#include "MVAIChat_global.h"

class QFile;
class QCryptographicHash;
class QNetworkAccessManager;
class QNetworkReply;

/// GitHub Release 更新检查 + 下载安装。
/// 手动：设置页"检查更新"。自动：启动后节流检查（默认开，24h 内不重复，
/// 发现有新版才通知）。仓库地址/Token 走 textEditor 配置或 SecretStore，
/// 默认 chennian64/NewApp8；私有库需要 fine-grained token（Contents: Read）。
///
/// 下载安装（downloadAndInstall）：取本机可执行文件同名的资产 → 下载到临时目录
/// → 校验 size + sha256 digest → 静默运行 NSIS（/S）→ 安装完自动重启。
/// 校验失败一律不执行，宁可不更新也不装一个坏包。
class MVAICHAT_EXPORT UpdateChecker : public QObject
{
    Q_OBJECT
public:
    explicit UpdateChecker(QObject* parent = nullptr);

    /// 手动检查（忽略节流）。必须是 Q_INVOKABLE：前端"检查更新"经
    /// AIChatRender::checkForUpdate 走 QMetaObject::invokeMethod 按名字调进来，
    /// 普通 public 成员不在元对象里，会静默失败（表现为前端 20s 后报 timeout）。
    Q_INVOKABLE void checkNow();
    /// 启动时调用：updateAutoCheck 关闭或 24h 内已检查过则跳过
    void checkAutoThrottled();

    /// 下载上一次检查结果里的安装包，校验通过后静默安装并重启本程序。
    /// 同样必须 Q_INVOKABLE（前端按钮经 AIChatRender 按名字调进来）。
    Q_INVOKABLE void downloadAndInstall();

    static QString repoFromConfig();
    static bool autoCheckEnabled();

signals:
    /// {status:"update-available"|"up-to-date"|"error",
    ///  currentVersion, latestVersion, releaseName, releaseNotes, releaseUrl, error,
    ///  assetName, assetId, assetSize, assetDigest}
    void updateCheckFinished(const QJsonObject& result);

    /// 下载进度（total <= 0 表示总大小未知）
    void updateDownloadProgress(qint64 received, qint64 total);
    /// 下载/校验结束：ok=true 表示安装器已启动，本进程随后退出
    void updateDownloadFinished(bool ok, const QString& error);

private:
    void startCheck(bool manual);
    void handleReply(QNetworkReply* reply, bool manual);
    /// 在 release JSON 里挑出与当前可执行文件同名的资产，填进 result
    static void attachAsset(const QJsonObject& release, QJsonObject* result);
    void finishDownload(bool ok, const QString& error);
    /// 起一个隐藏窗口的 cmd：等本进程退出 → /S 静默安装 → 拉起本程序
    bool launchInstaller(const QString& setupPath);

    QNetworkAccessManager* _nam{nullptr};
    QPointer<QNetworkReply> _reply;
    QDateTime _lastNotify;

    QJsonObject _lastResult;          // 上一次检查结果（含资产信息）
    QPointer<QNetworkReply> _download;
    QFile* _downloadFile{nullptr};
    QCryptographicHash* _hasher{nullptr};
    QString _downloadPath;
};

#endif // UPDATECHECKER_H
