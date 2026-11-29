
#include "MarkdownView.h"
#include "CustomWebPage.h"
#include <QMainWindow>
#include <QTimer>
#include <QCoreApplication>
#include <QPointer>
#include <QWebChannel>
#include <QFile>
#include <QTextStream>
#include <QVBoxLayout>
#include <QStackedLayout>
#include <QWebEngineSettings>
#include <QWebEngineProfile>
#include <QWebEngineUrlSchemeHandler>
#include <QWebEngineUrlRequestJob>
#include <QMimeDatabase>
#include <QWebEngineUrlScheme>
#include <QWebEngineProfile>
#include <QWebEnginePermission>
#include "CustomWebPage.h"
#include "CustomWebView.h"
// 启动分段探针（MV_STARTUP_PROBE=1 生效；header-only，不引入链接依赖）：
// 用来把 createAIChatView 里 Chromium 的两段初始化拆开计时。
#include "../MVAIChat/StartupProbe.h"

// Enable on-device Web Speech recognition before QApp starts (global init runs at DLL load time)
namespace {
    struct SpeechFlagInit {
        SpeechFlagInit() {
            QByteArray flags = qgetenv("QTWEBENGINE_CHROMIUM_FLAGS");
            auto addFlag = [&flags](const QByteArray& flag) {
                if (!flags.contains(flag)) {
                    if (!flags.isEmpty()) flags += ' ';
                    flags += flag;
                }
            };
            addFlag("--enable-features=OnDeviceWebSpeech");
            // 部分光栅化（partial raster）：Chromium 默认开启，作用是"只重画受损的那块"。
            //
            // 2026-10-23 闪烁取证结论：这里原来默认注入 --disable-partial-raster
            // （为了修"DOM 变化后部分区域(如页面按钮)不重绘"的老 bug），副作用是
            // **任何一处 DOM 损伤都要把整个视口重新光栅化**。而 AI 聊天页 DOM 很重
            // （聊天线程 + monaco + xterm + shiki + pdfjs），视口 1277x765 @1.5x DPR，
            // 整视口光栅化远超 16ms 单帧预算 → 渲染器跟不上 → 掉帧 → WebView 短暂
            // 显示出旧帧/空帧 → 用户看到"整个窗口一起闪一下"。
            // 探针实测(js flicker.frames)：
            //   禁用部分光栅化：帧数中位数 49fps，217 秒里 49 秒 n<40，帧间隔最大 233ms
            //   启用部分光栅化：帧数中位数 60fps，122 秒里仅 9 秒 n<40
            // 所以这里恢复默认（不加 --disable-partial-raster）。
            //
            // 回退开关：设 MV_WEBENGINE_DISABLE_PARTIAL_RASTER=1 即恢复旧行为
            // （如果"按钮不重绘"的老问题因此复现，用它临时退回）。
            // MV_WEBENGINE_PARTIAL_RASTER=1 是旧脚本用的"显式启用"开关，现在就是
            // 默认值，保留只为兼容，不再需要。
            if (qEnvironmentVariableIntValue("MV_WEBENGINE_DISABLE_PARTIAL_RASTER") == 1)
                addFlag("--disable-partial-raster");
            // 大图(高分辨率)时 GPU 合成器"原分辨率贴图+partial raster"会把按钮等层的纹理
            // 挤出显存预算且不再重新提交, 表现为按钮消失。当年因此整体退回软件合成,
            // 但软件合成会把整条合成线程常年烧在一个核上(聊天页 DOM 大 + 流式重绘),
            // 弱 GPU 机器上叠加拖选缺陷会造成整机假死(2026-08 现场取证: 浏览进程
            // 软件合成线程 ~90% 单核 + AppHangB1)。partial raster 已单独禁用,
            // 纹理淘汰的触发条件不再成立, 故默认恢复 GPU 合成; 个别环境若复现
            // "按钮消失", 设 MV_WEBENGINE_SOFTWARE_COMPOSITING=1 退回旧行为。
            if (qgetenv("MV_WEBENGINE_SOFTWARE_COMPOSITING") == "1") {
                addFlag("--disable-gpu-compositing");
            }
            // ponytail: 预览/标签窗口进程级隔离（默认开启）。跨 origin iframe
            // （含 sandbox 化的 HTML 预览）运行在独立渲染进程，其 JS 死循环/内存暴涨
            // 不再冻结 chat 所在的主线程。Qt WebEngine 对 site isolation 无官方支持，
            // 个别环境若出现输入路由/GPU 异常，设 MV_WEBENGINE_SITE_ISOLATION=0 回退
            // 单进程模式（不用环境变量，直接改这里去掉 addFlag 亦可）。
            if (qgetenv("MV_WEBENGINE_SITE_ISOLATION") != "0") {
                addFlag("--site-per-process");
            }
            // 2026-09 内存排查时这里默认封顶 256MB（webEng 子进程从 ~26MB 涨到 ~284-327MB
            // 平台后几乎不回落）。但那个平台值就是聊天页正常工作时的堆占用 —— 256MB 封顶
            // 把"内存慢慢涨"换成了"顶到就 V8 heap out of memory → 渲染进程崩 →
            // CustomWebView::forceReRender 整页 Reload → 重渲染同一份历史 → 再崩"，
            // 用户看到的就是窗口反复自动刷新。默认不再封顶（走 V8 自己的上限）。
            // 仍需要时用 MV_WEBENGINE_JS_OLDSPACE_MB=<MB> 显式封顶；不设或设 0 = 不注入。
            {
                const int mb = qgetenv("MV_WEBENGINE_JS_OLDSPACE_MB").toInt();
                if (mb > 0)
                    addFlag(QByteArray("--js-flags=--max-old-space-size=") + QByteArray::number(mb));
            }
            // 渲染进程数硬上限：当前实测 2 个（1 主渲染 + 1 GPU），给 3 留一点余量防未来多 iframe 时无上限扩张。
            addFlag("--renderer-process-limit=3");
            qputenv("QTWEBENGINE_CHROMIUM_FLAGS", flags);
        }
    };
    const SpeechFlagInit _initSpeech;
}
static QString _testMD=R"(
# Markdown渲染测试
## 1. 基本文本格式
这是普通文本，支持**粗体**、*斜体*和`行内代码`。
## 2. 数学公式测试
行内公式：$E = mc^2$
独立公式：

