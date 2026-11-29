// AIChatDialogUiBinder.cpp
#include "AIChatDialog.h"
#include "StartupProbe.h"
#include "FlickerProbe.h"
#include "FlickerProbeCxx.h"
#include "AIChatHelper.h"
#include "AIChatLoadingOverlay.h"
#include "MarkdownView.h"
#include "CustomWebView.h"
#include "AIChatRender.h"
#include "AIChatManager.h"
#include "ChatSession.h"
#include "ChatSessionRegistry.h"
#include "ProjectRegistry.h"
#include "ProjectContainer.h"
#include "AIConfigManager.h"
#include "AgentRegistry.h"
#include "BotRegistry.h"
#include "BotDef.h"
#include "NotificationHub.h"
#include "SpecWorkflowController.h"
#include "FileToolEngine.h"
#include "GitManager.h"
#include "Remote/SshProjectManager.h"
#include "ConPtyProcess.h"
#ifndef STANDALONE_AI
#include "INodeToolEngine.h"
#endif
#include "AIProvider.h"
#include "OpenAIProvider.h"
#include "AnthropicProvider.h"
#include "OpenAIResponsesProvider.h"
#include "AIStreamProcessor.h"
#include "SSEStreamClient.h"
#include "TokenOptConfig.h"
#include "TokenOptimizer.h"
#include "TokenUsageTracker.h"
#include "PromptComposer.h"
#include "PromptOptimizer.h"
#include "GoalEvaluator.h"
#include "mdialog.h"
#include "SubagentSession.h"
#include "TodoListModel.h"
#include "SkillManager.h"
#include "MCPManager.h"
#include "FileChangeTracker.h"
#include "UserManager.h"
#include "UpdateChecker.h"
#include "ToolExecutionDispatcher.h"
#include "ToolExecutionTypes.h"
#include "AIChatStreamController.h"
#include "WechatBridge.h"
#include "FileManagerPanel.h"
#include "SlashCommandHandler.h"
#include "GoalModeController.h"
#include "PartialJsonParser.h"
#include "SvgLoader.hpp"
#include "Config.hpp"
#include "UserDataRoot.h"
#include "ICustomResourceManager.hpp"
#include "MVMessageBox.h"
#include <QPointer>
#include <QAtomicInt>
#include <QUrl>
#include <QCoreApplication>
#include <QStyleHints>
#include <algorithm>
#include <QApplication>
#include <QDialog>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QComboBox>
#include <QLabel>
#include <QPushButton>
#include <QPlainTextEdit>
#include <QSplitter>
#include <QTreeWidget>
#include <QTreeWidgetItem>
#include <QFileDialog>
#include <QInputDialog>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QHttpMultiPart>
#include <QSslConfiguration>
#include <QSslSocket>
#include <QCheckBox>
#include <QClipboard>
#include <QFile>
#include <QFileSystemModel>
#include <QFileInfo>
#include <QDir>
#include <QDateTime>
#include <QWebEnginePage>
#include <QPainter>
#include <QKeyEvent>
#include <QProcess>
#include <QTimer>
#include <QEventLoop>
#include <QStandardPaths>
#include <QCryptographicHash>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QLocale>
#include <QPixmap>
#include <QImage>
#include <QImageReader>
#include <QBuffer>
#include <QDesktopServices>
#include <QHeaderView>
#include <QIcon>
#include <QFont>
#include <QMenu>
#include <QSystemTrayIcon>
#include <QSet>
#include <QHash>
#include <QUuid>
#include <QtConcurrent>
#include <atomic>
#include <memory>
#include <QTextBlock>
#include <QProgressDialog>
#include <QFutureWatcher>
#include <QElapsedTimer>
#include <functional>
#include <atomic>

namespace {
// 全局热键（设置页可改）：Configuration("textEditor", true) 是权威值，这里兜底默认值。
// 键名 = 动作名（AIChatRender::applyHotkeys 的入参），设置页读写与失败回传共用同一批键。
// 注册动作在 MarkdownRender 库（不链接 MVUtil，读不到 Configuration），由本文件推入。
QJsonObject readHotkeys()
{
    Configuration cfg(QStringLiteral("textEditor"), true);
    return QJsonObject{
        {QStringLiteral("hotkeyScreenshot"), cfg.getString(QStringLiteral("hotkeyScreenshot"), QStringLiteral("Ctrl+Alt+S"))},
        {QStringLiteral("hotkeyToggleWindow"), cfg.getString(QStringLiteral("hotkeyToggleWindow"), QStringLiteral("Ctrl+Alt+H"))},
    };
}

// 窗口内快捷键（设置页可改，空串 = 未绑定）：只进前端配置缓存，不参与 Qt 全局注册。
// 键名与前端 configStore / App.tsx 的 keydown handler 一致。
QJsonObject readAppShortcuts()
{
    Configuration cfg(QStringLiteral("textEditor"), true);
    return QJsonObject{
        {QStringLiteral("shortcutNewTask"), cfg.getString(QStringLiteral("shortcutNewTask"), QStringLiteral("Ctrl+N"))},
        {QStringLiteral("shortcutSearch"), cfg.getString(QStringLiteral("shortcutSearch"), QStringLiteral("Ctrl+K"))},
        {QStringLiteral("shortcutToggleSidebar"), cfg.getString(QStringLiteral("shortcutToggleSidebar"), QStringLiteral("Ctrl+B"))},
        {QStringLiteral("shortcutBackgroundTasks"), cfg.getString(QStringLiteral("shortcutBackgroundTasks"), QString())},
        {QStringLiteral("shortcutSettings"), cfg.getString(QStringLiteral("shortcutSettings"), QString())},
    };
}

std::function<void(int, int)> makeProgressReporter(QProgressDialog* dlg)
{
    auto timer = std::make_shared<QElapsedTimer>();
    return [dlg, timer](int done, int total) {
        if (total <= 0) return;
        if (done < total && timer->isValid() && timer->elapsed() < 50) return;
        if (!timer->isValid()) timer->start();
        QMetaObject::invokeMethod(dlg, "setRange", Qt::QueuedConnection,
            Q_ARG(int, 0), Q_ARG(int, total));
        QMetaObject::invokeMethod(dlg, "setValue", Qt::QueuedConnection,
            Q_ARG(int, done));
    };
}

// 把 children 挂进已缓存的目录树：找到 path 对应的目录节点就标记为已展开，返回是否命中。
// 本地/远端共用 —— 远端的 children 在线程池里列完再回 GUI 线程挂上。
bool applyDirTreeExpansion(QJsonArray& nodes, const QString& targetPath, const QJsonArray& children)
{
    for (int i = 0; i < nodes.size(); ++i) {
        QJsonObject obj = nodes[i].toObject();
        if (obj[QStringLiteral("type")] != QStringLiteral("directory"))
            continue;
        if (obj[QStringLiteral("path")] == targetPath) {
            obj[QStringLiteral("expanded")] = true;
            obj[QStringLiteral("children")] = children;
            nodes[i] = obj;
            return true;
        }
        QJsonArray sub = obj[QStringLiteral("children")].toArray();
        if (applyDirTreeExpansion(sub, targetPath, children)) {
            obj[QStringLiteral("children")] = sub;
            nodes[i] = obj;
            return true;
        }
    }
    return false;
}
} // namespace

void AIChatDialog::applyInitialThemeAndLanguage(ShowMode mode)
{
    Configuration langCfg(QStringLiteral("textEditor"), true);
    _uiLang = langCfg.get(QStringLiteral("language"), QStringLiteral("zh")).toString();
    onSetLanguage(_uiLang);
    if (mode != WithoutEditor) return;
    // 主题偏好是用户域配置（写入侧与系统主题监听都读 users/<user>/textEditor），
    // 这里必须同样按 userScoped 读：漏了 true 会读到全局组的值，表现为菜单勾了
    // 深色、界面却是浅色（全局组/system + 系统浅色）。
    _isDarkTheme = resolveThemeDark(Configuration("textEditor", true).getString("aiChatDarkTheme", "false"));
    applyThemeSheet();
}

// 主题模式解析："system" 跟随操作系统深浅，否则 "true" = 深色。
// 供启动恢复、设置页切换、系统主题变化三处共用。
bool AIChatDialog::resolveThemeDark(const QString& mode)
{
    if (mode == QStringLiteral("system"))
        return QGuiApplication::styleHints()->colorScheme() == Qt::ColorScheme::Dark;
    return mode == QStringLiteral("true");
}

// 按当前 _isDarkTheme 重放 QSS（仅独立窗口模式 WithoutEditor 生效，
// 嵌入模式的主题由前端 CSS 变量 .dark 控制，不触碰宿主 QSS）。
void AIChatDialog::applyThemeSheet()
{
    if (_showMode != WithoutEditor) return;
    // 闪烁探针：applyThemeSheet 是整窗重绘的最强嫌疑（qApp->setStyleSheet 替换全局
    // QSS + 全部 widget repolish + 全量图标重刷）。打点用于确认它是不是周期性地被调用。
    flickerMark(QStringLiteral("theme.applyThemeSheet dark=%1").arg(_isDarkTheme ? 1 : 0));
    auto curPath = QCoreApplication::applicationDirPath();
    auto sheetsPath = curPath + QStringLiteral("/stylesheets");
    auto themeFile = _isDarkTheme ? QStringLiteral("Darker-blue.qss") : QStringLiteral("Light-blue.qss");
    QFile file(sheetsPath + QStringLiteral("/") + themeFile);
    if (file.open(QIODevice::ReadOnly)) {
        QString sheet = QString::fromUtf8(file.readAll());
        sheet.replace(QStringLiteral("qss:"), sheetsPath + QStringLiteral("/"));
        // Same chrome override as the start-up path in MVisionAIAgent/main.cpp. This function is
        // what runs on every theme switch and on every system-theme change, and it replaces the
        // whole application sheet, so it has to re-append the override or the theme file would
        // silently put its own (darker) title-bar colour back.
        sheet += AIShellTheme::chromeSheet(_isDarkTheme);
        qApp->setStyleSheet(sheet);
        file.close();
    }
    SVGLoader::setSystemColor(AIShellTheme::iconColor(_isDarkTheme));
    // 强制 repolish，让全局 QSS 重新作用到所有控件
    for (QWidget* w : QApplication::allWidgets()) {
        w->style()->unpolish(w);
        w->style()->polish(w);
    }
    // 文件树/列表内部硬编码颜色（不走全局 QSS，各自 setStyleSheet 覆盖）
    if (_filePanel)
        _filePanel->setDarkTheme(_isDarkTheme);
    // 按 svgPath 属性重新生成主题图标（无需重建 UI）。
    // 遍历所有顶层控件（含 MDialog 标题栏按钮），递归覆盖其全部子控件。
    for (QWidget* w : QApplication::topLevelWidgets())
        SVGLoader::refreshIcons(w);
    // 主分割线（硬编码内联样式，同样随主题刷新）
    applySplitterTheme();
    // 标题栏窗口控制按钮（最小化/最大化/还原/关闭）图标随主题切换黑/白
    if (_standaloneMd)
        _standaloneMd->updateSystemButtonIcons();
#ifdef STANDALONE_AI
    // Agent 独立版：固定配色品牌图标，不随主题变色。
    // 注意不要在这里写 QIcon(":/res/mv.ico")：那会同步加载 qico 插件并解码（实测 3.7s），
    // 而本函数在启动路径上被调用（applyInitialThemeAndLanguage）。统一走预热+异步替换。
    applyAgentBrandIcon();
#else
    // 主窗口图标 + 系统托盘图标随主题刷新（mv.svg 由 SVGLoader 按当前系统色重新生成）
    QColor icoColor = _isDarkTheme ? Qt::white : Qt::black;
    QIcon appIcon(SVGLoader::getPixmap(QStringLiteral(":/res/svg/mv.svg"), icoColor));
    if (!appIcon.isNull()) {
        if (_standaloneMd) _standaloneMd->setWindowIcon(appIcon);
        if (_trayIcon) _trayIcon->setIcon(appIcon);
    }
#endif
    // 托盘右键菜单图标随主题刷新（三项都要刷，漏刷的项会停留在建菜单时的初始颜色）
    if (_trayShowAct) _trayShowAct->setIcon(SVGLoader::getPixmapSystem(QStringLiteral(":/res/svg/eye.svg")));
    if (_trayResetEngineAct) _trayResetEngineAct->setIcon(SVGLoader::getPixmapSystem(QStringLiteral(":/res/svg/reset.svg")));
    if (_trayQuitAct) _trayQuitAct->setIcon(SVGLoader::getPixmapSystem(QStringLiteral(":/res/svg/close_circle.svg")));
}

// 主分割条（文件树 | 聊天区）的 1px 分隔线颜色，随主题深浅切换。
// 与 showDialog 里构造时用的样式保持一致，主题切换时重放。
void AIChatDialog::applySplitterTheme()
{
    if (!_mainSplitter) return;
    _mainSplitter->setStyleSheet(_isDarkTheme
        ? QStringLiteral("QSplitter::handle{margin:0px;padding:0px;border:none}"
                        "QSplitter::handle:horizontal{background:transparent;border-left:1px solid #333}"
                        "QSplitter::handle:horizontal:hover{border-left:1px solid rgba(212,212,212,40%)}"
                        "QSplitter::handle:vertical{margin:0px;padding:0px;border:none}")
        : QStringLiteral("QSplitter::handle{margin:0px;padding:0px;border:none}"
                        "QSplitter::handle:horizontal{background:transparent;border-left:1px solid #e6e6e6}"
                        "QSplitter::handle:horizontal:hover{border-left:1px solid rgba(51,51,51,40%)}"
                        "QSplitter::handle:vertical{margin:0px;padding:0px;border:none}"));
}

void AIChatDialog::startModelsCatalogTimer()
{
    if (!_modelsCatalogRefreshTimer) {
        _modelsCatalogRefreshTimer = new QTimer(this);
        _modelsCatalogRefreshTimer->setInterval(3600000); // 60 min
        connect(_modelsCatalogRefreshTimer, &QTimer::timeout, this, &AIChatDialog::fetchModelsCatalog);
    }
    _modelsCatalogRefreshTimer->start();
    fetchModelsCatalog();
}

void AIChatDialog::buildStandaloneTitleBarButtons(MDialog& md, QDialog* dlg)
{
    if (_showMode != WithoutEditor) return;
    Q_UNUSED(dlg); // 仅保留帮助按钮，dlg 不再被按钮回调使用
    auto* helpBtn = new QPushButton();
    _helpBtn = helpBtn; // 存成员，语言切换时刷新 tooltip
    helpBtn->setProperty("svgPath", QStringLiteral(":/res/svg/help2.svg")); // 主题切换时按此重刷图标
    helpBtn->setIcon(QIcon(SVGLoader::getPixmapSystem(":/res/svg/help2.svg")));
    helpBtn->setIconSize(QSize(16, 16));
    helpBtn->setToolTip(tr("Help"));
    connect(helpBtn, &QPushButton::clicked, this, [this]() {
        auto* cd = new QDialog();
        Qt::WindowFlags flags = Qt::Dialog;
        flags |= Qt::WindowMinMaxButtonsHint | Qt::WindowCloseButtonHint;
        cd->setWindowFlags(flags);
        cd->setWindowTitle(tr("Help MVisionAIAgent"));
        cd->setAttribute(Qt::WA_DeleteOnClose);
        auto* mv = new MarkdownView(cd);
        mv->createAIMarkdownView(cd, _isDarkTheme);
        QString docsDir = QCoreApplication::applicationDirPath() + QStringLiteral("/docs/");
        QString docPath = docsDir + QStringLiteral("README.md");
        QFile f(docPath);
        if (f.open(QIODevice::ReadOnly)) {
            QString mdContent = QString::fromUtf8(f.readAll());
            f.close();

            {
                QRegularExpression imgRe(QStringLiteral(R"(!\[([^\]]*)\]\(([^)]+)\))"));
                struct ImgReplace { qsizetype start; qsizetype end; QString text; };
                QVector<ImgReplace> imgReplacements;
                auto it = imgRe.globalMatch(mdContent);
                while (it.hasNext()) {
                    auto m = it.next();
                    QString src = m.captured(2).trimmed();
                    if (src.startsWith(QStringLiteral("http://")) ||
                        src.startsWith(QStringLiteral("https://")) ||
                        src.startsWith(QStringLiteral("file://")) ||
                        src.startsWith(QStringLiteral("qrc:")) ||
                        src.startsWith(QStringLiteral("data:")))
                        continue;
                    QString lower = src.toLower();
                    if (!lower.endsWith(QStringLiteral(".png")) &&
                        !lower.endsWith(QStringLiteral(".jpg")) &&
                        !lower.endsWith(QStringLiteral(".jpeg")) &&
                        !lower.endsWith(QStringLiteral(".gif")) &&
                        !lower.endsWith(QStringLiteral(".webp")) &&
                        !lower.endsWith(QStringLiteral(".svg")) &&
                        !lower.endsWith(QStringLiteral(".bmp")))
                        continue;
                    QFile imgFile(QDir(docsDir).absoluteFilePath(src));
                    if (imgFile.open(QIODevice::ReadOnly)) {
                        QString mime = lower.endsWith(".png") ? "image/png" :
                                       lower.endsWith(".jpg") || lower.endsWith(".jpeg") ? "image/jpeg" :
                                       lower.endsWith(".gif") ? "image/gif" :
                                       lower.endsWith(".webp") ? "image/webp" :
                                       lower.endsWith(".svg") ? "image/svg+xml" :
                                       lower.endsWith(".bmp") ? "image/bmp" : "image/png";
                        QString dataUri = QStringLiteral("data:%1;base64,").arg(mime) +
                                          QString::fromLatin1(imgFile.readAll().toBase64());
                        imgReplacements.append({m.capturedStart(0), m.capturedEnd(0),
                            QStringLiteral("![%1](%2)").arg(m.captured(1), dataUri)});
                    }
                }
                std::sort(imgReplacements.begin(), imgReplacements.end(),
                          [](const ImgReplace& a, const ImgReplace& b) { return a.start > b.start; });
                for (const auto& r : imgReplacements)
                    mdContent.replace(r.start, r.end - r.start, r.text);
            }

            if (auto* render = mv->renderer()) render->setTheme(_isDarkTheme ? "dark" : "light");
            // 内容就绪即灌入即可：ai_markdown.html 两侧就绪后（QWebChannel 连接 /
            // 脚本解析完成）会各自主动拉取渲染，不依赖此处与页面加载的时序
            mv->setContent(mdContent);
        } else {
            mv->setContent(QStringLiteral("## %1").arg(tr("Help file not found")));
        }
        MDialog helpMd(cd);
        helpMd.exec();
    });

    md.addTitleBarCustomButton(helpBtn);
}

// 侧边栏标题栏按钮 tooltip：组合键读设置（快捷键分类）的 shortcutToggleSidebar，
// 默认 Ctrl+B；按钮创建 / 改绑 / 切语言时重算，避免 tooltip 与实际键位不符。
QString AIChatDialog::sidebarToggleTooltip() const
{
    const QString combo = Configuration(QStringLiteral("textEditor"), true)
        .getString(QStringLiteral("shortcutToggleSidebar"), QStringLiteral("Ctrl+B"));
    return tr("Toggle sidebar (%1)").arg(combo);
}

