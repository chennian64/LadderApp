#include "CustomWebView.h"
#include "CustomWebPage.h"
#include "LocalFileSchemeHandler.h"
#include <QTimer>
#include <QResizeEvent>
#include <QWebEngineSettings>
#include <QWebEngineProfile>
#include <QWebEngineScript>
#include <QWebEngineScriptCollection>
#include <QWebEngineUrlSchemeHandler>
#include <QWebEngineUrlRequestJob>
#include <QMimeDatabase>
#include <QWebEngineUrlScheme>
#include <QWebEngineProfile>
#include <QDropEvent>
#include <QMimeData>
#include <QDir>
CustomWebView::CustomWebView(QWidget *parent):QWebEngineView(parent)
{
    setupWebEngine();
    connect(this,&QWebEngineView::loadFinished,this,&CustomWebView::onLoadFinished);
    connect(this,&QWebEngineView::renderProcessTerminated,this,[this](){
        QTimer::singleShot(500,this,&CustomWebView::forceReRender);
    });
    // F12 shortcut for DevTools
    auto *devShortcut = new QShortcut(QKeySequence(Qt::Key_F12), this);
    connect(devShortcut, &QShortcut::activated, this, &CustomWebView::toggleDevTools);
}
void CustomWebView::onLoadFinished(bool success)
{
}

void CustomWebView::forceReRender(){
    if(!isVisible())
        return;
    page()->triggerAction(QWebEnginePage::Reload);
}
void CustomWebView::setupWebEngine()
{
    QWebEngineSettings *setting=settings();
    setting->setAttribute(QWebEngineSettings::WebGLEnabled,true);
    setting->setAttribute(QWebEngineSettings::JavascriptEnabled,true);
    setting->setAttribute(QWebEngineSettings::Accelerated2dCanvasEnabled,true);
    setting->setAttribute(QWebEngineSettings::AllowWindowActivationFromJavaScript,true);
    setting->setAttribute(QWebEngineSettings::LocalStorageEnabled,true);
    setting->setAttribute(QWebEngineSettings::WebGLEnabled,true);
    setting->setAttribute(QWebEngineSettings::Accelerated2dCanvasEnabled,true);
    setting->setAttribute(QWebEngineSettings::ScrollAnimatorEnabled,true);
    setting->setAttribute(QWebEngineSettings::LocalContentCanAccessFileUrls,true);
    setting->setAttribute(QWebEngineSettings::LocalContentCanAccessRemoteUrls,true);
    setting->setAttribute(QWebEngineSettings::JavascriptEnabled,true);
    setting->setAttribute(QWebEngineSettings::JavascriptCanAccessClipboard,true);
    setting->setAttribute(QWebEngineSettings::AllowRunningInsecureContent,true);
    setting->setAttribute(QWebEngineSettings::AllowGeolocationOnInsecureOrigins,true);
#if QT_VERSION >= QT_VERSION_CHECK(6,0,0)
    setting->setAttribute(QWebEngineSettings::PdfViewerEnabled,true);
#endif
    //设置默认字体
    setting->setFontFamily(QWebEngineSettings::StandardFont,"Arial");
    setting->setFontFamily(QWebEngineSettings::FixedFont,"Consolas");
    setting->setFontSize(QWebEngineSettings::DefaultFontSize,16);
    setting->setFontSize(QWebEngineSettings::DefaultFixedFontSize,14);
}
void CustomWebView::dropEvent(QDropEvent *event)
{
    const QMimeData *mime = event->mimeData();

    // A row dragged out of the SSH file tree arrives as kRemoteDropMime, carrying a
    // far-side absolute POSIX path. Forward it verbatim, tagged with kRemoteDropPrefix:
    // toLocalFile() cannot represent such a path, and toNativeSeparators() would corrupt
    // it on Windows. Only the first row of a multi-selection is carried — see
    // RemoteTreeItemModel::mimeData() for why.
    if (mime->hasFormat(QLatin1String(kRemoteDropMime))) {
        const QString remotePath =
            QString::fromUtf8(mime->data(QLatin1String(kRemoteDropMime))).trimmed();
        if (!remotePath.isEmpty()) {
            event->acceptProposedAction();
            emit fileDropped(QLatin1String(kRemoteDropPrefix) + remotePath);
            return;
        }
    }

    if (mime->hasUrls()) {
        const auto urls = mime->urls();
        if (!urls.isEmpty()) {
            QString filePath = QDir::toNativeSeparators(urls.first().toLocalFile());
            if (!filePath.isEmpty()) {
                event->acceptProposedAction();
                emit fileDropped(filePath);
                return;
            }
        }
    }
    QWebEngineView::dropEvent(event);
}

void CustomWebView::setUpPage()
{
    //配置WebEngine配置文件
    QWebEngineProfile *profile=page()->profile();
    profile->setHttpCacheType(QWebEngineProfile::NoCache);
    profile->clearHttpCache();
    profile->setPersistentCookiesPolicy(QWebEngineProfile::AllowPersistentCookies);
    // 设置页面缓存
    page()->setLifecycleState(QWebEnginePage::LifecycleState::Active);

    // setupWebEngine() 在构造函数中对默认 page 的设置，
    // 在 setPage() 替换后对新 page 不生效，这里重新确保关键权限
    page()->settings()->setAttribute(QWebEngineSettings::LocalContentCanAccessFileUrls, true);
    page()->settings()->setAttribute(QWebEngineSettings::LocalContentCanAccessRemoteUrls, true);

    // qrc 页面加载本地图片走 mvimg:// scheme
    LocalFileSchemeHandler::installOnProfile(page()->profile());

    // Connect page's devToolsRequested signal
    if (auto *customPage = qobject_cast<CustomWebPage*>(page())) {
        connect(customPage, &CustomWebPage::devToolsRequested,
                this, &CustomWebView::onDevToolsRequested);
    }
}

void CustomWebView::toggleDevTools()
{
    if (_devToolsView) {
        _devToolsView->close();
        _devToolsView->deleteLater();
        _devToolsView = nullptr;
        return;
    }
    _devToolsView = new QWebEngineView();
    _devToolsView->resize(900, 700);
    _devToolsView->setWindowTitle(tr("DevTools"));
    // Qt::Tool: 工具窗口，不受父窗口模态对话框阻塞
    if (auto* mainWin = window()) {
        _devToolsView->setParent(mainWin, Qt::Tool | Qt::WindowCloseButtonHint | Qt::WindowStaysOnTopHint);
    } else {
        _devToolsView->setWindowFlags(Qt::Tool | Qt::WindowCloseButtonHint | Qt::WindowStaysOnTopHint);
    }
    _devToolsView->show();
    page()->setDevToolsPage(_devToolsView->page());
}

void CustomWebView::closeDevTools()
{
    if (_devToolsView) {
        _devToolsView->close();
        _devToolsView->deleteLater();
        _devToolsView = nullptr;
    }
}

void CustomWebView::onDevToolsRequested()
{
    toggleDevTools();
}