$$
\frac{-b \pm \sqrt{b^2 - 4ac}}{2a}
$$

$$
\alpha \cdot \beta \pm \gamma \leq \infty, \quad \nabla f(x,y)
$$

$$
\sum_{i=1}^n i = \frac{n(n+1)}{2}, \quad \int_{0}^{2\pi} \sin x \,dx = 0
$$

$$
\begin{bmatrix}
1 & 2 \\\\
3 & 4
\end{bmatrix}, \quad
$$

$$
\begin{cases}
x + 2y = 5 \\\\
3x - y = 1
\end{cases}
$$

## 3. 代码高亮测试
```javascript
// JavaScript代码示例
function factorial(n) {
    if (n <= 1) return 1;
    return n * factorial(n - 1);
}

class Calculator {
    constructor() {
        this.value = 0;
    }

    add(n) {
        this.value += n;
        return this;
    }
}
```
```python
# Python代码示例
def quick_sort(arr):
    if len(arr) <= 1:
        return arr
    pivot = arr[len(arr) // 2]
    left = [x for x in arr if x < pivot]
    middle = [x for x in arr if x == pivot]
    right = [x for x in arr if x > pivot]
    return quick_sort(left) + middle + quick_sort(right)
```
## 4. 流程图测试

```mermaid
graph TD
    A[开始] --> B{是否有数据?}
    B -->|是| C[处理数据]
    B -->|否| D[获取数据]
    C --> E[结束]
    D --> B
```

## 5. 表格测试

| 功能 | 支持情况 | 说明 |
|------|----------|------|
| Markdown | ✅ | 基本语法 |
| 代码高亮 | ✅ | 内置实现 |
| 数学公式 | ✅ | MathJax |
| 流程图 | ✅ | Mermaid |

## 6. 列表测试

有序列表：
1. 第一项
2. 第二项
3. 第三项

无序列表：
- 项目一
- 项目二
- 项目三

## 7. 图表测试补充

### 饼图测试

```mermaid
pie
    title 编程语言使用比例
    "JavaScript" : 45
    "Python" : 30
    "Java" : 15
    "其他" : 10
```

### 直方图测试

