#include "UpdateChecker.h"
#include "Config.hpp"
#include "SecretStore.h"
#include <QNetworkAccessManager>
#include <QNetworkProxyFactory>
#include <QNetworkRequest>
#include <QNetworkReply>
#include <QVersionNumber>
#include <QCoreApplication>
#include <QDateTime>
#include <QJsonDocument>
#include <QJsonArray>
#include <QCryptographicHash>
#include <QStandardPaths>
#include <QFileInfo>
#include <QDir>
#include <QFile>
#include <QProcess>
#include <QTextStream>
#include <QTimer>
#include <QLoggingCategory>

#ifdef Q_OS_WIN
#  define NOMINMAX
#  include <windows.h>   // CREATE_NO_WINDOW：隐藏更新用的 cmd 窗口
#endif

namespace {
constexpr int kTimeoutMs = 8000;
// 下载超时按"多久没收到数据"算（transferTimeout 的语义），不是总时长：
// 168MB/387MB 的安装包慢速链路要下很久，卡死才该中断。
constexpr int kDownloadIdleMs = 30000;
constexpr int kThrottleHours = 24;

/// 私有仓库的 PAT。优先专用名 update_token（只读、只授权本仓库），再回退
/// github_token —— 后者是 bash 里推代码/发版用的写凭据，不该被每台机器
/// 都用来跑更新检查。两者都可以由凭据卡（request_secret）存下，省掉在
/// 配置文件里留明文 PAT。
QString authToken()
{
    Configuration cfg(QStringLiteral("textEditor"), true);
    QString token = cfg.getString(QStringLiteral("updateToken")).trimmed();
    if (token.isEmpty())
        token = SecretStore::self()->valueForName(QStringLiteral("update_token")).trimmed();
    if (token.isEmpty())
        token = SecretStore::self()->valueForName(QStringLiteral("github_token")).trimmed();
    return token;
}

/// Qt NAM 默认不走系统代理；内网代理环境下不显式设置请求直接失败
/// （与 models catalog 拉取同款处理）
void applySystemProxy(QNetworkAccessManager* nam, const QUrl& url)
{
    const auto proxies = QNetworkProxyFactory::systemProxyForQuery(QNetworkProxyQuery{url});
    if (!proxies.isEmpty() && proxies.constFirst().type() != QNetworkProxy::NoProxy)
        nam->setProxy(proxies.constFirst());
}
}

UpdateChecker::UpdateChecker(QObject* parent)
    : QObject(parent)
{
}

QString UpdateChecker::repoFromConfig()
{
    Configuration cfg(QStringLiteral("textEditor"), true);
    const QString repo = cfg.getString(QStringLiteral("updateRepo"),
                                       QStringLiteral("chennian64/NewApp8")).trimmed();
    if (repo.startsWith(QStringLiteral("https://github.com/")))
        return repo.mid(QStringLiteral("https://github.com/").size());
    return repo;
}

bool UpdateChecker::autoCheckEnabled()
{
    Configuration cfg(QStringLiteral("textEditor"), true);
    return cfg.getString(QStringLiteral("updateAutoCheck"), QStringLiteral("true")) != QStringLiteral("false");
}

void UpdateChecker::checkAutoThrottled()
{
    if (!autoCheckEnabled()) return;
    Configuration cfg(QStringLiteral("textEditor"), true);
    const qint64 last = cfg.getInt64(QStringLiteral("lastUpdateCheck"), 0);
    if (last > 0 && QDateTime::currentSecsSinceEpoch() - last < kThrottleHours * 3600)
        return;
    startCheck(false);
}

void UpdateChecker::checkNow()
{
    startCheck(true);
}

void UpdateChecker::startCheck(bool manual)
{
    if (_reply) return;   // 单飞：检查中忽略后续请求

    const QString repo = repoFromConfig();
    if (repo.isEmpty()) {
        if (manual)
            Q_EMIT updateCheckFinished(QJsonObject{
                {QStringLiteral("status"), QStringLiteral("error")},
                {QStringLiteral("error"), QStringLiteral("repo not configured")}});
        return;
    }

    {
        Configuration cfg(QStringLiteral("textEditor"), true);
        cfg.set(QStringLiteral("lastUpdateCheck"), QDateTime::currentSecsSinceEpoch());
    }

    _nam = new QNetworkAccessManager(this);
    applySystemProxy(_nam, QUrl(QStringLiteral("https://api.github.com")));

    QNetworkRequest req(QUrl(QStringLiteral("https://api.github.com/repos/%1/releases/latest").arg(repo)));
    // GitHub API 无 User-Agent 直接 403
    req.setRawHeader("User-Agent", "MVisionAIAgent");
    req.setRawHeader("Accept", "application/vnd.github+json");
    req.setTransferTimeout(kTimeoutMs);
    // 私有仓库：匿名访问 releases/latest 只会拿到 403，必须带 token。
    const QString token = authToken();
    if (!token.isEmpty())
        req.setRawHeader("Authorization", QByteArray("Bearer ") + token.toUtf8());

    _reply = _nam->get(req);
    connect(_reply, &QNetworkReply::finished, this, [this, reply = _reply, manual]() {
        handleReply(reply, manual);
    });
}

