#pragma once
// 记忆区主体面板：左侧六张分区卡片 + 右侧定位清单（地址 | POU | 变量 | 类型 |
// 地址范围 | 状态），按 CODESYS"资源使用表"的形态组织。
//
// 与图示的对应关系：
//   左侧卡片   —— 程序(B) / 数据(B) / 掉电保持(B) / %M 区(B) / %I 区(B) / %Q 区(B)，
//                 竖向进度条 + 总容量(可编辑旋钮) / 已用 / 可用 / 使用率 四行；
//   右侧页签   —— 全部 / %M 区 / %I 区 / %Q 区，切页签过滤清单（有地址的定位
//                 变量只落在这三区，数据/掉电保持区的变量没有 AT 地址、不进清单，
//                 只进左侧卡片的用量）；
//   顶部状态条 —— 统计口径说明 + "重新统计"（页签形态里由宿主接线）。
//
// "划分"落在每张卡片的总容量旋钮上：改它就是把多少字节划给这个区，
// Result() 取回的 MemoryConfig 随工程保存（project_.memory），装载期据此给
// %M/%I/%Q 定容并校验地址越界 —— 容量既是**展示的分母**，也是**校验的边界**。
//
// 清单数据优先用 runtime 汇总的 MemUsageReport（地址↔符号来自装载期实际登记
// 的 AT 定位，含程序区实值）；没连 runtime 时用同一套算法按工程离线算，
// 口径与 runtime::ApplyMemoryConfig 一致：
//   · 有地址     -> 进清单，按 %I/%Q/%M 归区，用量 = 最大触及地址 + 1；
//   · 无地址     -> 不进清单，RETAIN 计入掉电保持区、否则计数据区（IEC 宽度）；
//   · 地址写错   -> 进清单标"未定位"，不计任何区用量（装载期同样如此处理）；
//   · 程序区     -> 离线为 0（IR 编译产物只有装载后才知道），live 报告有实值。
//
// 两种宿主共用本类：MemoryDialog（对话框形态）与"资源使用表"页签。
#include <QWidget>

#include <vector>

#include "ladderapp/common/ProjectDoc.hpp"

class QCheckBox;
class QGroupBox;
class QLabel;
class QLineEdit;
class QProgressBar;
class QSpinBox;
class QTableWidget;
class QTabBar;

class MemoryPanel : public QWidget
{
    Q_OBJECT
public:
    explicit MemoryPanel(QWidget* parent = nullptr);

    // 换数据源/重算（页签打开、工程变化、"重新统计"都走它）。
    // liveReport 指针由调用方保证在本控件使用期间有效；nullptr = 按工程离线算。
    void reload(const ladderapp::ProjectDoc& doc,
                const ladderapp::MemUsageReport* liveReport = nullptr);

    // 划分结果（容量改动后取回写进工程的 memory 段）
    const ladderapp::MemoryConfig& Result() const { return m_mem; }

signals:
    // 卡片上的容量旋钮被改（= 改了某一区的划分）；宿主据此把 Result() 写回工程
    void capacityChanged();
    // 状态条"重新统计"被点；宿主 sync 文档后调 Reload 一族接口重刷
    void refreshRequested();

private:
    void buildUi();
    // 按当前 m_mem（容量）+ 清单 + 区用量重算并刷新（容量变了、清单来了都走它）
    void recompute();
    void refreshCards();
    void refreshTable();
    // 当前生效的页签：-1 = 全部区
    int currentArea() const;
    // 一行记录是否命中当前的筛选条件（只看已用 / 页签 / 关键字 / 地址范围）
    bool matches(const ladderapp::MemAllocation& a) const;
    void onCapacityChanged(int area, long long bytes);

    ladderapp::MemoryConfig m_mem;                     // 容量（可编辑）
    std::vector<ladderapp::MemAllocation> m_allocs;    // 清单
    std::vector<ladderapp::MemAreaUsage> m_areas;      // 每区已用/可用/使用率（recompute 算）
    const ladderapp::MemUsageReport* m_live{nullptr};  // runtime 报告（可空）
    long long m_dataUsed = 0;                          // 数据区离线已用（无地址非 RETAIN）
    long long m_retainUsed = 0;                        // 掉电保持离线已用（无地址 RETAIN）
    bool m_overflow = false;                           // 清单里有越界声明
    bool m_loading = false;                            // 改容量时不重入

    QLabel* m_hint{nullptr};
    QTabBar* m_areaTabs{nullptr};
    QCheckBox* m_usedOnly{nullptr};
    QLineEdit* m_find{nullptr};
    QSpinBox* m_rangeFrom{nullptr};
    QSpinBox* m_rangeTo{nullptr};
    QLabel* m_countLabel{nullptr};
    QTableWidget* m_table{nullptr};

    // 每区一张卡片（构造时建好，refreshCards 只改数字与进度条）
    struct Card {
        QGroupBox* box{nullptr};
        QSpinBox* cap{nullptr};      // 总容量（字节）—— 这里就是"划分"
        QLabel* used{nullptr};
        QLabel* free{nullptr};
        QLabel* percent{nullptr};
        QProgressBar* bar{nullptr};
    };
    Card m_cards[ladderapp::MemoryConfig::kAreaCount];
};
