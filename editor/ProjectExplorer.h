#pragma once
// 设备树（左侧停靠，InoProShop/CODESYS 风格组织）：
//   <工程名>
//     └─ Device (LadderApp)       （双击 → 设备管理器页签）
//        ├─ 故障诊断 / 网络组态
//        ├─ PLC 逻辑
//        │   └─ Application（全局变量 / 数据类型 / POU × N / 任务配置 / 库管理器）
//        ├─ 资源使用表
//        └─ EtherCAT（轴 + IO 位 + 映像 I/O 组态）
// 双击 POU 打开编辑页，双击配置节点打开对应对话框；右键提供新建/删除/重命名。
#include <QTreeWidget>

#include "ladderapp/common/ProjectDoc.hpp"

class ProjectExplorer : public QTreeWidget
{
    Q_OBJECT
public:
    explicit ProjectExplorer(QWidget* parent = nullptr);

    void Rebuild(const ladderapp::ProjectDoc& doc);
    QString SelectedPou() const;
    // 工程名（根节点标题；打开/保存/另存为后由 EditorWindow 同步）
    void SetProjectName(const QString& name);

    // 语言/类型徽标图标（语言色圆角方块）
    static QIcon PouIcon(ladderapp::PouLanguage lang, ladderapp::PouKind kind);

signals:
    void pouActivated(const QString& name);
    void addPouRequested();
    void deletePouRequested(const QString& name);
    void renamePouRequested(const QString& name);
    void globalsRequested();
    void tasksRequested();
    void typesRequested();
    void libraryRequested();         // 库管理器节点 → 库管理器对话框
    void networkRequested();         // 网络组态节点 → 网络组态对话框
    void ethercatRequested();
    void deviceRequested();         // Device 节点 → 设备管理器页签
    void diagnosticsRequested();    // 故障诊断节点 → 消息面板
    void resourceUsageRequested();  // 资源使用表节点 → 资源汇总

private:
    QString m_projectName;
};
