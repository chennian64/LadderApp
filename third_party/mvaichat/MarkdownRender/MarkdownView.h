#include "mddefines.h"
#include <QWidget>
#include "MarkdownRender.h"
#include "AIChatRender.h"
#include <QWebEngineView>
class QWebEngineProfile;
class MDLIB_EXPORT MarkdownView : public QObject {
    Q_OBJECT
public:
    explicit MarkdownView(QObject *parent = nullptr);

    void createView(QWidget* parent,bool isDarkTheme=false,bool edit=false);

    void createAIMarkdownView(QWidget* parent,bool isDarkTheme=false);

    void createAIChatView(QWidget* parent,bool isDarkTheme=false);

    // 重置 AI 聊天视图：销毁旧 CustomWebView/CustomWebPage/自建 QWebEngineProfile 并重建，
    // 复用 _chatRender 对象（C++ 侧信号绑定不受影响）。用于手动释放 QWebEngine 后端内存。
    void resetAIChatWebView(QWidget* parent,bool isDarkTheme=false);

    void createChartView(QWidget* parent);

    void createStatisticsView(QWidget* parent);

    void createCameraLensView(QWidget* parent);

    void createExpView(QWidget* parent);

    void createLensRelationView(QWidget* parent);

    void createGlobalHelpView(QWidget* parent);

    void createHelpView(QWidget* parent);

    void createDashboardView(QWidget* parent);

    void create3DView(QWidget* parent);

    void createGRRView(QWidget* parent);

    void createDrawROIView(QWidget* parent);

    void createRuntimePieView(QWidget* parent, const QString& jsonData);
    void createYieldPieView(QWidget* parent, const QString& jsonData);

    void setContent(const QString& content);

    bool exportToPDF(const QString& filePath);

    bool saveHTML(const QString& filePath);

    QWebEngineView* getWebView()const{return _webView;}
    MarkdownRender* renderer()const{return _render;}
    AIChatRender* chatRender()const{return _chatRender;}
    void toggleDevTools();
    // 聊天视图的"重头"：建 profile + WebView/page/channel + setUrl。里面同步跑 Chromium 的
    // 两段初始化（profile 构造、WebContentsAdapter::initialize），实测 3.7s，都在 GUI 线程上。
    // 与 createAIChatView（只建外壳：布局 + AIChatRender + 主题）拆开，是为了让调用方先把
    // 窗口显示出来，再在事件循环第一拍调它（见 AIChatDialog::showDialog 尾部）。幂等。
    void initAIChatWebView(QWidget* parent, bool isDarkTheme);
private:
    void createViewInternal(QWidget* parent,const QUrl& url);
    // 创建 AI 聊天视图专用的 off-the-record profile（可整体销毁，实现"重置 WebEngine"）
    QWebEngineProfile* createChatProfile();
    // 重建 view/page/channel 的公共路径（createAIChatView 与 resetAIChatWebView 共用）
    void buildAIChatWebView(QWidget* parent,QWebEngineProfile* profile);
private:
    MarkdownRender* _render{nullptr};
    AIChatRender* _chatRender{nullptr};
    QWebEngineView* _webView{nullptr};
    QWebEngineProfile* _chatProfile{nullptr};
};
