#pragma once
// 「网络组态」页签（CODESYS Network Configuration 的对应物）：
//   左：可视化拓扑（主站 + 从站链路，可拖动重排、可删除）；
//   右：设备目录（内置型号表 + 用户 ESI 库，可搜索，**拖到画布上就插一台从站**）；
//   下：选中从站的参数（型号/设备名/类别）与该站联动入口（加轴 / 从站 IO 位）。
//
// 为什么单独一页：原来"网络组态"只有一张表格（轴 / IO 位 / ESI 追溯记录），从站是
// 隐式的整数站号，看不见链路、也说不清"链路上有哪几台设备"。这一页把从站摆成看得见
// 的实体（EsiDeviceRef 数组顺序 = 链路顺序，站号 = 位置），并从设备目录拖入外部节点。
//
// 页内是草稿：改结构置脏、点「应用到工程」或保存/运行检查前由宿主统一落库（与
// EtherCAT 组态页、运动组态页同一套口径）。
#include <QDialog>
#include <QString>
#include <vector>

#include "ladderapp/common/ProjectDoc.hpp"

class EcatTopologyView;
class HintLabel;
class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QToolButton;
class QTreeWidget;
class QTreeWidgetItem;

class NetTopologyDialog : public QDialog
{
    Q_OBJECT
public:
    explicit NetTopologyDialog(const ladderapp::ProjectDoc& doc, QWidget* parent = nullptr,
                               bool embedded = false);

    // 草稿（顺序 = 链路顺序，站号 = 位置 + 1）
    std::vector<ladderapp::EsiDeviceRef> Slaves() const;
    // 可落库校验：型号非空 + 站号与链路位置一致（不一致时提示点「重编站号」）
    bool Validate(QString* why = nullptr) const;

    // 文档被外部改过（轴 / IO 位 / ESI 列表变了）：重画徽标与目录，保留当前选中。
    // 注意它会把**从站链路**按文档重设（换工程/重新打开页签用）；只想换引用（加轴、
    // 生成 IO 位之后）请用 RefreshRefs —— 否则未应用的从站草稿会被文档值抹掉。
    void Reload(const ladderapp::ProjectDoc& doc);
    // 只更新文档快照与引用徽标（轴 / IO 位），不动正在编辑的从站链路
    void RefreshRefs(const ladderapp::ProjectDoc& doc);
    void SelectSlave(int index);

signals:
    void changed();                                       // 草稿被改（宿主标脏）
    void applyRequested();                                // 「应用到工程」
    void portsRequested();                                // 「端口与协议…」（原网络组态对话框）
    void addAxisRequested(const ladderapp::AxisConfig& axis);
    void addBitsRequested(const std::vector<ladderapp::IoBitConfig>& bits);

private:
    void buildUi(const ladderapp::ProjectDoc& doc, bool embedded);
    void rebuildCatalog();                                // 按搜索框重填设备目录树
    void refreshParamPanel();                             // 选中从站 -> 参数区 + 状态行
    void applyParamsFromUi();                             // 参数区编辑 -> 草稿（只在这里写回）
    void addSelectedDevice();                             // 目录里选中一条 -> 追加到链路
    void importEsiFile();
    void addAxisForCurrent();
    void addBitsForCurrent();
    void updateStatusLine();
    QString uniqueName(const QString& base, const QStringList& used) const;

    ladderapp::ProjectDoc m_doc;                          // 文档快照（引用徽标/命名去重）
    EcatTopologyView* m_view{nullptr};
    QLineEdit* m_search{nullptr};
    QTreeWidget* m_catalog{nullptr};
    HintLabel* m_status{nullptr};
    HintLabel* m_emptyHint{nullptr};
    // 从站参数区
    QLabel* m_station{nullptr};
    QLineEdit* m_type{nullptr};
    QLineEdit* m_name{nullptr};
    QComboBox* m_kind{nullptr};
    QLabel* m_vendor{nullptr};
    QLabel* m_source{nullptr};
    QLabel* m_refs{nullptr};
    QPushButton* m_axisBtn{nullptr};
    QPushButton* m_bitsBtn{nullptr};
    QToolButton* m_delBtn{nullptr};       // 工具栏按钮（画布工具条与 FBD/SFC 页同款控件）
    QToolButton* m_leftBtn{nullptr};
    QToolButton* m_rightBtn{nullptr};
    bool m_loading{false};                                // 回填参数区时抑制写回
};
