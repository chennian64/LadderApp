#include "ProjectExplorer.h"

#include <QCoreApplication>
#include <QDir>
#include <QDropEvent>
#include <QFont>
#include <QHash>
#include <QMenu>
#include <QMimeData>
#include <QScrollBar>
#include <QSet>
#include <QStringList>

#include <functional>

#include "AppIcons.h"

namespace {

enum ItemRole {
    RolePou = Qt::UserRole,        // POU 叶：POU 名
    RoleCategory = Qt::UserRole + 1,  // 类目/节点：字符串标识
    RoleFolder = Qt::UserRole + 2,    // 分组文件夹节点：完整路径（"Motion/Drives"）
    RoleSlave = Qt::UserRole + 3,     // EtherCAT 从站叶：链路下标（打开网络组态时定位）
    RoleMemberOwner = Qt::UserRole + 4,  // POU 子对象叶：宿主 POU 名
    RoleMember = Qt::UserRole + 5,       // POU 子对象叶：成员名
    RolePouKind = Qt::UserRole + 6,      // POU 叶：PouKind int（右键菜单判断可否加子对象）
    RoleDevice = Qt::UserRole + 7,       // 设备节点：devices 段下标（重命名/属性页用）
    RoleApplication = Qt::UserRole + 8,  // 应用节点：applications 段下标
    RoleActive = Qt::UserRole + 9,       // 设备/应用节点：是否是活动项（下载目标/已装载）
};

// 节点标识（对应信号/动作）
const char* kCatDiag = "diag";
const char* kCatNetwork = "network";
const char* kCatPlcLogic = "plclogic";
const char* kCatApplication = "application";
const char* kCatGlobals = "globals";
const char* kCatTypes = "types";
const char* kCatConfig = "config";
const char* kCatLibraries = "libraries";
const char* kCatLibrary = "library";
const char* kCatTasks = "tasks";
const char* kCatTask = "task";
const char* kCatResources = "resources";
const char* kCatEthercat = "ethercat";
const char* kCatDevice = "device";
const char* kCatMotion = "motion";     // 轴组 / 凸轮表（ethercat 段的运动组态）
const char* kCatEcatTopo = "ecattopo"; // EtherCAT 机架 / 从站叶 → 网络组态（拓扑）页签
const char* kCatPorts = "netports";    // 端口与协议叶 → 端口矩阵对话框
const char* kCatRetain = "retain";     // 掉电保持变量（RETAIN / PERSISTENT）
const char* kCatSymbols = "symbols";   // 符号配置（对外导出符号清单）
const char* kCatAlarms = "alarms";     // alarm configuration (project-side)
const char* kCatRecipes = "recipes";   // recipes
const char* kCatVisu = "visu";         // visualization pages
const char* kCatTrace = "trace";       // Trace sampling object (application-side)
const char* kCatFolder = "folder";     // POU 分组文件夹
const char* kCatHsio = "hsio";         // 本地高速IO（CPU 本体 X/Y 端子与高速通道）

// 某个节点所属的分组路径：沿父链找最近的文件夹节点（根 = 空串）
QString FolderPathOf(const QTreeWidgetItem* it)
{
    for (const QTreeWidgetItem* p = it; p != nullptr; p = p->parent()) {
        if (p->data(0, RoleCategory).toString() == QLatin1String(kCatFolder))
            return p->data(0, RoleFolder).toString();
    }
    return {};
}

// POU 叶显示名：Main (PRG) / Motor (FB) / Calc (FUN)，InoProShop 风格
QString PouKindSuffix(ladderapp::PouKind kind)
{
    using ladderapp::PouKind;
    switch (kind) {
    case PouKind::Program: return QStringLiteral("PRG");
    case PouKind::FunctionBlock: return QStringLiteral("FB");
    case PouKind::Function: return QStringLiteral("FUN");
    // 接口：ITF（与 CODESYS 一样按"声明无体"归类，名字与图标都与可调用 POU 区分开）
    case PouKind::Interface: return QStringLiteral("ITF");
    }
    return QStringLiteral("PRG");
}

// POU 子对象图标键（与 AppIcons 六枚新图标对应）
const char* MemberIconKey(ladderapp::PouMemberKind kind)
{
    using ladderapp::PouMemberKind;
    switch (kind) {
    case PouMemberKind::Action:     return "member_action";
    case PouMemberKind::Method:     return "member_method";
    case PouMemberKind::Property:   return "member_property";
    case PouMemberKind::Transition: return "member_transition";
    }
    return "member_action";
}

} // namespace

