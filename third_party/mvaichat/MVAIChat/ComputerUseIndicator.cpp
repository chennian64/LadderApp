#include "ComputerUseIndicator.h"
#include "FileToolEngine.h"

#include <QCoreApplication>
#include <QCursor>
#include <QEventLoop>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QMetaObject>
#include <QScreen>
#include <QThread>
#include <QTimer>
#include <QWidget>
#include <functional>

namespace {

// ── 提示条窗口：只在 GUI 线程中被创建和触碰（Qt Widgets 只允许 GUI 线程使用）──
class IndicatorBanner : public QWidget
{
public:
    IndicatorBanner()
    {
        setWindowFlags(Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint
                       | Qt::Tool | Qt::WindowTransparentForInput);
        setAttribute(Qt::WA_ShowWithoutActivating);
        setAttribute(Qt::WA_TranslucentBackground);
        setAttribute(Qt::WA_StyledBackground);
        setStyleSheet(QStringLiteral(
            "background: rgba(18,20,26,232); border-radius: 10px;"));
        m_label = new QLabel(this);
        m_label->setTextFormat(Qt::RichText);
        QFont f = m_label->font();
        f.setPointSize(11);
        f.setBold(true);
        m_label->setFont(f);
        auto* lay = new QHBoxLayout(this);
        lay->setContentsMargins(18, 9, 18, 9);
        lay->addWidget(m_label);
        m_blinkTimer.setInterval(600);
        connect(&m_blinkTimer, &QTimer::timeout, this, [this] {
            m_blinkOn = !m_blinkOn;
            refresh();
        });
    }

    void setMessage(const QString& toolName)
    {
        m_toolName = toolName;
        refresh();
        adjustSize();
    }

    void placeOn(const QRect& screenGeo)
    {
        if (!screenGeo.isValid()) return;
        move(screenGeo.x() + (screenGeo.width() - width()) / 2, screenGeo.y() + 14);
    }

    void reveal()
    {
        show();
        raise();
        m_blinkTimer.start();
    }

    void conceal()
    {
        m_blinkTimer.stop();
        hide();
    }

private:
    void refresh()
    {
        const bool capture = (m_toolName == QLatin1String("screenshot"));
        const QString action = capture
            ? QCoreApplication::translate("ComputerUseIndicator", "AI 正在截取屏幕")
            : QCoreApplication::translate("ComputerUseIndicator", "AI 正在操作你的电脑");
        const QString dot = m_blinkOn
            ? QStringLiteral("<span style=\"color:#ff5252;\">●</span>")
            : QStringLiteral("<span style=\"color:#57201f;\">●</span>");
        m_label->setText(QStringLiteral("%1&nbsp;&nbsp;<b>%2</b>"
                                        "<span style=\"color:#9aa0a6;font-weight:normal;\">&nbsp;·&nbsp;%3</span>")
                             .arg(dot, action, m_toolName));
    }

    QLabel* m_label = nullptr;
    QTimer m_blinkTimer;
    QString m_toolName;
    bool m_blinkOn = true;
};

class IndicatorWorker : public QObject
{
public:
    ~IndicatorWorker() override { delete m_banner; }

    // 常驻型（鼠标/键盘）：显示后立即返回；末尾补一个绘制节拍——同步工具随后会
    // 阻塞主线程（dispatchSync），不先把横幅画出来，操作期间用户就看不到提示条
    void showActivity(const QString& toolName, const QRect& screenGeo)
    {
        ++m_active;
        ensureBanner();
        ensureDeadman();
        m_banner->setMessage(toolName);
        m_banner->placeOn(screenGeo);
        m_banner->reveal();
        m_deadman->start(60 * 1000);
        QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents, 30);
    }

    // 截图型：显示 → 让事件循环把横幅画出来 → 停留一拍 → 隐藏（干净截图）。
    // 调用方阻塞等待，返回时横幅已不在屏上，随后 grabWindow 拍不到提示条。若此刻
    // 还有其他鼠标/键盘操作在显示横幅（多会话并发），保留横幅：用户知情优先于截图干净。
    void showCaptureNotice(const QString& toolName, const QRect& screenGeo)
    {
        ++m_active;
        ensureBanner();
        ensureDeadman();
        m_banner->setMessage(toolName);
        m_banner->placeOn(screenGeo);
        m_banner->reveal();
        for (int i = 0; i < 4; ++i) {
            QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents, 30);
            if (m_banner->isVisible()) break;
        }
        // 停留一拍让用户看见"正在截图"。本地事件循环代替 msleep：横幅要绘制/闪烁
        QEventLoop dwell;
        QTimer::singleShot(450, &dwell, &QEventLoop::quit);
        dwell.exec(QEventLoop::ExcludeUserInputEvents);
        if (m_active <= 1) {
            m_deadman->stop();
            m_banner->conceal();
        }
        QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents, 30);
    }

    // 延迟撤条：连续操作（截图→点击→截图…）间隔短，避免闪烁
    void hideActivity()
    {
        if (m_active <= 0) return;
        if (--m_active > 0) return;
        if (m_deadman) m_deadman->stop();
        if (!m_hideDelay) {
            m_hideDelay = new QTimer(this);
            m_hideDelay->setSingleShot(true);
            connect(m_hideDelay, &QTimer::timeout, this, [this] {
                if (m_active == 0 && m_banner) m_banner->conceal();
            });
        }
        // 连续操作（截图→点击→截图…）间隔短，延迟撤条避免闪烁
        m_hideDelay->start(1500);
    }

    // 截屏期隐藏/恢复（不改引用计数；hideDelay 定时器不动——若 pop 恰在此窗口
    // 到来，恢复逻辑会因 m_active==0 不再重显）
    void concealNow()
    {
        if (m_active > 0 && m_banner && m_banner->isVisible()) {
            m_banner->conceal();
            QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents, 30);
        }
    }

    void restoreNow()
    {
        if (m_active > 0 && m_banner) m_banner->reveal();
    }

