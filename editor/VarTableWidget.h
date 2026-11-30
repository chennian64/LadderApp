#pragma once
// 变量声明表编辑器：IEC 61131-3 风格的变量表。
// 供 POU 变量表页与全局变量表复用；数据与 common::VarDecl 直读直写。
// ST 模式（stMode）按 CODESYS 声明表的十列排布，运行期再插进「值/准备值」两列：
//   类别 | 名称 | 地址 | 数据类型 | 初值 | 值 | 准备值 | 保持 | 常量 | 网络公开 | 注释 | 特性
// 通用模式沿用四列：名称 | 类别 | 类型 | 初始值。
//
// 声明与监控合一个控件（CODESYS 口径）：离线时这是纯声明表（值/准备值两列收起、
// 行操作按钮可用）；运行模式下 SetMonitorMode(true) 把同一张表切成监控态 ——
// 值/准备值两列展开并逐帧刷新，声明结构转只读、行操作按钮收起，但「值」列仍可
// 编辑：在那里改一个值就是向运行时下装/强制该变量（发 forceRequested），CODESYS
// 的强制值就是这么发的，所以不需要另开一个监视表控件。
#include <QMap>
#include <QStringList>
#include <QWidget>
#include <map>
#include <vector>
#include "ladderapp/common/ProjectDoc.hpp"

class QLabel;
class QLineEdit;
class QTableWidget;

class VarTableWidget : public QWidget
{
    Q_OBJECT
public:
    // kind=Global 时类别列隐藏（恒为 GLOBAL）；stMode 开启 ST 声明表模式
    explicit VarTableWidget(bool global, QWidget* parent = nullptr,
                            bool stMode = false);

    void SetVars(const std::vector<ladderapp::VarDecl>& vars);
    std::vector<ladderapp::VarDecl> Vars() const;

    // 变量名列表（按行序），供补全/引用
    QStringList Names() const;

    // ---- 过滤与快捷行复制（P1-2）----
    void SetFilterText(const QString& text);
    QString FilterText() const;
    int VisibleRowCount() const;
    bool DuplicateSelectedRow();

    // ---- 监控态（运行模式）----
    // true：展开「值/准备值」两列、声明结构转只读、收起行操作按钮；
    // false：回到离线声明态（两列隐藏、声明可编辑），并清空准备值。
    void SetMonitorMode(bool on);
    bool MonitorMode() const { return m_monitorMode; }
    // 一帧变量快照灌进「值」列（按变量名匹配，大小写不敏感）。numeric 是整数视图，
    // text 带值形态（REAL 带小数、STRING 带引号）——两列都刷新，值形态的那份优先。
    void SetLiveValues(const std::map<std::string, long long>& numeric,
                       const std::map<std::string, std::string>& text);
    // 监视帧的共用入口：宿主一帧只把「小写名 -> 显示文本」建一次，所有页签共用
    // 这一份（不再每个页签各自把整帧快照重建一张 map）。键必须已小写（RowKey 同口径）。
    void SetLiveValuesLowered(const QMap<QString, QString>& lowerVals);
    // 用户在「值」列下发了新值、运行时还没体现出来的那一格（准备值）。
    void SetPrepared(const QString& name, const QString& value);
    void ClearPrepared();

signals:
    void changed();
    // 名称列改了名（from = 改之前那一格的名字，to = 现在这个名字）。
    // 与 changed() 的分工：changed() 只管"声明改了"（重排声明文本 + 标脏），
    // 这条专门给"改名要顺带改引用"用 —— 宿主据此做跨 POU 的重命名重构。
    void nameRenamed(const QString& from, const QString& to);
    // 删了变量（names = 被删掉的名字，按删除前行序；空名行不进表）。
    // 与 changed() 的分工：changed() 在改名/删行的**两条路径上都会先发**，语义只是
    // "表变了"，宿主没法据此分辨"这个没人认的名字是被删了"还是"改名中途一闪的旧名" ——
    // 在 changed() 上做"删变量重构"会把用户正在改名的元件误删（见对齐文档 §6.2）。
    // 这条只在**行真的被移除**后发，专供宿主做"删变量"的跨图重构（CFC 删元件/剪悬空线）。
    void variablesDeleted(const QStringList& names);
    // 用户改了「值」列：请求把 name 置成 value（宿主转发给运行时写值/强制）
    void forceRequested(const QString& name, const QString& value);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void addRow(const ladderapp::VarDecl& v, int insertAt = -1);
    ladderapp::VarDecl rowToVar(int row) const;
    void applyFilter();
    void onCellChanged(int row, int col);
    void moveSelected(int delta);
    // 表行号 -> Vars() 下标。Vars() 跳过空名行，两者不是同一套下标。
    // 行自身无名字时返回 -1（没有对应变量可搬）。
    int VarIndexOfRow(int row) const;
    // 按监控态重设各单元格的可编辑性与下拉框可用性
    void applyEditability();
    // 每次重建行/改名后刷新"本行当前叫什么"的快照 —— 改名要报出旧名，而改名
    // 提交时旧名已经不在格子里了（表格是唯一存储，没有第二份可查）。
    void snapshotNames();
    std::vector<QString> m_rowNames;
    // 第 row 行的变量名（小写，灌快照/准备值按它匹配）
    QString RowKey(int row) const;
    // 刷新全部「准备值」格（准备值表变了才调）
    void repaintPrepared();

    QLineEdit* m_filterEdit{nullptr};
    QLabel* m_filterCount{nullptr};
    QTableWidget* m_table{nullptr};
    QWidget* m_btnRow{nullptr};       // 行操作按钮行（监控态整行收起）
    bool m_global{false};
    bool m_stMode{false};
    bool m_updating{false};
    bool m_monitorMode{false};
    bool m_valueUpdating{false};      // SetLiveValues 刷格中，别把自己的写回当用户输入
    // 已下发的准备值（小写变量名 -> 值文本）。与「值」一致即视为已生效并清掉。
    std::map<QString, QString> m_prepared;
    // 上一次刷进「值」列的文本（表行号 -> 文本）。刷新时用它分辨"这一格是我们写
    // 的、可以覆盖"还是"用户正在改/改过、别碰"——不能拿 view 的 EditingState 判断，
    // 那个枚举是 protected，且用户改完提交后编辑状态已结束但格子仍是他的字。
    std::map<int, QString> m_liveText;
    // 行号 -> (原名文本, 小写键) 缓存：RowKey 命中时零分配，原名变化自动刷新（N3）
    mutable QVector<QPair<QString, QString>> m_rowKeyCache;
    // 列索引（未启用的列为 -1，读写处都先判）
    int m_colName{0};
    int m_colCls{1};
    int m_colAddr{-1};
    int m_colType{2};
    int m_colInit{3};
    int m_colValue{-1};               // 「值」（运行期列，离线态隐藏）
    int m_colPrep{-1};                // 「准备值」（运行期列，离线态隐藏）
    int m_colRetain{-1};
    int m_colConst{-1};
    int m_colAccess{-1};
    int m_colComment{-1};
    int m_colAttrs{-1};
};