ProjectExplorer::ProjectExplorer(QWidget* parent) : QTreeWidget(parent)
{
    setHeaderHidden(true);
    setRootIsDecorated(true);
    setUniformRowHeights(true);
    setFrameShape(QFrame::NoFrame);
    setContextMenuPolicy(Qt::CustomContextMenu);
    setExpandsOnDoubleClick(false);
    // POU/文件夹拖拽归组。拖放**不搬视图项**：dropEvent 只发信号，工程文档改完
    // 由 Rebuild 重画（否则视图与工程会各说各话，下一次重建就把视图的搬动抹掉）。
    setDragEnabled(true);
    setAcceptDrops(true);
    setDropIndicatorShown(true);
    setDragDropMode(QAbstractItemView::InternalMove);
    setDefaultDropAction(Qt::MoveAction);

    connect(this, &QTreeWidget::itemDoubleClicked, this, [this](QTreeWidgetItem* it, int) {
        if (it == nullptr) return;
        const QString memberOwner = it->data(0, RoleMemberOwner).toString();
        if (!memberOwner.isEmpty()) {
            emit memberActivated(memberOwner, it->data(0, RoleMember).toString());
            return;
        }
        const QString pou = it->data(0, RolePou).toString();
        if (!pou.isEmpty()) {
            emit pouActivated(pou);
            return;
        }
        const QString cat = it->data(0, RoleCategory).toString();
        if (cat == QLatin1String(kCatDiag))
            emit diagnosticsRequested();
        else if (cat == QLatin1String(kCatEthercat))
            emit ethercatRequested();   // EtherCAT（主站）子节点 → EtherCAT 组态页
        else if (cat == QLatin1String(kCatDevice))
            emit deviceRequested();
        else if (cat == QLatin1String(kCatNetwork))
            emit netTopologyRequested(-1);   // 网络组态节点 → 可视化拓扑页签
        else if (cat == QLatin1String(kCatEcatTopo))
            emit netTopologyRequested(it->data(0, RoleSlave).toInt());   // 定位到该从站
        else if (cat == QLatin1String(kCatPorts))
            emit netPortsRequested();        // 端口叶 → 端口矩阵对话框
        else if (cat == QLatin1String(kCatGlobals))
            emit globalsRequested();
        else if (cat == QLatin1String(kCatTypes))
            emit typesRequested();
        else if (cat == QLatin1String(kCatConfig))
            emit configRequested();
        else if (cat == QLatin1String(kCatLibraries) ||
                 cat == QLatin1String(kCatLibrary))
            emit libraryRequested();
        else if (cat == QLatin1String(kCatTasks) || cat == QLatin1String(kCatTask))
            emit tasksRequested();
        else if (cat == QLatin1String(kCatResources))
            emit resourceUsageRequested();
        else if (cat == QLatin1String(kCatHsio))
            emit hsioRequested();
        else if (cat == QLatin1String(kCatMotion))
            emit motionRequested();
        else if (cat == QLatin1String(kCatRetain))
            emit retainRequested();
        else if (cat == QLatin1String(kCatSymbols))
            emit symbolsRequested();
        else if (cat == QLatin1String(kCatAlarms))
            emit alarmsRequested();
        else if (cat.startsWith(QLatin1String("alarmtext:")))
            emit alarmTextListRequested(cat.mid(10));
        else if (cat == QLatin1String(kCatRecipes))
            emit recipesRequested();
        else if (cat == QLatin1String(kCatVisu))
            emit visualizationRequested();
        else if (cat == QLatin1String(kCatTrace))
            emit traceRequested();
        else if (cat == QLatin1String(kCatFolder))
            it->setExpanded(!it->isExpanded());   // 文件夹：双击展开/折叠
        else if (it->childCount() > 0)
            it->setExpanded(!it->isExpanded());   // PLC 逻辑 / Application：双击展开/折叠
    });
    connect(this, &QWidget::customContextMenuRequested, this, [this](const QPoint& pos) {
        QTreeWidgetItem* it = itemAt(pos);
        QMenu menu(this);
        // 右键菜单与主窗口菜单共用同一套图标键（AppIcons），语义一致好认
        const auto act = [this, &menu](const char* icon, const QString& text,
                                       auto&& slot) {
            return menu.addAction(AppIcons::Get(QLatin1String(icon)), text, slot);
        };
        if (it != nullptr) {
            const QString pou = it->data(0, RolePou).toString();
            const QString cat = it->data(0, RoleCategory).toString();
            // POU 子对象（成员）：打开 / 重命名 / 删除
            const QString memberOwner = it->data(0, RoleMemberOwner).toString();
            if (!memberOwner.isEmpty()) {
                const QString member = it->data(0, RoleMember).toString();
                act("tb_open", tr("打开"),
                    [this, memberOwner, member] {
                        emit memberActivated(memberOwner, member);
                    });
                act("rename", tr("重命名…"),
                    [this, memberOwner, member] {
                        emit renameMemberRequested(memberOwner, member);
                    });
                act("tb_delete", tr("删除…"),
                    [this, memberOwner, member] {
                        emit deleteMemberRequested(memberOwner, member);
                    });
            } else if (!pou.isEmpty()) {
                act("tb_open", tr("打开"), [this, pou] { emit pouActivated(pou); });
                act("rename", tr("重命名…"), [this, pou] { emit renamePouRequested(pou); });
                act("tb_delete", tr("删除"), [this, pou] { emit deletePouRequested(pou); });
                // 添加对象（CODESYS）：仅 PROGRAM / FUNCTION_BLOCK 可拥有子对象。
                // INTERFACE 的方法写在源码体里（INTERFACE…METHOD…END_INTERFACE），
                // 不走"子对象"这套存储，所以也不给入口。
                if (it->data(0, RolePouKind).toInt() !=
                        int(ladderapp::PouKind::Function) &&
                    it->data(0, RolePouKind).toInt() !=
                        int(ladderapp::PouKind::Interface)) {
                    QMenu* addObj = menu.addMenu(
                        AppIcons::Get(QStringLiteral("pou_new")),
                        tr("添加对象"));
                    const auto memberItem =
                        [this, &addObj, pou](const char* icon,
                                             const QString& text,
                                             ladderapp::PouMemberKind k) {
                            addObj->addAction(
                                AppIcons::Get(QLatin1String(icon)), text,
                                [this, pou, k] {
                                    emit addMemberRequested(pou, int(k));
                                });
                        };
                    memberItem("member_action", tr("动作…"),
                               ladderapp::PouMemberKind::Action);
                    memberItem("member_method", tr("方法…"),
                               ladderapp::PouMemberKind::Method);
                    memberItem("member_property", tr("属性…"),
                               ladderapp::PouMemberKind::Property);
                    memberItem("member_transition", tr("转移…"),
                               ladderapp::PouMemberKind::Transition);
                }
                // 归组：拖拽之外的确定性入口（拖拽在 touchpad/远程桌面上不好使）
                QMenu* move = menu.addMenu(AppIcons::Get(QStringLiteral("folder")),
                                           tr("移动到分组"));
                const QString cur = FolderPathOf(it);
                move->addAction(tr("（根目录）"), [this, pou, cur] {
                    if (!cur.isEmpty()) emit movePouRequested(pou, QString());
                })->setEnabled(!cur.isEmpty());
                move->addSeparator();
                if (m_folderPaths.isEmpty())
                    move->addAction(tr("（还没有文件夹）"))->setEnabled(false);
                for (const QString& path : m_folderPaths) {
                    QAction* a = move->addAction(path, [this, pou, path, cur] {
                        if (path != cur) emit movePouRequested(pou, path);
                    });
                    a->setEnabled(path != cur);   // 已经在里面：置灰而不是静默无事
                }
            } else if (cat == QLatin1String(kCatFolder)) {
                const QString path = it->data(0, RoleFolder).toString();
                act("pou_new", tr("在此新建 POU…"),
                    [this, path] { emit addPouInFolderRequested(path); });
                menu.addSeparator();
                act("folder", tr("新建子文件夹…"),
                    [this, path] { emit addFolderRequested(path); });
                act("rename", tr("重命名文件夹…"),
                    [this, path] { emit renameFolderRequested(path); });
                act("tb_delete", tr("删除文件夹…"),
                    [this, path] { emit deleteFolderRequested(path); });
            } else if (cat == QLatin1String(kCatGlobals)) {
                act("globals", tr("编辑全局变量…"),
                    [this] { emit globalsRequested(); });
            } else if (cat == QLatin1String(kCatTasks) ||
                       cat == QLatin1String(kCatTask)) {
                act("taskcfg", tr("任务配置…"), [this] { emit tasksRequested(); });
            } else if (cat == QLatin1String(kCatTypes)) {
                act("types", tr("编辑数据类型…"), [this] { emit typesRequested(); });
            } else if (cat == QLatin1String(kCatConfig)) {
                act("config", tr("编辑配置（CONFIGURATION）…"),
                    [this] { emit configRequested(); });
            } else if (cat == QLatin1String(kCatLibraries) ||
                       cat == QLatin1String(kCatLibrary)) {
                act("library", tr("库管理器…"), [this] { emit libraryRequested(); });
            } else if (cat == QLatin1String(kCatRetain)) {
                act("retain", tr("掉电保持变量…"), [this] { emit retainRequested(); });
            } else if (cat == QLatin1String(kCatSymbols)) {
                act("symbol", tr("符号配置…"), [this] { emit symbolsRequested(); });
            } else if (cat == QLatin1String(kCatMotion)) {
                act("cam", tr("运动组态（轴组 / 凸轮表）…"),
                    [this] { emit motionRequested(); });
            } else if (cat == QLatin1String(kCatEcatTopo)) {
                const int slave = it->data(0, RoleSlave).toInt();
                act("ethercat", tr("网络组态（定位到该从站）…"),
                    [this, slave] { emit netTopologyRequested(slave); });
            } else if (cat == QLatin1String(kCatPorts)) {
                act("network", tr("端口与协议…"), [this] { emit netPortsRequested(); });
            } else if (cat == QLatin1String(kCatNetwork) ||
                       cat == QLatin1String(kCatEthercat)) {
                act("network", tr("网络组态（从站拓扑）…"),
                    [this] { emit netTopologyRequested(-1); });
                act("ethercat", tr("EtherCAT 组态（轴 / IO 位 / 映像）…"),
                    [this] { emit ethercatRequested(); });
                act("cam", tr("运动组态（轴组 / 凸轮表）…"),
                    [this] { emit motionRequested(); });
            } else if (cat == QLatin1String(kCatDevice)) {
                const int dev = it->data(0, RoleDevice).toInt();
                const bool active = it->data(0, RoleActive).toBool();
                act("device", tr("设备管理器"), [this] { emit deviceRequested(); });
                menu.addSeparator();
                if (!active) {
                    act("tb_open", tr("设为活动设备（下载目标）"),
                        [this, dev] { emit setActiveDeviceRequested(dev); });
                }
                act("rename", tr("重命名设备…"),
                    [this, dev] { emit renameDeviceRequested(dev); });
                act("properties", tr("设备属性…"),
                    [this, dev] { emit devicePropertiesRequested(dev); });
                act("device", tr("替换设备…"),
                    [this, dev] { emit replaceDeviceRequested(dev); });
                menu.addSeparator();
                act("pou_new", tr("插入设备…"), [this] { emit addDeviceRequested(); });
                act("device", tr("扫描设备…"), [this] { emit scanDevicesRequested(); });
                act("device", tr("设备存储库…"),
                    [this] { emit deviceRepositoryRequested(); });
                // The active device cannot be deleted here: switch to another one first.
                // The model rejects it as well; greying the entry out only keeps the menu
                // from offering an item that is guaranteed to fail.
                act("tb_delete", tr("删除设备…"),
                    [this, dev] { emit removeDeviceRequested(dev); })
                    ->setEnabled(!active);
            } else if (cat == QLatin1String(kCatApplication)) {
                const int appIndex = it->data(0, RoleApplication).toInt();
                const bool loaded = it->data(0, RoleActive).toBool();
                if (!loaded) {
                    act("tb_open", tr("设为活动应用"),
                        [this, appIndex] { emit setActiveApplicationRequested(appIndex); });
                }
                act("rename", tr("重命名应用…"),
                    [this, appIndex] { emit renameApplicationRequested(appIndex); });
                act("tb_delete", tr("删除应用…"),
                    [this, appIndex] { emit removeApplicationRequested(appIndex); })
                    ->setEnabled(!loaded);
                menu.addSeparator();
                act("pou_new", tr("添加应用…"),
                    [this] { emit addApplicationRequested(); });
            } else if (cat == QLatin1String(kCatDiag)) {
                act("msg_panel", tr("打开消息面板"),
                    [this] { emit diagnosticsRequested(); });
            } else if (cat == QLatin1String(kCatResources)) {
                act("resources", tr("查看资源使用"),
                    [this] { emit resourceUsageRequested(); });
            } else if (cat == QLatin1String(kCatHsio)) {
                act("hsio", tr("本地高速IO 配置…"),
                    [this] { emit hsioRequested(); });
            } else if (cat == QLatin1String(kCatApplication) ||
                       cat == QLatin1String(kCatPlcLogic)) {
                act("pou_new", tr("新建 POU…"), [this] { emit addPouRequested(); });
                act("folder", tr("新建文件夹…"),
                    [this] { emit addFolderRequested(QString()); });
                menu.addSeparator();
                if (cat == QLatin1String(kCatApplication)) {
                    act("globals", tr("全局变量…"),
                        [this] { emit globalsRequested(); });
                    act("retain", tr("掉电保持变量…"),
                        [this] { emit retainRequested(); });
                    act("symbol", tr("符号配置…"),
                        [this] { emit symbolsRequested(); });
                }
                act("types", tr("数据类型…"), [this] { emit typesRequested(); });
                act("taskcfg", tr("任务配置…"), [this] { emit tasksRequested(); });
                menu.addSeparator();
                act("pou_new", tr("添加应用…"),
                    [this] { emit addApplicationRequested(); });
            }
        }
        if (menu.isEmpty()) {
            // 兜底：只给工程根 / POU 空提示 / 任务空提示准确菜单，其余节点不弹
            // （原实现一律给"新建 POU…"，轴、IO 位等节点上属于误导）
            if (it == nullptr || it->parent() == nullptr) {
                act("pou_new", tr("新建 POU…"), [this] { emit addPouRequested(); });
                act("folder", tr("新建文件夹…"),
                    [this] { emit addFolderRequested(QString()); });
                menu.addSeparator();
                act("device", tr("插入设备…"), [this] { emit addDeviceRequested(); });
                act("device", tr("扫描设备…"), [this] { emit scanDevicesRequested(); });
                act("device", tr("设备存储库…"),
                    [this] { emit deviceRepositoryRequested(); });
            } else {
                const QString pcat =
                    it->parent()->data(0, RoleCategory).toString();
                if (pcat == QLatin1String(kCatApplication) ||
                    pcat == QLatin1String(kCatPlcLogic)) {
                    act("pou_new", tr("新建 POU…"),
                        [this] { emit addPouRequested(); });
                    act("folder", tr("新建文件夹…"),
                        [this] { emit addFolderRequested(QString()); });
                } else if (pcat == QLatin1String(kCatFolder)) {
                    // 文件夹里的提示行：按所在分组来（新 POU / 子文件夹）
                    const QString path = FolderPathOf(it->parent());
                    act("pou_new", tr("在此新建 POU…"),
                        [this, path] { emit addPouInFolderRequested(path); });
                    act("folder", tr("新建子文件夹…"),
                        [this, path] { emit addFolderRequested(path); });
                } else if (pcat == QLatin1String(kCatTasks) ||
                           pcat == QLatin1String(kCatTask))
                    act("taskcfg", tr("任务配置…"),
                        [this] { emit tasksRequested(); });
                else
                    return;   // 无动作的节点：不弹误导菜单
            }
        }
        menu.exec(viewport()->mapToGlobal(pos));
    });
}