void AIChatDialog::updateSidebarToggleTooltip()
{
    if (!_standaloneMd) return;
    if (auto* sidebarBtn = _standaloneMd->findChild<QPushButton*>(QStringLiteral("sidebarToggleTitleBarBtn")))
        sidebarBtn->setToolTip(sidebarToggleTooltip());
}

void AIChatDialog::buildSidebarToggleTitleBarButton(MDialog& md)
{
    // The web sidebar toggle moved out of the page and into the window title bar.
    // Nothing is cached on the Qt side: the frontend sidebarStore stays the single owner of
    // sidebar visibility, so this button just forwards the click (same entry point as Ctrl+B)
    // and keeps one fixed icon instead of tracking the current state.
    auto* btn = new QPushButton();
    // objectName lets the language switch find it again without a data member (adding one
    // would change the class layout and break already deployed consumers)
    btn->setObjectName(QStringLiteral("sidebarToggleTitleBarBtn"));
    const QString iconPath = QStringLiteral(":/svg/panel_left_close.svg");
    btn->setProperty("svgPath", iconPath);   // recoloured by SVGLoader::refreshIcons on theme switch
    btn->setIcon(QIcon(SVGLoader::getPixmapSystem(iconPath)));
    btn->setIconSize(QSize(16, 16));
    btn->setToolTip(sidebarToggleTooltip());
    QPointer<MarkdownView> mvGuard(_mv);
    connect(btn, &QPushButton::clicked, this, [mvGuard]() {
        if (!mvGuard)
            return;
        auto* wv = mvGuard->getWebView();
        if (!wv)
            return;
        // No-op before the bundle finishes loading (window.__auiToggleSidebar not defined yet)
        wv->page()->runJavaScript(QStringLiteral(
            "(function(){if(window.__auiToggleSidebar)window.__auiToggleSidebar();})();"));
    });
    md.addTitleBarButtonAfterIcon(btn);
}

void AIChatDialog::buildFilePanelToggleTitleBarButton(MDialog& md)
{
    // The Qt file panel used to keep its own collapse button inside the [Files] row, and the
    // web column reserved a 24px strip on top just to host the matching "show" button — an empty
    // band across the whole column with a lone arrow at its right end. Both are gone: this title
    // bar button is now the single entry point, mirroring the sidebar toggle on the left end.
    auto* btn = new QPushButton();
    // objectName lets the language switch find it again without a data member (adding one
    // would change the class layout and break already deployed consumers)
    btn->setObjectName(QStringLiteral("filePanelToggleTitleBarBtn"));
    const QString iconPath = QStringLiteral(":/svg/panel_right_close.svg");
    btn->setProperty("svgPath", iconPath);   // recoloured by SVGLoader::refreshIcons on theme switch
    btn->setIcon(QIcon(SVGLoader::getPixmapSystem(iconPath)));
    btn->setIconSize(QSize(16, 16));
    btn->setToolTip(tr("Toggle file panel"));
    connect(btn, &QPushButton::clicked, this, &AIChatDialog::toggleFilePanel);
    // Right end of the title bar: inserted right before the window buttons
    md.addTitleBarCustomButton(btn);
}

