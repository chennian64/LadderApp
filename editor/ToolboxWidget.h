#pragma once
// 指令工具箱（右侧停靠，InoProShop 风格）：搜索框 + 分类指令树。
// 条目 id 约定（EditorWindow::insertFromToolbox 路由）：
//   ld:<MNU 十六进制>  梯形图指令（MainControl::ProcessMenu，插入光标处）
//   fbd:<TYPE>         FBD 节点/功能块（FbdScene::InsertAt，视图中心）
//   st:<片段名>        ST 文本片段（插入当前 ST/IL 页光标处）
//   sfc:step|macro|trans  SFC elements (dropped at the canvas landing point, see SfcScene::DropStep /
//                      DropBranch; double-click lands at the view center)
// 双击条目发 insertRequested；说明列与工具提示注明指令目标语言。
#include <QWidget>

class QTreeWidget;
class QLineEdit;

class ToolboxWidget : public QWidget
{
    Q_OBJECT
public:
    explicit ToolboxWidget(QWidget* parent = nullptr);

    // Mime type of the drag payload: shared by the sender (ToolboxTree::startDrag) and every receiver
    // (LD canvas, SFC canvas). Writing the literal twice will drift apart eventually -- the symptom
    // is "drags out but nothing accepts it", which is hard to trace.
    static const char* DragMime();

    // ST 片段文本查询（st:<片段名> -> 源码文本；未知名返回空）
    static QString StSnippet(const QString& name);

signals:
    void insertRequested(const QString& id);

private:
    void buildTree();
    void applyFilter(const QString& text);

    QTreeWidget* m_tree{nullptr};
    QLineEdit* m_search{nullptr};
};