QIcon ProjectExplorer::PouIcon(ladderapp::PouLanguage lang, ladderapp::PouKind kind)
{
    using ladderapp::PouKind;
    using ladderapp::PouLanguage;
    if (kind == PouKind::FunctionBlock) return AppIcons::Get(QStringLiteral("pou_fb"));
    if (kind == PouKind::Function) return AppIcons::Get(QStringLiteral("pou_fun"));
    // 接口：语言恒为 ST，但图标按"契约"单独给一枚（虚框），不跟 ST 的源码图标混
    if (kind == PouKind::Interface) return AppIcons::Get(QStringLiteral("pou_itf"));
    const char* key = "pou_ld";
    switch (lang) {
    case PouLanguage::Ld:  key = "pou_ld";  break;
    case PouLanguage::St:  key = "pou_st";  break;
    case PouLanguage::Il:  key = "pou_il";  break;
    case PouLanguage::Fbd: key = "pou_fbd"; break;
    case PouLanguage::Sfc: key = "pou_sfc"; break;
    case PouLanguage::Cfc: key = "pou_fbd"; break;  // 暂借 FBD 图标：对侧 CFC 有独立图标，P3 随编辑器一起补
    case PouLanguage::Ir: break;   // IR 级 POU 只有 FB/FUNCTION（上方已返回图标）
    }
    return AppIcons::Get(QLatin1String(key));
}

void ProjectExplorer::SetProjectName(const QString& name)
{
    m_projectName = name;
    if (topLevelItemCount() > 0)
        topLevelItem(0)->setText(
            0, name.isEmpty() ? tr("未命名工程") : name);
}

// 节点路径：根到叶的 "文本\x1f分类" 序列。重建后靠它把老节点对上新节点。
// 用 0x1f/0x1e 作分隔符：这些控制字符不会出现在界面文案里。
QString NodePath(const QTreeWidgetItem* it)
{
    QStringList parts;
    for (const QTreeWidgetItem* p = it; p != nullptr; p = p->parent())
        parts.prepend(p->text(0) + QString(QChar(0x1f)) +
                      p->data(0, RoleCategory).toString());
    return parts.join(QChar(0x1e));
}

using NodeMap = QHash<QString, QTreeWidgetItem*>;

void IndexTree(QTreeWidgetItem* it, NodeMap* out)
{
    out->insert(NodePath(it), it);
    for (int i = 0; i < it->childCount(); ++i) IndexTree(it->child(i), out);
}

