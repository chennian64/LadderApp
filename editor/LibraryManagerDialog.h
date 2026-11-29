#pragma once
// 库管理器（CODESYS Library Manager 的极简版）：列出工程引用的库，支持
// 添加库（导入 .ldlib）/ 删除库 / 更新库，以及从当前工程导出创建新库。
// 库分两个级别（见 LibraryDoc.hpp）：源码级（带源码，可查看/调试）与 IR 级
// （只有编译产物，不可查看/调试）。两种级别在导入/删除/更新上完全同权。
// 语义见 LibraryDoc.hpp：导入 = 拷贝进工程（POU/TYPE/GVL），台账仅用于展示与反删。
// 选中库行后下方给出内容树（POU / 数据类型 / 全局变量表），右侧详情面板把
// CODESYS 分页的"图形的 / 输入输出 / 文档"三视图合成一屏：调用盒图形 +
// 接口表 + 文档正文自上而下滚动查看。
#include <QDialog>
#include <QTableWidgetItem>
#include <QString>
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "MDialog.h"
#include "ladderapp/common/LibraryDoc.hpp"
#include "ladderapp/common/LibraryRepository.hpp"

class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;
class QScrollArea;
class QTableWidget;
class QTreeWidget;
class QTreeWidgetItem;
class QVBoxLayout;

// IR 体编译回调（编辑器注入）的产物：编译结果 + FUNCTION 返回值信息。
// retVar/retType 供导出端把"写在 FUNCTION 头上"的返回值补成接口声明表里
// 与 POU 同名的 VAR 变量（非 ST 族的接口约定，运行时按同名扫描）。
struct IrPouExport {
    ladderapp::IrProgram ir;    // 编译产物（已剥 END_OF_PROGRAM）
    std::string retVar;         // FUNCTION 返回值变量名（FB / VOID 为空）
    std::string retType;        // FUNCTION 返回类型
};

// IR 体编译回调（编辑器注入）：把选中的 FB/FUNCTION 编译成 IR（名字 -> 编译产物）。
// 与编辑器的 F7 检查同一条编译路径，导出产物与装载期看到的一致。全部成功返回
// true；失败时 errs 列出各 POU 的诊断。
using IrBodyCompiler = std::function<bool(
    const std::vector<std::string>& names,
    std::map<std::string, IrPouExport>& out,
    std::vector<std::string>& errs)>;

// ---- 库管理器主对话框（工程菜单"库管理器…" / 设备树节点双击）----
class LibraryManagerDialog : public MDialog
{
    Q_OBJECT
public:
    explicit LibraryManagerDialog(ladderapp::ProjectDoc& doc, QWidget* parent = nullptr);

    // IR 级库导出的编译回调（EditorWindow::openLibraryManager 注入；不设则导出
    // 对话框里的 IR 级选项不可用）
    void SetIrBodyCompiler(IrBodyCompiler c) { m_irCompiler = std::move(c); }

    // 对话框关闭后工程是否有改动（导入/删除/更新过库）
    bool Changed() const { return m_changed; }

private:
    void addLibrary();
    void addFromRepository();
    void installToRepository();
    void uninstallFromRepository();
    static QString RepoEntryLabel(const ladderapp::LibraryRepoEntry& e);
    bool importLoadedLibrary(const ladderapp::LibraryDoc& lib, const QString& file,
                             const QString& title);
    void removeLibrary();
    void updateLibrary();
    void editLibraryParams();
    void createLibrary();
    void reloadTable();
    void rebuildTree();
    void updateCycleWarning();
    void clearDetail();
    void showDetail(QTreeWidgetItem* cur);
    QString selectedName() const;
    const ladderapp::LibraryRef* selectedRef() const;
    void notifyChanged() { m_changed = true; reloadTable(); }

    ladderapp::ProjectDoc& m_doc;
    IrBodyCompiler m_irCompiler;
    QTableWidget* m_table{nullptr};
    QTreeWidget* m_tree{nullptr};
    QLabel* m_cycleWarn{nullptr};        // 依赖环告警（无环时隐藏）
    QScrollArea* m_detailScroll{nullptr};
    QWidget* m_detailHost{nullptr};      // 详情内容容器（每次重建）
    QVBoxLayout* m_detailLay{nullptr};
    bool m_changed = false;
};

// ---- 从工程导出库对话框：填报库信息 + 勾选要打包的 FB/FUNCTION / TYPE / 全局变量。
// 可选勾选"IR 级库"：勾选后所有选中的 POU 编译成 IR（无源码、不可调试）再入库。----
class LibraryExportDialog : public MDialog
{
    Q_OBJECT
public:
    explicit LibraryExportDialog(const ladderapp::ProjectDoc& doc,
                                 IrBodyCompiler compileIr = IrBodyCompiler(),
                                 QWidget* parent = nullptr);
    // Accepted 后给出库对象（未勾选任何条目时为空）
    ladderapp::LibraryDoc Result() const;

private:
    void browseSavePath();
    // 接受前把选中的 POU 转成 IR 级（编译 + 剥源码 + 接口落 vars）。失败弹诊断
    // 并返回 false（不接受关闭）。成功时产物存在 m_irBodies 供 Result() 取用。
    bool buildIrBodies();

    QLineEdit* m_name{nullptr};
    QLineEdit* m_version{nullptr};
    QLineEdit* m_vendor{nullptr};
    QLineEdit* m_desc{nullptr};
    QLineEdit* m_path{nullptr};
    QListWidget* m_pous{nullptr};    // 勾选态 = 打包
    QListWidget* m_types{nullptr};
    QListWidget* m_globals{nullptr};
    QListWidget* m_params{nullptr};  // 勾选态 = 作为库参数（Parameter List）打包
    class QCheckBox* m_irLevel{nullptr};   // IR 级库（无源码，不可调试）
    IrBodyCompiler m_compileIr;
    std::map<std::string, IrPouExport> m_irBodies;  // IR 级导出的编译产物
    const ladderapp::ProjectDoc& m_doc;
};