void UpdateChecker::handleReply(QNetworkReply* reply, bool manual)
{
    if (!reply) return;
    QJsonObject result;
    const QString current = QCoreApplication::applicationVersion();

    if (reply->error() != QNetworkReply::NoError) {
        qWarning() << "UpdateChecker:" << reply->errorString();
        result[QStringLiteral("status")] = QStringLiteral("error");
        result[QStringLiteral("error")] = reply->errorString();
    } else {
        const auto doc = QJsonDocument::fromJson(reply->readAll());
        const auto obj = doc.object();
        const bool draft = obj.value(QStringLiteral("draft")).toBool();
        const bool prerelease = obj.value(QStringLiteral("prerelease")).toBool();
        QString tag = obj.value(QStringLiteral("tag_name")).toString();
        if (tag.startsWith(QLatin1Char('v'), Qt::CaseInsensitive))
            tag = tag.mid(1);
        const auto latest = QVersionNumber::fromString(tag);
        const auto cur = QVersionNumber::fromString(current);
        if (draft || prerelease || tag.isEmpty() || latest.isNull()) {
            result[QStringLiteral("status")] = QStringLiteral("up-to-date");
        } else if (QVersionNumber::compare(latest, cur) > 0) {
            result[QStringLiteral("status")] = QStringLiteral("update-available");
            result[QStringLiteral("latestVersion")] = tag;
            result[QStringLiteral("releaseName")] = obj.value(QStringLiteral("name")).toString();
            result[QStringLiteral("releaseNotes")] = obj.value(QStringLiteral("body")).toString();
            result[QStringLiteral("releaseUrl")] = obj.value(QStringLiteral("html_url")).toString();
            attachAsset(obj, &result);
        } else {
            result[QStringLiteral("status")] = QStringLiteral("up-to-date");
        }
    }
    result[QStringLiteral("currentVersion")] = current;
    _lastResult = result;

    reply->deleteLater();
    if (_nam) {
        _nam->deleteLater();
        _nam = nullptr;
    }
    _reply = nullptr;

    // 自动检查只打扰"有新版本"的用户；错误一律静默（手动检查回给前端展示）
    if (manual || result.value(QStringLiteral("status")).toString() == QStringLiteral("update-available")) {
        if (_lastNotify.isValid() &&
            _lastNotify.secsTo(QDateTime::currentDateTime()) < 5)
            return;   // 手动+自动检查撞车，5s 内去重
        _lastNotify = QDateTime::currentDateTime();
        Q_EMIT updateCheckFinished(result);
    }
}

void UpdateChecker::attachAsset(const QJsonObject& release, QJsonObject* result)
{
    // 资产名形如 MVisionAIAgent-6.7.0.0916-setup.exe；两个程序共用同一个仓库，
    // 必须按本机 exe 名挑，否则 FlowSystem 会装上 Agent 的安装包。
    const QString exe = QFileInfo(QCoreApplication::applicationFilePath()).completeBaseName();
    const QJsonArray assets = release.value(QStringLiteral("assets")).toArray();
    for (const auto& value : assets) {
        const QJsonObject asset = value.toObject();
        const QString name = asset.value(QStringLiteral("name")).toString();
        if (!name.endsWith(QStringLiteral(".exe"), Qt::CaseInsensitive)) continue;
        if (!name.startsWith(exe, Qt::CaseInsensitive)) continue;
        result->insert(QStringLiteral("assetName"), name);
        result->insert(QStringLiteral("assetId"),
                       QString::number(asset.value(QStringLiteral("id")).toVariant().toLongLong()));
        result->insert(QStringLiteral("assetSize"),
                       asset.value(QStringLiteral("size")).toVariant().toLongLong());
        result->insert(QStringLiteral("assetDigest"), asset.value(QStringLiteral("digest")).toString());
        return;
    }
}