void ProjectExplorer::captureState(QStringList* expanded, QString* selected) const
{
    // 只需收集"哪些节点是展开的"和"选中的是谁"，走一遍即可，不必建索引
    std::function<void(const QTreeWidgetItem*)> walk = [&](const QTreeWidgetItem* it) {
        if (it->isExpanded()) expanded->append(NodePath(it));
        if (it == currentItem() && selected->isEmpty()) *selected = NodePath(it);
        for (int i = 0; i < it->childCount(); ++i) walk(it->child(i));
    };
    for (int i = 0; i < topLevelItemCount(); ++i) walk(topLevelItem(i));
}

void ProjectExplorer::restoreState(const QStringList& expanded, const QString& selected)
{
    NodeMap idx;
    for (int i = 0; i < topLevelItemCount(); ++i) IndexTree(topLevelItem(i), &idx);
    const QSet<QString> expandedSet(expanded.begin(), expanded.end());
    // 展开态：Rebuild 里对 root/device/net/plc/app 做了强制 setExpanded(true)，
    // 用户手动折起来的要在这之后按保存的状态折回去。
    for (auto it = idx.cbegin(); it != idx.cend(); ++it) {
        if (it.value()->childCount() > 0) {
            it.value()->setExpanded(expandedSet.contains(it.key()));
        }
    }
    if (!selected.isEmpty()) {
        if (QTreeWidgetItem* it = idx.value(selected, nullptr)) setCurrentItem(it);
    }
}

