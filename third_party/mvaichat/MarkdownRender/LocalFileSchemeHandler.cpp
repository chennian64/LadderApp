#include "LocalFileSchemeHandler.h"

#include <QWebEngineUrlRequestJob>
#include <QWebEngineUrlScheme>
#include <QWebEngineProfile>
#include <QCoreApplication>
#include <QStandardPaths>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMimeDatabase>

namespace {

constexpr char kSchemeName[] = "mvimg";

// 白名单：只服务应用数据目录下的图片（聊天附件落盘目录、tool-output），
// 避免该 scheme 变成页面侧的任意本地文件读取通道
bool isAllowedImagePath(const QString &path)
{
    const QString root = QDir::cleanPath(
        QStandardPaths::writableLocation(QStandardPaths::AppDataLocation));
    const QString clean = QDir::cleanPath(path);
    if (!clean.startsWith(root + QLatin1Char('/'), Qt::CaseInsensitive))
        return false;
    static const char *kImageSuffixes[] = { "png", "jpg", "jpeg", "gif", "webp", "bmp" };
    const QString suffix = QFileInfo(clean).suffix().toLower();
    for (const char *s : kImageSuffixes) {
        if (suffix == QLatin1String(s))
            return true;
    }
    return false;
}

void registerMvImgScheme()
{
    LocalFileSchemeHandler::registerScheme();
}

Q_COREAPP_STARTUP_FUNCTION(registerMvImgScheme)

} // namespace

LocalFileSchemeHandler::LocalFileSchemeHandler(QObject *parent)
    : QWebEngineUrlSchemeHandler(parent)
{
}

void LocalFileSchemeHandler::requestStarted(QWebEngineUrlRequestJob *job)
{
    // mvimg://img/C:/Users/...：固定 host "img" 占位。Chromium 会把
    // mvimg:///C:/...（空 host）规范化成 mvimg://c/...（盘符被吞成 host），
    // 因此路径整体放在 path 分量；FullyEncoded 保留百分号编码，
    // 避免路径本身含 '%' 时二次解码出错
    QString path = job->requestUrl().path(QUrl::FullyEncoded);
    if (path.startsWith(QLatin1Char('/')))
        path.remove(0, 1);
    path = QUrl::fromPercentEncoding(path.toUtf8());

    if (!isAllowedImagePath(path)) {
        job->fail(QWebEngineUrlRequestJob::UrlNotFound);
        return;
    }

    auto *file = new QFile(path, job);
    if (!file->open(QIODevice::ReadOnly)) {
        job->fail(QWebEngineUrlRequestJob::UrlNotFound);
        return;
    }
    static const QMimeDatabase mimeDb;
    const QMimeType mime = mimeDb.mimeTypeForFile(path, QMimeDatabase::MatchExtension);
    job->reply(mime.name().toUtf8(), file);
}

void LocalFileSchemeHandler::registerScheme()
{
    static bool registered = false;
    if (registered)
        return;
    registered = true;
    QWebEngineUrlScheme scheme(kSchemeName);
    scheme.setSyntax(QWebEngineUrlScheme::Syntax::Host);
    // 不能带 LocalScheme：Chromium 会把 local scheme 视同 file://，
    // qrc 源页面加载其子资源直接被拦（Not allowed to load local resource），
    // 请求根本到不了 handler。作为普通安全 scheme 注册即可，
    // qrc 页面对它按跨域图片处理（img 标签无 CORS 要求）
    scheme.setFlags(QWebEngineUrlScheme::SecureScheme
                    | QWebEngineUrlScheme::CorsEnabled
                    | QWebEngineUrlScheme::FetchApiAllowed);
    QWebEngineUrlScheme::registerScheme(scheme);
}

void LocalFileSchemeHandler::installOnProfile(QWebEngineProfile *profile)
{
    if (!profile)
        return;
    // handler 以 profile 为父对象，用 findChild 判断是否已安装
    if (profile->findChild<LocalFileSchemeHandler *>())
        return;
    profile->installUrlSchemeHandler(kSchemeName, new LocalFileSchemeHandler(profile));
}
