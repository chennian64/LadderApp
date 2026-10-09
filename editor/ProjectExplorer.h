#pragma once
// 设备树（左侧停靠，InoProShop/CODESYS 风格组织）：
//   <工程名>
//     └─ Device (LadderApp)       （双击 → 设备管理器页签）
//        ├─ 故障诊断 / 网络组态
//        ├─ PLC 逻辑
//        │   └─ Application（全局变量 / 掉电保持变量 / 数据类型 / 配置 / 符号配置 /
//        │                   分组文件夹 × N + POU × N / 任务配置 / 库管理器）
//        ├─ 资源使用表
//        └─ EtherCAT（轴 + IO 位 + 轴组 + 凸轮表 + 映像 I/O 组态）
// 双击 POU 打开编辑页，双击配置节点打开对应对话框；右键提供新建/删除/重命名。
// POU 可以拖到文件夹上归组（拖放只发信号，树永远由工程文档重建）。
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
    void deviceRequested();         // Device 节点 → 设备管理器页签
    void diagnosticsRequested();    // 故障诊断节点 → 消息面板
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