void AIChatDialog::resetWebEngineProfile(bool confirm)
{
    if (_shuttingDown || !_mv)
        return;
    auto* wvOld = qobject_cast<CustomWebView*>(_mv->getWebView());
    if (!wvOld || !wvOld->parentWidget())
        return;
    QWidget* container = wvOld->parentWidget();

    // 运行中的会话禁止重置：流式渲染/工具状态挂在旧 page 上，销毁会导致状态错乱
    if (auto* s = activeSession(); s && s->isSending()) {
        MVMessageBox::warning(_dlg, tr("Reset WebEngine"),
            tr("A session is still running. Stop it before resetting."));
        return;
    }
    // confirm=false 供进程内切换用户调用：切换本身就是显式意图，再弹确认框是打扰
    if (confirm) {
        const auto ret = MVMessageBox::question(_dlg, tr("Reset WebEngine"),
            tr("This will destroy and rebuild the embedded browser backend (QWebEngineProfile) to release its memory.\n"
               "The chat view will be blank for a few seconds. Chat history is kept and will be restored. Continue?"),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (ret != QMessageBox::Yes)
            return;
    }

    const bool dark = _isDarkTheme;
    _mv->resetAIChatWebView(container, dark);

    auto* wv = qobject_cast<CustomWebView*>(_mv->getWebView());
    if (!wv || !wv->page())
        return;
    auto* page = wv->page();

    // The rebuilt page carries a brand-new QWebChannel, so the panel bridges have to be
    // registered on it again. The bridge objects themselves are parented to the render
    // (which is reused across resets), so this only rebinds the channel.
    initWorkspaceBridge();
    initAuxChatBridge();

    // 重放 showDialog 中的 view 层绑定：页面底色（消除白闪）/加载遮罩/拖放
    const QColor bg = dark ? QColor("#1a1a1a") : QColor("#ffffff");
    page->setBackgroundColor(bg);
    auto* overlay = new AIChatLoadingOverlay(_agentPersonas, dark, container);
    container->layout()->addWidget(overlay);
    // 抬到最上层：StackAll 布局下 addWidget 不保证压住先建的 view，而 show() 会把
    // 新建的 view 提到兄弟控件之上。
    overlay->raise();
    // 不藏 wv：容器现在是 StackAll 布局，遮罩与网页同尺寸叠放，网页按真实尺寸渲染
    // 完再撤遮罩（否则第一帧只有左上角一小片有内容，见 MarkdownView::createAIChatView）。
    // 闪烁探针：重置 WebView 会换一个新 view/page，事件要重新登记。
    flicker::Probe::instance()->watch(wv);
    // 重放启动动画：Qt 文件树同样先藏后现（恢复逻辑在 revealChatViewWhenReady）。
    // 按 _filePanelHost 定位（splitter 索引 0 是网页）
    if (_filePanelHost)
        _filePanelHost->setVisible(false);
    connect(wv, SIGNAL(fileDropped(QString)), this, SLOT(onFileDropped(QString)));
    connect(page, &QWebEnginePage::loadFinished, this, [this, wv, overlay, dark](bool ok) {
        if (_shuttingDown || !ok)
            return;
        startupMark("page.loadFinished");
        revealChatViewWhenReady(wv, overlay);
        // 页面 ready：同步语言，延时 1s 复查 assistant-ui 是否挂载（未挂载则降级 fallback 渲染）
        if (auto* cr = _chatRender()) {
            cr->setLanguage(_uiLang);
            Q_EMIT cr->configChanged(QStringLiteral("language"), _uiLang);
        }
        QTimer::singleShot(1000, this, [this, dark]() {
            if (_shuttingDown || !_mv)
                return;
            auto* wv2 = qobject_cast<CustomWebView*>(_mv->getWebView());
            if (!wv2 || !wv2->page())
                return;
            QPointer<CustomWebView> wvGuard(wv2);
            wv2->page()->runJavaScript(
                QStringLiteral("(typeof window.__assistantUILoaded!=='undefined'&&window.__assistantUILoaded===true)"),
                [this, wvGuard, dark](const QVariant& result) {
                    if (_shuttingDown || !wvGuard)
                        return;
                    if (!result.toBool())
                        _useAssistantUI = false;
                });
        });
        // 前端 React 挂载后重推全量状态（前端主动拉取依赖这些缓存）
        QTimer::singleShot(1500, this, [this]() {
            if (_shuttingDown)
                return;
            refreshProjectsToFrontend();
            refreshSessionsToFrontend();
            bindActiveSessionToRender();
            syncStreamBindings();
            emitSessionConfigToFrontend();
            pushSubagentDisplaysToFrontend();
            auto* s = activeSession();
            if (auto* cr = _chatRender()) {
                Q_EMIT cr->activeSessionChanged(s ? s->id() : QString());
                pushRunningStateAfterSwitch();
                cr->setCurrentChatFile(s ? s->chatFile() : QString());
                Q_EMIT cr->chatListRequested();
            }
        });
    });
}

namespace {
// 图像插件预热状态：0=未开始 1=进行中 2=就绪 3=失败。
//
// 只预热"插件加载"，不碰图标本体。11:05 那次启动 [GUI-stall] ~3668ms 的栈是
// QIcon(":/res/mv.ico") → QIcon::addFile → QImageReader::read → qico.dll —— 贵的是
// 首次加载 qico 图像插件（imageformats 目录扫描 + Defender 逐 DLL 扫），解码本身很便宜。
//
// 注意**不要**改成"worker 解码成单帧 QImage，GUI 线程 QPixmap::fromImage"：
// QImage::fromData 只返回 ICO 的一帧，QIcon 于是只有一档尺寸，标题栏/任务栏/托盘需要
// 别的尺寸时只能拉伸 —— 图标就糊了（2026-09-28 现场反馈）。多尺寸 ICO 必须交给
// Qt 自己的 QIcon(path) 加载，它会把每一档尺寸都放进 icon engine。
QAtomicInt g_imagePluginState{0};
} // namespace

void AIChatDialog::warmTrayIconAsync()
{
#ifdef STANDALONE_AI
    if (g_imagePluginState.loadAcquire() != 0)
        return;
    g_imagePluginState.storeRelease(1);
    QtConcurrent::run([]() {
        // 触发 imageformats 插件的枚举/加载（qico 在内）。QImageReader 是可在非 GUI
        // 线程使用的（插件加载由 Qt 内部互斥保护）。
        const bool ok = !QImageReader::supportedImageFormats().isEmpty();
        g_imagePluginState.storeRelease(ok ? 2 : 3);
    });
#endif
}

// 预热完成后补应用品牌图标：只在"还没成功应用"时挂一次。
// 用 objectName 判重，避免为它加成员而改变 sizeof(AIChatDialog)。
void AIChatDialog::ensureBrandIconPoll()
{
    if (findChild<QTimer*>(QStringLiteral("mvBrandIconPoll")))
        return;
    auto* poll = new QTimer(this);
    poll->setObjectName(QStringLiteral("mvBrandIconPoll"));
    poll->setInterval(200);
    connect(poll, &QTimer::timeout, this, [this]() { applyAgentBrandIcon(); });
    poll->start();
}

// 品牌图标（窗口 + 托盘）统一应用口。
// 图标仍由 Qt 加载（QIcon(path)）以保证 ICO 多档尺寸 → 各尺寸下清晰；这里只避免在
// 启动路径上同步等插件加载：预热没完成就先不设（窗口图标短暂沿用旧值，预热完成后由
// ensureBrandIconPoll 补上）。静态缓存保证一个进程只加载一次 —— 重置 WebEngine/重登
// 重建对话框都不会再付第二遍。
void AIChatDialog::applyAgentBrandIcon()
{
#ifdef STANDALONE_AI
    static QIcon s_brandIcon;
    if (s_brandIcon.isNull()) {
        const int st = g_imagePluginState.loadAcquire();
        if (st != 2 && st != 3) {          // 预热进行中：稍后补，别在这里同步等
            ensureBrandIconPoll();
            return;
        }
        s_brandIcon = QIcon(QStringLiteral(":/res/mv.ico"));  // 就绪；预热失败（罕见）时自己加载
        if (s_brandIcon.isNull())
            return;
    }
    if (_standaloneMd) _standaloneMd->setWindowIcon(s_brandIcon);
    if (_trayIcon) _trayIcon->setIcon(s_brandIcon);
    if (auto* poll = findChild<QTimer*>(QStringLiteral("mvBrandIconPoll"))) {
        poll->stop();
        poll->deleteLater();
    }
#endif
}

void AIChatDialog::setupTrayForBackground(MDialog& md, QDialog* dlg)
{
    // ponytail: ??? isSystemTrayAvailable() ?? false ??? eventFilter??
    QApplication::setQuitOnLastWindowClosed(false);
    _standaloneShell = &md;
    _backgroundModeOn = true;
    md.installEventFilter(this);
    if (dlg) dlg->installEventFilter(this);

    if (!_trayIcon) {
        _trayIcon = new QSystemTrayIcon(this);
    } else {
        _trayIcon->disconnect();
    }
#ifdef STANDALONE_AI
    // Agent 独立版：固定配色品牌图标，不随主题变色。
    // 图标本体由 applyAgentBrandIcon() 用 Qt 的 QIcon(path) 加载（保证 ICO 多档尺寸、
    // 各尺寸清晰）；它内部会等插件预热完成，没完成就挂轮询稍后补，绝不在这里同步等。
    // ic 因此可能为空 → 走下面的兜底链，预热完成后由轮询统一替换窗口与托盘图标。
    QIcon ic;
    applyAgentBrandIcon();
#else
    QIcon ic(SVGLoader::getPixmap(QStringLiteral(":/res/svg/mv.svg"), SVGLoader::getSystemColor()));
#endif
    if (ic.isNull()) ic = md.windowIcon();
    if (ic.isNull()) ic = QApplication::windowIcon();
    if (ic.isNull()) ic = QApplication::style()->standardIcon(QStyle::SP_ComputerIcon);
    _trayIcon->setIcon(ic);
    _trayIcon->setToolTip(md.windowTitle().isEmpty()
        ? QCoreApplication::applicationName() : md.windowTitle());

    if (auto* old = _trayIcon->contextMenu()) old->deleteLater();
    auto* menu = new QMenu();
    _trayMenu = menu; // 存成员，语言切换时刷新文本
    MVMessageBox::setMenuBackground(menu);
    auto* showAct = menu->addAction(
        QIcon(SVGLoader::getPixmapSystem(":/res/svg/eye.svg")), tr("Show"));
    _trayShowAct = showAct;
    // 重置 WebEngine：销毁/重建 AI 聊天后端（profile + renderer 子进程），释放 Chromium 侧内存。
    // 2026-09 内存排查结论：主进程内无干净杠杆让 PartitionAlloc 高水位回落（reload 只重建
    // 渲染进程、defaultProfile 常驻），唯一手段即整体销毁自建 profile 后端再重建（短暂白屏）。
    auto* resetAct = menu->addAction(
        QIcon(SVGLoader::getPixmapSystem(":/res/svg/reset.svg")), tr("Reset WebEngine"));
    _trayResetEngineAct = resetAct;
    menu->addSeparator();
    auto* quitAct = menu->addAction(
        QIcon(SVGLoader::getPixmapSystem(":/res/svg/close_circle.svg")), tr("Quit"));
    _trayQuitAct = quitAct;
    _trayIcon->setContextMenu(menu);

    auto restore = [this]() {
        if (!_standaloneShell) return;
        _standaloneShell->showNormal();
        _standaloneShell->raise();
        _standaloneShell->activateWindow();
#if defined(Q_OS_WIN)
        if (auto* h = (HWND)_standaloneShell->winId()) {
            SetForegroundWindow(h);
            SetWindowPos(h, HWND_TOP, 0,0,0,0, SWP_NOMOVE|SWP_NOSIZE|SWP_SHOWWINDOW);
        }
#endif
    };
    connect(showAct, &QAction::triggered, this, restore);
    // 托盘触发时窗口可能隐藏在后台：先恢复显示，确认框与重建白屏过程才对用户可见
    connect(resetAct, &QAction::triggered, this, [this, restore]() {
        restore();
        resetWebEngineProfile();
    });
    connect(_trayIcon, &QSystemTrayIcon::activated, this,
        [restore](QSystemTrayIcon::ActivationReason r){
            if (r == QSystemTrayIcon::Trigger || r == QSystemTrayIcon::DoubleClick) restore();
        });
    connect(_trayIcon, &QSystemTrayIcon::messageClicked, this, restore);
    connect(quitAct, &QAction::triggered, this, [this]() { quitFromTray(); });

    _trayIcon->show();
    QTimer::singleShot(800, _trayIcon, [tray = _trayIcon]() {
        if (tray && !tray->isVisible()) tray->show();
    });
}

void AIChatDialog::setupChatRenderConnections()
{
    auto* cr = _chatRender();
    if (!cr) return;
    connect(cr, &AIChatRender::switchProjectRequested, this, &AIChatDialog::onSwitchProject);
    connect(cr, &AIChatRender::switchSessionRequested, this, &AIChatDialog::onSwitchSession);
    connect(cr, &AIChatRender::openProjectByDirRequested, this, &AIChatDialog::onOpenProjectByDir);
    connect(cr, &AIChatRender::createNewSessionRequested, this, &AIChatDialog::onCreateNewSession);
    // 关闭窗口选择框（退出程序 / 最小化到托盘 + 记住我的选择）回传
    connect(cr, &AIChatRender::closeActionAnswered, this, &AIChatDialog::onCloseActionAnswered);
    bindHistoryNavigation();
    bindAttachmentsAndMessageInput();
    bindAgentsAndCommandsCatalog();
    bindConfigAndDirectoryTree();
    bindChatListAndProjectLifecycle();
    bindMediaAndPromptOptimize();
    bindTerminal();
    bindGitAndSystem();
    bindSshBridge();
}

void AIChatDialog::bindHistoryNavigation()
{
    auto* cr = _chatRender();
    if (!cr) return;

    // 用户消息回退（ZCode 对齐）：messageID 寻址 + 非破坏性 + 文件回滚独立询问。
    // 前端只在用户消息的 Undo 按钮上触发，不提供任何命令入口。
    connect(cr, &AIChatRender::rewindRequested, this, [this](const QString& messageId, int fallbackIndex) {
        withSessionContext(activeSession(), [this, messageId, fallbackIndex]() {
            int idx = _chatManager->indexOfMessage(messageId);
            if (idx < 0) idx = fallbackIndex;
            if (idx < 0 || idx >= _chatManager->history()->size()) {
                // 前端点回退时已经把原文放回输入框了，这里必须明确告诉用户没回退成功，
                // 否则用户重发就变成一条重复消息（ZCode finishUnavailableConversationRewind：
                // 失败不伪造 RewindTriggered，界面不能装作回退过）。
                if (_chatRender())
                    _chatRender()->notifyStreamError(
                        tr("回退失败：目标消息已不在当前对话里，请刷新对话后重试。"));
                return;
            }
            aiStop();
            // 回退 = 强行终止本轮，必须和「停止」按钮同一套收尾（AIChatDialog.cpp:1612、
            // 5390、9289 等所有中止路径都有这一段）。缺了它，isSending / isToolFollowUp
            // 会以残留状态留在会话里，直接影响用户紧接着发的那条消息：
            //   · isToolFollowUp 残留 true → ChatSession::sendMessage 不再新建用户消息
            //     （ChatSession.cpp:409 的门），用户刚发的那条**不会进历史**，请求带着
            //     裁剪后的旧上下文发出 —— 界面表现「没发出去 / 界面没反应」；
            //   · isSending 残留 true → 下一条消息被判为「运行中」排进待发队列，不立即发送。
            setIsToolFollowUp(false);
            setIsSending(false);
            setToolRoundActive(false);
            syncRunningState();
            // 其余收尾全部在 ChatSession 里：停旧分支后台任务、清 pendingToolCalls /
            // anthropicBlocks / readFileCounts、重置空转与压缩计数、落盘、刷新列表、通知前端。
            if (auto* s = activeSession(); s && !s->rewindToMessage(messageId, idx)) {
                if (_chatRender())
                    _chatRender()->notifyStreamError(
                        tr("回退失败：目标消息已不在当前对话里，请刷新对话后重试。"));
                return;
            }
            _renderChatFn(QString(), QString());
        });
    });

    // 文件恢复是**独立动作**（ZCode applyFileRewind）：用户在提示里选「恢复文件」才走这里。
    // 边界由 rewindToMessage 记在 manager 上，回退后目标消息已不在历史里，不能再按 id 反查。
    connect(cr, &AIChatRender::applyRewindFilesRequested, this, [this]() {
        withSessionContext(activeSession(), [this]() {
            if (!_chatManager)
                return;
            _chatManager->applyRewindFiles();
            // 撤销后的 file_changes 要立刻落盘：回退那一步已经 saveChat 过一次，
            // 这里不补一次的话，撤销掉的条目还留在 JSON 里，重启后会「复活」成可撤销项。
            if (auto* s = activeSession())
                s->saveChat();
        });
    });

    // force=true 的「连冲突文件一起恢复」已收口到 setRewindApplyProvider：
    // 前端 await applyRewindFilesAsync 直达 manager 的池任务，restore 在单线程池里跑
    // （GUI 零阻塞），saveChat 挂在同一条 then 链上 —— 应答到达时落盘已完成。

    connect(cr, &AIChatRender::refreshMessageRequested, this, [this](int messageIndex) {
        withSessionContext(activeSession(), [this, messageIndex]() {
            if (messageIndex >= 0 && messageIndex < _chatManager->history()->size()) {
                aiStop();
                clearPendingPrompts();
                if (_mv && _chatRender())
                    _chatRender()->setPendingPromptCount(0);
                pendingToolCalls() = QJsonArray();
                readFileCounts().clear();
                _chatManager->cropHistory(messageIndex);
                toolDisplayBuffer().clear();
                _streamController->clearAll();
                setRenderedMsgCount(0);
                if (!_subagentDisplayHistories.isEmpty()) {
                    _subagentDisplayHistories.clear();
                    _subagentDisplayNames.clear();
                    if (_subagentDisplayThrottle) _subagentDisplayThrottle->stop();
                }
                if (_mv && _chatRender()) _chatRender()->setSubagentDisplays(QJsonArray());
                clearRecentAiOutputFiles();
                _renderChatFn(QString(), QString());
                saveChat();
                if (!isSending()) {
                    setIsToolFollowUp(true);
                    _startStreaming();
                }
            }
        });
    });

    connect(cr, &AIChatRender::branchFromMessageRequested, this, [this, cr](int messageIndex) {
        withSessionContext(activeSession(), [this, cr, messageIndex]() {
            aiStop();
            if (messageIndex < 0 || messageIndex >= _chatManager->history()->size()) return;
            saveChat();
            QJsonArray branchMessages;
            const auto& msgs = _chatManager->history()->messages();
            for (int i = 0; i <= messageIndex; ++i)
                branchMessages.append(msgs[i]);
            if (branchMessages.isEmpty()) return;
            QString curDir = QFileInfo(chatFile()).absolutePath();
            QString newTs = QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss");
            QString newFile = curDir + QStringLiteral("/chat_") + newTs + QStringLiteral(".json");
            QJsonObject chat;
            chat["id"] = QFileInfo(newFile).baseName();
            // timestamps
            auto range = AIChatHelper::extractMessageTimeRange(branchMessages);
            if (!range.firstTime.isEmpty()) chat["first_message_time"] = range.firstTime;
            if (!range.lastTime.isEmpty()) {
                chat["last_message_time"] = range.lastTime;
                chat["updated"] = range.lastTime;
            } else {
                chat["updated"] = AIChatHelper::chatTimestamp();
            }
            chat["config"] = QJsonObject{
                {"modelName", _configManager->modelName()},
                {"thinkingMode", _configManager->thinkingMode()},
                {"agent", _configManager->currentAgent()},
                {"autoAllowOutsideDir", autoAllowOutsideDir()}
            };
            // 标题取自会话缓存（ChatSession::listDisplayTitle：内存直读；冷会话按
            // size+mtime 缓存一次），不再为它整份 fromJson 当前 chat 文件（5MB 级）。
            QString title = sessionContext() ? sessionContext()->listDisplayTitle() : QString();
            if (title.isEmpty())
                title = AIChatHelper::generateChatTitle(branchMessages, QFileInfo(newFile).baseName());
            chat["title"] = title + QStringLiteral(" (分支)");
            chat["messages"] = branchMessages;

            // 方案A：分支保留压缩状态，避免分支后退化为全量提交。
            // 仅当分支点落在"最近保留区"（未被摘要化）内或之后（messageIndex >= chatTailIdx）
            // 时压缩状态对分支仍然有效；分支点在压缩区之内时，早期原始消息本就是
            // 该分支的合法上下文，全量提交语义正确，故不携带压缩状态。
            // 注意：只合并 compaction 字段，不合并 messages（用裁剪后的 branchMessages），
            // 也不合并 file_changes（其索引基于原会话坐标，分支后坐标错位可能导致撤销误伤）。
            if (auto* compaction = _chatManager->compaction();
                compaction && compaction->hasCompaction() &&
                !compaction->compactedHistory().isEmpty() &&
                messageIndex >= compaction->chatTailIdx()) {
                const auto coreData = _chatManager->saveChat();
                chat[QStringLiteral("has_compaction")] =
                    coreData.value(QStringLiteral("has_compaction"));
                chat[QStringLiteral("compacted_tail_idx")] =
                    coreData.value(QStringLiteral("compacted_tail_idx"));
                // 压缩点只带簿记字段（摘要/区间/时间戳），没有会话目录相关的快照引用，
                // 分支直接沿用即可。
                chat[QStringLiteral("compaction_points")] =
                    coreData.value(QStringLiteral("compaction_points"));
                chat[QStringLiteral("compacted_history")] =
                    coreData.value(QStringLiteral("compacted_history"));
                chat[QStringLiteral("compaction_summary_start_idx")] =
                    coreData.value(QStringLiteral("compaction_summary_start_idx"));
            }

            QFile f(newFile);
            if (!f.open(QIODevice::WriteOnly)) return;
            f.write(QJsonDocument(chat).toJson());
            f.close();
            QString prevProjDir = _configManager->projectDir();
            loadChat(newFile);
            Q_EMIT cr->todosUpdated();
            syncModelFromList();
            QString displayName = _configManager->modelName().isEmpty() ? _configManager->model() : _configManager->modelName();
            Q_EMIT cr->configChanged(QStringLiteral("modelName"), displayName);
            Q_EMIT cr->configChanged(QStringLiteral("apiUrl"), _configManager->apiUrl());
            Q_EMIT cr->configChanged(QStringLiteral("apiType"), _configManager->apiType());
            Q_EMIT cr->configChanged(QStringLiteral("thinkingMode"), _configManager->thinkingMode());
            Q_EMIT cr->configChanged(QStringLiteral("autoAllowOutsideDir"), autoAllowOutsideDir());
            _renderChatFn(QString(), QString());
            syncRunningState();
            scheduleChatListUpdated();
            Q_EMIT cr->tokenUsageUpdated();
            if (auto* wv = _mv ? _mv->getWebView() : nullptr)
                wv->page()->runJavaScript(QStringLiteral("setTimeout(function(){if(window.__scrollChatToBottom)window.__scrollChatToBottom();},150);"));
            if (_configManager->projectDir() != prevProjDir)
                Q_EMIT cr->directoryTreeRequested();
        });
    });

    connect(cr, &AIChatRender::dismissSubagentDisplayRequested, this, [this](const QString& id) {
        withSessionContext(activeSession(), [this, id]() {
            bool ok = false;
            quintptr key = id.toULongLong(&ok);
            if (!ok) return;
            _subagentDisplayHistories.remove(key);
            _subagentDisplayNames.remove(key);
            _subagentDisplayOwnerKeys.remove(key);
            _subagentDisplayPersonas.remove(key);
            _subagentDisplaySessionOwners.remove(key);
            _completedSubagentKeys.remove(key);
            pushSubagentDisplaysToFrontend();

            // Also remove the corresponding committed message from history so the
            // dismiss action fully deletes it rather than leaving a ghost entry.
            // A finished subagent exists ONLY in history (persistSubagentDisplayCard
            // moves it out of _subagentDisplayHistories), so clearing the live maps
            // above does nothing for it -- without notifyMessagesUpdated the card stays
            // on screen and the close button looks dead.
            auto* hist = _chatManager->history();
            for (int i = 0; i < hist->size(); ++i) {
                auto msg = hist->at(i);
                if (msg["displayType"].toString() == QStringLiteral("subagent") &&
                    msg["id"].toString() == id) {
                    hist->removeAt(i);
                    setRenderedMsgCount(0);
                    saveChat();
                    if (auto* cr2 = _chatRender()) cr2->notifyMessagesUpdated();
                    break;
                }
            }
        });
    });
}

void AIChatDialog::bindAttachmentsAndMessageInput()
{
    auto* cr = _chatRender();
    if (!cr) return;

    connect(cr, &AIChatRender::attachedImagesReceived, this, [this](const QString& jsonImages) {
        const QJsonArray imgs = QJsonDocument::fromJson(jsonImages.toUtf8()).array();
        pendingAttachedImages() = imgs;
        // Batch 9：非多模态模型看不见图，附件一到就让视觉模型在后台把图读成文本
        // （结果落进读图缓存，发送时由请求构建期替换；不阻塞 GUI）。
        warmImageOcr(imgs);
    });

    // 主体已抽成 AIChatDialog::submitUserMessageTo —— 辅助对话（右侧面板）要在
    // withSessionContext 里跑同一套"排队 / 斜杠命令 / 发送 + 续流"逻辑，两处不能各写一份。
    connect(cr, &AIChatRender::sendMessageRequested, this, [this](const QString& text, const QString& displaySegmentsJson) {
        auto* uiSession = activeSession();
        if (!uiSession) return;
        if (!allowAnotherConcurrentSession(uiSession)) return;
        submitUserMessageTo(uiSession, text, displaySegmentsJson);
    });

    // Gen UI：visualize 页面里的控件值回传。卡片就渲染在活动会话的视图里，所以落活动会话。
    connect(cr, &AIChatRender::genUiStateRequested, this,
            [this](const QString& pageId, const QString& json) {
                if (auto* s = activeSession()) s->setGenUiState(pageId, json);
            });

    connect(cr, &AIChatRender::stopMessageRequested, this, [this]() {
        withSessionContext(activeSession(), [this]() {
            // goalEvalInProgress()：评估期间 isSending=false 且没有运行中的子代理，
            // 旧条件进不来，评估器根本停不下来（用户点了停止却仍在烧 token）。
            if (isSending() || !runningSubagents().isEmpty() || activeSubagent()
                || goalEvalInProgress()) {
                clearPendingPrompts();
                if (_mv && _chatRender())
                    _chatRender()->setPendingPromptCount(0);
                aiStop();
                QTimer::singleShot(0, this, [this]() { playSoundFile(QStringLiteral("nope-03.aac")); });
                pendingToolCalls() = QJsonArray();
                anthropicBlocks().clear();
                setIsToolFollowUp(false);
                readFileCounts().clear();
                setIsSending(false);
                // 用户停止：本回合结束，释放 message_bot exchange（下次从新链开始），
                // 并丢弃尚未投递的 reply_to "user" 答复。
                endBotExchangeForSession(sessionContext());
                syncRunningState();
                toolDisplayBuffer().clear();
                _streamController->clearThinking();
                if (_mv) _chatRender()->notifyStreamingUpdate();
                if (!chatFile().isEmpty()) saveChat();
                // 前端 running=false 只停表、不再清流式正文（等消息落地后统一清）。
                // 停止路径不走 clearStreamingState，这里不补一次消息刷新，半截正文会
                // 一直挂在消息流末尾，直到下一轮发送。
                if (_mv) {
                    if (auto* chatRender = _chatRender()) chatRender->notifyMessagesUpdated();
                }
                // 用户中断的一轮也要就地更新列表条目（截断的回复/条数/updated），
                // 而不是发一个"去拉"的信号干等下一次全目录扫描
                refreshChatListEntryForSession(sessionContext());
            }
            // 停止按钮等于暂停 goal：旧实现只停流、不碰控制器，state 停在 Pursuing
            // 但既无流也无评估 → 永久空转（/goal 新目标被拒、排队消息被持续压制）。
            // 复用 pause 分支：取消评估器、清评估标志、渲染暂停提示。
            if (_goalController && _goalController->isPursuing()
                && _goalSession && _goalSession == sessionContext()) {
                handleGoalLifecycle(QStringLiteral("pause"));
            }
        });
    });

    connect(cr, &AIChatRender::cancelCurrentPendingRequested, this, [this]() {
        withSessionContext(activeSession(), [this]() {
            if (hasPendingPrompts()) {
                removeLastPendingPrompt();
                if (_mv && _chatRender())
                    _chatRender()->setPendingPromptCount(pendingPromptCount());
            }
        });
    });

    connect(cr, &AIChatRender::cancelAllPendingRequested, this, [this]() {
        withSessionContext(activeSession(), [this]() {
            if (hasPendingPrompts()) {
                clearPendingPrompts();
                if (_mv && _chatRender())
                    _chatRender()->setPendingPromptCount(0);
            }
        });
    });

    connect(cr, &AIChatRender::sendPendingNowRequested, this, [this](int index) {
        auto* uiSession = activeSession();
        if (!uiSession) return;
        withSessionContext(uiSession, [this, uiSession, index]() {
            if (index < 0 || index >= pendingPromptCount()) return;
            // 只发用户点的那一条，其余留在队列里等本轮结束按原顺序补发。
            const PendingPrompt picked = uiSession->takePendingPromptAt(index);
            if (isSending() || !runningSubagents().isEmpty() || activeSubagent()) {
                // aiStop() 会同步触发 finished → flushPendingPrompt()，后者从队头再取一条
                // 补发。先摘下剩余队列、中断完再原样放回，否则"立刻发送"会把后面排队的
                // 消息一起带出去。
                const QQueue<PendingPrompt> rest = uiSession->pendingPrompts();
                uiSession->clearPendingPrompts();
                aiStop();
                pendingToolCalls() = QJsonArray();
                anthropicBlocks().clear();
                setIsToolFollowUp(false);
                readFileCounts().clear();
                setIsSending(false);
                endBotExchangeForSession(sessionContext());   // 打断本轮 = exchange 结束
                syncRunningState();
                toolDisplayBuffer().clear();
                _streamController->clearThinking();
                if (_mv) _chatRender()->notifyStreamingUpdate();
                for (const PendingPrompt& p : rest) uiSession->enqueuePendingPrompt(p);
            }
            pushPendingQueueToFrontend();
            QPointer<ChatSession> guard(uiSession);
            QTimer::singleShot(0, this, [this, guard, picked]() {
                if (_shuttingDown.load()) return;
                withSessionContext(guard, [this, guard, picked]() {
                    if (guard) {
                        // 该条目的图片附件随它一起发；队列其余条目不动
                        guard->pendingAttachedImages() = picked.images;
                        // 与 submitUserMessageTo 同款：发送期间强制 isToolFollowUp=false，
                        // 否则残留的 true 会让 ChatSession::sendMessage 跳过「新建用户消息」，
                        // 这条待发消息就永远进不了历史（"没发出去"）。
                        const bool oldTfu = guard->isToolFollowUp();
                        guard->setIsToolFollowUp(false);
                        guard->sendMessage(picked.text, picked.displaySegmentsJson);
                        guard->setIsToolFollowUp(oldTfu);
                    }
                    setIsToolFollowUp(true);
                    _startStreaming();
                });
            });
        });
    });
}

void AIChatDialog::bindAgentsAndCommandsCatalog()
{
    auto* cr = _chatRender();
    if (!cr) return;

    connect(cr, &AIChatRender::agentsRequested, this, [this, cr]() {
        QJsonArray arr;
        for (const auto& a : _agents)
            arr.append(QJsonObject{{"agentName", a.name}, {"description", a.description}, {"role", a.role}, {"modelName", a.modelName}});
        cr->_cachedAgents = arr;
    });

    connect(cr, &AIChatRender::skillsRequested, this, [this, cr]() {
        QJsonArray arr;
        if (_skillManager) {
            const auto& skills = _skillManager->installedSkills();
            for (const auto& s : skills)
                arr.append(QJsonObject{{"skillName", s.name}, {"description", s.description}});
        }
        cr->_cachedSkills = arr;
    });

    // ── 宏录制（Record Macro）：录制 AI 操作生成技能 ──
    connect(cr, &AIChatRender::startRecordingRequested, this, [this]() {
        if (!startMacroRecording() && _mv && _chatRender())
            _chatRender()->notifyRecordingChanged(false);
    });
    connect(cr, &AIChatRender::stopRecordingRequested, this, [this]() {
        stopMacroRecording();
    });
    connect(cr, &AIChatRender::refineRecordedSkillRequested, this, [this]() {
        refineRecordedSkill();
    });
    connect(cr, &AIChatRender::createRecordedSkillRequested, this,
            [this](const QString& name, const QString& description,
                   const QString& prompt, const QString& toolsCsv) {
                createRecordedSkill(name, description, prompt, toolsCsv);
            });
    connect(cr, &AIChatRender::cancelRecordedSkillRequested, this, [this]() {
        cancelRecordedSkill();
    });

    connect(cr, &AIChatRender::commandsRequested, this, [this, cr]() {
        cr->_cachedCommands = _slashHandler ? _slashHandler->commandsJson() : QJsonArray();
    });

    connect(cr, &AIChatRender::injectFileReferenceRequested, this, [this](const QString& filePath) {
        QString displayPath = filePath;
        if (!_configManager->projectDir().isEmpty()) {
            QString normPath = QDir::cleanPath(filePath).replace(QLatin1Char('\\'), QLatin1Char('/'));
            QString normProj = QDir::cleanPath(_configManager->projectDir()).replace(QLatin1Char('\\'), QLatin1Char('/'));
            if (normPath.startsWith(normProj + QLatin1Char('/'), Qt::CaseInsensitive))
                displayPath = normPath.mid(normProj.length() + 1);
        }
        if (_mv) {
            if (auto* wv = _mv->getWebView()) {
                QJsonObject chipObj;
                chipObj["display"] = QStringLiteral("#") + QFileInfo(displayPath).fileName();
                chipObj["actual"] = QStringLiteral("#") + displayPath;
                chipObj["kind"] = QStringLiteral("file");
                QString jsonStr = QString::fromUtf8(QJsonDocument(chipObj).toJson(QJsonDocument::Compact));
                wv->page()->runJavaScript(QStringLiteral(
                    "try{window.dispatchEvent(new CustomEvent('promptappend',{detail:%1}));}catch(e){}"
                ).arg(jsonStr));
            }
        }
        if (_chatManager->history()->isEmpty()) return;
        auto fileRef = AIChatHelper::parseFileReference(QStringLiteral("#") + filePath, fileToolEngine());
        if (!fileRef.attachedContent.isEmpty()) {
            auto obj = _chatManager->history()->last();
            obj["content"] = obj["content"].toString() + fileRef.attachedContent;
            _chatManager->history()->replaceLast(obj);
            if (_mv) {
                if (auto* cr2 = _chatRender()) cr2->notifyMessagesUpdated();
            }
        }
    });

    connect(cr, &AIChatRender::executeCommandRequested, this, [this](const QString& commandName) {
        if (commandName == QStringLiteral("compact")) {
            if (_chatManager->history()->size() > _contextKeepRecent) { CompactionRequest req; req.trigger = CompactionTrigger::Manual; req.silent = false; startCompaction(req); }
        } else if (commandName == QStringLiteral("init")) {
            if (!_configManager->projectDir().isEmpty()) doInit();
        } else if (commandName == QStringLiteral("spec")) {
            showInfoNotice(tr("Usage: /spec <description>\nEnter in the chat input, e.g.: /spec build a circle detection tool with edge extraction and radius measurement"));
        } else if (commandName == QStringLiteral("review")) {
            sendMessage(QStringLiteral("/review"));
            withSessionContext(activeSession(), [this]() {
                setIsToolFollowUp(true);
                _startStreaming();
            });
        } else if (commandName == QStringLiteral("new")) {
            requestNewConversation();
            if (auto* cr2 = _chatRender()) {
                scheduleChatListUpdated();
                Q_EMIT cr2->tokenUsageUpdated();
            }
        }
    });
}

void AIChatDialog::bindConfigAndDirectoryTree()
{
    auto* cr = _chatRender();
    if (!cr) return;

    // 全局热键：注册是进程级 RegisterHotKey，动作在渲染库、配置在本层，视图建好就推一次
    cr->applyHotkeys(readHotkeys());

    // 这里原先还预热一次 cr->_cachedConfig（与下面 configRequested 处理器里那段等价的
    // 构建，只是少了 apiType/toolUseEnabled 等几个键）。已删除：
    //   1) 渲染库的 getConfig(key) 是"先 emit configRequested 再由处理器同步重建
    //      _cachedConfig，然后返回它"（AIChatRender.cpp:910-924），前端 bootstrap 期间
    //      必然发一次 getConfig("all")（bridge.ts loadInitial），所以这份构建本来就
    //      会跑一遍 —— 预热只是把同样的活干了两遍；
    //   2) 处理器那份是超集，预热写的键随即被它整体覆盖，留着没有信息价值；
    //   3) 预热发生在 WebEngine 首帧加载的窗口里（showDialog→setupChatRenderConnections
    //      紧跟 createAIChatView），那段时间 GUI 线程与 Chromium 抢堆/CPU：09-28 11:31
    //      的 [GUI-stall] 3683ms 栈就是卡在这段构建的 QJsonObject 分配上
    //      （栈底全是 RtlAllocateHeap/realloc 内部分支）。
    // 唯一理论上的差异：首个 getConfig("all") 之前若有 C++ 侧读 _cachedConfig
    // （getCurrentProjectDir / search / 另存为默认目录 / resolveFileDisplayPath），
    // 这些全是前端在页面加载完成后才发起的调用，届时处理器已经填好。

    connect(cr, &AIChatRender::configRequested, this, [this, cr](const QString& key) {
        if (key == QStringLiteral("all")) {
            Configuration cfg("textEditor", true);
            // 目录限制索引（model id → 该条目的 limit 对象），首次需要时才建：原先是
            // 每个用户模型都对整份目录线性扫一遍（目录是 models.dev 全量快照，最多
            // 7000+ 条），O(模型数×目录数) 的 QJsonObject 转换 + 字符串比较全在 GUI 线程，
            // 且本处理器每次 getConfig("all") 都会跑（页面加载 + 每次会话/工程切换补发的
            // configChanged）。一次建表后按 id O(1) 命中，语义与原 break-on-match 一致。
            QHash<QString, QJsonObject> catalogLimits;   // 空 = 还没建表（懒建）
            bool catalogIndexed = false;
            const auto catalogLimitFor = [&](const QString& modelId) -> QJsonObject {
                if (!catalogIndexed) {
                    catalogIndexed = true;
                    const QJsonArray catalog = _configManager->catalogModels();
                    catalogLimits.reserve(catalog.size());
                    for (const auto& cv : catalog) {
                        const QJsonObject co = cv.toObject();
                        const QString id = co.value(QStringLiteral("model")).toString();
                        // 同名重复时保留第一条（与线性扫描"命中即 break"一致）
                        if (!id.isEmpty() && !catalogLimits.contains(id))
                            catalogLimits.insert(id, co.value(QStringLiteral("limit")).toObject());
                    }
                }
                return catalogLimits.value(modelId);
            };
            QJsonArray mergedModels;
            for (const auto& mv : _configManager->models()) {
                QJsonObject mo = mv.toObject();
                // 按字段补齐目录限制（与 AIConfigManager::resolveModelLimits 同语义）：
                // 条目只填了 context 时 output 也要取到目录值，否则前端「自定义」档
                // 显示的数值会与实际生效值不符（那边缺项只能按兜底值显示）。
                QJsonObject limit = mo[QStringLiteral("limit")].toObject();
                const bool needCtx = limit[QStringLiteral("context")].toInt(0) <= 0;
                const bool needOut = limit[QStringLiteral("output")].toInt(0) <= 0;
                const QString modelId = mo[QStringLiteral("model")].toString();
                if ((needCtx || needOut) && !modelId.isEmpty()) {
                    const QJsonObject cl = catalogLimitFor(modelId);
                    if (needCtx && cl[QStringLiteral("context")].toInt(0) > 0)
                        limit[QStringLiteral("context")] = cl[QStringLiteral("context")].toInt(0);
                    if (needOut && cl[QStringLiteral("output")].toInt(0) > 0)
                        limit[QStringLiteral("output")] = cl[QStringLiteral("output")].toInt(0);
                }
                if (!limit.isEmpty()) mo[QStringLiteral("limit")] = limit;
                mergedModels.append(mo);
            }
            QString modelsStr = QString::fromUtf8(QJsonDocument(mergedModels).toJson(QJsonDocument::Compact));
            QString personasStr = QString::fromUtf8(QJsonDocument(_agentPersonas).toJson(QJsonDocument::Compact));
            // 体积探针：getConfig("all") 的回复里 models/agents/personas 都是长字符串，
            // 序列化在 GUI 线程（[GUI-stall] 449ms 栈：QJsonDocument::toJson ←
            // QMetaObjectPublisher::handleMessage）。字符串大小是现成的，不额外序列化。
            {
                const int total = modelsStr.size() + personasStr.size();
                static int s_lastLoggedTotal = -1;
                if (total > 100000 && total != s_lastLoggedTotal) {
                    s_lastLoggedTotal = total;
                    const int agentsCount = agentListJson().size();
                    if (auto* r = _chatRender())
                        r->perfLog(QStringLiteral("bigReply getConfig/all models=%1 personas=%2 agents=%3")
                                       .arg(modelsStr.size()).arg(personasStr.size()).arg(agentsCount));
                }
            }
            cr->_cachedConfig = QJsonObject{
                {"apiUrl", _configManager->apiUrl()},
                {"apiKey", _configManager->apiKey()},
                {"modelName", _configManager->modelName().isEmpty() ? _configManager->model() : _configManager->modelName()},
                {"apiType", _configManager->apiType()},
                {"thinkingMode", _configManager->thinkingMode()},
                {"agentName", _configManager->currentAgent()},
        {"chatMode", _configManager->chatMode()},
        {"designStyle", _configManager->designStyle()},
                {"projectDir", _configManager->projectDir()},
                {"chatDir", chatDir()},
                {"chatLogEnabled", _configManager->chatLogEnabled()},
                {"ponytailEnabled", _configManager->ponytailEnabled()},
                // flow_* 流程源码工具总开关（默认 false）：关闭时这 5 个工具不进模型工具表
                {"flowToolsEnabled", _configManager->flowToolsEnabled()},
                {"customSystemPrompt", _configManager->customSystemPrompt()},
                {"maxConcurrentSessions", _configManager->maxConcurrentSessions()},
                {"maxConcurrentSubagents", _configManager->maxConcurrentSubagents()},
                {"autoBackgroundEnabled", _configManager->autoBackgroundEnabled()},
                {"toolUseEnabled", cfg.getString("toolUseEnabled", "true")},
                // 操作电脑总开关：关闭时整组桌面控制工具（截屏/鼠标/键盘/窗口/UIA/剪贴板）
                // 不进模型工具表。旧配置无该键 ⇒ 缺省 true（默认开；只有显式 "false" 才关），
                // 与 AIChatHelper::computerUseEnabled 的缺省语义一致。
                {"computerUseEnabled", cfg.getString("computerUseEnabled", "true")},
                // Git 上下文开关：关闭时系统提示词不注入 <gitContext> 节（分支/变更/最近提交）。
                // 缺省 false（2026-11-02 起默认关，对齐 AIChatHelper::gitContextEnabled）；
                // 只有显式 "true" 才是开。
                {"gitContextEnabled", cfg.getString("gitContextEnabled", "false")},
                {"passthrough", m_tokenOptConfig ? m_tokenOptConfig->passthrough() : false},
                {"compactionPercent", m_tokenOptConfig ? m_tokenOptConfig->compactionPercent() : 80.0},
                // 微压缩开关（默认 false，对齐 ZCode：opt-in，清旧工具结果省 token 但会丢细节）
                {"microcompactEnabled", m_tokenOptConfig ? m_tokenOptConfig->microcompactEnabled()
                                                         : false},
                {"firstTokenTimeoutMin", m_tokenOptConfig ? m_tokenOptConfig->firstTokenTimeoutMin() : 5},
                {"requestDelayMs", m_tokenOptConfig ? m_tokenOptConfig->requestDelayMs() : 0},
                // 流式空闲超时（秒）：设置页滑块读写 tokenOpt.streamIdleTimeoutSec，
                // 这里回显进程级运行值，保证前端显示与实际生效值一致（0 = 关闭）。
                {"streamIdleTimeoutSec", SSEStreamClient::idleTimeoutMs() / 1000},
                // 单条工具结果回显上限（字符）：默认 2000（对齐 ZCode 落盘预览）
                {"toolResultMaxChars", m_tokenOptConfig ? m_tokenOptConfig->toolResultMaxChars()
                                                        : AIChatHelper::kToolResultMaxCharsDefault},
                {"models", modelsStr},
                {"agents", agentListJson()},
                {"personas", personasStr},
                {"modelsCatalogUrl", _configManager->modelsCatalogUrl()},
                {"wechatAutoStart", wechatController() ? (wechatController()->autoStart() ? "true" : "false") : "false"},
                {"autoAllowOutsideDir", autoAllowOutsideDir()},
                {"globalMemoryEnabled", cfg.getString("globalMemoryEnabled", "false")},
                {"projectMemoryEnabled", cfg.getString("projectMemoryEnabled", "false")},
                {"memoryAutoMaintainEnabled", cfg.getString("memoryAutoMaintainEnabled", "true")},
                {"showBorders", cfg.getString("showBorders", "false")},
                {"streamingCollapsible", cfg.getString("streamingCollapsible", "true")},
                // Close-window behaviour preference ("" = ask every time, "tray", "exit").
                // Same key read by handleCloseRequested(), so the settings page stays authoritative.
                {"aiChatCloseAction", cfg.getString("aiChatCloseAction", "")},
                // 主题模式原始值："true"/"false" 强制深浅，"system" 跟随系统（设置页三选一）
                {"aiChatDarkTheme", cfg.getString("aiChatDarkTheme", "")},
                // 界面模式（应用外壳层）：office / programming / design
                {"uiMode", cfg.getString("uiMode", "office")},
                // 版本检查（UpdateChecker 读同键）
                {"updateAutoCheck", cfg.getString("updateAutoCheck", "true")},
                {"updateRepo", cfg.getString("updateRepo", "chennian64/NewApp8")},
                {"chatFontFamily", cfg.getString("chatFontFamily", "")},
                {"chatFontSize", cfg.getString("chatFontSize", "14")},
                {"editorFontFamily", cfg.getString("editorFontFamily", "")},
                {"editorFontSize", cfg.getString("editorFontSize", "13")},
                {"textFontFamily", cfg.getString("textFontFamily", "")},
                {"textFontSize", cfg.getString("textFontSize", "14")},
                // 群聊上下文限制（设置 → Bot → 群聊上下文）：GroupChatController 读同键
                // （textEditor 组）；默认值与范围同 MVGroupTools（GroupTools.h）口径。
                {"groupPromptFirstLook", cfg.getString("groupPromptFirstLook", "12")},
                {"groupPromptDeltaMax", cfg.getString("groupPromptDeltaMax", "24")},
                {"groupPromptTextLimit", cfg.getString("groupPromptTextLimit", "240")},
                {"groupMaxRoomMessages", cfg.getString("groupMaxRoomMessages", "400")},
                // Bot 收件箱未读上限（设置 → Bot → Bot 收件箱）：BotMessageRouter 读同键，
                // 默认值与范围同 MVBotInbox（BotInbox.h）口径。
                {"botInboxMaxUnread", cfg.getString("botInboxMaxUnread", "10")},
                {"compileEnvironments", readCompileEnvironments()},
                {"webSearchProvider", _configManager->webSearchProvider()},
                {"webExaApiKey", _configManager->webExaApiKey()},
                {"webParallelApiKey", _configManager->webParallelApiKey()},
                {"webDeepseekApiKey", _configManager->webDeepseekApiKey()},
                {"webDeepseekBaseUrl", _configManager->webDeepseekBaseUrl()},
                {"voiceProvider", _configManager->voiceProvider()},
                {"voiceApiUrl", _configManager->voiceApiUrl()},
                {"voiceApiKey", _configManager->voiceApiKey()},
                {"voiceModel", _configManager->voiceModel()}
            };
            // 全局热键 + 窗口内快捷键并入配置缓存：设置页读的就是这批键
            const QJsonObject hotkeys = readHotkeys();
            for (auto it = hotkeys.constBegin(); it != hotkeys.constEnd(); ++it)
                cr->_cachedConfig.insert(it.key(), it.value());
            const QJsonObject appShortcuts = readAppShortcuts();
            for (auto it = appShortcuts.constBegin(); it != appShortcuts.constEnd(); ++it)
                cr->_cachedConfig.insert(it.key(), it.value());
        }
    });

    connect(cr, &AIChatRender::setConfigRequested, this, [this](const QString& key, const QString& value) {
        onSetConfigRequested(key, value);
    });

    // 多用户：用户管理源 + 活跃用户（全局记忆等按用户数据根读它）
    cr->setUserSource(UserManager::instance());
    cr->setActiveDataUser(Configuration::activeUser());
    // 数据根由本侧（能看见 Configuration）解析后推给 render —— render 在 MarkdownRender.dll
    // 里不链接 MVUtil，自己推导会形成第二套口径，改规则时静默错位。见 UserDataRoot.h。
    cr->setMemoryDataRoot(MVUserData::resolvedRoot());

    // 更新检查：自动（节流）+ 菜单手动；结果经 AIChatRender 信号推给前端
    _updateChecker = new UpdateChecker(this);
    cr->setUpdateSource(_updateChecker);
    connect(_updateChecker, &UpdateChecker::updateCheckFinished, this,
            [cr](const QJsonObject& result) {
        cr->notifyUpdateCheckResult(result);
    });
    // 下载安装：进度与结果同样推给前端（安装成功后 UpdateChecker 会自己退出进程）
    connect(_updateChecker, &UpdateChecker::updateDownloadProgress, this,
             [cr](qint64 received, qint64 total) {
        cr->notifyUpdateDownloadProgress(received, total);
    });
    connect(_updateChecker, &UpdateChecker::updateDownloadFinished, this,
             [cr](bool ok, const QString& error) {
        cr->notifyUpdateDownloadFinished(ok, error);
    });
    // 更新检查：自动（节流）+ 菜单手动；结果经 AIChatRender 信号推给前端。
    // 停在登录页时 lastUpdateCheck 在空用户配置里读不到，每次启动都必然放行，
    // 等于登录页背后白跑一次 GitHub 请求——延后到登录完成再检查。
    if (!_startupDeferred)
        _updateChecker->checkAutoThrottled();

    // 切换用户/注销：前端用户菜单调用，经 _restartRequested 重启到登录页
    connect(cr, &AIChatRender::switchUserRequested, this, [this](const QString& name, const QString& token) {
        requestUserSwitch(name, token);
    });
    connect(cr, &AIChatRender::logoutRequested, this, [this]() {
        requestLogout();
    });

    // 目录树异步请求的 generation 计数（同 cr 生命周期，shared_ptr 免悬挂）
    auto dirTreeGen = std::make_shared<std::atomic<quint64>>(0);
    connect(cr, &AIChatRender::directoryTreeRequested, this, [this, cr, dirTreeGen]() {
        auto* fte = fileToolEngine();
        const QSharedPointer<IRemoteFileSystem> remote = fte ? fte->remoteFs() : nullptr;
        // 身份说"这是远程工程"但后端拿不到（连接被拒/主机配置已删）时必须停下：
        // 拿 QDir 去遍历 /home/dev/app，Windows 会把它当当前盘的相对路径，
        // 结果是一棵指向不存在位置的假树。
        if (!remote && !_configManager->projectUri().isEmpty()) return;
        QString rootPath = fte ? fte->projectDir() : QString();
        if (rootPath.isEmpty()) rootPath = _configManager->projectDir().trimmed();
        // 远程工程的根就是远端 POSIX 路径，取不到时不能退回本机桌面 —— 那会让
        // 远程分组显示成另一台机器上的目录内容，看起来像"切工程没生效"。
        if (remote && rootPath.isEmpty()) return;
        if (rootPath.isEmpty()) rootPath = QDir::homePath() + QStringLiteral("/Desktop");
        // 目录遍历是数百次 stat 的同步 IO（NTFS 冷缓存 10-200ms；远端是数十次 SFTP
        // 往返），一律挪线程池；完成后回 GUI 线程赋值。generation 计数丢弃乱序过期
        // 结果（快速连点时旧请求可能晚于新请求完成），invokeMethod 带上下文对象防 cr
        // 悬挂。计数器用 shared_ptr 持有：worker 不捕获 this，UI 析构也无悬挂。
        const quint64 myGen = dirTreeGen->fetch_add(1) + 1;
        (void)QtConcurrent::run([cr, rootPath, myGen, dirTreeGen, remote]() {
            // 深度本地 2 / 远端 1：本地多走一层只多几次 readdir，远端每多一层是把
            // 上一轮的目录数乘一遍的 SFTP 往返。浅一层换来的是"秒开"，深层目录
            // 仍能看到、点进去再列。
            const QJsonArray tree = remote
                ? AIChatHelper::buildRemoteDirTree(remote, rootPath, 1)
                : AIChatHelper::buildDirTree(rootPath, 2);
            QMetaObject::invokeMethod(cr, [cr, tree, myGen, dirTreeGen]() {
                if (myGen != dirTreeGen->load()) return;  // 已有更新的请求，丢弃过期结果
                cr->_cachedDirectoryTree = tree;
                Q_EMIT cr->directoryUpdated();
            }, Qt::QueuedConnection);
        });
    });

    // 系统字体枚举同理：枚举（families + 每族 isFixedPitch，冷缓存可达数百 ms）
    // 丢线程池，完成后回 GUI 线程赋值并通知前端重取。busy 标志保证同一 cr 只枚举
    // 一次（字体列表运行期稳定）；worker 不捕获 this，UI 析构无悬挂。
    auto fontBusy = std::make_shared<std::atomic<bool>>(false);
    connect(cr, &AIChatRender::systemFontsRequested, this, [cr, fontBusy]() {
        if (fontBusy->exchange(true)) return;   // 已有枚举在跑，忽略重复请求
        (void)QtConcurrent::run([cr, fontBusy]() {
            const QJsonObject fonts = AIChatRender::buildSystemFonts();
            QMetaObject::invokeMethod(cr, [cr, fonts, fontBusy]() {
                fontBusy->store(false);
                cr->_cachedSystemFonts = fonts;
                Q_EMIT cr->systemFontsUpdated();
            }, Qt::QueuedConnection);
        });
    });

    connect(cr, &AIChatRender::expandDirectoryRequested, this, [this, cr](const QString& path) {
        auto* fte = fileToolEngine();
        const QSharedPointer<IRemoteFileSystem> remote = fte ? fte->remoteFs() : nullptr;
        if (!remote && !_configManager->projectUri().isEmpty()) return;  // 同上：远程身份没有后端就停下
        // 展开一个目录 = 本地一次 readdir / 远端一个 SFTP 往返（几十毫秒起，
        // 掉线时还要等重连）。以前这一句直接写在 GUI 线程上，现在一律进线程池，
        // 列完再回 GUI 线程把 children 挂进缓存树。
        (void)QtConcurrent::run([cr, remote, path]() {
            // 远端只列被点开的这一层（depth 0 = 一次 listDir），再深的等用户继续点；
            // 本地沿用原来的 depth 1，一次 readdir 顺手把下一层带好，省得连点。
            const QJsonArray children = remote
                ? AIChatHelper::buildRemoteDirTree(remote, path, 0)
                : AIChatHelper::buildDirTree(path, 1);
            QMetaObject::invokeMethod(cr, [cr, path, children]() {
                applyDirTreeExpansion(cr->_cachedDirectoryTree, path, children);
                Q_EMIT cr->directoryUpdated();
            }, Qt::QueuedConnection);
        });
    });

    connect(cr, &AIChatRender::selectFileRequested, this, [this, cr](const QString& path) {
        auto* fte = fileToolEngine();
        if (!fte) return;
        const QSharedPointer<IRemoteFileSystem> remote = fte->remoteFs();
        if (!remote && !_configManager->projectUri().isEmpty()) return;
        // resolvePath 对远端只是纯字符串清洗，但存在性检查是一次真 I/O（本地 stat /
        // 远端一个 SFTP 往返），所以确认动作也放线程池，确认有了再回 GUI 线程注入引用。
        const QString absPath = fte->resolvePath(path);
        (void)QtConcurrent::run([cr, remote, absPath, path]() {
            const bool exists = remote ? remote->stat(absPath).exists : QFile::exists(absPath);
            if (!exists) return;
            QMetaObject::invokeMethod(cr, [cr, path]() {
                Q_EMIT cr->injectFileReferenceRequested(path);
            }, Qt::QueuedConnection);
        });
    });

    connect(cr, &AIChatRender::tokenUsageRequested, this, [this, cr]() {
        // 修复多对话串扰：必须读活动会话的 tracker，不能读 m_usageTracker。
        // m_usageTracker 在 withSessionContext（后台会话回调节点）期间会被临时
        // 切换到后台会话的 tracker，此时前端 getTokenUsage 重拉会把后台会话的
        // token 统计写进前端缓存（"切换会话后 Token 统计不对"）。
        ChatSession* sess = activeSession();
        const TokenUsage last = sess && sess->usageTracker() ? sess->usageTracker()->lastUsage() : TokenUsage{};
        const CumulativeTokenUsage cumulative = sess && sess->usageTracker() ? sess->usageTracker()->cumulative() : CumulativeTokenUsage{};
        const int ctxLimit = sess && sess->modelContextLimit() > 0 ? sess->modelContextLimit() : m_tokenOptConfig->contextLimit();
        cr->_cachedTokenUsage = AIChatHelper::buildTokenUsageJson(last, cumulative, ctxLimit,
            sess ? sess->lastContextBreakdown() : QJsonObject());
    });

    connect(cr, &AIChatRender::usageStatisticsRequested, this, [this, cr]() {
        // getUsageStatistics() returns _cachedUsageStatistics immediately, so this handler
        // must NOT do the heavy work inline any more: it used to run the full-archive
        // scan/parse (QDirIterator over every chat_*.json + usage.json) synchronously on
        // the GUI thread (DirectConnection inside a QWebChannel Q_INVOKABLE), freezing the
        // whole UI while the usage dashboard kept spinning. Recompute on a worker thread
        // instead and push the fresh snapshot back via usageStatisticsUpdated.
        const QString chatDirPath = chatDir();
        const AIChatHelper::ModelNameAliases aliases =
            AIChatHelper::buildModelNameAliases(_configManager->models());
        // Prefetch on the GUI thread: Configuration::userDataRoot() reads a process-global
        // QString that user switching may rewrite concurrently — not safe from a worker.
        const QString usageRoot = Configuration::userDataRoot();
        // Bot display names for the by-bot usage dimension. Prefetched here for the same
        // reason (BotRegistry is GUI-thread state); missing ids fall back to the raw id and
        // to the name snapshot archived in usage.json.
        QVariantMap botNames;
        for (const BotDef& b : BotRegistry::self()->bots()) {
            const QString label = b.displayName.isEmpty() ? b.name : b.displayName;
            if (!b.id.isEmpty() && !label.isEmpty())
                botNames.insert(b.id, label);
        }
        // Single-flight: the per-file parse caches inside buildUsageStatistics are
        // function-local statics without locking; serializing runs also makes repeated
        // clicks harmless (warm caches make a rerun cheap).
        static QAtomicInt s_recomputeBusy{0};
        if (!s_recomputeBusy.testAndSetAcquire(0, 1)) return;  // in-flight run will push when done
        (void)QtConcurrent::run([chatDirPath, aliases, usageRoot, botNames, cr]() {
            const QJsonObject stats = AIChatHelper::buildUsageStatistics(chatDirPath, aliases, usageRoot, botNames);
            s_recomputeBusy.fetchAndStoreRelease(0);
            QPointer<AIChatRender> guard(cr);
            if (!guard) return;
            QMetaObject::invokeMethod(cr, [cr, stats]() {
                // 只有统计真的变了才回推。前端每次 getUsageStatistics() 都会 emit
                // usageStatisticsRequested（AIChatRender.cpp:1031 无条件发），而本 handler
                // 每次调用都重算并回推 usageStatisticsUpdated —— 于是
                // 前端拉取 → 全量重算 → 回推 → 前端再拉取 构成永不停歇的环：
                // 标题刷新图标一直闪，且全量归档扫描在后台无限重复空转。
                // 上面的 single-flight 只挡并发，串行接力挡不住；这里靠「没变就不推」断环。
                if (cr->_cachedUsageStatistics == stats) return;
                cr->_cachedUsageStatistics = stats;
                Q_EMIT cr->usageStatisticsUpdated();
            }, Qt::QueuedConnection);
        });
    });

    connect(cr, &AIChatRender::testModelConnectionRequested, this,
            [this, cr](const QString& requestId, const QString& url, const QString& apiKey,
                 const QString& model, const QString& apiType) {
        // 「联通测试」发一次极小的 chat/completions 请求：只要服务端回了 HTTP 响应，
        // 就说明 URL / Key / 协议都通。不走 SSE、不解析流，够用且不必等 token。
        //
        // 端点必须走 AIChatHelper::normalizeEndpointUrl —— 它处理了本项目所有网关形态：
        //   · 已含 /chat/completions、/responses、/messages → 原样使用（跨格式识别）
        //   · 路径以 /vN 结尾（火山引擎 /api/plan/v3 这类）→ 只补资源路径，不补 /v1
        //   · 其余才补 /v1/资源路径
        // 之前在这里自己无条件拼 base + "/v1/chat/completions"，把用户填的
        // .../api/plan/v3 拼成 .../api/plan/v3/v1/chat/completions，直接 404。
        const QString endpoint = AIChatHelper::normalizeEndpointUrl(url, apiType);
        if (endpoint.trimmed().isEmpty()) {
            Q_EMIT cr->testConnectionFinished(requestId, false, QStringLiteral("empty url"));
            return;
        }
        const QUrl parsed(endpoint);
        if (!parsed.isValid() || parsed.scheme().isEmpty()) {
            Q_EMIT cr->testConnectionFinished(requestId, false,
                                              QStringLiteral("bad url: ") + endpoint);
            return;
        }

        const bool isAnthropic = apiType == QLatin1String("anthropic");
        const bool isResponses = apiType == QLatin1String("openai-responses");

        QNetworkRequest req(parsed);
        req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
        if (isAnthropic) {
            req.setRawHeader("x-api-key", apiKey.toUtf8());
            req.setRawHeader("anthropic-version", "2023-06-01");
        } else {
            req.setRawHeader("Authorization", QByteArray("Bearer ") + apiKey.toUtf8());
        }
        // 联通测试同样要带模型条目的自定义请求头（设置页「请求头」），否则配了网关
        // 必需头（如 OpenCode Go 的 x-opencode-session）的条目永远测不通，用户没法
        // 确认配置对不对。前端传的是已保存的行数据，按 url+model 回找该条目即可；
        // {session} 无人可用，替换成临时 ID（测试是一次性请求，不需要会话稳定）
        if (_configManager) {
            for (const auto& mv : _configManager->models()) {
                const QJsonObject mo = mv.toObject();
                if (mo.value(QStringLiteral("url")).toString().trimmed() != url.trimmed()
                    || mo.value(QStringLiteral("model")).toString().trimmed() != model.trimmed())
                    continue;
                AIChatHelper::applyCustomHeaders(req,
                    AIChatHelper::substituteSessionToken(
                        mo.value(QStringLiteral("headers")).toObject(), QString()));
                break;
            }
        }

        QJsonObject body;
        body.insert(QStringLiteral("model"), model);
        if (isResponses) {
            body.insert(QStringLiteral("max_output_tokens"), 1);
            body.insert(QStringLiteral("input"), QStringLiteral("hi"));
        } else {
            body.insert(QStringLiteral("max_tokens"), 1);
            body.insert(QStringLiteral("messages"), QJsonArray{
                QJsonObject{{QStringLiteral("role"), QStringLiteral("user")},
                            {QStringLiteral("content"), QStringLiteral("hi")}}});
        }
        const QByteArray payload = QJsonDocument(body).toJson(QJsonDocument::Compact);

        auto* mgr = new QNetworkAccessManager(cr);
        QPointer<AIChatRender> guard(cr);
        auto* reply = mgr->post(req, payload);
        // 上限 15s：网关挂住时不能让那一行永远转圈
        auto* timer = new QTimer(reply);
        timer->setSingleShot(true);
        // metaDataChanged（收到响应头）之后 finished（读完整个响应体）也会触发，
        // abort() 同样会补一次 finished。用这个标志保证只上报一次结果。
        auto reported = std::make_shared<bool>(false);
        QObject::connect(timer, &QTimer::timeout, reply, [guard, requestId, reported]() {
            if (*reported) return;
            *reported = true;
            if (guard) Q_EMIT guard->testConnectionFinished(requestId, false, QStringLiteral("timeout"));
        });
        timer->start(15000);

        // 收到 HTTP 响应头即判定：状态码一到就说明 URL / Key / 协议都通了，
        // 没必要等模型把话说完 —— 带推理的模型（GLM、xhigh 档位）可能思考很久才吐
        // 第一个字，等 finished 会白等好几秒。立刻上报成功并 abort，顺带把这次
        // 请求的 token 花费掐断（联通测试只验通路，不需要答案）。
        QObject::connect(reply, &QNetworkReply::metaDataChanged, cr,
                         [reply, requestId, guard, reported]() {
            if (*reported) return;
            const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            if (status < 200 || status >= 400) return;   // 交给下面的 finished 带上报文
            *reported = true;
            if (guard) Q_EMIT guard->testConnectionFinished(requestId, true, QString());
            reply->abort();
        });

        QObject::connect(reply, &QNetworkReply::finished, cr, [reply, requestId, guard, mgr, timer, reported]() {
            timer->stop();
            if (!*reported) {
                *reported = true;
                const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
                if (status >= 200 && status < 400) {
                    if (guard) Q_EMIT guard->testConnectionFinished(requestId, true, QString());
                } else {
                    // 把服务端回的话带回去，比光一个 401 有用得多
                    const QString raw = QString::fromUtf8(reply->readAll().left(300)).simplified();
                    const QString err = status > 0
                        ? QStringLiteral("HTTP %1 %2").arg(status).arg(raw)
                        : reply->errorString();
                    if (guard) Q_EMIT guard->testConnectionFinished(requestId, false, err);
                }
            }
            reply->deleteLater();
            mgr->deleteLater();
        });
    });
}

void AIChatDialog::bindChatListAndProjectLifecycle()
{
    auto* cr = _chatRender();
    if (!cr) return;

    connect(cr, &AIChatRender::chatListRequested, this, [this]() {
        onChatListRequested();
    });

    // Shared tail for every "a new session was just created and switched to" entry
    // point (new chat / chat with the default bot / chat with a picked bot): re-read the
    // model list, push the freshly bound session's config to the frontend, redraw the
    // empty session, then sync the running state and the sidebar list.  Statement order
    // is load-bearing -- all three callers must share this one copy.
    auto afterNewSession = [this, cr]() {
        syncModelFromList();
        QString displayName = _configManager->modelName().isEmpty() ? _configManager->model() : _configManager->modelName();
        Q_EMIT cr->configChanged(QStringLiteral("modelName"), displayName);
        Q_EMIT cr->configChanged(QStringLiteral("apiUrl"), _configManager->apiUrl());
        Q_EMIT cr->configChanged(QStringLiteral("apiType"), _configManager->apiType());
        Q_EMIT cr->configChanged(QStringLiteral("thinkingMode"), _configManager->thinkingMode());
        Q_EMIT cr->configChanged(QStringLiteral("autoAllowOutsideDir"), QString());
        _renderChatFn(QString(), QString());
        syncRunningState();
        scheduleChatListUpdated();
        Q_EMIT cr->tokenUsageUpdated();
        if (auto* wv = _mv ? _mv->getWebView() : nullptr)
            wv->page()->runJavaScript(QStringLiteral("setTimeout(function(){if(window.__scrollChatToBottom)window.__scrollChatToBottom();},150);"));
        QTimer::singleShot(500, this, [this]() { _projectSwitching = false; });
    };

    connect(cr, &AIChatRender::newChatRequested, this, [this, afterNewSession]() {
        // 新建对话不再复用当前会话对象：空会话复用（旧行为）；有内容/运行中的会话
        // 创建新会话对象并切换，旧会话后台继续运行（不 aiStop 打断流）。
        // 旧会话落盘由 requestNewConversation→syncSessionForSwitch 完成；
        // 运行中会话的 _streamController 不 clearAll（后台流数据在它自己的 controller 里）。
        requestNewConversation();
        afterNewSession();
    });

    connect(cr, &AIChatRender::newBotChatRequested, this, [this, afterNewSession]() {
        // 侧栏「Bot」按钮：与 newChatRequested 同序的收尾，只是建会话时绑默认 bot。
        onCreateNewBotSession();
        afterNewSession();
    });

    connect(cr, &AIChatRender::newBotChatWithIdRequested, this, [this, afterNewSession](const QString& botId) {
        // Sidebar bot picker: same sequence as the two above, except the session is
        // bound to the bot the user picked.  An empty id means "no explicit binding"
        // and falls back to the default bot inside createNewSessionWithBot.
        createNewSessionWithBot(botId);
        afterNewSession();
    });

    connect(cr, &AIChatRender::openProjectRequested, this, [this](const QString& projectDir) {
        // 前端"打开工程/切换工程"统一走 onOpenProjectByDir 的完整切换流程。
        // 旧实现是新工程目录的盲区：openProject() 建出的新工程没有任何会话，
        // activeSession() 返回 nullptr → 新建对话（newChatRequested）与发送消息
        // （sendMessageRequested）都因 null 会话被静默丢弃（"新建对话无效、发送
        // 无响应"），且未重绑 render 历史指针（bindActiveSessionToRender 缺失），
        // 前端仍读旧会话容器。onOpenProjectByDir 会补建会话 + injectServices +
        // 重绑视图 + 补发 activeProjectChanged/activeSessionChanged 等全部信号。
        onOpenProjectByDir(projectDir.trimmed());
    });

    connect(cr, &AIChatRender::loadChatRequested, this, [this, cr](const QString& filePath) {
        if (auto* cm = _chatManager; cm && !cm->history()->isEmpty()) saveChat();
        QString prevProjDir = _configManager->projectDir();
        loadChat(filePath);
        Q_EMIT cr->todosUpdated();
        syncModelFromList();
        QString displayName = _configManager->modelName().isEmpty() ? _configManager->model() : _configManager->modelName();
        Q_EMIT cr->configChanged(QStringLiteral("modelName"), displayName);
        Q_EMIT cr->configChanged(QStringLiteral("apiUrl"), _configManager->apiUrl());
        Q_EMIT cr->configChanged(QStringLiteral("apiType"), _configManager->apiType());
        Q_EMIT cr->configChanged(QStringLiteral("thinkingMode"), _configManager->thinkingMode());
        Q_EMIT cr->configChanged(QStringLiteral("autoAllowOutsideDir"), autoAllowOutsideDir());
        _renderChatFn(QString(), QString());
        syncRunningState();
        scheduleChatListUpdated();
        Q_EMIT cr->tokenUsageUpdated();
        if (auto* wv = _mv ? _mv->getWebView() : nullptr)
            wv->page()->runJavaScript(QStringLiteral("setTimeout(function(){if(window.__scrollChatToBottom)window.__scrollChatToBottom();},150);"));
        if (_configManager->projectDir() != prevProjDir)
            Q_EMIT cr->directoryTreeRequested();
    });

    connect(cr, &AIChatRender::deleteChatRequested, this, [this, cr](const QString& filePath) {
        // 运行中的会话禁止删除（当前会话删除会中断流，后台会话会丢本轮内存对话）
        if (_projects) {
            for (auto* p : _projects->projects())
                for (auto* s : p->sessions()->sessions())
                    if (s->chatFile() == filePath && s->isRunning()) return;
        }
        ChatSession::flushPendingSaves();  // 删除前冲刷在途写任务（防文件复活）
        // 删除主体不依赖"当前有活动会话"：withSessionContext 对 null 直接跳过，活动
        // 会话为空时（切工程间隙/启动早期）整个删除会静默失联（点了没反应），所以
        // 只把"删除的是当前打开的会话"这一段放进会话上下文里。
        auto doDelete = [this, cr, filePath]() {
            AIChatHelper::deleteChatFile(filePath);
            // Drop its archive flag too, otherwise the index grows forever with paths of
            // chats that no longer exist.
            AIChatHelper::setChatArchived(chatDir(), filePath, false);
            markChatFilesDeleted();
            // 就地剔除缓存条目：列表刷新不能只等"信号 → 回拉 → 后台全量扫盘 → 结果
            // 落地 → 再补发信号 → 再回拉"这条异步链——旧扫描结果被更新的请求作废、
            // 扫描在途等任何一环掉链子，列表就停在旧快照上，表现为"删除不掉"（磁盘
            // 文件其实已删）。全量重建仍照发，兜住其余磁盘变化。
            cr->removeCachedChat(filePath);
            invalidateChatListCache();
        };
        if (auto* act = activeSession()) {
            withSessionContext(act, [this, cr, filePath, doDelete]() {
                if (chatFile() == filePath) {
                    if (auto* s = activeSession(); s && s->fileChangeTracker()) s->fileChangeTracker()->clearAll();
                    newChat();
                    cr->notifyMessagesUpdated();
                    syncRunningState();
                }
                doDelete();
            });
        } else {
            doDelete();
        }
    });

    connect(cr, &AIChatRender::renameChatRequested, this, [this, cr](const QString& filePath, const QString& newName) {
        if (newName.trimmed().isEmpty()) return;
        // 运行中的会话禁止重命名（改名会挪走会话文件路径，流式写盘路径漂移）
        if (_projects) {
            for (auto* p : _projects->projects())
                for (auto* s : p->sessions()->sessions())
                    if (s->chatFile() == filePath && s->isRunning()) return;
        }
        ChatSession::flushPendingSaves();  // 重命名挪动文件路径前冲刷在途写任务（防旧路径文件复活）
        auto res = AIChatHelper::renameChatFile(filePath, newName);
        if (res.success) {
            if (chatFile() == res.oldFilePath) {
                setChatFile(res.newFilePath);
                notifyCurrentChatFile();
            }
            if (_projects) {
                for (auto* p : _projects->projects()) {
                    for (auto* s : p->sessions()->sessions()) {
                        if (s->chatFile() == res.oldFilePath)
                            s->setChatFile(res.newFilePath);
                    }
                }
            }
            // Rename snap dir
            QString oldSnapDir = QFileInfo(res.oldFilePath).absolutePath() + QStringLiteral("/")
                + QFileInfo(res.oldFilePath).completeBaseName() + QStringLiteral("/rewind_snapshots");
            QFileInfo oldSnapFi(oldSnapDir);
            QString oldPerChatDir = oldSnapFi.absolutePath();
            QString newPerChatDir = oldSnapFi.absolutePath() + QStringLiteral("/chat_") + newName.trimmed();
            if (QDir(oldPerChatDir).exists())
                QDir().rename(oldPerChatDir, newPerChatDir);
            // The archive index is keyed by path, so follow the rename or an archived chat
            // would silently lose its flag (and reappear in a "hide archived" list).
            if (AIChatHelper::readArchivedChats(chatDir()).contains(QDir::cleanPath(res.oldFilePath))) {
                AIChatHelper::setChatArchived(chatDir(), res.oldFilePath, false);
                AIChatHelper::setChatArchived(chatDir(), res.newFilePath, true);
            }
        }
        invalidateChatListCache();
    });

    connect(cr, &AIChatRender::archiveChatRequested, this, [this, cr](const QString& filePath, bool archived) {
        // No running-session guard on purpose: archiving only flips a list-filter bit in
        // chatDir/archived.json and never touches the chat file, so it cannot strand a
        // streaming session the way rename/delete can.
        if (AIChatHelper::setChatArchived(chatDir(), filePath, archived))
            invalidateChatListCache();
    });

    // 工程级 running 守卫：该工程（含 default）下任一会话运行中禁止重命名/删除工程。
    // 身份口径与 ProjectContainer::key() 一致（远程 = ssh:// URI，本地 = 目录）：
    // 只比目录的话，远程分组会命中本机那个同名目录的工程，守卫就看错了对象。
    auto folderHasRunningSession = [this](const QString& projectDir, const QString& projectUri) {
        if (!_projects) return false;
        const QString key = projectUri.isEmpty() ? projectDir : projectUri;
        for (auto* p : _projects->projects()) {
            const bool match = (key == QStringLiteral("default"))
                ? (p->projectDir().isEmpty() && p->projectUri().isEmpty())
                : (p->key() == key);
            if (!match) continue;
            for (auto* s : p->sessions()->sessions())
                if (s->isRunning()) return true;
        }
        return false;
    };

    connect(cr, &AIChatRender::deleteFolderChatsRequested, this,
            [this, folderHasRunningSession](const QString& projectDir, const QString& projectUri) {
        // 工程级 running 守卫：该工程（含 default）下任一会话运行中禁止删除，
        // 避免删除后后台会话 saveChat 重建文件、或删除运行中会话的磁盘历史
        if (folderHasRunningSession(projectDir, projectUri)) return;
        ChatSession::flushPendingSaves();  // 删除前冲刷在途写任务
        onDeleteFolderChatsRequested(projectDir, projectUri);
    });

    connect(cr, &AIChatRender::renameFolderRequested, this,
            [this, cr, folderHasRunningSession](const QString& projectDir, const QString& newName,
                                                const QString& projectUri) {
        // 工程级 running 守卫：该工程（含 default）下任一会话运行中禁止重命名
        //（工程文件夹改名会漂移运行中会话的写盘路径）
        if (folderHasRunningSession(projectDir, projectUri)) return;
        ChatSession::flushPendingSaves();  // 文件夹改名挪动全部会话路径前冲刷在途写任务
        AIChatHelper::renameProjectFolder(chatDir(), projectDir, newName, projectUri);
        // 自定义名按身份存（ChatSession 落库时按同一口径回查）
        _configManager->setProjectCustomName(projectUri.isEmpty() ? projectDir : projectUri,
                                             newName.trimmed());
        saveAiConfig();
        invalidateChatListCache();
    });

    connect(cr, &AIChatRender::exportChatsRequested, this, [this]() {
        if (chatDir().isEmpty()) return;
        QString defaultPath = chatDir() + QStringLiteral("/chat_history_backup_")
            + QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd_HHmmss")) + QStringLiteral(".zip");
        QString path = QFileDialog::getSaveFileName(_dlg, tr("Export Chat History"),
            defaultPath, tr("ZIP Files (*.zip);;All Files (*)"));
        if (path.isEmpty()) return;

        auto* progress = new QProgressDialog(tr("Exporting chat history..."), tr("Cancel"), 0, 100, nullptr);
        progress->setWindowTitle(tr("Export Chat History"));
        progress->setMinimumDuration(0);
        progress->setValue(0);
        auto* md = new MDialog(progress, false);
        md->setWindowModality(Qt::WindowModal);
        md->show();

        auto* cancel = new std::atomic_bool(false);
        connect(progress, &QProgressDialog::canceled, this, [cancel]() { cancel->store(true); });

        // 导出前冲刷在途写任务：后台线程马上要读盘打包，须是最新快照
        ChatSession::flushPendingSaves();
        const QString chatDirCopy = chatDir();
        auto report = makeProgressReporter(progress);
        auto future = QtConcurrent::run([chatDirCopy, path, cancel, report]() {
            return AIChatHelper::exportChatsToZip(chatDirCopy, path, report, cancel);
        });
        auto* watcher = new QFutureWatcher<AIChatHelper::ChatTransferResult>(this);
        connect(watcher, &QFutureWatcher<AIChatHelper::ChatTransferResult>::finished, this,
            [this, watcher, md, cancel]() {
                const auto res = watcher->result();
                const bool cancelled = cancel->load();
                watcher->deleteLater();
                delete cancel;
                if (md->isVisible()) md->close();
                md->deleteLater();
                if (cancelled)
                    MVMessageBox::information(_dlg, tr("Export Chat History"), tr("Export cancelled."));
                else if (res.ok)
                    MVMessageBox::information(_dlg, tr("Export Chat History"), res.message);
                else
                    MVMessageBox::warning(_dlg, tr("Export Chat History"), res.message);
            });
        watcher->setFuture(future);
    });

    connect(cr, &AIChatRender::importChatsRequested, this, [this, cr]() {
        if (chatDir().isEmpty()) return;
        if (anySessionSending()) return;  // 有会话运行中禁止导入，避免覆盖磁盘历史
        QString path = QFileDialog::getOpenFileName(_dlg, tr("Import Chat History"),
            QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation),
            tr("ZIP Files (*.zip);;All Files (*)"));
        if (path.isEmpty()) return;

        auto* progress = new QProgressDialog(tr("Importing chat history..."), tr("Cancel"), 0, 100, nullptr);
        progress->setWindowTitle(tr("Import Chat History"));
        progress->setMinimumDuration(0);
        progress->setValue(0);
        auto* md = new MDialog(progress, false);
        md->setWindowModality(Qt::WindowModal);
        md->show();

        auto* cancel = new std::atomic_bool(false);
        connect(progress, &QProgressDialog::canceled, this, [cancel]() { cancel->store(true); });

        // 导入前冲刷在途写任务：后台线程马上要覆盖磁盘历史
        ChatSession::flushPendingSaves();
        const QString chatDirCopy = chatDir();
        auto report = makeProgressReporter(progress);
        auto future = QtConcurrent::run([path, chatDirCopy, cancel, report]() {
            return AIChatHelper::importChatsFromZip(path, chatDirCopy, report, cancel);
        });
        auto* watcher = new QFutureWatcher<AIChatHelper::ChatTransferResult>(this);
        connect(watcher, &QFutureWatcher<AIChatHelper::ChatTransferResult>::finished, this,
            [this, cr, watcher, md, cancel]() {
                const auto res = watcher->result();
                const bool cancelled = cancel->load();
                watcher->deleteLater();
                delete cancel;
                if (md->isVisible()) md->close();
                md->deleteLater();
                if (cancelled)
                    MVMessageBox::information(_dlg, tr("Import Chat History"), tr("Import cancelled."));
                else if (res.ok) {
                    invalidateChatListCache();
                    MVMessageBox::information(_dlg, tr("Import Chat History"), res.message);
                } else
                    MVMessageBox::warning(_dlg, tr("Import Chat History"), res.message);
            });
        watcher->setFuture(future);
    });

    connect(cr, &AIChatRender::clearAllChatsRequested, this, [this, cr]() {
        if (anySessionSending()) return;  // 有会话运行中禁止清除，避免清空后丢本轮内存对话
        ChatSession::flushPendingSaves();  // 清空前冲刷在途写任务（防文件复活）
        AIChatHelper::clearAllChats(chatDir());
        if (!chatFile().isEmpty()) {
            if (_projects) {
                for (auto* p : _projects->projects())
                    for (auto* sess : p->sessions()->sessions())
                        if (sess->fileChangeTracker()) sess->fileChangeTracker()->clearAll();
            }
            newChat();
            syncRunningState();
        }
        invalidateChatListCache();
    });

    connect(cr, &AIChatRender::openDirectoryRequested, this, [](const QString& dirPath) {
        QDesktopServices::openUrl(QUrl::fromLocalFile(dirPath));
    });

    connect(cr, &AIChatRender::openUrlRequested, this, [](const QString& url) {
        QDesktopServices::openUrl(QUrl(url));
    });
}

