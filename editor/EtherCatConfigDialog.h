#pragma once
// EtherCAT 配置对话框：轴表（名称/从站号/模式/回零参数）与 IO 位映射表
// （名称/从站号/通道号/方向），确定后写回 EtherCatConfig。
// 另支持载入用户 ESI（EtherCAT Slave Information）文件：解析设备 PDO 条目
// 勾选生成 IO 位映射，并把设备来源记录进 esiDevices 随工程保存。
// 下半部是过程映像的 I/O 组态（io.mode / 映像容量 / 通道表）：与运行时读的
// 工程 io 段同一份数据，所以这里改的就是 ladderRuntime 装载时用的那一段。
#include <QDialog>
#include <QComboBox>
#include <QListWidget>
#include <QSpinBox>
#include <QTableWidget>
#include <string>
#include <vector>

#include "ladderapp/common/ProjectDoc.hpp"

class EtherCatConfigDialog : public QDialog
{
    Q_OBJECT
public:
    // embedded=true：作为中央页签内嵌（无确定/取消，改为"应用到工程"按钮；
    // 编辑内容由主窗口在保存/检查前统一应用）
    explicit EtherCatConfigDialog(const ladderapp::EtherCatConfig& cfg,
                                  const ladderapp::IoConfig& io,
                                  QWidget* parent = nullptr, bool embedded = false);

    ladderapp::EtherCatConfig result() const;   // 由表格内容读回配置
    ladderapp::IoConfig ioResult() const;       // 映像容量 + 通道表（模式取下拉框）

    // 载入 ESI 文件：interactive=true 弹导入对话框勾选条目；false 用首个设备
    // 全部条目按默认名导入（自动化/截图用）。成功返回 true 并刷新表格与列表。
    bool LoadEsiFile(const QString& path, bool interactive);

    // 表格数值列合法性（非整数 = 非法；空单元格按默认值处理）。原实现非法值
    // 静默取默认，用户填错无感知；现在确定/应用前先校验。
    bool Validate(QString* why) const;
    // 内容指纹（任何编辑都会改变它；主窗口据此判断是否需要应用）
    QString Fingerprint() const;

signals:
    void changed();          // 页签模式：内容被编辑（节流 400ms）
    void applyRequested();   // 页签模式：点击"应用到工程"

private:
    void addAxisRow(const ladderapp::AxisConfig& a);
    void addBitRow(const ladderapp::IoBitConfig& b);
    void addEsiItem(const ladderapp::EsiDeviceRef& d);
    void addIoMapRow(const ladderapp::IoMapEntry& e);

    QSpinBox* m_cycle{nullptr};
    QTableWidget* m_axes{nullptr};
    QTableWidget* m_bits{nullptr};
    QListWidget* m_esiList{nullptr};
    std::vector<ladderapp::EsiDeviceRef> m_esiDevices;
    QComboBox* m_ioMode{nullptr};
    QSpinBox* m_ioInBytes{nullptr};
    QSpinBox* m_ioOutBytes{nullptr};
    QTableWidget* m_ioMap{nullptr};

    bool m_embedded{false};
    QString m_lastFp;   // 指纹基线（页签模式的变更检测）
};