```mermaid
xychart-beta
    title "Sales Revenue"
    x-axis [jan, feb, mar, apr, may, jun, jul, aug, sep, oct, nov, dec]
    y-axis "Revenue" 4000 --> 11000
    bar [5000, 6000, 7500, 8200, 9500, 10500, 11000, 10200, 9200, 8500, 7000, 6000]
    line [5000, 6000, 7500, 8200, 9500, 10500, 11000, 10200, 9200, 8500, 7000, 6000]

```

### 甘特图测试

```mermaid
gantt
    title 项目开发计划
    dateFormat  YYYY-MM-DD
    section 设计阶段
    需求分析      :done,    des1, 2023-01-01,2023-01-10
    原型设计      :active,  des2, 2023-01-11,2023-01-20
    section 开发阶段
    前端开发      :         dev1, 2023-01-21,2023-02-10
    后端开发      :         dev2, 2023-01-21,2023-02-15
```

### 类图测试

```mermaid
classDiagram
    Animal <|-- Duck
    Animal <|-- Fish
    Animal : +int age
    Animal : +String gender
    Animal: +isMammal()
    Animal: +mate()
    class Duck{
      +String beakColor
      +swim()
      +quack()
    }
    class Fish{
      -int sizeInFeet
      -canEat()
    }
```
)";
void registerCustomScheme() {
    QWebEngineUrlScheme scheme("local");
    scheme.setFlags(QWebEngineUrlScheme::SecureScheme |
                    QWebEngineUrlScheme::LocalScheme |
                    QWebEngineUrlScheme::LocalAccessAllowed |
                    QWebEngineUrlScheme::CorsEnabled);
    QWebEngineUrlScheme::registerScheme(scheme);
}