void AIChatDialog::bindMediaAndPromptOptimize()
{
    auto* cr = _chatRender();
    if (!cr) return;

    connect(cr, &AIChatRender::audioTranscribeRequested, this, [this](const QString& base64Data, const QString& mimeType) {
        onAudioTranscribeRequested(base64Data, mimeType);
    });

    connect(cr, &AIChatRender::optimizePromptRequested, this, [this](const QString& requestId, const QString& input) {
        // 优化器的创建与 finished/failed 连接都收口在 requestPromptOptimizeFor 里：
        // 辅助对话的润色走同一个入口，两处各建一次会连出两套结果处理。
        requestPromptOptimizeFor(activeSession(), requestId, input);
    });
    connect(cr, &AIChatRender::cancelPromptOptimizeRequested, this, [this]() {
        cancelPromptOptimize();
    });

    connect(cr, &AIChatRender::openFileRequested, this, [this](const QString& filePath) {
        onOpenFileRequested(filePath);
    });

    connect(cr, &AIChatRender::saveFileRequested, this, [this, cr](const QString& filePath, const QString& content, const QString& encoding) {
        // 远程工程的文件绝不能落到本机 saveFileWithEncoding 上：resolvePath 会把
        // '/home/dev/app/main.cpp' 当本机路径拼，文件就写到了开发者自己的磁盘上，
        // 而且没有任何报错。远程写回尚未打通，先明确拒绝（编辑器里的远程文件是只读预览）。
        if (isActiveRemotePath(filePath)) {
            cr->notifyFileError(filePath, tr("Remote files cannot be saved directly (read-only preview)"));
            return;
        }
        QString absPath = fileToolEngine() ? fileToolEngine()->resolvePath(filePath) : filePath;
        QString err = AIChatHelper::saveFileWithEncoding(absPath, content, encoding);
        if (!err.isEmpty()) { cr->notifyFileError(filePath, QStringLiteral("Cannot save file: ") + err); return; }
        if (auto* wv = _mv ? _mv->getWebView() : nullptr) {
            QString ep = filePath;
            ep.replace('\\', QStringLiteral("\\\\")).replace('\'', QStringLiteral("\\'"));
            wv->page()->runJavaScript(QStringLiteral(
                "try{console.log('[editor] calling __markFileSaved');"
                "window.__markFileSaved('%1');}catch(e){console.log('[editor] __markFileSaved error:',e)}"
            ).arg(ep));
        }
        cr->notifyFileSaved(filePath);
    });

    connect(cr, &AIChatRender::revealInExplorerRequested, this, [this](const QString& filePath) {
        // 远程工程的路径在本机资源管理器里不存在（explorer /select 会提示找不到文件）。
        // 远程文件浏览在左侧文件树里做，这里直接忽略。
        if (isActiveRemotePath(filePath)) return;
        QString absPath = fileToolEngine() ? fileToolEngine()->resolvePath(filePath) : filePath;
        absPath = QDir::toNativeSeparators(absPath);
#ifdef Q_OS_WIN
        QProcess::startDetached(QStringLiteral("explorer.exe"),
            QStringList{QStringLiteral("/select,"), absPath});
#else
        QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(absPath).absolutePath()));
#endif
    });
}

