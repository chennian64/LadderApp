#include "MDialog.h"

#include <QApplication>
#include <QEvent>
#include <QGridLayout>
#include <QLayout>
#include <QMargins>
#include <QPointer>
#include <QVBoxLayout>
#include <QWidget>

#include "FramelessShell.h"

namespace {
bool g_chromeEnabled = true;
QPointer<QWidget> g_autoChromeScope;
// 已装过标题栏的标记：ApplyChrome 会被反复调用（构造 + Exec + 库回调），
// 没有这道闸会出现两条标题栏
const char kChromeDone[] = "_mdialogChromeDone";

// 标题栏是对话框的直接子控件，摆放在布局顶部让出的一条边带里；对话框
// 宽度变化时跟随重摆（高度由 FramelessTitleBar 自身固定）。
//
// 为什么不用 takeLayout()/重建根布局：
//   1) QWidget::takeLayout 是 protected，经 QDialog* 调用不合法（编译期即拒）；
//   2) 各对话框的根布局类型不一（编辑器侧 QVBoxLayout、ladder 侧 QGridLayout），
//      换成垂直盒只对其中一部分成立；
//   3) 调用方在 ApplyChrome 之后仍继续往自己那个布局里加控件
//      （EsiImportDialog::buildUi、EtherCatConfigDialog、ContactsGrid 都是这样），
//      所以那个布局实例必须原地存活 —— 本实现完全不碰它。
class ChromeResizer : public QObject
{
public:
    ChromeResizer(QWidget* dlg, QWidget* bar)
        : QObject(dlg), m_dlg(dlg), m_bar(bar)
    {
        dlg->installEventFilter(this);
        sync();
    }

protected:
    bool eventFilter(QObject* watched, QEvent* ev) override
    {
        if (watched == m_dlg &&
            (ev->type() == QEvent::Resize || ev->type() == QEvent::Show ||
             ev->type() == QEvent::Polish))
            sync();
        return QObject::eventFilter(watched, ev);
    }

private:
    void sync()
    {
        m_bar->setGeometry(0, 0, m_dlg->width(), m_bar->maximumHeight());
        m_bar->raise();
    }

    QWidget* m_dlg;
    QWidget* m_bar;
};
}

MDialog::MDialog(QWidget* parent)
    : QDialog(parent)
{
    ApplyChrome(this);
}

void MDialog::ApplyChrome(QDialog* dlg)
{
    if (!g_chromeEnabled) return;
    if(dlg == nullptr || dlg->property(kChromeDone).toBool())
        return;
    // 抓取式弹层（I/O 模拟量滑条那一类）没有标题栏可言：装了会把 32px 边带
    // 垫进一个几十像素高的窗口，还让 WidgetWindowAgent 去接管一个 Popup。
    if (dlg->windowFlags().testFlag(Qt::Popup))
        return;
    dlg->setProperty(kChromeDone, true);

    FramelessTitleBar* bar = FramelessShell::InstallDialog(dlg);
    // 标题栏是父对话框的裸子控件（不进布局）。自动补装走的是对话框自己的
    // Show 事件，而 Qt 在派发 Show 之后才去显示子控件——此刻新建的子控件
    // 赶不上那班车，会一直停在隐藏态，所以必须自己 show。
    bar->show();
    const int barH = bar->maximumHeight();

    // 让出顶部一条边带：有布局就加在布局的内容边距上（保留调用方已设的边距），
    // 还没装布局的对话框退化为控件自身的内容边距，等布局装上后同样生效。
    if (QLayout* content = dlg->layout()) {
        const QMargins m = content->contentsMargins();
        content->setContentsMargins(m.left(), m.top() + barH, m.right(), m.bottom());
    } else {
        const QMargins m = dlg->contentsMargins();
        dlg->setContentsMargins(m.left(), m.top() + barH, m.right(), m.bottom());
    }
    // 边带里的标题栏不占布局名额，故把对话框最小高度一并抬高，
    // 避免被拖到内容钻到标题栏底下
    dlg->setMinimumHeight(dlg->minimumHeight() + barH);

    new ChromeResizer(dlg, bar);   // 以 dlg 为父，随对话框一起析构
}