// 2. 创建URL方案处理器
class QrcSchemeHandler : public QWebEngineUrlSchemeHandler
{
public:
    void requestStarted(QWebEngineUrlRequestJob *job) override {
        QString path=job->requestUrl().path();
        QFile file(":"+path); // 去掉qrc:前缀，添加:前缀访问资源
        if(file.open(QIODevice::ReadOnly)){
            QString mimeType=getMimeType(path);
            job->reply(mimeType.toUtf8(),&file);
        }else{
            job->fail(QWebEngineUrlRequestJob::UrlNotFound);
        }
    }

private:
    QString getMimeType(const QString &path) {
        if(path.endsWith(".ttf")||path.endsWith(".otf")){
            return "font/ttf";
        }else if(path.endsWith(".woff")){
            return "font/woff";
        }else if (path.endsWith(".woff2")){
            return "font/woff2";
        }
        return "application/octet-stream";
    }
};
MarkdownView::MarkdownView(QObject *parent) :
    QObject(parent)
{
    //registerCustomScheme();
    //QrcSchemeHandler *handler=new QrcSchemeHandler();
    //QWebEngineProfile::defaultProfile()->installUrlSchemeHandler("local", handler);
}
void MarkdownView::createViewInternal(QWidget* parent,const QUrl& url)
{
    auto l=new QVBoxLayout(parent);
    auto wv=new CustomWebView(parent);
    _webView=wv;
    auto page=new CustomWebPage(_webView);
    _webView->setPage(page);
    wv->setUpPage();
    l->addWidget(_webView);
    _webView->setUrl(url);
}
void MarkdownView::createGRRView(QWidget* parent)
{
    createViewInternal(parent,QUrl("qrc:/markdown/view_grr.html"));
}
void MarkdownView::createDashboardView(QWidget* parent)
{
    createViewInternal(parent,QUrl("qrc:/markdown/view_dashboard.html"));
}
void MarkdownView::create3DView(QWidget* parent)
{
    createViewInternal(parent,QUrl("qrc:/markdown/view_3d.html"));
}
void MarkdownView::createHelpView(QWidget* parent)
{
    createViewInternal(parent,QUrl("qrc:/markdown/help_document.html"));
}
void MarkdownView::createGlobalHelpView(QWidget* parent)
{
    createViewInternal(parent,QUrl("qrc:/markdown/help_global.html"));
}
void MarkdownView::createCameraLensView(QWidget* parent)
{
    createViewInternal(parent,QUrl("qrc:/markdown/view_camera_lens.html"));
}
void MarkdownView::createExpView(QWidget* parent)
{
    createViewInternal(parent,QUrl("qrc:/markdown/view_exp.html"));
}
void MarkdownView::createLensRelationView(QWidget* parent)
{
    createViewInternal(parent,QUrl("qrc:/markdown/view_lens_relation.html"));
}
void MarkdownView::createStatisticsView(QWidget* parent)
{
    createViewInternal(parent,QUrl("qrc:/markdown/view_statistics.html"));
}
void MarkdownView::createChartView(QWidget* parent)
{
    createViewInternal(parent,QUrl("qrc:/markdown/view_chart.html"));
}
void MarkdownView::createDrawROIView(QWidget* parent)
{
    createViewInternal(parent,QUrl("qrc:/markdown/draw_roi.html"));
}
void MarkdownView::createRuntimePieView(QWidget* parent, const QString& jsonData)
{
    auto l=new QVBoxLayout(parent);
    auto wv=new CustomWebView(parent);
    _webView=wv;
    auto page=new CustomWebPage(_webView);
    _webView->setPage(page);
    wv->setUpPage();
    l->addWidget(_webView);
    QObject::connect(page,&QWebEnginePage::loadFinished,parent,
        [this,jsonData](bool ok){
            if(ok)
                _webView->page()->runJavaScript(
                    QString("initRuntimeChart(%1);").arg(jsonData));
        });
    _webView->setUrl(QUrl("qrc:/markdown/view_runtime_pie.html"));
}
void MarkdownView::createYieldPieView(QWidget* parent, const QString& jsonData)
{
    auto l=new QVBoxLayout(parent);
    auto wv=new CustomWebView(parent);
    _webView=wv;
    auto page=new CustomWebPage(_webView);
    _webView->setPage(page);
    wv->setUpPage();
    l->addWidget(_webView);
    QObject::connect(page,&QWebEnginePage::loadFinished,parent,
        [this,jsonData](bool ok){
            if(ok)
                _webView->page()->runJavaScript(
                    QString("initYieldChart(%1);").arg(jsonData));
        });
    _webView->setUrl(QUrl("qrc:/markdown/view_yield_pie.html"));
}
void MarkdownView::createView(QWidget* parent,bool isDarkTheme,bool edit)
{
    auto l=new QVBoxLayout(parent);
    auto wv=new CustomWebView(parent);
    _webView=wv;
    auto page=new CustomWebPage(_webView);
    _webView->setPage(page);
    wv->setUpPage();
    l->addWidget(_webView);
    _render=new MarkdownRender(parent);
    auto *channel=new QWebChannel(_webView->page());
    _webView->page()->setWebChannel(channel);
    channel->registerObject("renderer",_render);
    _render->setContent(_testMD);
    if(edit)
        _webView->setUrl(QUrl("qrc:/markdown/markdown_edit.html"));
    else{
        _webView->setUrl(QUrl("qrc:/markdown/markdown.html"));
        _render->setTheme(isDarkTheme?"dark":"light");
    }
}
void MarkdownView::createAIMarkdownView(QWidget* parent,bool isDarkTheme)
{
    auto l=new QVBoxLayout(parent);
    auto wv=new CustomWebView(parent);
    _webView=wv;
    auto page=new CustomWebPage(_webView);
    _webView->setPage(page);
    wv->setUpPage();
    l->addWidget(_webView);
    _render=new MarkdownRender(parent);
    auto *channel=new QWebChannel(_webView->page());
    _webView->page()->setWebChannel(channel);
    channel->registerObject("renderer",_render);
    _render->setContent(QString());
    _render->setTheme(isDarkTheme?"dark":"light");
    _webView->setUrl(QUrl("qrc:/markdown/ai_markdown.html"));
}
void MarkdownView::createAIChatView(QWidget* parent,bool isDarkTheme)
{
    // 外壳：布局 + AIChatRender + 主题。全是廉价操作（AIChatRender 构造不碰 WebEngine），
    // 目的只是把 _chatRender 与容器准备好，让 showDialog 里后续那些依赖 _chatRender 的
    // 构造代码照旧运行。Chromium 那两段初始化在 initAIChatWebView() 里，由调用方在
    // 窗口显示之后再调 —— 与外壳拆开就是为了"窗口先亮、3.7s 的初始化后跑"。
    // 用 StackAll 叠放：加载遮罩与 WebView 同尺寸叠在一起，且两者都算"可见"。
    // 不能再用 QVBoxLayout 一显一藏 —— 隐藏的 widget 拿不到布局几何（还是默认
    // 100x30），Chromium 只按这个尺寸栅格化，遮罩一撤第一帧就是"左上角一小片有
    // 内容、其余空白"（实测 100x30 @DPR1.5 = 150x45 的碎片，2026-11-02）。
    auto l=new QStackedLayout(parent);
    l->setStackingMode(QStackedLayout::StackAll);
    l->setContentsMargins(0,0,0,0);
    _chatRender=new AIChatRender(parent);
    _chatRender->setTheme(isDarkTheme?"dark":"light");
}