// 构造"实时跟随日志文件"的 shell 命令：先等文件出现（后台任务刚启动时日志可能还没落盘），
// 再持续输出新增内容，复用既有 ConPTY 终端链路把输出推到 xterm。
// Windows 用 PowerShell 的 Get-Content -Wait（-Encoding UTF8 对应
// BackgroundCommandManager 外层脚本的 Out-File -Encoding utf8）；Unix 用 tail -f。
static QString backgroundLogTailCommand(const QString& logPath)
{
#ifdef Q_OS_WIN
    QString path = QString(logPath);
    path.replace(QLatin1Char('/'), QLatin1Char('\\'));
    path.replace(QLatin1Char('\''), QLatin1String("''"));  // PowerShell 单引号串内转义
    return QStringLiteral(
        "powershell -NoProfile -Command \""
        "while(-not (Test-Path -LiteralPath '%1')){Start-Sleep -Milliseconds 200};"
        "Get-Content -LiteralPath '%1' -Wait -Tail 500 -Encoding UTF8\"")
        .arg(path);
#else
    QString path = QString(logPath);
    path.replace(QLatin1Char('\''), QLatin1String("'\\''"));  // sh 单引号串内转义
    return QStringLiteral("while [ ! -f '%1' ]; do sleep 0.2; done; tail -f -n 500 '%1'").arg(path);
#endif
}