void ProjectExplorer::Rebuild(const ladderapp::ProjectDoc& doc)
{
    // 重建会丢掉选中项和展开态：配置页签每 400ms 就重建一次，不保留的话用户
    // 敲全局变量时，正在展开的"库管理器/任务配置/资源使用表"会自己折起来、
    // 选中的节点也会丢掉。先存后还原。
    const bool hadItems = topLevelItemCount() > 0;
    const int savedScroll = verticalScrollBar() != nullptr ? verticalScrollBar()->value() : 0;
    QStringList expanded;
    QString selected;
    if (hadItems) captureState(&expanded, &selected);
    clear();
    auto* root = new QTreeWidgetItem(
        this, {m_projectName.isEmpty() ? tr("未命名工程") : m_projectName});
    root->setIcon(0, AppIcons::Get(QStringLiteral("project")));
    root->setExpanded(true);

    // Device nodes come from the project file (devices section): name, type, vendor and
    // version are read from the project plus the device repository. With several devices
    // only the **active** one expands its full subtree (applications, configuration,
    // resources); the others are "another controller the same program can be downloaded
    // to" and get nothing but their identity and the entry points -- drawing them a second
    // configuration would be drawing hardware that does not exist (see ProjectDoc.hpp).
    const auto devices = ladderapp::EffectiveDevices(doc.devices);
    const int activeDevice = ladderapp::EffectiveActiveDeviceIndex(doc);
    QTreeWidgetItem* device = nullptr;
    for (size_t i = 0; i < devices.size(); ++i) {
        const auto& d = devices[i];
        const ladderapp::DeviceTypeInfo* type = ladderapp::FindDeviceType(d.typeId);
        const bool active = static_cast<int>(i) == activeDevice;
        QString label = QString::fromStdString(d.name);
        if (type == nullptr)
            label += tr("（未知类型 %1）").arg(QString::fromStdString(d.typeId));
        auto* node = new QTreeWidgetItem(root, {label});
        node->setData(0, RoleCategory, QLatin1String(kCatDevice));
        node->setData(0, RoleDevice, int(i));
        node->setData(0, RoleActive, active);
        node->setIcon(0, AppIcons::Get(QStringLiteral("device")));
        if (active) {
            QFont f = node->font(0);
            f.setBold(true);
            node->setFont(0, f);
        }
        node->setExpanded(active);
        QString tip = type != nullptr
            ? tr("%1 · %2 %3\n双击打开设备管理器；右键可重命名、看属性")
                  .arg(QString::fromStdString(type->label),
                       QString::fromStdString(type->vendor),
                       QString::fromStdString(type->version))
            : tr("设备类型「%1」不在设备存储库里").arg(QString::fromStdString(d.typeId));
        if (!active)
            tip += tr("\n未激活：右键「设为活动设备」后它才是下载目标");
        node->setToolTip(0, tip);
        if (active) device = node;
    }
    // No PLC in the table: fall back to the first node so the tree does not collapse.
    if (device == nullptr) device = root->child(0);

    auto makeNode = [&](QTreeWidgetItem* parent, const QString& title,
                        const char* cat, const char* iconKey) {
        auto* it = new QTreeWidgetItem(parent, {title});
        it->setData(0, RoleCategory, QLatin1String(cat));
        it->setIcon(0, AppIcons::Get(QLatin1String(iconKey)));
        return it;
    };

    makeNode(device, tr("故障诊断"), kCatDiag, "diag");
    // 注：这里原来还有一条 makeNode(device, tr("网络组态"), kCatNetwork, "network")，
    // 紧接着下面又建了同名的可展开"网络组态"父节点 —— 设备树里会并排出现两个
    // "网络组态"。父节点那条已经带 kCatNetwork 与子项，重复的那条删掉。

    // ---- 网络组态：端口 × 已开放协议（串口 / 网口）+ EtherCAT 主站入口 ----
    // 端口数随控制器型号固定（见 NetworkConfig 默认表）；协议名按工程 network 段。
    auto* net = makeNode(device, tr("网络组态"), kCatNetwork, "network");
    net->setExpanded(true);
    makeNode(net, tr("EtherCAT（主站）"), kCatEthercat, "ethercat");

    // ---- EtherCAT 机架：链路上的从站（双击进网络组态并定位到该站）----
    // 从站清单本来就随工程保存（esiDevices），这里把它显式摆到设备树上 —— CODESYS
    // 的 Device → 网络组态 → EtherCAT 机架 → 从站 就是这个层级。
    {
        const auto& slaves = doc.ethercat.esiDevices;
        auto* rack = new QTreeWidgetItem(
            net, {slaves.empty() ? tr("EtherCAT 机架（空）")
                                 : tr("EtherCAT 机架  ·  %1 台从站").arg(slaves.size())});
        rack->setData(0, RoleCategory, QLatin1String(kCatEcatTopo));
        rack->setData(0, RoleSlave, -1);
        rack->setIcon(0, AppIcons::Get(QStringLiteral("ethercat")));
        rack->setToolTip(0, tr("双击打开网络组态（可视化拓扑）：从设备目录拖入外部节点，"
                               "站号 = 链路位置（自动分配）"));
        rack->setExpanded(true);
        for (size_t i = 0; i < slaves.size(); ++i) {
            const auto& s = slaves[i];
            const QString kind = QString::fromStdString(ladderapp::EcatKindOf(s));
            const QString text =
                tr("站 %1  ·  %2").arg(s.slave).arg(QString::fromStdString(
                    s.type.empty() ? QObject::tr("（未命名）").toStdString() : s.type));
            auto* leaf = new QTreeWidgetItem(
                rack, {text + (s.name.empty() ? QString()
                                              : tr("  ·  ") + QString::fromStdString(s.name))});
            leaf->setData(0, RoleCategory, QLatin1String(kCatEcatTopo));
            leaf->setData(0, RoleSlave, int(i));
            leaf->setIcon(0, AppIcons::Get(QStringLiteral("ec_") +
                                           (kind.isEmpty() ? QStringLiteral("other") : kind)));
            // 该从站被哪些轴 / IO 位引用（与网络组态页的徽标同一口径）
            QStringList axes;
            for (const auto& a : doc.ethercat.axes)
                if (a.slave == s.slave) axes << QString::fromStdString(a.name);
            int bits = 0;
            for (const auto& b : doc.ethercat.ioBits)
                if (b.slave == s.slave) ++bits;
            leaf->setToolTip(0, tr("%1\n类别：%2 · 厂商：%3\n轴：%4 · IO 位：%5%6")
                                    .arg(s.name.empty() ? tr("（设备名未填）")
                                                        : QString::fromStdString(s.name))
                                    .arg(QCoreApplication::translate(
                                        "Lang", ladderapp::EcatKindLabel(
                                                    kind.toStdString())))
                                    .arg(s.vendor.empty() ? tr("（未声明）")
                                                          : QString::fromStdString(s.vendor))
                                    .arg(axes.isEmpty() ? tr("无")
                                                        : axes.join(QStringLiteral(", ")))
                                    .arg(bits)
                                    .arg(s.file.empty()
                                             ? QString()
                                             : tr("\n来源：%1").arg(QDir::toNativeSeparators(
                                                   QString::fromStdString(s.file)))));
        }
    }

    auto portLeaf = [&](QTreeWidgetItem* parent, const QString& text,
                        const QString& tip) {
        auto* leaf = new QTreeWidgetItem(parent, {text});
        leaf->setToolTip(0, tip);
        leaf->setFlags(Qt::NoItemFlags);
        return leaf;
    };
    for (const auto& s : doc.network.serial) {
        auto* port = new QTreeWidgetItem(
            net, {QString::fromStdString(s.id) + tr("  ·  ") +
                  QString::fromStdString(s.type) +
                  (s.protocols.empty() ? tr("（未开放）") : QString())});
        port->setData(0, RoleCategory, QLatin1String(kCatPorts));
        port->setIcon(0, AppIcons::Get(QStringLiteral("network")));
        port->setExpanded(true);
        for (const auto& p : s.protocols) {
            // 不标"组态预留"：树上的协议名来自工程 network 段，段里的名字在装载校验
            // 就被 NetworkConfig::IsSerialProtocol 收敛成"串口三个 + 网口五个"，八个
            // 在 runtime/NetworkDriver.cpp 两个循环里都有驱动。旧的硬白名单只认
            // modbus_*，把已通的 free/melsec_master/enip_* 全误标成了预留。
            portLeaf(port, QString::fromStdString(p),
                     QString::fromLatin1("%1 %2：%3，%4%5%6")
                         .arg(QString::fromStdString(s.id))
                         .arg(QString::fromStdString(s.type))
                         .arg(s.baud)
                         .arg(s.dataBits).arg(QChar('N')).arg(s.stopBits));
        }
        if (s.protocols.empty())
            portLeaf(port, tr("（无协议，双击网络组态开放）"), QString());
    }
    for (const auto& e : doc.network.ethernet) {
        auto* port = new QTreeWidgetItem(
            net, {QString::fromStdString(e.id) + tr("  ·  网口") +
                  (e.protocols.empty() ? tr("（未开放）") : QString())});
        port->setData(0, RoleCategory, QLatin1String(kCatPorts));
        port->setIcon(0, AppIcons::Get(QStringLiteral("network")));
        port->setExpanded(true);
        for (const auto& p : e.protocols) {
            portLeaf(port, QString::fromStdString(p),
                     QObject::tr("%1：%2:%3，单元号 %4")
                         .arg(QString::fromStdString(e.id))
                         .arg(QString::fromStdString(e.ip))
                         .arg(e.tcpPort)
                         .arg(e.unitId));
        }
        if (e.protocols.empty())
            portLeaf(port, tr("（无协议，双击网络组态开放）"), QString());
    }

    // ---- PLC 逻辑 → Application ----
    auto* plc = new QTreeWidgetItem(device, {tr("PLC 逻辑")});
    plc->setData(0, RoleCategory, QLatin1String(kCatPlcLogic));
    plc->setIcon(0, AppIcons::Get(QStringLiteral("plclogic")));
    plc->setExpanded(true);
    // Applications: list them all, but only the active one expands its content (an
    // unloaded application is a program snapshot inside the project file and is swapped in
    // when you switch to it -- see ApplicationInstance in ProjectDoc.hpp).
    const auto apps = ladderapp::EffectiveApplications(doc.applications);
    const int activeApp = ladderapp::EffectiveActiveApplicationIndex(doc);
    QTreeWidgetItem* app = nullptr;
    for (size_t ai = 0; ai < apps.size(); ++ai) {
        const bool loaded = static_cast<int>(ai) == activeApp;
        auto* node = new QTreeWidgetItem(
            plc, {QString::fromStdString(apps[ai].name) +
                  (loaded ? QString() : tr("  ·  未装载"))});
        node->setData(0, RoleCategory, QLatin1String(kCatApplication));
        node->setData(0, RoleApplication, int(ai));
        node->setData(0, RoleActive, loaded);
        node->setIcon(0, AppIcons::Get(QStringLiteral("application")));
        node->setExpanded(loaded);
        node->setToolTip(
            0, loaded
                   ? tr("当前装载的应用：编译、下载、运行都是它")
                   : tr("未装载：右键「设为活动应用」后换入它的程序（会重新编译）"));
        // 拖到 Application（或它上面的空白）上 = 移回根目录
        node->setFlags(node->flags() | Qt::ItemIsDropEnabled);
        if (loaded) {
            QFont f = node->font(0);
            f.setBold(true);
            node->setFont(0, f);
            app = node;
        }
    }
    if (app == nullptr) {   // 手改过的文件可能没有应用：树不能塌，给一个占位节点
        app = new QTreeWidgetItem(plc, {tr("Application")});
        app->setData(0, RoleCategory, QLatin1String(kCatApplication));
        app->setIcon(0, AppIcons::Get(QStringLiteral("application")));
        app->setExpanded(true);
        app->setFlags(app->flags() | Qt::ItemIsDropEnabled);
    }

    makeNode(app, tr("全局变量 (%1)").arg(doc.globals.size()), kCatGlobals, "globals");
    // 掉电保持变量：RETAIN（掉电保持区）+ PERSISTENT（独立保持文件）的总览/编辑入口。
    // 数据本来就有（声明表里的"保持"勾选 + PERSISTENT 的落盘语义），缺的是"一眼看全"
    // 的地方 —— 逐个 POU 翻声明表看不出总占用，也判断不出装不装得下。
    int retainN = 0;
    for (const auto& g : doc.globals)
        if (g.retain || g.persistent) ++retainN;
    for (const auto& p : doc.pous)
        for (const auto& v : p.vars)
            if (v.retain || v.persistent) ++retainN;
    auto* retainNode = makeNode(app, tr("掉电保持变量 (%1)").arg(retainN), kCatRetain,
                                "retain");
    retainNode->setToolTip(
        0, tr("RETAIN / PERSISTENT 变量总览与编辑（含设备侧\"清除保持数据\"入口）"));
    makeNode(app, tr("数据类型"), kCatTypes, "types");
    // CONFIGURATION 源：装载期按它实例化 PROGRAM / 并配置级全局 / 派生任务调度表
    makeNode(app, doc.configText.empty() ? tr("配置（CONFIGURATION）")
                                        : tr("配置（CONFIGURATION）· 已填写"),
             kCatConfig, "types");
    // 符号配置：对外导出符号清单（口径 = 运行期 VisibleVarDecls）
    auto* symNode = makeNode(app, tr("符号配置"), kCatSymbols, "symbol");
    symNode->setToolTip(0, tr("对外导出符号清单（OPC UA 的 Vars 节点 / LA1 GetMap 地址表）"));
    // The product-face trio: definitions in the project, live state on the device
    // (device manager "Alarms" page)
    const int alarmN = static_cast<int>(doc.alarms.AlarmCount());
    auto* alarmNode = makeNode(
        app, alarmN > 0 ? tr("报警配置 (%1)").arg(alarmN) : tr("报警配置"), kCatAlarms,
        "alarm");
    alarmNode->setToolTip(
        0, tr("报警定义随工程保存、随下载进入设备；谁现在报着、谁没确认去设备管理器「报警」页看"));
    // 共享文本列表对象（对侧 Application 下的 TextList 节点）：多个组引用同一份时，
    // 在这里打开改一次，引用它的组都跟着变。内嵌表仍从报警配置页的「文本列表…」进。
    for (const auto& tl : doc.alarms.textLists) {
        const QString title =
            tr("%1 (%2 行)").arg(QString::fromStdString(tl.name)).arg(tl.list.rows.size());
        const QByteArray cat = QByteArray("alarmtext:") + QByteArray::fromStdString(tl.name);
        auto* node = makeNode(alarmNode, title, cat.constData(), "alarm");
        node->setToolTip(0, tr("共享文本列表：组按名字引用它（改一次，引用它的组都跟着变）"));
    }
    int recipeN = 0;
    for (const auto& g : doc.recipes.groups)
        recipeN += static_cast<int>(g.recipes.size());
    auto* recipeNode = makeNode(
        app, recipeN > 0 ? tr("配方 (%1)").arg(recipeN) : tr("配方"), kCatRecipes,
        "recipe");
    recipeNode->setToolTip(
        0, tr("配方组 = 共享参数表 + 组内配方值集；可读取设备当前值、也可把一条配方写入设备"));
    const int pageN = static_cast<int>(doc.visualizations.pages.size());
    auto* visuNode = makeNode(
        app, pageN > 0 ? tr("可视化 (%1)").arg(pageN) : tr("可视化"), kCatVisu, "visu");
    visuNode->setToolTip(
        0, tr("画面 + 元素 + 变量绑定；连上设备后按 500ms 轮询做在线预览（不提供 WebVisu）"));
    // Trace 是 Application 下的对象（与对侧同名）：一个应用可以有多个**具名**对象，
    // 每个对象一个子节点。采样变量/采样率（可绑任务）/触发/容量随工程保存，
    // 采样点、armed 状态留在设备上。
    const int traceN = static_cast<int>(doc.traces.size());
    auto* traceNode = makeNode(
        app, traceN > 0 ? tr("Trace (%1)").arg(traceN) : tr("Trace"), kCatTrace, "trace");
    traceNode->setToolTip(
        0, tr("采样对象：变量 / 采样率（可绑定任务）/ 触发 / 容量随工程保存；开始记录、"
              "曲线与 CSV 在设备管理器「Trace」页"));
    for (const auto& t : doc.traces) {
        const QString name = QString::fromStdString(t.name);
        const int varN = static_cast<int>(t.vars.size());
        auto* tn = makeNode(traceNode,
                            varN > 0 ? QStringLiteral("%1 (%2)").arg(name).arg(varN) : name,
                            kCatTrace, "trace");
        QString tip = tr("采样变量 %1 个").arg(varN);
        if (!t.task.empty()) tip += tr(" · 任务 %1").arg(QString::fromStdString(t.task));
        if (!t.triggerExpr.empty())
            tip += tr(" · 表达式触发");
        else if (t.triggerEdge != "none")
            tip += tr(" · %1 触发").arg(QString::fromStdString(t.triggerEdge));
        tn->setToolTip(0, tip);
    }

    // ---- 库管理器：每个库一个子节点，POU 叶可双击直接打开（同工程 POU）----
    auto* libs = makeNode(
        app, doc.libraries.empty() ? tr("库管理器")
                                   : tr("库管理器 (%1)").arg(doc.libraries.size()),
        kCatLibraries, "library");
    for (const auto& l : doc.libraries) {
        auto* ln = makeNode(
            libs, QString::fromStdString(l.name) +
                      (l.version.empty() ? QString() : tr("  ·  %1").arg(
                                                              QString::fromStdString(l.version))),
            kCatLibrary, "library");
        ln->setToolTip(0, QString::fromLatin1("%1  ·  %2")
                              .arg(QString::fromStdString(l.vendor))
                              .arg(QString::fromStdString(l.file)));
        if (l.pous.empty() && l.types.empty()) {
            auto* hint = new QTreeWidgetItem(ln, {tr("（空库）")});
            hint->setFlags(Qt::NoItemFlags);
        }
        for (const auto& p : l.pous) {
            const ladderapp::PouDoc* pd = doc.FindPou(p);
            if (pd == nullptr) continue;   // 台账里的 POU 已被手工删除
            auto* leaf = new QTreeWidgetItem(
                ln, {QString::fromStdString(pd->name) + QStringLiteral("  (") +
                     PouKindSuffix(pd->kind) + QStringLiteral(")")});
            leaf->setData(0, RolePou, QString::fromStdString(pd->name));
            leaf->setIcon(0, PouIcon(pd->language, pd->kind));
            leaf->setToolTip(0, QStringLiteral("%1  ·  %2")
                                      .arg(QString::fromLatin1(PouKindName(pd->kind)))
                                      .arg(QString::fromLatin1(PouLangName(pd->language)).toUpper()));
        }
        for (const auto& t : l.types) {
            auto* leaf = new QTreeWidgetItem(
                ln, {QString::fromStdString(t) + tr("  (TYPE)")});
            leaf->setIcon(0, AppIcons::Get(QStringLiteral("types")));
        }
    }
    if (doc.libraries.empty()) {
        auto* hint = new QTreeWidgetItem(libs, {tr("（双击打开库管理器）")});
        hint->setFlags(Qt::NoItemFlags);
    }

    // ---- 分组文件夹 + POU 叶 ----
    // 文件夹是纯组织层：POU 名仍全局唯一、引用不带前缀（同 CODESYS）。节点顺序固定
    // "先文件夹、后 POU"；台账顺序就是用户建立的顺序，不排序 —— 排一次序会让用户
    // 刚建的分组跑到别处去。父节点先建：AllFolderPaths 保证父路径排在子路径之前。
    m_folderItems.clear();
    m_folderPaths.clear();
    for (const std::string& path : ladderapp::AllFolderPaths(doc)) {
        const std::vector<std::string> parts = ladderapp::SplitGroupPath(path);
        if (parts.empty()) continue;
        const std::string parentPath = ladderapp::JoinGroupPath(
            std::vector<std::string>(parts.begin(), parts.end() - 1));
        QTreeWidgetItem* parent = app;
        if (!parentPath.empty()) {
            const auto pit = m_folderItems.find(QString::fromStdString(parentPath));
            if (pit != m_folderItems.end()) parent = *pit;
        }
        auto* node = new QTreeWidgetItem(parent, {QString::fromStdString(parts.back())});
        node->setData(0, RoleCategory, QLatin1String(kCatFolder));
        node->setData(0, RoleFolder, QString::fromStdString(path));
        node->setIcon(0, AppIcons::Get(QStringLiteral("folder")));
        node->setToolTip(0, tr("分组 %1 · POU 名仍全局唯一，调用不带前缀")
                                .arg(QString::fromStdString(path)));
        // 可拖出（整个文件夹换位置）也可拖入（收 POU / 子文件夹）
        node->setFlags(node->flags() | Qt::ItemIsDropEnabled | Qt::ItemIsDragEnabled);
        m_folderItems.insert(QString::fromStdString(path), node);
        m_folderPaths << QString::fromStdString(path);
    }
    for (const auto& p : doc.pous) {
        QTreeWidgetItem* parent = app;
        if (!p.group.empty()) {
            const auto pit = m_folderItems.find(QString::fromStdString(p.group));
            if (pit != m_folderItems.end()) parent = *pit;
        }
        auto* it = new QTreeWidgetItem(
            parent, {QString::fromStdString(p.name) + QStringLiteral("  (") +
                    PouKindSuffix(p.kind) + QStringLiteral(")")});
        it->setIcon(0, PouIcon(p.language, p.kind));
        it->setData(0, RolePou, QString::fromStdString(p.name));
        it->setData(0, RolePouKind, int(p.kind));
        it->setToolTip(0, QStringLiteral("%1 · %2")
                              .arg(QString::fromLatin1(PouKindName(p.kind)))
                              .arg(QString::fromLatin1(PouLangName(p.language)).toUpper()));
        it->setFlags(it->flags() | Qt::ItemIsDragEnabled | Qt::ItemIsDropEnabled);

        // ---- POU 子对象（动作/方法/属性/转移）：仅 PRG/FB 可拥有 ----
        // 成员名宿主内唯一（对话框校验），显示纯成员名（CODESYS 风格）；
        // 属性只有一个节点，打开后页内分 Get/Set 两个子页（Task 6）。
        // INTERFACE 不在此列：它的方法是源码体里的声明（SynthesizeMemberPous 也跳过
        // 接口宿主），有成员数据反而是坏文件。
        if (p.kind != ladderapp::PouKind::Function &&
            p.kind != ladderapp::PouKind::Interface) {
            for (const auto& m : p.members) {
                auto* mn = new QTreeWidgetItem(
                    it, {QString::fromStdString(m.name)});
                mn->setData(0, RoleMemberOwner, QString::fromStdString(p.name));
                mn->setData(0, RoleMember, QString::fromStdString(m.name));
                mn->setIcon(0, AppIcons::Get(
                                 QLatin1String(MemberIconKey(m.kind))));
                QString kindLabel;
                switch (m.kind) {
                case ladderapp::PouMemberKind::Action:
                    kindLabel = tr("动作"); break;
                case ladderapp::PouMemberKind::Method:
                    kindLabel = tr("方法"); break;
                case ladderapp::PouMemberKind::Property:
                    kindLabel = tr("属性"); break;
                case ladderapp::PouMemberKind::Transition:
                    kindLabel = tr("转移"); break;
                }
                QString tip = kindLabel + QStringLiteral(" · ") +
                              QString::fromLatin1(
                                  PouLangName(m.language)).toUpper();
                if (m.kind == ladderapp::PouMemberKind::Method) {
                    if (!m.returnType.empty())
                        tip += QStringLiteral(" · : ") +
                               QString::fromStdString(m.returnType);
                    if (m.isAbstract || m.isFinal || m.isOverride) {
                        QStringList flags;
                        if (m.isAbstract) flags << QStringLiteral("ABSTRACT");
                        if (m.isFinal) flags << QStringLiteral("FINAL");
                        if (m.isOverride) flags << QStringLiteral("OVERRIDE");
                        tip += QStringLiteral(" · ") + flags.join(QLatin1Char('/'));
                    }
                } else if (m.kind == ladderapp::PouMemberKind::Property) {
                    tip = kindLabel + QStringLiteral(" · ") +
                          QString::fromStdString(m.propType) +
                          QStringLiteral(" · ") +
                          (m.getter.present ? QStringLiteral("Get") : QString()) +
                          ((m.getter.present && m.setter.present)
                               ? QStringLiteral("/")
                               : QString()) +
                          (m.setter.present ? QStringLiteral("Set") : QString());
                }
                mn->setToolTip(0, tip);
            }
        }
    }
    if (doc.pous.empty() && m_folderPaths.isEmpty()) {
        auto* hint = new QTreeWidgetItem(app, {tr("（右键新建 POU / 文件夹）")});
        hint->setFlags(Qt::NoItemFlags);
    }

    auto* tasksRoot = new QTreeWidgetItem(app, {tr("任务配置")});
    tasksRoot->setData(0, RoleCategory, QLatin1String(kCatTasks));
    tasksRoot->setIcon(0, AppIcons::Get(QStringLiteral("taskcfg")));
    for (const auto& t : doc.tasks) {
        auto* tn = new QTreeWidgetItem(
            tasksRoot, {QString::fromStdString(t.name) +
                        (t.intervalUs > 0
                             ? tr("  ·  %1 μs · 优先级 %2").arg(t.intervalUs).arg(t.priority)
                             : tr("  ·  跟随周期 · 优先级 %1").arg(t.priority))});
        tn->setData(0, RoleCategory, QLatin1String(kCatTask));
        tn->setIcon(0, AppIcons::Get(QStringLiteral("task")));
        for (const auto& pou : t.pous) {
            const ladderapp::PouDoc* pd = doc.FindPou(pou);
            auto* leaf = new QTreeWidgetItem(tn, {QString::fromStdString(pou) +
                                                  QStringLiteral("  (PRG)")});
            leaf->setData(0, RolePou, QString::fromStdString(pou));
            if (pd != nullptr) leaf->setIcon(0, PouIcon(pd->language, pd->kind));
        }
        if (t.pous.empty()) {
            auto* hint = new QTreeWidgetItem(tn, {tr("（未排入程序）")});
            hint->setFlags(Qt::NoItemFlags);
        }
    }
    if (doc.tasks.empty()) {
        auto* hint = new QTreeWidgetItem(tasksRoot, {tr("（默认单任务 · 双击配置）")});
        hint->setFlags(Qt::NoItemFlags);
    }

    makeNode(device, tr("资源使用表"), kCatResources, "resources");
    // 本地高速IO：CPU 本体端子与高速通道组态（随工程 localHsio 段保存）
    makeNode(device, tr("本地高速IO"), kCatHsio, "hsio");

    // ---- EtherCAT（轴 + IO 位）----
    auto* ec = new QTreeWidgetItem(device, {tr("EtherCAT  ·  周期 %1 μs")
                                                .arg(doc.ethercat.cycleUs)});
    ec->setData(0, RoleCategory, QLatin1String(kCatEthercat));
    ec->setIcon(0, AppIcons::Get(QStringLiteral("ethercat")));
    // EtherCAT 子节点（轴/IO 位/映像）统一带 kCatEthercat：双击/右键都进网络组态，
    // 不留"点了没反应"的叶节点
    for (const auto& ax : doc.ethercat.axes) {
        auto* leaf = new QTreeWidgetItem(ec, {QString::fromStdString(ax.name) +
                                       tr("  ·  从站 %1  ·  模式 %2").arg(ax.slave).arg(ax.mode)});
        leaf->setIcon(0, AppIcons::Get(QStringLiteral("axis")));
        leaf->setData(0, RoleCategory, QLatin1String(kCatEthercat));
    }
    int nIn = 0, nOut = 0;
    for (const auto& io : doc.ethercat.ioBits) (io.input ? nIn++ : nOut++);
    auto* io = new QTreeWidgetItem(
        ec, {tr("IO 位  ·  输入 %1 / 输出 %2").arg(nIn).arg(nOut)});
    io->setIcon(0, AppIcons::Get(QStringLiteral("io")));
    io->setData(0, RoleCategory, QLatin1String(kCatEthercat));
    for (const auto& b : doc.ethercat.ioBits) {
        auto* leaf = new QTreeWidgetItem(io, {QString::fromStdString(b.name) +
                                       (b.input ? tr("  ·  输入") : tr("  ·  输出")) +
                                       tr("  ·  从站 %1").arg(b.slave)});
        leaf->setIcon(0, AppIcons::Get(QLatin1String(b.input ? "io_in" : "io_out")));
        leaf->setData(0, RoleCategory, QLatin1String(kCatEthercat));
    }
    if (doc.ethercat.axes.empty() && doc.ethercat.ioBits.empty()) {
        auto* hint = new QTreeWidgetItem(ec, {tr("（双击打开网络组态）")});
        hint->setFlags(Qt::ItemIsEnabled);   // 可命中：双击同样进组态
        hint->setData(0, RoleCategory, QLatin1String(kCatEthercat));
    }
    // 轴组 / 凸轮表：ethercat 段里被运动层真消费的两块（motion 按 groups 建组、
    // camTables 做主轴插补），原来树上没有入口、只能在工程文件里手写。
    auto groupLeaf = [&](QTreeWidgetItem* parent, const QString& text,
                         const QString& tip) {
        auto* leaf = new QTreeWidgetItem(parent, {text});
        leaf->setIcon(0, AppIcons::Get(QStringLiteral("axisgroup")));
        leaf->setData(0, RoleCategory, QLatin1String(kCatMotion));
        if (!tip.isEmpty()) leaf->setToolTip(0, tip);
        return leaf;
    };
    auto* groupsNode =
        groupLeaf(ec, tr("轴组  ·  %1").arg(doc.ethercat.groups.size()), QString());
    groupsNode->setToolTip(0, tr("MC_* 运动功能块的组句柄；双击打开运动组态"));
    for (const auto& g : doc.ethercat.groups) {
        QStringList members;
        for (int id : g.axes) {
            if (id >= 0 && id < int(doc.ethercat.axes.size()))
                members << QString::fromStdString(doc.ethercat.axes[size_t(id)].name);
            else
                members << QString::number(id);   // 轴已删：原样显示，组态页会报越界
        }
        groupLeaf(groupsNode, QString::fromStdString(g.name) + tr("  ·  ") +
                                  (members.isEmpty() ? tr("（无成员）")
                                                     : members.join(QStringLiteral(", "))),
                  tr("成员轴按轴号映射到轴表（0 基）"));
    }
    if (doc.ethercat.groups.empty()) {
        auto* hint = new QTreeWidgetItem(groupsNode, {tr("（双击添加轴组）")});
        hint->setFlags(Qt::ItemIsEnabled);
        hint->setData(0, RoleCategory, QLatin1String(kCatMotion));
    }
    auto* camsNode = groupLeaf(
        ec, tr("凸轮表  ·  %1").arg(doc.ethercat.camTables.size()), QString());
    camsNode->setIcon(0, AppIcons::Get(QStringLiteral("cam")));
    camsNode->setToolTip(0, tr("MC_CamTableSelect / MC_CamIn 的表来源；双击打开运动组态"));
    for (const auto& t : doc.ethercat.camTables) {
        auto* leaf = groupLeaf(
            camsNode,
            QString::fromStdString(t.name) + tr("  ·  %1 点").arg(t.points.size()) +
                (t.periodic ? tr("  ·  周期") : QString()),
            tr("主轴位置必须严格单调递增（装载期校验）"));
        leaf->setIcon(0, AppIcons::Get(QStringLiteral("cam")));
    }
    if (doc.ethercat.camTables.empty()) {
        auto* hint = new QTreeWidgetItem(camsNode, {tr("（双击添加凸轮表）")});
        hint->setFlags(Qt::ItemIsEnabled);
        hint->setData(0, RoleCategory, QLatin1String(kCatMotion));
    }
    // 过程映像的对面（工程 io 段）：ladderRuntime 装载时用的就是这一段。配置只在
    // 对话框里看得见、树上看不见，是"改了却没生效"这类排查的头一号来源。
    auto* imgIo = new QTreeWidgetItem(
        ec, {tr("映像 I/O  ·  %1  ·  输入 %2 / 输出 %3 字节  ·  通道表 %4")
                 .arg(QString::fromStdString(doc.io.mode))
                 .arg(doc.io.inputBytes)
                 .arg(doc.io.outputBytes)
                 .arg(doc.io.map.empty() ? tr("直线 1:1")
                                         : QString::number(doc.io.map.size()))});
    imgIo->setIcon(0, AppIcons::Get(QStringLiteral("io")));
    imgIo->setData(0, RoleCategory, QLatin1String(kCatEthercat));

    // 树重建完毕，把重建前的展开态、选中项与滚动位置放回去（见 Rebuild 开头的说明）
    if (hadItems) {
        restoreState(expanded, selected);
        if (QScrollBar* sb = verticalScrollBar()) {
            sb->setValue(qBound(sb->minimum(), savedScroll, sb->maximum()));
        }
    }
}