int MDialog::Exec(QDialog* dlg)
{
    ApplyChrome(dlg);
    return dlg == nullptr ? QDialog::Rejected : dlg->exec();
}

//-----------------------------------------------------------------------------
// 全局兜底
//-----------------------------------------------------------------------------
namespace {

// QMessageBox::warning / QInputDialog::getText 这类静态入口在自己内部 new 完就
// 直接 exec，调用方拿不到"构造后、显示前"的窗口，所以只能挂在 Show 事件上补装。
// Show 时原生窗口已建好但还没映射，实测 QWK 在这一步仍然能收掉原生标题栏
// （窗口矩形与客户区只差那圈隐形缩放边）。
class AutoChromeFilter : public QObject
{
public:
    using QObject::QObject;

protected:
    bool eventFilter(QObject* watched, QEvent* ev) override
    {
        if (ev->type() == QEvent::Show && g_chromeEnabled) {
            auto* dlg = qobject_cast<QDialog*>(watched);
            if (dlg != nullptr && dlg->isWindow()) {
                if (g_autoChromeScope == nullptr || g_autoChromeScope->isAncestorOf(dlg))
                    MDialog::ApplyChrome(dlg);
            }
        }
        return false;   // 只旁观，不吞事件
    }
};

} // namespace

void MDialog::SetChromeEnabled(bool enabled)
{
    g_chromeEnabled = enabled;
}

void MDialog::SetAutoChromeScope(QWidget* root)
{
    g_autoChromeScope = root;
}

void MDialog::InstallAutoChrome()
{
    // 过滤器必须是**堆上、以 qApp 为父**的对象，且只装一次。
    //
    // 原来是 `static AutoChromeFilter s_filter(qApp);` —— 函数内静态对象却挂在
    // qApp 名下，于是同一个对象有两条销毁路径：qApp（main 里的栈对象）析构时会把
    // 子对象一起删掉，而静态对象的析构函数在 atexit 阶段还会再跑一次 —— 双重释放。
    // 现象很能骗人：进程**把全部工作干完之后**才以 0xC0000374（堆损坏）退出，所以
    // 抓图、结果、日志全都是好的，只有退出码是红的；而 --selftest 在装这个过滤器
    // 之前就 return 了，所以那条路径一直"干净"，把范围指向别处。
    // 对照 Theme.cpp 的 MenuCornerFilter：那边用的是 new + 以 app 为父，只有一条
    // 销毁路径，所以同样"装全局事件过滤器"却不炸。
    if (qApp == nullptr) return;
    static bool installed = false;  // 普通 bool：无析构，不再引入第二条销毁路径
    if (installed) return;          // 重复调用会把同一过滤器装两遍（Qt 允许多装）
    installed = true;
    qApp->installEventFilter(new AutoChromeFilter(qApp));
}

void MDialog::setContentLayout(QLayout* content)
{
    if (content == nullptr)
        return;
    // MDialog 构造与 ApplyChrome 都不装根布局：缺根布局时就地补一个，不能
    // 静默丢弃内容——否则只有带显式父控件的部分露出来，工具条整条消失。
    // ApplyChrome 在"无布局"分支已把标题栏边带垫进控件边距，setLayout 时随布局生效。
    QLayout* root = layout();
    if (root == nullptr)
        root = new QVBoxLayout(this);
    // 必须走 addLayout 而非 addItem：子布局要经 addChildLayout 挂上父子链，
    // 否则布局激活/控件重父化只作用于根布局，无父控件（工具条那一串）会一直
    // 游离在对话框之外——看起来"没装上"。
    if (auto* box = qobject_cast<QBoxLayout*>(root)) {
        box->addLayout(content);
    } else if (auto* grid = qobject_cast<QGridLayout*>(root)) {
        grid->addLayout(content, grid->rowCount(), 0);   // 追加到末行
    } else {
        root->addItem(content);   // 兜底：其它布局类型先保证内容挂得住
    }
}