void UpdateChecker::downloadAndInstall()
{
    if (_download) return;   // 单飞：下载中忽略重复点击

    const QString assetId = _lastResult.value(QStringLiteral("assetId")).toString();
    const QString assetName = _lastResult.value(QStringLiteral("assetName")).toString();
    if (assetId.isEmpty() || assetName.isEmpty()) {
        Q_EMIT updateDownloadFinished(false, QStringLiteral("no update package, check for updates first"));
        return;
    }
    const QString repo = repoFromConfig();
    if (repo.isEmpty()) {
        Q_EMIT updateDownloadFinished(false, QStringLiteral("repo not configured"));
        return;
    }

    _downloadPath = QDir(QStandardPaths::writableLocation(QStandardPaths::TempLocation))
                        .filePath(QFileInfo(assetName).fileName());
    _downloadFile = new QFile(_downloadPath, this);
    if (!_downloadFile->open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        const QString err = _downloadFile->errorString();
        _downloadFile->deleteLater();
        _downloadFile = nullptr;
        Q_EMIT updateDownloadFinished(false, QStringLiteral("cannot write temp file: %1").arg(err));
        return;
    }
    _hasher = new QCryptographicHash(QCryptographicHash::Sha256);

    // 走 API 而不是 browser_download_url：私有仓库的 browser_download_url 是网页
    // 地址，带 token 也只会被 302 到登录页；API 会 302 到带签名的对象存储地址
    // （Qt6 默认跟随重定向，签名地址不再需要 token）。
    auto* nam = new QNetworkAccessManager(this);
    applySystemProxy(nam, QUrl(QStringLiteral("https://api.github.com")));
    QNetworkRequest req(QUrl(QStringLiteral("https://api.github.com/repos/%1/releases/assets/%2")
                                 .arg(repo, assetId)));
    req.setRawHeader("User-Agent", "MVisionAIAgent");
    req.setRawHeader("Accept", "application/octet-stream");
    req.setTransferTimeout(kDownloadIdleMs);
    const QString token = authToken();
    if (!token.isEmpty())
        req.setRawHeader("Authorization", QByteArray("Bearer ") + token.toUtf8());

    _download = nam->get(req);
    connect(_download, &QNetworkReply::readyRead, this, [this]() {
        if (!_download || !_downloadFile || !_hasher) return;
        const QByteArray chunk = _download->readAll();
        _hasher->addData(chunk);
        _downloadFile->write(chunk);
    });
    connect(_download, &QNetworkReply::downloadProgress, this, [this](qint64 received, qint64 total) {
        Q_EMIT updateDownloadProgress(received, total);
    });
    connect(_download, &QNetworkReply::finished, this, [this]() {
        QNetworkReply* reply = _download;
        if (!reply) return;
        // readyRead 不一定把最后一段吐完，收尾时再排空一次
        if (_downloadFile && _hasher) {
            const QByteArray tail = reply->readAll();
            _hasher->addData(tail);
            _downloadFile->write(tail);
        }
        const auto netError = reply->error();
        const QString netErrorText = reply->errorString();
        _download = nullptr;
        if (QNetworkAccessManager* manager = reply->manager())
            manager->deleteLater();
        reply->deleteLater();

        finishDownload(netError == QNetworkReply::NoError, netErrorText);
    });
}

void UpdateChecker::finishDownload(bool ok, const QString& error)
{
    QString failure = ok ? QString()
                         : (error.isEmpty() ? QStringLiteral("download failed") : error);

    if (_downloadFile) {
        _downloadFile->close();
        if (!failure.isEmpty()) {
            const qint64 received = _downloadFile->size();
            _downloadFile->remove();
            qWarning() << "UpdateChecker: download failed after" << received << "bytes:" << failure;
        }
        _downloadFile->deleteLater();
        _downloadFile = nullptr;
    }

    // 校验：大小先挡一道（老 release 没有 digest 字段），sha256 有就必须过。
    // 任何一项不符一律删包不执行 —— 装一个坏包比不更新糟得多。
    if (failure.isEmpty()) {
        const qint64 expectedSize = _lastResult.value(QStringLiteral("assetSize")).toVariant().toLongLong();
        const qint64 actualSize = QFileInfo(_downloadPath).size();
        if (expectedSize > 0 && actualSize != expectedSize)
            failure = QStringLiteral("size mismatch: %1 != %2").arg(actualSize).arg(expectedSize);
    }
    if (failure.isEmpty() && _hasher) {
        const QString digest = _lastResult.value(QStringLiteral("assetDigest")).toString();
        if (digest.startsWith(QStringLiteral("sha256:"), Qt::CaseInsensitive)) {
            const QString actual = QString::fromLatin1(_hasher->result().toHex());
            const QString expected = digest.mid(7).trimmed().toLower();
            if (actual != expected)
                failure = QStringLiteral("sha256 mismatch");
        } else {
            qWarning() << "UpdateChecker: release asset has no sha256 digest, size check only";
        }
    }
    delete _hasher;
    _hasher = nullptr;

    if (!failure.isEmpty()) {
        if (!_downloadPath.isEmpty()) QFile::remove(_downloadPath);
        Q_EMIT updateDownloadFinished(false, failure);
        return;
    }

    if (!launchInstaller(_downloadPath)) {
        Q_EMIT updateDownloadFinished(false, QStringLiteral("cannot start installer"));
        return;
    }
    Q_EMIT updateDownloadFinished(true, QString());
    // 留 2.5s 让前端把"正在安装，程序将重启"显示出来，也让会话保存落盘
    QTimer::singleShot(2500, qApp, []() { QCoreApplication::quit(); });
}