QString ProjectExplorer::SelectedPou() const
{
    QTreeWidgetItem* it = currentItem();
    if (it == nullptr) return {};
    return it->data(0, RolePou).toString();
}

// 只有"当前项本身就是文件夹"才算选中了文件夹：POU 叶的父链上也有文件夹，
// 若沿父链回退，拖 POU 时会被当成拖文件夹。
QString ProjectExplorer::SelectedFolder() const
{
    const QTreeWidgetItem* it = currentItem();
    if (it == nullptr) return {};
    if (it->data(0, RoleCategory).toString() != QLatin1String(kCatFolder)) return {};
    return it->data(0, RoleFolder).toString();
}

void ProjectExplorer::RevealFolder(const QString& path)
{
    const auto it = m_folderItems.find(path);
    if (it == m_folderItems.end()) return;
    for (QTreeWidgetItem* p = *it; p != nullptr; p = p->parent())
        p->setExpanded(true);
    setCurrentItem(*it);
    scrollToItem(*it);
}

void ProjectExplorer::RevealPou(const QString& name)
{
    // 名字可能重复出现在库节点下：只认 RolePou 且带该名字的最先命中项（工程树
    // 顺序在前，库叶在后）
    std::function<QTreeWidgetItem*(QTreeWidgetItem*)> find =
        [&](QTreeWidgetItem* node) -> QTreeWidgetItem* {
        for (int i = 0; i < node->childCount(); ++i) {
            QTreeWidgetItem* c = node->child(i);
            if (c->data(0, RolePou).toString() == name) return c;
            if (auto* r = find(c)) return r;
        }
        return nullptr;
    };
    QTreeWidgetItem* hit = nullptr;
    for (int i = 0; i < topLevelItemCount() && hit == nullptr; ++i)
        hit = find(topLevelItem(i));
    if (hit == nullptr) return;
    for (QTreeWidgetItem* p = hit->parent(); p != nullptr; p = p->parent())
        p->setExpanded(true);   // 含所在的文件夹：移动完要能看见它落在哪
    setCurrentItem(hit);
    scrollToItem(hit);
}

void ProjectExplorer::dropEvent(QDropEvent* event)
{
    // 只接自己树里的拖拽：工具箱/其它面板拖过来的东西没有 POU 语义
    if (event->source() != this) {
        event->ignore();
        return;
    }
    const QTreeWidgetItem* hit = itemAt(event->position().toPoint());
    const QString target = hit == nullptr ? QString() : FolderPathOf(hit);
    const QString pou = SelectedPou();
    const QString folder = SelectedFolder();
    if (pou.isEmpty() && folder.isEmpty()) {
        event->ignore();
        return;
    }
    if (!folder.isEmpty()) {
        // 文件夹不能拖进自己或自己的子孙：路径会自指，渲染时成环
        if (target == folder || target.startsWith(folder + QLatin1Char('/'))) {
            event->ignore();
            return;
        }
        emit moveFolderRequested(folder, target);
    } else {
        emit movePouRequested(pou, target);
    }
    // 视图不搬项：层级只认工程文档，改完由 Rebuild 重画（否则下一次重建就把
    // 视图里的搬动抹掉，看起来像"移动没生效"）
    event->acceptProposedAction();
}