void MarkdownView::initAIChatWebView(QWidget* parent,bool isDarkTheme)
{
    if (_webView)
        return;   // 幂等：重复调用只建一次（showDialog 的推迟路径与 reset 路径都可能走到）
    // 启动耗时探针（MV_STARTUP_PROBE=1 生效）：这一句里藏着 Chromium 的两段初始化 ——
    // createChatProfile（QWebEngineProfile 构造 + 七个字体族设置）与 buildAIChatWebView
    // 里 setUrl 触发的 WebContentsAdapter::initialize。09-28 的 [GUI-stall] 显示
    // 404ms + 3692ms 连成一片，用这两个标记把它们分开。
    startupMark("view.beforeProfile");
    auto* chatProfile = createChatProfile();
    startupMark("view.afterProfile");
    buildAIChatWebView(parent, chatProfile);
    startupMark("view.afterBuild");
    if (_chatRender) _chatRender->setTheme(isDarkTheme?"dark":"light");
}

QWebEngineProfile* MarkdownView::createChatProfile()
{
    // QWebEngineSettings 构造时为空字体族取 QFont::defaultFamily → DirectWrite 逐族
    // populateFamily（主线程 3-4s，栈实锤：QWebEngineProfilePrivate → QWebEngineSettings
    // → defaultFamily → fallbacksForFamily → populateFamily）。预置族名后 profile 构造
    // 从全局默认 settings 拷贝非空默认值，跳过该查询；Segoe UI/Consolas 即 Windows 上
    // defaultFamily 的返回值，视觉无变化。defaultProfile 全进程单例，静态只设一次。
    // 注意：必须覆盖 QWebEngineSettings 的全部 7 个族。只设 Standard/Fixed 时，
    // 其余 5 个空族仍会各自走一次 QFont::defaultFamily() → DirectWrite 逐族枚举
    // （09-05 stall_stack.log 里 populateFamily 命中 17 次、单次 1.3~2.6s，即由此而来）。
    static const bool s_fontFamilyPreset = []() {
        // Disable the Chromium renderer accessibility tree: when any UIA client
        // is present on the machine (desktop automation tools), focus/show
        // events reach Qt6WebEngineCore's accessibility bridge and crash the
        // process (UnhandledExceptionFilter via UiaRaiseAutomationEvent, see
        // stall_stack.log 09-07 12:28; same family as QTBUG-106588). This app
        // has no screen-reader requirement, so drop the a11y tree instead.
        // Must run BEFORE the first WebEngine initialization (defaultProfile
        // below) or the flag is read too late to take effect.
        const QByteArray existingFlags = qgetenv("QTWEBENGINE_CHROMIUM_FLAGS");
        if (!existingFlags.contains("disable-renderer-accessibility")) {
            qputenv("QTWEBENGINE_CHROMIUM_FLAGS", existingFlags.isEmpty()
                ? QByteArray("--disable-renderer-accessibility")
                : existingFlags + " --disable-renderer-accessibility");
        }
        // Qt6 无 globalSettings()：defaultProfile 的 settings 即全局默认单例，
        // 自建 profile 的 settings 从它拷贝初值
        auto* gs = QWebEngineProfile::defaultProfile()->settings();
        const QString ui(QStringLiteral("Segoe UI"));
        const QString mono(QStringLiteral("Consolas"));
        gs->setFontFamily(QWebEngineSettings::StandardFont, ui);
        gs->setFontFamily(QWebEngineSettings::SansSerifFont, ui);
        gs->setFontFamily(QWebEngineSettings::SerifFont, ui);
        gs->setFontFamily(QWebEngineSettings::CursiveFont, ui);
        gs->setFontFamily(QWebEngineSettings::FantasyFont, ui);
        gs->setFontFamily(QWebEngineSettings::PictographFont, ui);
        gs->setFontFamily(QWebEngineSettings::FixedFont, mono);
        return true;
    }();
    Q_UNUSED(s_fontFamilyPreset);
    // AI 聊天视图使用自建 off-the-record profile（无参构造 = 无磁盘持久化）。
    // 不用 defaultProfile()：它是进程级 static 单例、无法销毁，不可能实现"重置 WebEngine"。
    // parent 挂 qApp（最后销毁），规避 view/page/profile 析构顺序不定导致的悬垂；
    // 重置时由 resetAIChatWebView 显式延迟 deleteLater。
    return new QWebEngineProfile(qApp);
}