bool UpdateChecker::launchInstaller(const QString& setupPath)
{
    // 安装器要覆盖正在运行的本程序（exe/dll 全被锁），所以必须先等本进程退出。
    // 不额外做 updater.exe：一个临时 bat + 隐藏窗口的 cmd 就够了。
    const QString batPath = QDir(QDir::tempPath()).filePath(QStringLiteral("mvision_update.bat"));
    QFile bat(batPath);
    // 不能开 QIODevice::Text：它会再补一次 \r，cmd 读到的脚本就断了
    if (!bat.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;
    const QString setup = QDir::toNativeSeparators(setupPath);
    const QString setupName = QFileInfo(setupPath).fileName();
    const QString appPath = QDir::toNativeSeparators(QCoreApplication::applicationFilePath());
    {
        QTextStream out(&bat);
        // cmd.exe 按系统 ANSI 代码页读 .bat：路径里可能有中文（用户名/开发目录），
        // 用 UTF-8 写进去会被当成 GBK 乱码，安装器路径就错了。
        out.setEncoding(QStringConverter::System);
        const qint64 pid = QCoreApplication::applicationPid();
        // 延时一律用 ping，不用 timeout：这个 cmd 没有控制台（CREATE_NO_WINDOW），
        // timeout 会因为拿不到 stdin 立刻报错返回，循环就变成空转。
        out << "@echo off\r\n"
            << ":waitapp\r\n"
            << "ping -n 2 127.0.0.1 >nul\r\n"
            << "tasklist /FI \"PID eq " << pid << "\" 2>nul | find \"" << pid << "\" >nul\r\n"
            << "if not errorlevel 1 goto waitapp\r\n"
            // /S = 静默安装。安装器带 admin manifest，UAC 仍会弹一次确认（半静默）。
            // 不用 start /wait：提权那一路 start 不一定真等，宁可自己轮询进程名。
            << "start \"\" \"" << setup << "\" /S\r\n"
            << ":waitinstall\r\n"
            << "ping -n 3 127.0.0.1 >nul\r\n"
            << "tasklist /FI \"IMAGENAME eq " << setupName << "\" 2>nul | find /i \"" << setupName << "\" >nul\r\n"
            << "if not errorlevel 1 goto waitinstall\r\n"
            // 用户取消 UAC 时安装器根本没起来，这一行会立刻删失败——无所谓
            << "del /q \"" << setup << "\" 2>nul\r\n"
            << "start \"\" \"" << appPath << "\"\r\n"
            << "del \"%~f0\"\r\n";
    }
    bat.close();

    // 故意不设 parent 也不 delete：QProcess 析构会 kill 子进程，而本进程紧接着
    // 就要退出 —— 退出时它还在跑，正是我们要的（进程退出不会回收它）。
    auto* proc = new QProcess();
    proc->setProgram(QStringLiteral("cmd.exe"));
    proc->setArguments({QStringLiteral("/c"), QDir::toNativeSeparators(batPath)});
    proc->setCreateProcessArgumentsModifier([](QProcess::CreateProcessArguments* args) {
        args->flags |= CREATE_NO_WINDOW;   // 否则整个安装过程都挂着一个黑窗口
    });
    QObject::connect(proc, &QProcess::finished, proc, &QObject::deleteLater);
    proc->start();
    if (!proc->waitForStarted(3000)) {
        qWarning() << "UpdateChecker: cannot start update helper:" << proc->errorString();
        delete proc;
        return false;
    }
    return true;
}