void AIChatDialog::bindTerminal()
{
    auto* cr = _chatRender();
    if (!cr) return;

    connect(cr, &AIChatRender::createTerminalRequested, this, [this, cr](const QString& shell) {
        int id = _nextTerminalId++;
        QString sh = shell.isEmpty() ? QStringLiteral("cmd.exe") : shell;
        auto* proc = new ConPtyProcess(this);
        _terminalProcesses.insert(id, proc);
        connect(proc, &ConPtyProcess::readyRead, this, [this, cr, id, proc]() {
            QByteArray raw = proc->readAll();
            if (raw.isEmpty()) return;
            QString text = QString::fromUtf8(raw);
            cr->notifyTerminalOutput(id, text);
        });
        if (!proc->start(sh, _configManager->projectDir())) {
            cr->notifyTerminalOutput(id, QStringLiteral("[Failed to start: ") + proc->lastError() + QStringLiteral("]\r\n"));
            _terminalProcesses.remove(id);
            proc->deleteLater();
            return;
        }
        cr->notifyTerminalCreated(id, sh);
    });

    connect(cr, &AIChatRender::writeTerminalRequested, this, [this](int terminalId, const QString& data) {
        if (auto* proc = _terminalProcesses.value(terminalId)) {
            if (proc->isRunning()) {
                proc->write(data.toUtf8());
            }
        }
    });

    connect(cr, &AIChatRender::resizeTerminalRequested, this, [this](int terminalId, int cols, int rows) {
        if (auto* proc = _terminalProcesses.value(terminalId)) {
            proc->resize(cols, rows);
        }
    });

    connect(cr, &AIChatRender::closeTerminalRequested, this, [this](int terminalId) {
        if (auto* proc = _terminalProcesses.take(terminalId)) {
            proc->kill();
            proc->deleteLater();
        }
    });

    connect(cr, &AIChatRender::runCompileCommandRequested, this, [this, cr](const QString& command) {
        int id = _nextTerminalId++;
        auto* proc = new ConPtyProcess(this);
        _terminalProcesses.insert(id, proc);
        connect(proc, &ConPtyProcess::readyRead, this, [this, cr, id, proc]() {
            QByteArray raw = proc->readAll();
            if (raw.isEmpty()) return;
            QString text = QString::fromUtf8(raw);
            cr->notifyTerminalOutput(id, text);
        });
        if (!proc->start(QStringLiteral("cmd.exe"), _configManager->projectDir())) {
            cr->notifyTerminalOutput(id, QStringLiteral("[Failed to start: ") + proc->lastError() + QStringLiteral("]\r\n"));
            _terminalProcesses.remove(id);
            proc->deleteLater();
            return;
        }
        cr->notifyTerminalCreated(id, QStringLiteral("cmd.exe"));
        proc->write((command + QStringLiteral("\r\n")).toUtf8());
    });

    // 后台任务"在终端跟随"：新建终端并在其 shell 会话里跟随日志文件，
    // 新增输出经 ConPTY 即时推到 xterm（编辑器打开 .log 只是静态快照，不会刷新）。
    connect(cr, &AIChatRender::tailBackgroundLogRequested, this, [this, cr](const QString& logPath, const QString& title) {
        int id = _nextTerminalId++;
        auto* proc = new ConPtyProcess(this);
        _terminalProcesses.insert(id, proc);
        connect(proc, &ConPtyProcess::readyRead, this, [this, cr, id, proc]() {
            QByteArray raw = proc->readAll();
            if (raw.isEmpty()) return;
            QString text = QString::fromUtf8(raw);
            cr->notifyTerminalOutput(id, text);
        });
#ifdef Q_OS_WIN
        const QString shell = QStringLiteral("cmd.exe");
#else
        const QString shell = QStringLiteral("bash");
#endif
        if (!proc->start(shell, _configManager->projectDir())) {
            cr->notifyTerminalOutput(id, QStringLiteral("[Failed to start: ") + proc->lastError() + QStringLiteral("]\r\n"));
            _terminalProcesses.remove(id);
            proc->deleteLater();
            return;
        }
        cr->notifyTerminalCreated(id, title.isEmpty() ? QStringLiteral("tail") : title);
        proc->write((backgroundLogTailCommand(logPath) + QStringLiteral("\r\n")).toUtf8());
    });

    connect(cr, &AIChatRender::detectCompileEnvironmentsRequested, this, [this, cr]() {
        struct Probe { const char* id; const char* cmd; const char* args; bool local8bit; };
        static const Probe probes[] = {
            {"python",  "python",  "--version",                      false},
            {"dotnet",  "dotnet",  "--version",                       false},
            {"java",    "java",    "-version",                         false},
            {"cpp_qt",  "qmake",   "--version",                      false},
            {"cpp_qt",  "jom",     "/version",                        false},
            {"cpp_vs",  "cmd.exe", "/c cl 2>&1 | findstr /i \"Microsoft\"", true},
            {"cpp_gcc", "g++",     "--version",                       false},
            {"nodejs",  "node",    "--version",                       false},
        };
        QPointer<AIChatDialog> self = this;
        QtConcurrent::run([self, cr]() {
            if (!self || !cr) return;
            QMap<QString, QJsonObject> merged;
            for (const auto& p : probes) {
                QProcess proc;
                proc.setProgram(QString::fromLatin1(p.cmd));
                proc.setArguments({QString::fromLatin1(p.args)});
                proc.setProcessChannelMode(QProcess::MergedChannels);
                proc.start();
                proc.waitForStarted(3000);
                bool finished = proc.waitForFinished(8000);
                if (proc.state() != QProcess::NotRunning) proc.kill();
                QByteArray raw = proc.readAllStandardOutput();
                if (raw.isEmpty()) raw = proc.readAllStandardError();
                QString text = p.local8bit ? QString::fromLocal8Bit(raw) : QString::fromUtf8(raw);
                text = text.trimmed();
                bool found = finished && !text.isEmpty();
                if (found) {
                    auto lines = text.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
                    text = lines.isEmpty() ? text : lines.first().trimmed();
                }
                QString id = QString::fromLatin1(p.id);
                QJsonObject item = merged.value(id, QJsonObject{{QStringLiteral("id"), id}, {QStringLiteral("found"), false}});
                if (found) {
                    item[QStringLiteral("found")] = true;
                    item[QStringLiteral("version")] = item.contains(QStringLiteral("version"))
                        ? item.value(QStringLiteral("version")).toString() + QStringLiteral("; ") + text
                        : text;
                }
                merged.insert(id, item);
            }
            QJsonArray results;
            for (const auto& item : merged) results.append(item);
            QMetaObject::invokeMethod(cr, [cr, results]() {
                Q_EMIT cr->compileEnvironmentsDetected(results);
            }, Qt::QueuedConnection);
        });
    });
}

