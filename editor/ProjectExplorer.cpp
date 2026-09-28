#include "ProjectExplorer.h"

#include <QMenu>

#include "AppIcons.h"

namespace {

enum ItemRole {
    RolePou = Qt::UserRole,        // POU 叶：POU 名
    RoleCategory = Qt::UserRole + 1,  // 类目/节点：字符串标识
};

// 节点标识（对应信号/动作）
const char* kCatDiag = "diag";
const char* kCatNetwork = "network";
const char* kCatPlcLogic = "plclogic";
const char* kCatApplication = "application";
const char* kCatGlobals = "globals";
const char* kCatTypes = "types";
const char* kCatLibraries = "libraries";
const char* kCatLibrary = "library";
const char* kCatTasks = "tasks";
const char* kCatTask = "task";
const char* kCatResources = "resources";
const char* kCatEthercat = "ethercat";
const char* kCatDevice = "device";

// POU 叶显示名：Main (PRG) / Motor (FB) / Calc (FUN)，InoProShop 风格
QString PouKindSuffix(ladderapp::PouKind kind)
{
    using ladderapp::PouKind;
    switch (kind) {
    case PouKind::Program: return QStringLiteral("PRG");
    case PouKind::FunctionBlock: return QStringLiteral("FB");
    case PouKind::Function: return QStringLiteral("FUN");
    }
    return QStringLiteral("PRG");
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

    connect(this, &QTreeWidget::itemDoubleClicked, this, [this](QTreeWidgetItem* it, int) {
        if (it == nullptr) return;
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
            emit networkRequested();   // 网络组态节点 → 端口矩阵对话框
        else if (cat == QLatin1String(kCatGlobals))
            emit globalsRequested();
        else if (cat == QLatin1String(kCatTypes))
            emit typesRequested();
        else if (cat == QLatin1String(kCatLibraries) ||
                 cat == QLatin1String(kCatLibrary))
            emit libraryRequested();
        else if (cat == QLatin1String(kCatTasks) || cat == QLatin1String(kCatTask))
            emit tasksRequested();
        else if (cat == QLatin1String(kCatResources))
            emit resourceUsageRequested();
        else if (it->childCount() > 0)
            it->setExpanded(!it->isExpanded());   // PLC 逻辑 / Application：双击展开/折叠
    });
    connect(this, &QWidget::customContextMenuRequested, this, [this](const QPoint& pos) {
        QTreeWidgetItem* it = itemAt(pos);
        QMenu menu(this);
        if (it != nullptr) {
            const QString pou = it->data(0, RolePou).toString();
            const QString cat = it->data(0, RoleCategory).toString();
            if (!pou.isEmpty()) {
                menu.addAction(tr("打开"), this, [this, pou] { emit pouActivated(pou); });
                menu.addAction(tr("重命名…"), this,
                               [this, pou] { emit renamePouRequested(pou); });
                menu.addAction(tr("删除"), this,
                               [this, pou] { emit deletePouRequested(pou); });
            } else if (cat == QLatin1String(kCatGlobals)) {
                menu.addAction(tr("编辑全局变量…"), this,
                               [this] { emit globalsRequested(); });
            } else if (cat == QLatin1String(kCatTasks) ||
                       cat == QLatin1String(kCatTask)) {
                menu.addAction(tr("任务配置…"), this,
                               [this] { emit tasksRequested(); });
            } else if (cat == QLatin1String(kCatTypes)) {
                menu.addAction(tr("编辑数据类型…"), this,
                               [this] { emit typesRequested(); });
            } else if (cat == QLatin1String(kCatLibraries) ||
                       cat == QLatin1String(kCatLibrary)) {
                menu.addAction(tr("库管理器…"), this,
                               [this] { emit libraryRequested(); });
            } else if (cat == QLatin1String(kCatNetwork) ||
                       cat == QLatin1String(kCatEthercat)) {
                menu.addAction(tr("网络组态…"), this,
                               [this] { emit networkRequested(); });
                menu.addAction(tr("EtherCAT 组态…"), this,
                               [this] { emit ethercatRequested(); });
            } else if (cat == QLatin1String(kCatDevice)) {
                menu.addAction(tr("设备管理器"), this,
                               [this] { emit deviceRequested(); });
            } else if (cat == QLatin1String(kCatDiag)) {
                menu.addAction(tr("打开消息面板"), this,
                               [this] { emit diagnosticsRequested(); });
            } else if (cat == QLatin1String(kCatResources)) {
                menu.addAction(tr("查看资源使用"), this,
                               [this] { emit resourceUsageRequested(); });
            } else if (cat == QLatin1String(kCatApplication) ||
                       cat == QLatin1String(kCatPlcLogic)) {
                menu.addAction(tr("新建 POU…"), this, [this] { emit addPouRequested(); });
                menu.addSeparator();
                if (cat == QLatin1String(kCatApplication))
                    menu.addAction(tr("全局变量…"), this,
                                   [this] { emit globalsRequested(); });
                menu.addAction(tr("数据类型…"), this,
                               [this] { emit typesRequested(); });
                menu.addAction(tr("任务配置…"), this,
                               [this] { emit tasksRequested(); });
            }
        }
        if (menu.isEmpty()) {
            // 兜底：只给工程根 / POU 空提示 / 任务空提示准确菜单，其余节点不弹
            // （原实现一律给"新建 POU…"，轴、IO 位等节点上属于误导）
            if (it == nullptr || it->parent() == nullptr) {
                menu.addAction(tr("新建 POU…"), this, [this] { emit addPouRequested(); });
            } else {
                const QString pcat =
                    it->parent()->data(0, RoleCategory).toString();
                if (pcat == QLatin1String(kCatApplication) ||
                    pcat == QLatin1String(kCatPlcLogic))
                    menu.addAction(tr("新建 POU…"), this,
                                   [this] { emit addPouRequested(); });
                else if (pcat == QLatin1String(kCatTasks) ||
                         pcat == QLatin1String(kCatTask))
                    menu.addAction(tr("任务配置…"), this,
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
    const char* key = "pou_ld";
    switch (lang) {
    case PouLanguage::Ld:  key = "pou_ld";  break;
    case PouLanguage::St:  key = "pou_st";  break;
    case PouLanguage::Il:  key = "pou_il";  break;
    case PouLanguage::Fbd: key = "pou_fbd"; break;
    case PouLanguage::Sfc: key = "pou_sfc"; break;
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

void ProjectExplorer::Rebuild(const ladderapp::ProjectDoc& doc)
{
    clear();
    auto* root = new QTreeWidgetItem(
        this, {m_projectName.isEmpty() ? tr("未命名工程") : m_projectName});
    root->setIcon(0, AppIcons::Get(QStringLiteral("project")));
    root->setExpanded(true);

    auto* device = new QTreeWidgetItem(root, {tr("Device (LadderApp)")});
    device->setData(0, RoleCategory, QLatin1String(kCatDevice));
    device->setIcon(0, AppIcons::Get(QStringLiteral("device")));
    device->setExpanded(true);

    auto makeNode = [&](QTreeWidgetItem* parent, const QString& title,
                        const char* cat, const char* iconKey) {
        auto* it = new QTreeWidgetItem(parent, {title});
        it->setData(0, RoleCategory, QLatin1String(cat));
        it->setIcon(0, AppIcons::Get(QLatin1String(iconKey)));
        return it;
    };

    makeNode(device, tr("故障诊断"), kCatDiag, "diag");
    makeNode(device, tr("网络组态"), kCatNetwork, "network");

    // ---- 网络组态：端口 × 已开放协议（串口 / 网口）+ EtherCAT 主站入口 ----
    // 端口数随控制器型号固定（见 NetworkConfig 默认表）；协议名按工程 network 段。
    auto* net = makeNode(device, tr("网络组态"), kCatNetwork, "network");
    net->setExpanded(true);
    makeNode(net, tr("EtherCAT（主站）"), kCatEthercat, "ethercat");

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
        port->setData(0, RoleCategory, QLatin1String(kCatNetwork));
        port->setIcon(0, AppIcons::Get(QStringLiteral("network")));
        port->setExpanded(true);
        for (const auto& p : s.protocols) {
            // 组态预留：协议栈不在本版本里，树上也如实标出来（别显示成已启用）
            const bool implemented = (p == "modbus_master" || p == "modbus_slave");
            portLeaf(port, QString::fromStdString(p) +
                               (implemented ? QString() : tr("  ·  组态预留")),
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
        port->setData(0, RoleCategory, QLatin1String(kCatNetwork));
        port->setIcon(0, AppIcons::Get(QStringLiteral("network")));
        port->setExpanded(true);
        for (const auto& p : e.protocols) {
            const bool implemented = (p == "modbus_tcp_master" ||
                                      p == "modbus_tcp_slave");
            portLeaf(port, QString::fromStdString(p) +
                               (implemented ? QString() : tr("  ·  组态预留")),
                     QString::fromLatin1("%1：%2:%3，单元号 %4")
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
    auto* app = new QTreeWidgetItem(plc, {tr("Application")});
    app->setData(0, RoleCategory, QLatin1String(kCatApplication));
    app->setIcon(0, AppIcons::Get(QStringLiteral("application")));
    app->setExpanded(true);

    makeNode(app, tr("全局变量 (%1)").arg(doc.globals.size()), kCatGlobals, "globals");
    makeNode(app, tr("数据类型"), kCatTypes, "types");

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

    for (const auto& p : doc.pous) {
        auto* it = new QTreeWidgetItem(
            app, {QString::fromStdString(p.name) + QStringLiteral("  (") +
                  PouKindSuffix(p.kind) + QStringLiteral(")")});
        it->setIcon(0, PouIcon(p.language, p.kind));
        it->setData(0, RolePou, QString::fromStdString(p.name));
        it->setToolTip(0, QStringLiteral("%1 · %2")
                              .arg(QString::fromLatin1(PouKindName(p.kind)))
                              .arg(QString::fromLatin1(PouLangName(p.language)).toUpper()));
    }
    if (doc.pous.empty()) {
        auto* hint = new QTreeWidgetItem(app, {tr("（右键新建 POU）")});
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
}

QString ProjectExplorer::SelectedPou() const
{
    QTreeWidgetItem* it = currentItem();
    if (it == nullptr) return {};
    return it->data(0, RolePou).toString();
}
