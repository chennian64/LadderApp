#pragma once
// ESI（EtherCAT Slave Information，ETG.2000）导入对话框：
// 解析用户提供的 ESI XML，按设备列出 RxPdo（从站输出）/TxPdo（从站输入）的
// 对象条目（名称/位长/位偏移），勾选后生成本工程 IO 位映射（IoBitConfig：
// 名称 + 从站位置 + 通道号 = 位偏移）。
// 位偏移按 ESI 中 PDO 声明顺序对每个方向独立线性累加（固定 PDO 布局设备即
// 实际映像；主站重映射 PDO 的设备可在表格中手工改通道号）。
// 运行时 IO 模型为 (从站号, 位偏移)（EtherCatBridge::GetIO/SetIO），与生成
// 的 IoBitConfig.idx 一致。
#include <QDialog>
#include <QComboBox>
#include <QSpinBox>
#include <QTableWidget>
#include <QStringList>
#include <string>
#include <vector>

#include "ladderapp/common/ProjectDoc.hpp"

class QLabel;

// ESI 解析产物（解析与 UI 分离，供 SelfTest 直测）
struct EsiEntry {
    bool input = false;      // true=TxPdo（从站输入）；false=RxPdo（从站输出）
    int pdoIndex = 0;        // PDO 索引（如 0x1A00）
    QString pdoName;
    int objIndex = 0;        // 对象索引（如 0x6000）
    int subIndex = 0;
    QString name;            // ESI 原始条目名（可为空）
    int bitLen = 1;
    int bitOffset = 0;       // 本方向映像内的位偏移（即运行时通道号 idx）
};
struct EsiDevice {
    QString type;            // <Type> 文本（如 "EL1008"）
    unsigned productCode = 0;
    QString name;            // <Name> 文本
    std::vector<EsiEntry> entries;
};
struct EsiParseResult {
    std::vector<EsiDevice> devices;
    QStringList warnings;    // 跳过的异常条目说明
    QString error;           // 非空 = 解析失败原因
};

class EsiImportDialog : public QDialog
{
    Q_OBJECT
public:
    explicit EsiImportDialog(QWidget* parent = nullptr);
    explicit EsiImportDialog(const QString& esiPath, QWidget* parent = nullptr);

    // 解析 ESI XML 文本（纯静态，无 UI 依赖）
    static EsiParseResult ParseEsiXml(const QString& text);
    // ESI 条目名 -> 合法 IEC 标识符（非法字符转 '_'，首字符数字补 '_'，空则 Var）
    static QString SanitizeIdent(const QString& raw);

    // 解析文件并填充设备下拉；失败提示并返回 false
    bool LoadFile(const QString& path);
    QString FilePath() const { return m_filePath; }

    // 勾选条目 -> IO 位映射（变量名取表格可编辑列，非法名自动清洗）
    std::vector<ladderapp::IoBitConfig> SelectedBits() const;
    // 当前设备 + 从站位置 -> 来源记录（随工程保存）
    ladderapp::EsiDeviceRef DeviceRef() const;
    // 非交互导入（自动化/截图用）：指定设备全部条目按默认名生成 IO 位。
    // 须先 LoadFile 成功；失败返回 false 并填 err。
    bool ImportAll(int deviceIndex, int slave,
                   std::vector<ladderapp::IoBitConfig>* out,
                   ladderapp::EsiDeviceRef* ref, QString* err);

private:
    void buildUi();
    void repopulate();                       // 按当前设备重填条目表
    QString autoName(const EsiEntry& e);     // 默认变量名（同设备内去重）

    QString m_filePath;
    EsiParseResult m_parsed;
    QComboBox* m_device{nullptr};
    QSpinBox* m_slave{nullptr};
    QTableWidget* m_table{nullptr};
    QLabel* m_fileLabel{nullptr};
};