void AIChatDialog::bindGitAndSystem()
{
    auto* cr = _chatRender();
    if (!cr) return;

    // === Git bridge ===
    if (!gitManager()) {
        setGitManager(new GitManager(this));
        // 同 syncGitWorkDir：跟活动工程容器，不跟可能残留旧值的 _configManager
        gitManager()->setWorkDir(gitWorkDirForActiveProject());
        cr->setGitSource(gitManager());
    }
    if (_filePanel) _filePanel->setGitManager(gitManager());

    // 窗口置前：通知点击与全局热键共用
    auto bringToFront = [this]() {
        QWidget* win = _dlg ? _dlg->window() : nullptr;
        if (!win) {
            const auto tops = QApplication::topLevelWidgets();
            for (auto* w : tops) {
                if (w->isWindow() && w->isVisible()) {
                    win = w;
                    break;
                }
            }
        }
        if (!win) win = QApplication::activeWindow();
        if (win) {
            win->showNormal();
            win->raise();
            win->activateWindow();
#ifdef Q_OS_WIN
            HWND hwnd = (HWND)win->winId();
            if (hwnd && GetForegroundWindow() != hwnd) {
                INPUT input = {};
                input.type = INPUT_KEYBOARD;
                input.ki.wVk = VK_F22;
                SendInput(1, &input, sizeof(INPUT));
                SetForegroundWindow(hwnd);
                SetWindowPos(hwnd, HWND_TOP, 0, 0, 0, 0,
                             SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW);
            }
#endif
        }
    };
    connect(cr, &AIChatRender::focusWindowRequested, this, bringToFront);

    // 全局热键「显示/隐藏窗口」：已在前台且能收到托盘 → 收起；否则一律唤起到前台。
    // 无托盘模式（宿主程序内嵌的助手）不隐藏：藏起来后用户只能靠热键召回。
    connect(cr, &AIChatRender::toggleWindowRequested, this, [this, bringToFront]() {
        QWidget* win = _standaloneShell ? _standaloneShell.data()
                                        : (_dlg ? _dlg->window() : nullptr);
        if (win && _backgroundModeOn && win->isVisible() && !win->isMinimized() && win->isActiveWindow()) {
            hideToTray();
            return;
        }
        bringToFront();
    });

    connect(cr, &AIChatRender::showNotificationRequested, this,
            [this](const QString& title, const QString& body, const QString& targetChatFile) {
        bool appActive = false;
        const auto tops = QApplication::topLevelWidgets();
        for (auto* w : tops) {
            if (w->isWindow() && w->isVisible() && !w->isMinimized() && w->isActiveWindow()) {
                appActive = true;
                break;
            }
        }
        if (appActive) return;
        auto showBubble = [this, title, body, targetChatFile]() {
            if (!_trayIcon) return;
            // The jump target lives on the tray icon: messageClicked is a separate lambda
            // and cannot see this call's arguments. Always overwritten by the latest
            // notification, so a click maps to the bubble that was actually shown.
            _trayIcon->setProperty("mvTargetChatFile", targetChatFile);
            _trayIcon->showMessage(title, body, QSystemTrayIcon::Information, 5000);
        };
        if (!_trayIcon) {
            _trayIcon = new QSystemTrayIcon(this);
            QIcon icon = QApplication::windowIcon();
            if (icon.isNull())
                icon = QApplication::style()->standardIcon(QStyle::SP_ComputerIcon);
            _trayIcon->setIcon(icon);
            _trayIcon->setToolTip(QCoreApplication::applicationName());
            connect(_trayIcon, &QSystemTrayIcon::messageClicked, this, [this]() {
                // Clicking the bubble opens the conversation it belongs to (when it has a
                // target) and then raises the window. Notifications usually say "the answer
                // is in some other conversation" — raising the window alone would leave the
                // user to go find it.
                const QString target = _trayIcon
                    ? _trayIcon->property("mvTargetChatFile").toString() : QString();
                if (!target.isEmpty())
                    loadChat(target);
                if (auto* cr = _chatRender())
                    Q_EMIT cr->focusWindowRequested();
            });
            _trayIcon->show();
            QTimer::singleShot(500, this, showBubble);
        } else {
            showBubble();
        }
    });

    connect(cr, &AIChatRender::toggleDevToolsRequested, this, [this]() {
        if (_mv) _mv->toggleDevTools();
    });
}

void AIChatDialog::bindSshBridge()
{
    auto* cr = _chatRender();
    if (!cr) return;
    if (!_sshManager)
        _sshManager = new SshProjectManager(this);
    cr->setSshSource(_sshManager);
    // 左侧文件树在远程工程下要用它按 URI 异步列目录（QFileSystemModel 只能读本机磁盘）。
    // bindSshBridge 与文件树的创建顺序不固定，所以这里每次绑定时都补一次 —— setter 幂等。
    if (_filePanel)
        _filePanel->setSshManager(_sshManager);

    // 注册钩子：管理器已经把两条角色连接建好、也确认过目标是个目录，这里只做
    // "登记 + 激活"。返回 false 一律意味着"没登记成"，管理器会把它翻成错误回给
    // 前端 —— 一个没有后端的远程 URI 绝不能进工程表（工具层会把 /home/dev/app
    // 当本地相对路径去读写本机磁盘）。
    _sshManager->setRegisterProjectHook([this](const QString& uri, const QString& dir,
                                               const QSharedPointer<IRemoteFileSystem>& remote) {
        if (!_projects)
            return false;
        auto* p = _projects->openRemoteProject(uri, dir, remote);
        if (!p)
            return false;
        refreshProjectsToFrontend();
        // 激活走既有的工程切换路径（保存旧会话、换服务、进度信号一条龙），排队
        // 执行：此刻还在管理器"等连接结果"的回调栈里，同步重入切换不合适。
        const QString id = p->id();
        QMetaObject::invokeMethod(this, [this, id]() { onSwitchProject(id); }, Qt::QueuedConnection);
        return true;
    });

    connect(_sshManager, &SshProjectManager::endpointLost, this,
            [this](const QString& endpointKey) {
                // 只推一次状态，不做任何"关闭工程"的动作：RemoteFileSystem 会在
                // 自己的工作线程上重连一次（那是它的契约），前端只需把该主机的
                // 工程画成"待重连"，不要弹一个"项目已关闭"的假象。
                qInfo() << "[AIChatDialog] SSH 端点掉线，等待自愈重连:" << endpointKey;
                if (auto* r = _chatRender())
                    r->notifySshConnectionsUpdated();
            });
}

QString AIChatDialog::gitWorkDirForActiveProject() const
{
    auto* p = _projects ? _projects->activeProject() : nullptr;
    const QString dir = p ? p->projectDir().trimmed() : QString();
    return dir.isEmpty() ? _configManager->projectDir() : dir;
}

void AIChatDialog::syncGitWorkDir()
{
    auto* p = _projects ? _projects->activeProject() : nullptr;
    // 远程工程的仓库在对端机器上。本机 GitManager 跑 'git -C /home/dev/app status'
    // 只会看到"目录不存在"，前端据此显示"这不是 git 仓库"是假信号 —— 与其显示错的，
    // 不如清空：git 面板呈现为空状态。远程 git 走 exec 通道，等 GitManager 有后端抽象
    // 之后在这里改成注入 remoteFs。
    // 身份判断同样以活动工程容器为准（config 的 projectUri 会被 push/pop 改写）。
    const bool remoteProject = p ? !p->projectUri().isEmpty()
                                 : !_configManager->projectUri().isEmpty();
    if (remoteProject) {
        // 不发 notifyGitUpdated：切工程不主动拉/推 git。前端在 currentProjectDirChanged
        // 里本地清空 Git 视图，等用户点 Git 栏才拉（lazy；远程工程拉到的也是空）。
        if (auto* cr = _chatRender()) cr->setGitSource(nullptr);
        if (_filePanel) _filePanel->setGitManager(nullptr);
        return;
    }
    // GitManager 只在启动时创建并挂到首个活动工程；切到其它工程时该容器为 nullptr，
    // 直接 return 会导致 workDir 不更新（git 不跟随切换）。→ 按需创建并挂到当前活动工程。
    if (!gitManager()) {
        setGitManager(new GitManager(this));
    }
    // 工作目录取活动工程容器（见 gitWorkDirForActiveProject）：读 _configManager 的话，
    // withSessionContext 把 config 临时/恢复成旧工程目录的窗口里，本工程的 GitManager
    // 会被 setWorkDir 指到上一个工程，之后前端怎么刷新都是上一次的 git。
    // setWorkDir 换目录时会作废缓存 + 丢弃在途旧重建（不排新重建，留给点 Git 栏时）。
    gitManager()->setWorkDir(gitWorkDirForActiveProject());
    if (auto* cr = _chatRender()) {
        // 每次切换都重指向渲染源到当前活动工程的 GitManager（setGitSource 会先断开旧源），
        // 否则切回一个已持有 GitManager 的旧工程时 _gitSource 仍是其它工程的，显示会串。
        cr->setGitSource(gitManager());
        // 刻意不 notifyGitUpdated：切工程不主动推 git（= 不触发前端拉取/后台重建）。
        // 前端在 currentProjectDirChanged 里本地清空面板，点 Git 栏时才 getGitStatus →
        // status() 缓存已空 → 排后台重建返回 loading，完成后 gitChanged 推真实数据。
    }
    if (_filePanel) _filePanel->setGitManager(gitManager());
}

void AIChatDialog::setupSlashCommands()
{
    if (!_slashHandler) {
        _slashHandler = new SlashCommandHandler(this);
        registerSlashCommandDescriptors();
        initSpecAndGoalControllers();
        initGoalEvaluator();
        bindSpecWorkflowSignals();
        bindSlashHandlerActions();
    }
}

void AIChatDialog::registerSlashCommandDescriptors()
{
    if (!_slashHandler) return;
    _slashHandler->registerCommand({QStringLiteral("compact"), tr("Compress context (AI generates summary)"), [this]() { return _chatManager->history()->size() > _contextKeepRecent; }});
        // /rewind 已移除（ZCode 对齐）：回退是用户消息上的动作，压缩点不是回退目标。
        _slashHandler->registerCommand({QStringLiteral("init"), tr("Generate CLAUDE.md project instructions")});
        _slashHandler->registerCommand({QStringLiteral("spec"), tr("Execute spec workflow")});
        _slashHandler->registerCommand({QStringLiteral("goal"), tr("Autonomously pursue a high-level goal (plan + execute loop)")});
        _slashHandler->registerCommand({QStringLiteral("review"), tr("Code review of recent changes")});
        _slashHandler->registerCommand({QStringLiteral("new"), tr("Start a new conversation")});
}

void AIChatDialog::initSpecAndGoalControllers()
{
    if (!_slashHandler) return;
    _specWorkflow = new SpecWorkflowController(_chatManager, _agentRegistry, this);
    auto flushGoalPending = [this]() {
        QPointer<ChatSession> g = _goalSession;
        QTimer::singleShot(0, this, [this, g]() {
            if (g) withSessionContext(g, [this]() { flushPendingPrompt(); });
            else flushPendingPrompt();
        });
    };
        _goalController = new GoalModeController(this);
        // 前端 Goal 卡片：任何状态迁移都推一次（显示/隐藏、轮次、验收标准）。
        // goalStarted 不接 —— 它在 _goalSession 赋值之前发出，带出去的 chatFile 是空的。
        auto pushGoalCard = [this]() { notifyGoalStateChanged(); };
        connect(_goalController, &GoalModeController::criteriaEstablished, this,
                [pushGoalCard](const QString&) { pushGoalCard(); });
        connect(_goalController, &GoalModeController::paused, this, pushGoalCard);
        connect(_goalController, &GoalModeController::resumed, this, pushGoalCard);
        connect(_goalController, &GoalModeController::cleared, this, pushGoalCard);
        connect(_goalController, &GoalModeController::goalCompleted, this, pushGoalCard);
        connect(_goalController, &GoalModeController::goalBlocked, this, pushGoalCard);
        connect(_goalController, &GoalModeController::maxIterationsReached, this, pushGoalCard);
        connect(_goalController, &GoalModeController::goalCompleted, this, [this, flushGoalPending]() {
            // AI's last message is itself the completion summary, already rendered; here just a status hint
            // No status notification on WeChat to save session round quota
            // 但"无人值守"结果要有一个出口（Phase 3 §2.2）：Goal 循环结束正是用户最可能
            // 已经离开的时刻，走 NotificationHub（免打扰 + 1h 限流由 hub 统一把关，微信
            // 未登录时自动退到托盘/静默）。_isWechatCommand 时跳过：那一路已经在
            // sendWechatFollowUpReply 里回推过，再 deliver 会重复发一条。
            if (!_isWechatCommand) {
                QString reason = _goalController ? _goalController->lastReason() : QString();
                QString goal = _goalController ? _goalController->currentGoal() : QString();
                if (reason.isEmpty()) reason = goal.left(200);
                NotificationHub::self()->deliver(QStringLiteral("goal"),
                                                 QStringLiteral("[Goal] ") + tr("Goal completed"),
                                                 reason,
                                                 // Jump target: the conversation the goal ran in.
                                                 _goalSession ? _goalSession->chatFile()
                                                              : QString());
            }
            if (_isWechatCommand) return;
            QString reason = _goalController ? _goalController->lastReason() : QString();
            if (!reason.isEmpty())
                showInfoNotice(tr("Goal completed (evaluator: %1), loop ended.").arg(reason));
            else
                showInfoNotice(tr("Goal completed, loop ended."));
            flushGoalPending();
        });
        connect(_goalController, &GoalModeController::goalBlocked, this, [this, flushGoalPending]() {
            if (!_isWechatCommand) {
                QString reason = _goalController ? _goalController->lastReason() : QString();
                QString goal = _goalController ? _goalController->currentGoal() : QString();
                if (reason.isEmpty()) reason = goal.left(200);
                NotificationHub::self()->deliver(QStringLiteral("goal"),
                                                 QStringLiteral("[Goal] ") + tr("Goal blocked"),
                                                 reason,
                                                 _goalSession ? _goalSession->chatFile()
                                                              : QString());
            }
            if (_isWechatCommand) return;
            QString reason = _goalController ? _goalController->lastReason() : QString();
            if (!reason.isEmpty())
                showInfoNotice(tr("Goal blocked (evaluator: %1), loop stopped (see AI reply above).").arg(reason));
            else
                showInfoNotice(tr("Goal blocked, loop stopped (see AI reply above)."));
            flushGoalPending();
        });
        connect(_goalController, &GoalModeController::maxIterationsReached, this, [this, flushGoalPending]() {
            if (!_goalController) return;
            QString reachedGoal = _goalController->currentGoal();
            int limit = _goalController->maxIterations();
            QString preview = reachedGoal.left(80);
            if (reachedGoal.size() > 80) preview += QStringLiteral("...");
            showInfoNotice(
                tr("Goal reached max iterations (%1), auto-stopped.\nGoal: %2\nUse /goal clear to clear, or /goal <new goal> to start fresh.")
                    .arg(limit).arg(preview));
            flushGoalPending();
        });
}

