#pragma once
// 指令工具箱（右侧停靠，InoProShop 风格）：搜索框 + 分类指令树。
// 条目 id 约定（EditorWindow::insertFromToolbox 路由）：
//   ld:<MNU 十六进制>  梯形图指令（MainControl::ProcessMenu，插入光标处）
//   fbd:<TYPE>         FBD 节点/功能块（FbdScene::InsertAt，视图中心）
//   cfc:<KIND>         CFC 元件（CfcEditor::InsertAtViewCenter，当前 CFC 页视图中心）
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
    // (LD canvas, SFC canvas, CFC canvas). Writing the literal twice will drift apart eventually -- the
    // symptom is "drags out but nothing accepts it", which is hard to trace.
    // Must match draw.cpp's kToolboxLdMime letter for letter -- that one lives in ladder.dll (cross-DLL
    // it is unreachable); changing here means changing there.
    // Inline (not out-of-line in ToolboxWidget.cpp): a TU that compiles a canvas standalone -- e.g.
    // cfc_canvas_test compiles CfcEditor.cpp without ToolboxWidget.cpp -- must still link.
    static const char* DragMime() { return "application/x-LadderApp-ld-insn"; }

    // ST 片段文本查询（st:<片段名> -> 源码文本；未知名返回空）
    static QString StSnippet(const QString& name);

    // 切换深浅主题后按新墨线色重建树图标
    void RetuneIcons();

    // 随当前编辑页签语言自动展开对应分组、折叠无关语言分组（搜索中不干扰）
    void SetActiveLanguage(const QString& lang);

signals:
    void insertRequested(const QString& id);

private:
    void buildTree();
    void applyFilter(const QString& text);
    void applyActiveLanguage();

    QTreeWidget* m_tree{nullptr};
    QLineEdit* m_search{nullptr};
    QString m_activeLang;
};