private:
    void ensureBanner()
    {
        if (!m_banner) m_banner = new IndicatorBanner();
    }

    void ensureDeadman()
    {
        if (m_deadman) return;
        m_deadman = new QTimer(this);
        m_deadman->setSingleShot(true);
        connect(m_deadman, &QTimer::timeout, this, [this] {
            m_active = 0;  // 泄漏保险：主线程卡死/异常导致 pop 永不到来时强制撤下
            if (m_banner) m_banner->conceal();
        });
    }

    IndicatorBanner* m_banner = nullptr;
    QTimer* m_hideDelay = nullptr;
    QTimer* m_deadman = nullptr;
    int m_active = 0;
};

IndicatorWorker* g_worker = nullptr;
int g_refCount = 0;

// 横幅（QWidget）+ 定时器全部常驻 GUI 线程，进程退出时统一收摊（qAddPostRoutine 在主线程跑）
void ensureWorker()
{
    if (g_worker) return;
    g_worker = new IndicatorWorker;
    qAddPostRoutine([] {
        delete g_worker;
        g_worker = nullptr;
    });
}

// 所有横幅操作一律收敛到 GUI 线程：主线程直调，工作线程经 invokeMethod 入队
// （阻塞语义的操作用 BlockingQueuedConnection）。此前横幅跑在专属线程里 new QWidget +
// 富文本排版 + adjustSize，与主线程绘制、字体/样式缓存并发即未定义行为——WER c0000374
// 堆损坏的头号嫌疑。注：主线程当前从不反向阻塞等工作线程的横幅调用（调用点全在完成
// 回调里），BlockingQueuedConnection 不会成环。
void runOnMain(const std::function<void()>& fn, bool blocking)
{
    if (QThread::currentThread() == qApp->thread()) { fn(); return; }
    QMetaObject::invokeMethod(qApp, fn,
        blocking ? Qt::BlockingQueuedConnection : Qt::QueuedConnection);
}

// 横幅跟随"正在被操作的屏幕"：光标所在屏（mouse 工具移动光标后，后续 push 跟随）
QRect operatedScreenGeometry()
{
    QScreen* scr = QGuiApplication::screenAt(QCursor::pos());
    if (!scr) scr = QGuiApplication::primaryScreen();
    return scr ? scr->geometry() : QRect();
}

} // namespace

void ComputerUseIndicator::pushActivity(const QString& toolName)
{
    ++g_refCount;
    ensureWorker();
    // geo 在 GUI 线程上取：QScreen/QCursor 都是 GUI 线程对象
    runOnMain([toolName] {
        g_worker->showActivity(toolName, operatedScreenGeometry());
    }, false);
}

void ComputerUseIndicator::pushCaptureNotice(const QString& toolName)
{
    ++g_refCount;
    ensureWorker();
    // 阻塞直至横幅显示又隐藏完成——返回后立刻 grabWindow 也拍不到横幅
    runOnMain([toolName] {
        g_worker->showCaptureNotice(toolName, operatedScreenGeometry());
    }, true);
}

void ComputerUseIndicator::popActivity()
{
    if (g_refCount > 0) --g_refCount;
    if (!g_worker) return;
    runOnMain([] { g_worker->hideActivity(); }, false);
}

void ComputerUseIndicator::concealForCapture()
{
    if (!g_worker) return;
    // 阻塞直至隐藏生效——返回后立刻 grabWindow 也拍不到提示条
    runOnMain([] { g_worker->concealNow(); }, true);
}

void ComputerUseIndicator::restoreAfterCapture()
{
    if (!g_worker) return;
    runOnMain([] { g_worker->restoreNow(); }, false);
}

QString ComputerUseIndicator::captureAndMergePostActionState(FileToolEngine* engine,
                                                            const QString& toolName,
                                                            const QString& resultJson,
                                                            int screenIndex,
                                                            QJsonArray* imagesOut)
{
    if (!engine) return resultJson;
    const QJsonObject before = QJsonDocument::fromJson(resultJson.toUtf8()).object();
    // 结果里的 screen 字段标明动作发生在哪块屏（mouse_* / window_activate 会带）
    int hint = screenIndex;
    if (hint < 0 && before.value(QStringLiteral("screen")).isDouble())
        hint = before.value(QStringLiteral("screen")).toInt(-1);
    concealForCapture();
    QString stateErr;
    const QString stateJson = engine->capturePostActionState(toolName, stateErr, imagesOut, hint);
    restoreAfterCapture();
    if (stateJson.isEmpty()) return resultJson;  // 截屏失败/非主线程：不阻塞流程
    if (before.isEmpty()) return resultJson;     // 非 JSON 成功结果（理论兜底）：保持原样
    QJsonObject merged = before;
    merged[QStringLiteral("post_action_state")] =
        QJsonDocument::fromJson(stateJson.toUtf8()).object();
    return QString::fromUtf8(QJsonDocument(merged).toJson(QJsonDocument::Compact));
}