void AIChatDialog::initGoalEvaluator()
{
    if (!_slashHandler) return;
        _goalEvaluator = new GoalEvaluator(this);
        _goalEvaluator->setSessionFactory(
            [this](const QString& agentName, const QString& prompt) -> SubagentSession* {
            const AgentDef* evalDef = _agentRegistry ? _agentRegistry->findAgent(QStringLiteral("goal-evaluator")) : nullptr;
            if (!evalDef) return nullptr;

            QString evalModelName;
            {
                QJsonObject agentModels = _configManager ? _configManager->agentModels() : QJsonObject();
                if (agentModels.contains(QStringLiteral("goal-evaluator")))
                    evalModelName = agentModels[QStringLiteral("goal-evaluator")].toString();
            }
            QString evalApiUrl, evalApiKey, evalModel, evalApiType;
            int evalCtxLimit = m_tokenOptConfig ? m_tokenOptConfig->contextLimit() : 32000;
            int evalOutLimit = m_tokenOptConfig ? m_tokenOptConfig->outputLimit() : 4096;
            QJsonObject evalEntry;   // 评估器实际使用的模型条目（自定义请求头按它解析）
            if (_configManager && !evalModelName.isEmpty()) {
                // 与 launchSubagentDirectly 一致：在用户模型列表中按显示名(name)匹配，
                // 而非在远端目录里按 model ID 匹配——evalModelName 是显示名，目录里
                // 用到的是 model ID，且目录字段是 url/key 而非 apiUrl/apiKey。
                const QJsonObject mo = AIConfigManager::findModelByName(_configManager->models(), evalModelName);
                if (!mo.isEmpty()) {
                    evalEntry = mo;
                    evalApiUrl = mo[QStringLiteral("url")].toString();
                    if (evalApiUrl.isEmpty()) evalApiUrl = _configManager->apiUrl();
                    evalApiKey = mo[QStringLiteral("key")].toString();
                    if (evalApiKey.isEmpty()) evalApiKey = _configManager->apiKey();
                    evalModel = mo[QStringLiteral("model")].toString();
                    evalApiType = mo[QStringLiteral("type")].toString();
                    resolveModelLimits(mo, _configManager->catalogModels(), evalCtxLimit, evalOutLimit);
                } else {
                    // 不静默回退：见 AIConfigManager::findModelByName 注释
                    qWarning().noquote() << QStringLiteral("[GoalEvaluator] 指定的模型条目「%1」不在模型列表中，已回退主模型").arg(evalModelName);
                }
            }
            if (evalModel.isEmpty()) {
                evalApiUrl = _configManager ? _configManager->apiUrl() : QString();
                evalApiKey = _configManager ? _configManager->apiKey() : QString();
                evalModel = _configManager ? _configManager->model() : QString();
                evalApiType = _configManager ? _configManager->apiType() : QString();
            }

            AgentDef sessionDef = *evalDef;
            sessionDef.extraPrompt = GoalEvaluator::buildSystemPrompt();

            // 评估器默认压到 16k（只读文件做判定，无需大窗口）；用户显式选
            // 「上下文 Max = 默认」时以用户选择为准，覆盖该启发式上限
            AIChatDialog::applyContextMax(sessionDef.contextMax, evalCtxLimit, evalOutLimit);
            const int evalEffectiveCtxLimit = sessionDef.contextMax == QStringLiteral("default")
                ? evalCtxLimit : qMin(evalCtxLimit, 16000);

            AIProvider* agentProvider = _provider;
            if (evalApiType == QStringLiteral("anthropic") && _anthropicProvider) {
                agentProvider = _anthropicProvider;
            } else if (evalApiType == QStringLiteral("openai-responses") && _openaiResponsesProvider) {
                agentProvider = _openaiResponsesProvider;
            } else if ((evalApiType.isEmpty() || evalApiType == QStringLiteral("openai")) && _openaiProvider) {
                agentProvider = _openaiProvider;
            }

            QJsonArray readOnlyTools;
            {
                const QJsonArray& allTools = getToolDefs();
                static const QSet<QString> allowedTools = {
                    QStringLiteral("read"), QStringLiteral("read_file"),
                    QStringLiteral("grep"),
                    QStringLiteral("glob"), QStringLiteral("glob_search"),
                    QStringLiteral("list_files"), QStringLiteral("file_tree"),
                    QStringLiteral("webfetch"),
                    QStringLiteral("websearch")
                };
                for (const auto& t : allTools) {
                    const auto obj = t.toObject();
                    const QString name = obj[QStringLiteral("name")].toString();
                    if (allowedTools.contains(name)) {
                        readOnlyTools.append(obj);
                    }
                }
            }

            QPointer<ChatSession> evalOwner = sessionContext() ? sessionContext() : activeSession();
            // 模型条目自定义请求头（与主代理同源；{session} 用发起会话令牌）
            const QString evalToken = evalOwner ? evalOwner->sessionToken() : QString();
            const QJsonObject evalHeaders = evalEntry.isEmpty()
                ? AIChatHelper::modelCustomHeaders(
                      _configManager ? _configManager->models() : QJsonArray(), evalModel, evalToken)
                : AIChatHelper::substituteSessionToken(
                      evalEntry.value(QStringLiteral("headers")).toObject(), evalToken);
            auto* session = new SubagentSession(
                agentName, sessionDef, prompt, readOnlyTools,
                agentProvider, _anthropicProvider,
                evalOwner ? evalOwner->fileToolEngine() : fileToolEngine(),
                nullptr,              // TodoListModel
#ifdef STANDALONE_AI
                nullptr,              // INodeToolEngine
#else
                _nodeToolEngine,
#endif
                evalModel, evalApiUrl, evalApiKey,
                sessionDef.thinkingMode.isEmpty()
                    ? (_configManager ? _configManager->thinkingMode() : QStringLiteral("off"))
                    : sessionDef.thinkingMode,
                evalEffectiveCtxLimit, evalOutLimit,
                this,                 // parent
                nullptr,              // FileChangeTracker
                nullptr,              // FileSnapshots
                -1,                   // historyIndex
                SandboxConfig(),
                PermissionEngine(),
                false,
                QString());
            // 后台任务归属：评估器同样可能跑 bash background，日志挂到发起会话名下
            if (evalOwner)
                session->setHostSessionId(evalOwner->id());
            // Per-agent runtime parameters (settings page → 子代理参数): 0 = no limit.
            // goal-evaluator defaults to uncapped tool calls and a 30-minute timeout, so a
            // user-configured number is the only way the strip-tools guard can trigger.
            session->setMaxToolCalls(AIChatHelper::subagentMaxToolCalls(agentName));
            session->setTimeoutMs(AIChatHelper::subagentTimeoutMinutes(agentName) * 60 * 1000);
            session->setForceFinalWithoutTools(true);
            session->setCustomHeaders(evalHeaders);
            session->setUsageTracker(m_usageTracker);
            if (m_tokenOptConfig)
                session->setFirstTokenTimeoutMs(m_tokenOptConfig->firstTokenTimeoutMin() * 60 * 1000);
            // 上下文压缩策略：与主代理同一张预算表（ZCode 对齐）
            if (m_tokenOptConfig)
                session->setCompactionPolicy(m_tokenOptConfig->compactionAuto(),
                                             m_tokenOptConfig->compactionPercent(),
                                             m_tokenOptConfig->compactionReserved());
            if (m_tokenOptConfig)
                session->setMicrocompactEnabled(m_tokenOptConfig->microcompactEnabled());
            // 工具结果回显上限：与主代理同一配置项（评估器结论短，主要影响它 read/grep 的输出）
            if (m_tokenOptConfig)
                session->setToolResultMaxChars(m_tokenOptConfig->toolResultMaxChars());

            connect(session, &SubagentSession::historyUpdated, this,
                    [this, evalOwner](const QJsonArray& history) {
                _subagentDisplayHistories[kGoalEvalSessionKey] = history;
                // 原先这里漏了派生字段缓存，评估器每 tick 的读取都会 miss 并整表重扫。
                cacheSubagentDerived(kGoalEvalSessionKey, evalOwner.data(), history);
                _subagentDisplayNames[kGoalEvalSessionKey] = QStringLiteral("goal-evaluator");
                _subagentDisplaySessionOwners[kGoalEvalSessionKey] = evalOwner;
                // 评估器是全局单例，可能为后台会话跑：只有它是活动会话时才推主聊天，
                // 否则只 notify 该会话自己的右栏 tab。
                scheduleSubagentDisplayPush(evalOwner.data());
            });

            return session;
        });
        connect(_goalEvaluator, &GoalEvaluator::finished, this,
                [this](const QString& reqId, GoalEvaluator::Verdict verdict, const QString& reason) {
            Q_UNUSED(reqId);
            // owner 优先取 goal 所属会话：评估器是全局单例，activeSession() 可能已被切走。
            // owner 无法确定（factory 返回 null 等）时直接放弃本次裁决 —— 旧实现回落
            // activeSession() 会把状态推进到错误会话，随后 continueGoalLoop 因会话
            // 不匹配静默返回，goal 永久停摆。
            ChatSession* evalOwner = _goalSession ? _goalSession.data() : activeSession();
            {
                auto ownerIt = _subagentDisplaySessionOwners.constFind(kGoalEvalSessionKey);
                if (ownerIt != _subagentDisplaySessionOwners.constEnd() && ownerIt.value())
                    evalOwner = ownerIt.value();
            }
            if (!evalOwner)
                return;
            withSessionContext(evalOwner, [this, verdict, reason]() {
            setGoalEvalInProgress(false);
            syncRunningState();

            QString evaluatorOutput;
            auto histIt = _subagentDisplayHistories.find(kGoalEvalSessionKey);
            ChatSession* evalOwner = sessionContext();  // withSessionContext 已锁定归属会话
            if (histIt != _subagentDisplayHistories.end() && evalOwner && evalOwner->chatManager()) {
                QJsonArray evalHistory = histIt.value();
                for (int i = evalHistory.size() - 1; i >= 0; --i) {
                    const auto m = evalHistory.at(i).toObject();
                    if (m.value(QStringLiteral("role")).toString() == QStringLiteral("assistant")) {
                        evaluatorOutput = m.value(QStringLiteral("content")).toString();
                        break;
                    }
                }
                QJsonObject displayMsg;
                displayMsg[QStringLiteral("role")] = QStringLiteral("assistant");
                displayMsg[QStringLiteral("displayType")] = QStringLiteral("subagent");
                displayMsg[QStringLiteral("agent")] = QStringLiteral("goal-evaluator");
                displayMsg[QStringLiteral("id")] = QString::number(
                    QDateTime::currentMSecsSinceEpoch());
                displayMsg[QStringLiteral("content")] = evaluatorOutput.isEmpty() ? reason : evaluatorOutput;
                displayMsg[QStringLiteral("subagentHistory")] = evalHistory;
                appendSubagentProgressFields(displayMsg, evalHistory, true);
                evalOwner->chatManager()->history()->append(displayMsg);
                _subagentDisplayHistories.erase(histIt);
                _subagentDisplayNames.remove(kGoalEvalSessionKey);
                _subagentDisplaySessionOwners.remove(kGoalEvalSessionKey);
                if (_subagentDisplayThrottle) _subagentDisplayThrottle->stop();
                pushSubagentDisplaysToFrontend();
                evalOwner->saveChat();
                if (_mv) { if (auto* cr = _chatRender()) cr->notifyMessagesUpdated(); }
            }

            if (_goalController) {
                _goalController->setLastEvaluatorOutput(evaluatorOutput);
            }

            if (_shuttingDown || !_goalController || !_goalController->isPursuing()) {
                return;
            }
            GoalModeController::ExternalVerdict ev = GoalModeController::ExternalVerdict::Continue;
            if (verdict == GoalEvaluator::Verdict::Done) ev = GoalModeController::ExternalVerdict::Done;
            else if (verdict == GoalEvaluator::Verdict::Blocked) ev = GoalModeController::ExternalVerdict::Blocked;
            auto outcome = _goalController->applyExternalVerdict(ev, reason);
            if (outcome == GoalModeController::TurnOutcome::Continue) {
                continueGoalLoop();
            } else if (!isSending()) {
                // Goal 已结束（Done/Blocked/达到上限）：回合结束时的 flush 因当时仍在
                // Pursuing 被跳过，不补这一次，排队消息会一直滞留在内存队列里。
                flushPendingPrompt();
            }
            });
        });
        connect(_goalEvaluator, &GoalEvaluator::failed, this,
                [this](const QString& reqId, const QString& err) {
            Q_UNUSED(reqId);
            if (err == QStringLiteral("aborted")) {
                return;
            }
            // 同 finished：owner 优先 goal 所属会话，无法确定时不推进全局状态。
            ChatSession* evalOwner = _goalSession ? _goalSession.data() : activeSession();
            {
                auto ownerIt = _subagentDisplaySessionOwners.constFind(kGoalEvalSessionKey);
                if (ownerIt != _subagentDisplaySessionOwners.constEnd() && ownerIt.value())
                    evalOwner = ownerIt.value();
            }
            if (!evalOwner)
                return;
            withSessionContext(evalOwner, [this, err]() {
            setGoalEvalInProgress(false);
            syncRunningState();
            auto histIt = _subagentDisplayHistories.find(kGoalEvalSessionKey);
            ChatSession* evalOwner = sessionContext();  // withSessionContext 已锁定归属会话
            if (histIt != _subagentDisplayHistories.end() && evalOwner && evalOwner->chatManager()) {
                QJsonArray evalHistory = histIt.value();
                QJsonObject displayMsg;
                displayMsg[QStringLiteral("role")] = QStringLiteral("assistant");
                displayMsg[QStringLiteral("displayType")] = QStringLiteral("subagent");
                displayMsg[QStringLiteral("agent")] = QStringLiteral("goal-evaluator");
                displayMsg[QStringLiteral("id")] = QString::number(
                    QDateTime::currentMSecsSinceEpoch());
                displayMsg[QStringLiteral("content")] =
                    tr("Goal evaluator failed: %1").arg(err.left(200));
                displayMsg[QStringLiteral("subagentHistory")] = evalHistory;
                appendSubagentProgressFields(displayMsg, evalHistory, true);
                evalOwner->chatManager()->history()->append(displayMsg);
                _subagentDisplayHistories.erase(histIt);
                _subagentDisplayNames.remove(kGoalEvalSessionKey);
                _subagentDisplaySessionOwners.remove(kGoalEvalSessionKey);
                if (_subagentDisplayThrottle) _subagentDisplayThrottle->stop();
                pushSubagentDisplaysToFrontend();
                evalOwner->saveChat();
                if (_mv) { if (auto* cr = _chatRender()) cr->notifyMessagesUpdated(); }
            }

            if (_goalController)
                _goalController->setLastEvaluatorOutput(QString());

            if (_shuttingDown || !_goalController || !_goalController->isPursuing())
                return;
            auto outcome = _goalController->applyExternalVerdict(
                GoalModeController::ExternalVerdict::Continue, QString());
            if (outcome == GoalModeController::TurnOutcome::Continue) {
                showInfoNotice(
                    tr("Goal evaluator unavailable (%1), continuing loop by default.").arg(err.left(120)));
                continueGoalLoop();
            } else if (!isSending()) {
                // 兜底判定同样结束了 Goal：补一次排队消息放行，避免滞留。
                flushPendingPrompt();
            }
            });
        });
}

void AIChatDialog::bindSpecWorkflowSignals()
{
    if (!_slashHandler || !_specWorkflow) return;
    connect(_specWorkflow, &SpecWorkflowController::stepStarted, this, [this](int step, const QString& prompt, const QString& stepInput) {
            Q_UNUSED(step); Q_UNUSED(stepInput);
            if (isSending()) {
                aiStop();
                setIsSending(false);
                syncRunningState();
                clearPendingPrompts();
                if (_mv && _chatRender())
                    _chatRender()->setPendingPromptCount(0);
                pendingToolCalls() = QJsonArray();
                anthropicBlocks().clear();
                if (_streamController) _streamController->clearAll();
            }
            _chatManager->appendUserMessage(prompt);
            if (_mv) { if (auto* cr = _chatRender()) cr->notifyMessagesUpdated(); }
            setIsToolFollowUp(true);
            QPointer<ChatSession> guard(sessionContext());
            QTimer::singleShot(0, this, [this, guard]() {
                if (_shuttingDown) return;
                withSessionContext(guard, [this]() {
                    setStopRequested(false);
                    _startStreaming();
                });
            });
        });
        connect(_specWorkflow, &SpecWorkflowController::workflowCompleted, this, [this]() {
        });
}

void AIChatDialog::bindSlashHandlerActions()
{
    if (!_slashHandler) return;
    connect(_slashHandler, &SlashCommandHandler::compactRequested, this, [this]() {
            if (_chatManager->history()->size() > _contextKeepRecent) {
                { CompactionRequest req; req.trigger = CompactionTrigger::Manual; req.silent = false; startCompaction(req); }
            } else {
            }
        });

        connect(_slashHandler, &SlashCommandHandler::initRequested, this, [this]() { doInit(); });

        connect(_slashHandler, &SlashCommandHandler::specRequested, this, [this](const QString& args) {
            if (args.isEmpty()) {
                if (_isWechatCommand) { if (wechatController()) wechatController()->sendMessage(wechatController()->lastContactId(), tr("Usage: /spec <description>\nExample: /spec build a circle detection tool"), wechatController()->currentContextToken()); }
                else { showInfoNotice(tr("Usage: /spec <description>\nExample: /spec build a circle detection tool with edge extraction and radius measurement")); }
                return;
            }
            executeSpecWorkflow(args);
        });

        connect(_slashHandler, &SlashCommandHandler::goalRequested, this, [this](const QString& args) {
            executeGoal(args);
        });

        connect(_slashHandler, &SlashCommandHandler::goalLifecycleRequested, this, [this](const QString& sub) {
            handleGoalLifecycle(sub);
        });

        connect(_slashHandler, &SlashCommandHandler::reviewRequested, this, [this]() {
            sendMessage(QStringLiteral("/review"));
            setIsToolFollowUp(true);
            _startStreaming();
        });

        connect(_slashHandler, &SlashCommandHandler::newRequested, this, [this]() {
            QString savedWechatId;
            if (wechatController())
                savedWechatId = wechatController()->lastContactId();
            requestNewConversation();
            if (_isWechatCommand) {
                wechatController()->setPendingReply(false);
                wechatController()->clearLastContactId();
                if (auto* cr2 = _chatRender()) { cr2->notifyMessagesUpdated(); Q_EMIT cr2->tokenUsageUpdated(); }
                scheduleChatListUpdated();
            } else {
                showInfoNotice(tr("New conversation created, you can start a new session."));
                if (auto* cr2 = _chatRender()) { Q_EMIT cr2->tokenUsageUpdated(); }
                scheduleChatListUpdated();
            }
        });
}

void AIChatDialog::renderChatFallback(const QString& streaming, const QString& errorMsg, bool dark)
{
    if(_shuttingDown || !_mv) return;
    QString md = AIChatHelper::buildChatFallbackMarkdown(
        _chatManager->history(), streaming,
        _streamController->thinking(), _configManager->thinkingMode());
    if(!errorMsg.isEmpty())
        md += QStringLiteral("**Error:** ") + errorMsg + QStringLiteral("\n\n");
    if(md.isEmpty()) md = QString();
    if(auto* wv = _mv->getWebView()){
        auto esc = QString::fromUtf8(QJsonDocument(QJsonArray{md}).toJson(QJsonDocument::Compact));
        esc = esc.mid(1, esc.length() - 2);
        wv->page()->runJavaScript(
            QStringLiteral("if(typeof renderFull==='function'){renderFull(%1,%2);}"
                           "else{window._aiThemeDark=%2;window.renderFullQueue=window.renderFullQueue||[];window.renderFullQueue.push(%1);}")
            .arg(esc).arg(dark ? QStringLiteral("true") : QStringLiteral("false")));
    }
    setRenderedMsgCount(_chatManager->history()->size());
}
