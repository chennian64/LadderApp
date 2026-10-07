#pragma once
// 设备目录（CODESYS「网络设备列表」的对应物）：网络组态里可拖进拓扑的从站型号。
//
// 两个来源，合成一个可搜索的清单：
//   1) 内置型号表（代码里的静态表）：常见耦合器 / 数字量 / 模拟量模块，以及本机
//      ethercatsim 真能对接的虚拟从站（VirtualIo / VirtualDrive）；
//   2) 用户 ESI 库：用户导入的 ESI XML 累积到设备库目录（AppLocalData 下的
//      devicelib/），下次启动仍在 —— 这是"外部节点"的入口，不需要重新选文件。
//      ESI 解析复用 EsiImportDialog::ParseEsiXml（静态、无 UI 依赖）。
//
// 目录只描述"能拖什么"；拖进拓扑后落成 EsiDeviceRef（站号 = 链路位置，见 Renumber）
// 与工程一起保存。条目里的位/通道数是**便利操作的依据**（一键生成 IO 位 / 加轴），
// 真要按 PDO 精确映射仍走 ESI 导入对话框。
#include <QJsonObject>
#include <QString>
#include <QStringList>
#include <vector>

#include "ladderapp/common/ProjectDoc.hpp"

class QMimeData;

struct EcCatalogDevice {
    QString type;                 // 型号（EK1100 / EL1008 / SV660N…）
    QString name;                 // 设备名（ESI <Name> 或内置描述）
    QString vendor;               // 厂商（目录分组；用户库条目统一为"用户 ESI 库"）
    QString kind;                 // 类别：coupler/di/do/io/ai/ao/drive/other
    unsigned productCode = 0;
    QString revision;
    QString file;                 // 来源 ESI 文件（内置条目为空）
    int diBits = 0;               // 数字量输入点数
    int doBits = 0;               // 数字量输出点数
    int aiCh = 0;                 // 模拟量输入通道
    int aoCh = 0;                 // 模拟量输出通道
    bool drive = false;           // 可一键添加轴（伺服/驱动）
    bool builtin = false;         // 内置（true）还是用户 ESI 库（false）

    QString KindLabel() const;    // 中文类别标签
    // "EK1100 · 耦合器 · 2 端口" 这类一行显示文本
    QString Detail() const;
    QJsonObject ToJson() const;
    static EcCatalogDevice FromJson(const QJsonObject& o);
    // 目录条目 -> 工程里的从站记录（站号由调用方按插入位置给）
    ladderapp::EsiDeviceRef ToSlave(int slave) const;
};

class DeviceCatalog
{
public:
    static DeviceCatalog& Instance();

    // 内置型号表 + 用户 ESI 库（首次调用扫库，之后走缓存；Reload 强制重扫）。
    // const 也允许（目录是懒加载缓存，内部成员 mutable）——到处传 const 引用调用方的便利。
    const std::vector<EcCatalogDevice>& Devices() const;
    QStringList Vendors() const;
    std::vector<int> ByVendor(const QString& vendor) const;
    std::vector<int> Search(const QString& text) const;   // 型号/名字/厂商模糊匹配

    // 导入 ESI 文件：解析全部设备 -> 加入用户库（文件复制进设备库目录）+ 写缓存
    bool ImportEsi(const QString& path, QString* err, int* added);
    static QString LibraryDir();   // 用户 ESI 库目录（静态：导入/打开目录都用它）
    // 删掉用户库里的来源文件（内置条目不可删）
    bool RemoveEsi(const QString& file, QString* err);
    void Reload();

    // 拖拽 MIME：目录树 -> 拓扑画布的载荷就是这个
    static QString MimeType();
    static QMimeData* MakeMime(const EcCatalogDevice& d);
    static bool FromMime(const QMimeData* m, EcCatalogDevice* out);

private:
    DeviceCatalog() = default;
    void ensureLoaded() const;
    void loadLibrary() const;

    mutable std::vector<EcCatalogDevice> m_devices;   // 内置在前、用户库在后
    mutable bool m_loaded{false};
};
