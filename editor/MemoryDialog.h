#pragma once
// 记忆区对话框：MDialog 外壳（标题栏 + 关闭）+ MemoryPanel（主体界面与口径）。
// 界面本体在 MemoryPanel —— 与"资源使用表"页签共用同一实现，两种宿主只是壳不同。
//
// "划分"落在 MemoryPanel 每张卡片的容量旋钮上：Result() 取回的 MemoryConfig
// 随工程保存（project_.memory），装载期据此给 %M/%I/%Q 定容并校验地址越界
// —— 容量既是**展示的分母**，也是**校验的边界**。
#include <QDialog>

#include "MDialog.h"
#include "ladderapp/common/ProjectDoc.hpp"

class MemoryPanel;

class MemoryDialog : public MDialog
{
    Q_OBJECT
public:
    // liveReport = nullptr 表示没连 runtime（按工程离线算清单）
    explicit MemoryDialog(const ladderapp::ProjectDoc& doc, QWidget* parent = nullptr,
                          const ladderapp::MemUsageReport* liveReport = nullptr);

    // 划分结果（容量改动后取回写进工程的 memory 段）
    const ladderapp::MemoryConfig& Result() const;

    // "重新统计"：宿主 sync 文档后用新数据重刷面板
    void Reload(const ladderapp::ProjectDoc& doc,
                const ladderapp::MemUsageReport* liveReport = nullptr);

signals:
    // 卡片上的容量旋钮被改（= 改了某一区的划分）；调用方据此把 Result() 写回工程
    void capacityChanged();
    // 状态条"重新统计"被点；调用方 sync 文档后调 Reload
    void refreshRequested();

private:
    MemoryPanel* m_panel{nullptr};
};