void MarkdownView::buildAIChatWebView(QWidget* parent,QWebEngineProfile* profile)
{
    startupMark("view.beforeWebView");
    _chatProfile=profile;
    auto l=qobject_cast<QStackedLayout*>(parent->layout());
    if(!l){
        l=new QStackedLayout(parent);
        l->setStackingMode(QStackedLayout::StackAll);
        l->setContentsMargins(0,0,0,0);
    }
    auto wv=new CustomWebView(parent);
    _webView=wv;
    auto page=new CustomWebPage(profile,_webView);
    _webView->setPage(page);
    wv->setUpPage();
    // 插到最底层：加载遮罩一般已经先加进布局，插 0 保证遮罩仍在上面盖住它。
    // 这里不藏：见 createAIChatView 里 StackAll 的说明 —— 隐藏的 view 拿不到真实
    // 尺寸（布局跳过隐藏项），Chromium 只会按 100x30 栅格化。
    l->insertWidget(0, _webView);
    _webView->setVisible(true);
    auto *channel=new QWebChannel(_webView->page());
    _webView->page()->setWebChannel(channel);
    channel->registerObject("aiChat",_chatRender);
    QObject::connect(page, &QWebEnginePage::permissionRequested,
        [](const QWebEnginePermission &permission) {
            if (permission.permissionType() == QWebEnginePermission::PermissionType::MediaAudioCapture)
                permission.grant();
        });
    // setUrl 内部同步跑 WebContentsAdapter::initialize（起渲染进程/profile/网络服务），
    // 是启动时最长的那一笔；之后页面装载本身是异步的。
    startupMark("view.beforeSetUrl");
    _webView->setUrl(QUrl("qrc:/markdown/ai_chat.html"));
    startupMark("view.afterSetUrl");
}

void MarkdownView::resetAIChatWebView(QWidget* parent,bool isDarkTheme)
{
    // 从未创建过聊天视图：等同首次创建（外壳 + 重头，与 showDialog 的推迟路径同构）
    if(!_webView||!_chatRender){
        createAIChatView(parent,isDarkTheme);
        initAIChatWebView(parent,isDarkTheme);
        return;
    }
    // 1) 销毁旧 view/page：先关 DevTools（其引用旧 page），再 deleteLater（连同 page/channel）
    if(auto* cv=qobject_cast<CustomWebView*>(_webView)){
        cv->closeDevTools();
    }
    _webView->deleteLater();
    _webView=nullptr;
    // 2) 延迟销毁旧 profile：必须等引用它的 page 完成析构（deleteLater 队列先于本定时器），
    //    Chromium 侧 StoragePartition 资源随 profile 析构释放，renderer 子进程随后退出。
    QPointer<QWebEngineProfile> oldProfile=_chatProfile;
    _chatProfile=nullptr;
    if(oldProfile){
        QTimer::singleShot(500,this,[oldProfile](){
            if(oldProfile)
                oldProfile->deleteLater();
        });
    }
    // 3) 重建：新 profile + 新 view/page/channel，复用 _chatRender（保留 C++ 侧全部信号绑定）
    buildAIChatWebView(parent,createChatProfile());
    _chatRender->setTheme(isDarkTheme?"dark":"light");
}
void MarkdownView::toggleDevTools()
{
    if (auto *cv = qobject_cast<CustomWebView*>(_webView)) {
        cv->toggleDevTools();
    }
}

void MarkdownView::setContent(const QString& content)
{
    if(_render!=nullptr){
        _render->setContent(content);
    }
}

bool MarkdownView::exportToPDF(const QString &filePath)
{
    if(!_webView||!_webView->page())
        return false;
    _webView->page()->printToPdf(filePath);
    return true;
}

bool MarkdownView::saveHTML(const QString &filePath)
{
    if(!_webView||!_webView->page())
        return false;
    _webView->page()->save(filePath,QWebEngineDownloadRequest::MimeHtmlSaveFormat);
    return true;
}
