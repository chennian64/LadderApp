#pragma once
// Device tree (left dock, organised the InoProShop / CODESYS way):
//   <project>
//     ├─ <device>                (from the project file's devices section; an empty table
//     │                           means one default controller. Every device owns its own
//     │                           program and I/O configuration; only the **active** one
//     │                           expands the subtree below, the others are switched to
//     │                           with "Set as Active Device" (the context is swapped, not
//     │                           duplicated on screen))
//     │  ├─ Fault diagnosis / Network configuration
//     │  ├─ PLC logic
//     │  │   ├─ Application        (the loaded one: globals / retain variables / data types /
//     │  │   │                       configuration / symbol configuration / alarms /
//     │  │   │                       recipes / visualisations / group folders x N +
//     │  │   │                       POUs x N / task configuration / library manager)
//     │  │   └─ App2 · Not loaded  (switch with "Set as Active Application"; one at a time)
//     │  ├─ Resource usage
//     │  └─ EtherCAT (axes + IO bits + axis groups + cam tables + image I/O configuration)
//     └─ <another device>        (identity and entry points only, see ProjectDoc.hpp)
// Double-click a POU to open its editor page, double-click a configuration node to open the
// matching dialog; the context menu offers new / delete / rename. POUs can be dragged onto a
// folder to group them (drops only emit signals, the tree is always rebuilt from the doc).
#include <QHash>
#include <QTreeWidget>
#include <QStringList>

#include "ladderapp/common/ProjectDoc.hpp"

class ProjectExplorer : public QTreeWidget
{
    Q_OBJECT
public:
    explicit ProjectExplorer(QWidget* parent = nullptr);

    void Rebuild(const ladderapp::ProjectDoc& doc);
    QString SelectedPou() const;
    // 当前选中的文件夹路径（选中项不在文件夹里时返回空串）
    QString SelectedFolder() const;
    // 展开并定位到某个文件夹 / 某个 POU：新建与移动之后要让用户直接看到结果
    void RevealFolder(const QString& path);
    void RevealPou(const QString& name);
    // 工程名（根节点标题；打开/保存/另存为后由 EditorWindow 同步）
    void SetProjectName(const QString& name);

    // 语言/类型徽标图标（语言色圆角方块）
    static QIcon PouIcon(ladderapp::PouLanguage lang, ladderapp::PouKind kind);

signals:
    void pouActivated(const QString& name);
    // POU 子对象（动作/方法/属性/转移）双击
    void memberActivated(const QString& owner, const QString& member);
    void addPouRequested();
    void addPouInFolderRequested(const QString& folder);   // 在指定分组里新建 POU
    void addFolderRequested(const QString& parent);        // 在 parent 下新建子文件夹
    void renamePouRequested(const QString& name);
    void renameFolderRequested(const QString& path);
    void deletePouRequested(const QString& name);
    void deleteFolderRequested(const QString& path);
    // POU 子对象：kind 为 PouMemberKind 的 int 值
    void addMemberRequested(const QString& owner, int kind);
    void renameMemberRequested(const QString& owner, const QString& member);
    void deleteMemberRequested(const QString& owner, const QString& member);
    void movePouRequested(const QString& pou, const QString& folder);
    void moveFolderRequested(const QString& folder, const QString& target);
    void globalsRequested();
    void tasksRequested();
    void typesRequested();
    void configRequested();          // 配置（CONFIGURATION...END_CONFIGURATION）源
    void libraryRequested();         // 库管理器节点 → 库管理器对话框
    // 网络组态（可视化拓扑）页签：slave = 要定位的从站链路下标（-1 = 不指定）
    void netTopologyRequested(int slave);
    void netPortsRequested();        // 端口与协议对话框（串口/网口/服务/数据链接）
    void ethercatRequested();
    void motionRequested();          // 轴组 / 凸轮表节点 → 运动组态页签
    void retainRequested();          // 掉电保持变量节点 → 保持变量页签
    void symbolsRequested();         // 符号配置节点 → 对外导出符号页签
    // 产品面三件（配置进工程，状态在设备）
    void alarmsRequested();          // 报警配置节点 → 报警定义页签
    // 共享文本列表对象（对侧 Application 下的 TextList 节点）：按对象名打开编辑
    void alarmTextListRequested(const QString& name);
    void recipesRequested();         // 配方节点 → 配方页签
    void visualizationRequested();   // 可视化节点 → 画面页签
    void traceRequested();           // Trace 节点 → 设备管理器 Trace 页
    void deviceRequested();         // Device 节点 → 设备管理器页签
    // 设备对象：下标 = 工程文件 devices 段里的位置（见 ProjectDoc 的设备段注释）
    void renameDeviceRequested(int index);
    void devicePropertiesRequested(int index);
    // Replacing a device: same name and address, another installed PLC description.
    void replaceDeviceRequested(int index);
    // Device-tree object operations (several devices / applications / device repository)
    void addDeviceRequested();
    void removeDeviceRequested(int index);
    void setActiveDeviceRequested(int index);
    void deviceRepositoryRequested();
    // Network scan for reachable runtimes (LA1 Hello); does not touch the project.
    void scanDevicesRequested();
    void addApplicationRequested();
    void removeApplicationRequested(int index);
    void renameApplicationRequested(int index);
    void setActiveApplicationRequested(int index);
    void diagnosticsRequested();    // 故障诊断节点 → 设备管理器「故障诊断」页（设备诊断缓冲区）
    void resourceUsageRequested();  // 资源使用表节点 → 资源汇总
    void hsioRequested();           // 本地高速IO 节点 → 本地高速IO 配置页签

protected:
    // 拖放：只翻译成"把谁移到哪个分组"，不在这里改视图（视图由工程文档重建）
    void dropEvent(QDropEvent* event) override;

private:
    // Rebuild 会 clear() 整棵树再重建。配置页签（全局变量/任务）每 400ms 节流重建一次，
    // 不保留状态的话用户正在输入时选中项和展开态被清掉：库管理器/任务配置/
    // 资源使用表/EtherCAT 每敲几个字就自己折起来。重建前把状态存下来、重建后按
    // 同样的路径（根到叶的 文本+分类 序列）恢复。
    void captureState(QStringList* expanded, QString* selected) const;
    void restoreState(const QStringList& expanded, const QString& selected);

    // 分组节点表（路径 -> 节点）与路径清单（右键"移动到分组"菜单用），Rebuild 时重建
    QHash<QString, QTreeWidgetItem*> m_folderItems;
    QStringList m_folderPaths;
    QString m_projectName;
};
