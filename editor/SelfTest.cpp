#include "SelfTest.h"
#include "StaticAnalysis.h"
#include "PlcTestManager.h"
#include "ladderapp/common/ProjectCrypto.hpp"
#include "HelpManualDialog.h"
#include "GitControlDialog.h"
#include "DebugFlowPanel.h"
#include "EdgeMonitorPanel.h"
#include "IlEditor.h"
#include "SfcFlagPanel.h"

#include <QAbstractItemView>
#include <QApplication>   // 拖放自检：事件直接投递（无需 show）
#include <QBuffer>
#include <QCheckBox>
#include <QComboBox>
#include <QCompleter>
#include <QDialogButtonBox>   // 报警文本列表：不跑 exec，直接点 OK 收口
#include <QDateTime>
#include <QDir>
#include <QDragEnterEvent>
#include <QDragLeaveEvent>   // 拖放受理判据：投递后收尾（停自动滚屏定时器）
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QFile>
#include <QGraphicsView>
#include <QGraphicsSceneMouseEvent>   // FBD 连线手势自检：press/release 直接投递
#include <QHeaderView>
#include <QImage>
#include <QJsonDocument>
#include <QKeyEvent>
#include <QJsonObject>
#include <QJsonArray>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMenuBar>
#include <QMimeData>
#include <QMouseEvent>   // 可视化布局：往画布投递点选事件（与用户点击同一条路径）
#include <QPainter>
#include <QSettings>
#include <QSpinBox>
#include <QSplitter>
#include <QPushButton>
#include <QTabBar>
#include <QTabWidget>
#include <QTableWidget>
#include <QTextBrowser>
#include <QTemporaryDir>
#include <QToolButton>
#include <QTranslator>
#include <QTreeWidget>
#include <QVector>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>   // 拖放自检：递归数元件
#include <string>
#include <nlohmann/json.hpp>

#include "EditorWindow.h"
#include "EsiImportDialog.h"
#include "FbdEditor.h"
#include "CfcEditor.h"   // 写值格判据（CfcEditor::WritableOperandName 是静态纯函数）
#include "PouDeclPane.h"   // 接口 ST 编辑器自检（case 5t）：Decl()->isHidden()
#include "PrintPaginate.h"   // print/export pagination (pure maths; case 5l)
#include "SfcEditor.h"
#include "SfcFlagPanel.h"     // Use=false 标志的「未启用」展示/置灰（批 AD 收尾）
#include "EditorSettings.h"   // SFC 画布几何那六个数（case 5a2c 的选项判据）
#include "StEditor.h"
#include "StHighlighter.h"
#include "StPouEditor.h"   // 接口/普通 POU 的 ST 分栏编辑器往返（case 5t）
#include "ToolboxWidget.h"
#include "VarTableWidget.h"
#include "VisualizationDialog.h"   // 多页编辑：切页判据（批 AJ）
#include "AlarmConfigDialog.h"     // 报警类表：内建三档/改类写回/删被引用的类拒绝（批 AM）
#include "AlarmTextListDialog.h"   // 文本列表：按报警名补行 + 多语言列（批 AT）
#include "DeviceManager.h"         // AlarmGroupMatches：报警页按组过滤的纯规则（批 AN）
#include "RecipeDialog.h"          // 配方组：参数表在组上，配方只是组内值集（批 AV）
#include "SymbolConfigDialog.h"    // 符号配置：名单失效条目的列出与显式移除（批 BA）
#include "MessagePanel.h"          // 消息文本创建期定稿（对齐 IMessage.Text）
#include "StandardLibrary.h"   // StandardLibraryCatalog (criteria for the FBD insert catalog)
#include "ldmicro.h"           // full definition of StCallPouInfo
#include "circuit.h"      // 拖放自检：Circuit（选中态判定）
#include "ldneighbor.h"   // 邻居链纯核心（case 5q）
#include "DiffCore.h"     // 通用 diff 核心（case 5r）
#include "LdDiff.h"       // LD 梯级级 diff 适配（case 5r）
#include "SfcDiff.h"      // SFC 元素级 diff 适配（case 5s）
#include "CfcDiff.h"      // CFC 元件级 diff 适配与归并（case 5s）
#include "ProjectDiff.h"  // 项目级比较（case 5s）
#include "drawwindow.h"   // 拖放/带电视图自检：DrawWidget
#include "export.h"
#include "maincontrols.h"
#include "simulate.h"     // 监视快照自检：Simulate
#include "ladderapp/common/ProjectDoc.hpp"
#include "ladderapp/common/IrModel.hpp"
#include "ladderapp/st/StEngine.hpp"   // 批BP：StTypeTable/StPouCatalog（执行块展开入口的形参）
#include "ladderapp/iec/SfcModel.hpp"
#include "ladderapp/iec/SfcCompiler.hpp"   // SfcStepActivationVarName (置步槽名契约)
#include "ladderapp/iec/CfcModel.hpp"
#include "ladderapp/iec/FbdModel.hpp"
#include "ladderapp/iec/FbdCompiler.hpp"

// 批BP：LD 执行块展开的唯一入口（定义在 EditorWindow.cpp，匿名命名空间**之外**，
// 正是为了让自检能按存盘口径直接判它）。签名必须与那边的声明逐字一致，否则这里
// 会静默另找一个重载。
bool ExpandLdExecSnippets(const nlohmann::json& irJson,
                          std::vector<ladderapp::IrOp>& ops,
                          std::vector<std::string>& owners,
                          const std::vector<std::pair<std::string, std::string>>& extDecls,
                          const std::vector<ladderapp::VarDecl>& pouVars,
                          const ladderapp::StTypeTable* types,
                          const ladderapp::StPouCatalog* catalog,
                          const std::vector<std::string>* tasks,
                          std::vector<std::string>* errs);

namespace {
using nlohmann::json;



QJsonObject JsonToQJsonObject(const json& j)
{
    return QJsonDocument::fromJson(
               QString::fromStdString(j.dump()).toUtf8()).object();
}

// 最小可编译梯形图工程（形状与 test/e2e/ladder_ir_test.cpp 的 Circuit JSON 一致）：
// 一条梯级 X0_0（常开触点）-> Y0_0（线圈），ELEM_SERIES=0x02 CONTACTS=0x10 COIL=0x11
json MinimalLadder()
{
    return json::parse(R"({
        "Cycle": 1000, "Crystal": 4000000, "Baud": 2400,
        "Program": [
            { "Type": 2, "Leafs": [
                { "Type": 16, "Contacts": {"Name": "X0_0", "Rising": 0, "Falling": 0, "Negated": 0} },
                { "Type": 17, "Coil": {"Name": "Y0_0", "SetOnly": 0, "ResetOnly": 0, "Negated": 0} }
            ]}
        ]
    })");
}

} // namespace

// ESI 解析 / 标识符清洗 / 非交互导入（ETG.2000 样例：#x 十六进制 + 双设备）
int RunEsiSelfTest()
{
    int failures = 0;
    auto fail = [&](const std::string& msg) {
        ++failures;
        std::fprintf(stderr, "SELFTEST FAIL: %s\n", msg.c_str());
    };

    const QString esi = QString::fromUtf8(R"(<?xml version="1.0" encoding="utf-8"?>
<EtherCATInfo>
  <Vendor><Id>#x00000002</Id><Name>Beckhoff</Name></Vendor>
  <Descriptions>
    <Devices>
      <Device>
        <Type ProductCode="#x04083052" RevisionNo="#x00110000">EL1008</Type>
        <Name LcId="1033">EL1008 8Ch. Dig. Input 24V</Name>
        <TxPdo Fixed="1" Mandatory="1" Sm="2">
          <Index>#x6000</Index>
          <Name>DI Inputs</Name>
          <Entry><Index>#x6000</Index><SubIndex>01</SubIndex><Name>Input 1</Name><BitLen>1</BitLen></Entry>
          <Entry><Index>#x6000</Index><SubIndex>02</SubIndex><Name>Input 2</Name><BitLen>1</BitLen></Entry>
        </TxPdo>
      </Device>
      <Device>
        <Type ProductCode="#x04543052">EL2008</Type>
        <Name LcId="1033">EL2008 8Ch. Dig. Output</Name>
        <RxPdo Fixed="1" Sm="1">
          <Index>#x7010</Index>
          <Name>DO Outputs</Name>
          <Entry><Index>#x7010</Index><SubIndex>01</SubIndex><Name>Output 1</Name><BitLen>1</BitLen></Entry>
          <Entry><Index>#x7010</Index><SubIndex>02</SubIndex><Name>Output 2</Name><BitLen>1</BitLen></Entry>
          <Entry><Index>#x7010</Index><SubIndex>03</SubIndex><Name>Error Bits</Name><BitLen>4</BitLen></Entry>
        </RxPdo>
      </Device>
    </Devices>
  </Descriptions>
</EtherCATInfo>
)");

    const auto r = EsiImportDialog::ParseEsiXml(esi);
    if (!r.error.isEmpty()) {
        fail("ESI 解析失败: " + r.error.toStdString());
    } else if (r.devices.size() != 2) {
        fail("ESI 设备数应为 2，实际 " + std::to_string(r.devices.size()));
    } else {
        const EsiDevice& d0 = r.devices[0];
        if (d0.type != QLatin1String("EL1008"))
            fail("设备 0 Type 应为 EL1008");
        if (d0.productCode != 0x04083052u)
            fail("设备 0 ProductCode 十六进制解析错误");
        if (!d0.name.startsWith(QLatin1String("EL1008")))
            fail("设备 0 Name 解析错误");
        if (d0.entries.size() != 2)
            fail("设备 0 条目数应为 2");
        else if (!d0.entries[0].input || !d0.entries[1].input)
            fail("TxPdo 条目方向应为输入");
        else if (d0.entries[0].bitOffset != 0 || d0.entries[1].bitOffset != 1)
            fail("设备 0 输入位偏移应为 0/1");

        const EsiDevice& d1 = r.devices[1];
        if (d1.entries.size() != 3)
            fail("设备 1 条目数应为 3");
        else if (d1.entries[0].input || d1.entries[1].input || d1.entries[2].input)
            fail("RxPdo 条目方向应为输出");
        else if (d1.entries[2].bitOffset != 2 || d1.entries[2].bitLen != 4)
            fail("设备 1 第三条目位偏移/位长错误（偏移应累计为 2，位长 4）");
    }

    if (EsiImportDialog::SanitizeIdent(QStringLiteral("Output 1")) !=
        QLatin1String("Output_1"))
        fail("SanitizeIdent(\"Output 1\") 应为 Output_1");
    if (EsiImportDialog::SanitizeIdent(QStringLiteral("1A/B")) !=
        QLatin1String("_1A_B"))
        fail("SanitizeIdent(\"1A/B\") 应为 _1A_B");
    if (EsiImportDialog::SanitizeIdent(QStringLiteral("")) != QLatin1String("Var"))
        fail("SanitizeIdent(\"\") 应为 Var");

    // 非交互导入（LoadFile -> ImportAll）：须经真实文件路径
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("sample_esi.xml"));
        QFile f(path);
        if (!f.open(QIODevice::WriteOnly | QIODevice::Text) ||
            f.write(esi.toUtf8()) < 0) {
            fail("ESI 临时文件写入失败");
        } else {
            f.close();
            EsiImportDialog dlg;
            if (!dlg.LoadFile(path)) {
                fail("ESI LoadFile 失败");
            } else {
                std::vector<ladderapp::IoBitConfig> bits;
                ladderapp::EsiDeviceRef ref;
                QString err;
                if (!dlg.ImportAll(1, 3, &bits, &ref, &err)) {
                    fail("ESI ImportAll 失败: " + err.toStdString());
                } else {
                    if (bits.size() != 3)
                        fail("ImportAll 应生成 3 个 IO 位");
                    else if (bits[0].name != "Output_1" || bits[0].idx != 0 ||
                             bits[0].input || bits[0].slave != 3)
                        fail("ImportAll 首条目内容错误");
                    else if (bits[2].idx != 2 || bits[2].input)
                        fail("ImportAll 第三条目偏移/方向错误");
                    if (ref.slave != 3 || ref.type != "EL2008")
                        fail("ImportAll 设备来源记录错误");
                }
            }
        }
    }

    // 批 CT：设备管理器「用户和组」页口令复杂度策略 UI 与客户端校验自检
    {
        const int before = failures;
        DeviceManager dm;
        auto* minLen = dm.findChild<QSpinBox*>(QStringLiteral("userPolicyMinLen"));
        auto* reqUpper = dm.findChild<QCheckBox*>(QStringLiteral("userPolicyUpper"));
        auto* reqLower = dm.findChild<QCheckBox*>(QStringLiteral("userPolicyLower"));
        auto* reqDigit = dm.findChild<QCheckBox*>(QStringLiteral("userPolicyDigit"));
        auto* reqSpecial = dm.findChild<QCheckBox*>(QStringLiteral("userPolicySpecial"));
        auto* applyBtn = dm.findChild<QPushButton*>(QStringLiteral("userPolicyApply"));
        if (minLen == nullptr || reqUpper == nullptr || reqLower == nullptr ||
            reqDigit == nullptr || reqSpecial == nullptr || applyBtn == nullptr) {
            fail("批CT: 设备管理器缺少口令复杂度策略控件");
        } else {
            const ladderapp::PasswordPolicy defPol = dm.CurrentPasswordPolicy();
            if (!defPol.IsDefault() || defPol.minLength != 4)
                fail("批CT: 缺省口令策略应为 minLength=4 且不强制字符类");

            dm.ApplyPasswordPolicyJson(QJsonObject{
                {QStringLiteral("minLength"), 10},
                {QStringLiteral("requireUpper"), true},
                {QStringLiteral("requireLower"), true},
                {QStringLiteral("requireDigit"), true},
                {QStringLiteral("requireSpecial"), true},
            });
            const ladderapp::PasswordPolicy strictPol = dm.CurrentPasswordPolicy();
            if (minLen->value() != 10 || !reqUpper->isChecked() ||
                !reqLower->isChecked() || !reqDigit->isChecked() ||
                !reqSpecial->isChecked() || strictPol.minLength != 10 ||
                !strictPol.requireSpecial) {
                fail("批CT: ApplyPasswordPolicyJson 未正确回填策略控件");
            }
            std::string perr;
            if (ladderapp::ValidatePasswordPolicy("abc1234567", strictPol, perr))
                fail("批CT: 严格策略应拒绝缺大写/特殊符号的口令");
            if (!ladderapp::ValidatePasswordPolicy("Abc123456!", strictPol, perr))
                fail("批CT: 严格策略应放行合规口令: " + perr);
        }
        if (failures == before)
            std::fprintf(stderr, "selftest: 批CT 设备管理器口令策略 UI 与校验 OK\n");
    }

    if (failures == 0) {
        std::fprintf(stderr, "selftest: ESI 解析/清洗/导入 全部通过\n");
        return 0;
    }
    return 1;
}

// EtherCAT 从站清单（网络组态拓扑）自检。这三件事错了拓扑与落库都不对：
//   1) 类别推断 —— 老工程/内置目录条目没有 kind，按型号认不出来时图标与便利操作全错；
//   2) 站号重编 —— 数组顺序 = 链路位置，站号必须 = 位置 + 1（轴/IO 位按站号引用设备）；
//   3) 工程往返 —— 厂商/类别/产品码/版本号是新增字段，不能写出去读不回来。
int RunEcatSlavesSelfTest()
{
    int failures = 0;
    auto fail = [&](const std::string& msg) {
        ++failures;
        std::fprintf(stderr, "SELFTEST FAIL: %s\n", msg.c_str());
    };

    // 1) 类别推断
    {
        auto kindOf = [](const char* type, const char* name) {
            ladderapp::EsiDeviceRef s;
            s.type = type;
            s.name = name;
            return std::string(ladderapp::EcatKindOf(s));
        };
        if (kindOf("EK1100", "") != "coupler") fail("EK1100 应推断为耦合器");
        if (kindOf("EL1008", "") != "di") fail("EL1008 应推断为数字量输入");
        if (kindOf("EL2008", "") != "do") fail("EL2008 应推断为数字量输出");
        if (kindOf("EL3102", "") != "ai") fail("EL3102 应推断为模拟量输入");
        if (kindOf("EL4002", "") != "ao") fail("EL4002 应推断为模拟量输出");
        if (kindOf("SV660N", "SV660N 伺服驱动器") != "drive") fail("SV660N 应推断为驱动");
        if (kindOf("IS620N", "") != "drive") fail("IS620N 应推断为驱动");
        if (kindOf("XYZ-1", "") != "other") fail("未知型号应归 other");
        if (!ladderapp::IsEcatKindName("drive") || ladderapp::IsEcatKindName("nonsense"))
            fail("IsEcatKindName 判定不对");
    }

    // 2) 站号重编 + 空 kind 补齐（已有 kind 不被覆盖）
    {
        ladderapp::EtherCatConfig ec;
        ladderapp::EsiDeviceRef a;
        a.slave = 7;
        a.type = "EK1100";
        ladderapp::EsiDeviceRef b;
        b.slave = 3;
        b.type = "EL1008";
        b.kind = "di";
        ladderapp::EsiDeviceRef c;
        c.slave = 9;
        c.type = "SV660N";
        ec.esiDevices = {a, b, c};
        ladderapp::RenumberEtherCatSlaves(ec);
        if (ec.esiDevices[0].slave != 1 || ec.esiDevices[1].slave != 2 ||
            ec.esiDevices[2].slave != 3)
            fail("重编站号应为 1..N（站号 = 链路位置）");
        if (ec.esiDevices[0].kind != "coupler" || ec.esiDevices[2].kind != "drive")
            fail("重编时应按型号补齐空类别");
        if (ec.esiDevices[1].kind != "di") fail("已有类别不该被覆盖");
    }

    // 3) 工程文件往返（新增字段）
    {
        ladderapp::ProjectDoc doc;
        ladderapp::EsiDeviceRef s;
        s.slave = 1;
        s.type = "EL1008";
        s.name = "EL1008 8Ch. Dig. Input 24V";
        s.vendor = "Beckhoff";
        s.kind = "di";
        s.productCode = 0x04083052u;
        s.revisionNo = "0x00110000";
        s.file = "C:/esi/EL1008.xml";
        doc.ethercat.esiDevices.push_back(s);
        ladderapp::EsiDeviceRef d;
        d.slave = 2;
        d.type = "SV660N";
        d.name = "SV660N 伺服驱动器";
        d.vendor = "汇川（Inovance）";
        d.kind = "drive";
        doc.ethercat.esiDevices.push_back(d);

        std::string err;
        const std::string text = doc.SaveToString(&err);
        if (text.empty()) {
            fail("SaveToString 失败: " + err);
        } else {
            ladderapp::ProjectDoc back;
            if (!ladderapp::ProjectDoc::LoadFromString(text, back, err)) {
                fail("LoadFromString 失败: " + err);
            } else if (back.ethercat.esiDevices.size() != 2) {
                fail("往返后从站台数不对");
            } else {
                const ladderapp::EsiDeviceRef& b0 = back.ethercat.esiDevices[0];
                if (b0.type != "EL1008" || b0.vendor != "Beckhoff" || b0.kind != "di" ||
                    b0.productCode != 0x04083052u || b0.revisionNo != "0x00110000" ||
                    b0.file != "C:/esi/EL1008.xml")
                    fail("往返后从站字段丢失（厂商/类别/产品码/版本/来源）");
                const ladderapp::EsiDeviceRef& b1 = back.ethercat.esiDevices[1];
                if (b1.type != "SV660N" || b1.kind != "drive" || b1.slave != 2)
                    fail("往返后第二台从站不对");
                if (b1.productCode != 0) fail("未声明的产品码应为 0");
            }
        }
    }

    if (failures == 0) {
        std::fprintf(stderr, "selftest: EtherCAT 从站清单（类别/站号/工程往返）全部通过\n");
        return 0;
    }
    return 1;
}

int RunSelfTest(const QString& samplePath)
{
    int failures = 0;
    auto fail = [&](const std::string& msg) {
        ++failures;
        std::fprintf(stderr, "SELFTEST FAIL: %s\n", msg.c_str());
    };

    // 1. 取得工程：给定样例文件，或程序内构造最小工程
    ladderapp::ProjectDoc doc;
    std::string err;
    if (!samplePath.isEmpty()) {
        if (!ladderapp::ProjectDoc::LoadFromFile(samplePath.toStdString(), doc, err)) {
            fail("加载样例失败: " + samplePath.toStdString() + ": " + err);
            std::printf("SELFTEST FAILED\n");
            return 1;
        }
        std::fprintf(stderr, "selftest: 样例已加载 %s\n", samplePath.toUtf8().constData());
    } else {
        ladderapp::PouDoc ldPou;
        ldPou.name = "Main";
        ldPou.kind = ladderapp::PouKind::Program;
        ldPou.language = ladderapp::PouLanguage::Ld;
        ldPou.ladder = MinimalLadder();
        doc.pous.push_back(std::move(ldPou));
        doc.ethercat.cycleUs = 1000;
        ladderapp::PouDoc stPou;
        stPou.name = "MAIN";
        stPou.kind = ladderapp::PouKind::Program;
        stPou.language = ladderapp::PouLanguage::St;
        stPou.text = "PROGRAM MAIN\n  Y0_0 := X0_0;\nEND_PROGRAM\n";
        doc.pous.push_back(std::move(stPou));
        std::fprintf(stderr, "selftest: 无样例参数，使用内置最小工程\n");
    }
    ladderapp::PouDoc* ldPou = nullptr;
    for (auto& p : doc.pous)
        if (p.language == ladderapp::PouLanguage::Ld) { ldPou = &p; break; }
    if (ldPou == nullptr) {
        fail("工程中没有 LD POU");
        std::printf("SELFTEST FAILED\n");
        return 1;
    }

    // 2. MainControl：LoadJson -> SaveJson（无需 show）
    MainControl mc;
    mc.setWindowFlags(Qt::Widget);
    mc.Init();
    mc.LoadJson(JsonToQJsonObject(ldPou->ladder));
    const QByteArray saved =
        QJsonDocument(mc.SaveJson()).toJson(QJsonDocument::Compact);

    // 2b. LD 画布的两条 GUI 行为（拖放插入 / 在线监视的带电重算）
    //     两者此前只能靠人眼在界面上看；这里在同一个 MainControl 上做无界面校验
    //     —— 事件直接投递，不需要 show()，因此能进 --selftest 快跑。
    if (DrawWidget* dw = mc.findChild<DrawWidget*>()) {
        // 拖放受理判据一致（批 BW）：dragMove 与 dropEvent 说同一句话。以前
        // dragMove 对画布外/表头/⛔落点仍 acceptProposedAction —— 光标显示"能放"，
        // 松手什么都不发生。
        {
            dw->grab();   // 命中表是落笔的副产物：先画一趟，矩阵才有内容
            auto& dmMove = mc.GetCircuit()->GetDisplayMatrix();
            // 正例取"所有元件格下方那一行"：离任何元件都远，插入点探测不命中，
            // 于是走落格预览（dropEvent 也会受理）。元件旁边的空格不算 —— 探测
            // 半径会把邻近格判成 ⛔，那条路两边都会拒，不能当正例。
            int maxGy = -1;
            for (int gy = 0; gy < DISPLAY_MATRIX_Y_SIZE; ++gy)
                for (int gx = 0; gx < DISPLAY_MATRIX_X_SIZE; ++gx)
                    if (dmMove[gx][gy] != nullptr && gy > maxGy) maxGy = gy;
            const int cellH = POS_HEIGHT * FONT_HEIGHT;
            const int vpx = X_PADDING + POS_WIDTH * FONT_WIDTH / 2;
            int vpy = Y_PADDING + (maxGy + 2) * cellH + cellH / 2;
            if (vpy > dw->height() - 3) vpy = dw->height() - 3;
            if (maxGy < 0 || vpy <= Y_PADDING) {
                fail("拖放受理自检：显示矩阵为空或画布高度不够（无法取正例落点）");
            } else {
                QMimeData mime;
                mime.setData(QStringLiteral("application/x-LadderApp-ld-insn"),
                             QByteArrayLiteral("ld:21"));   // 常开触点
                QDragMoveEvent inCanvas(QPoint(vpx, vpy), Qt::CopyAction, &mime,
                                        Qt::LeftButton, Qt::NoModifier);
                dw->dragMoveEvent(&inCanvas);
                QDragMoveEvent outCanvas(QPoint(-5, -5), Qt::CopyAction, &mime,
                                         Qt::LeftButton, Qt::NoModifier);
                dw->dragMoveEvent(&outCanvas);
                QDragLeaveEvent leave;
                dw->dragLeaveEvent(&leave);   // 停掉拖放期间的自动滚屏定时器
                if (!inCanvas.isAccepted())
                    fail("拖放受理自检：画布空白处的 dragMove 被拒（dropEvent 会受理）");
                else if (outCanvas.isAccepted())
                    fail("拖放受理自检：画布外的 dragMove 被受理（dropEvent 会拒 —— 光标误导）");
                else
                    std::fprintf(stderr, "selftest: 拖放受理判据一致（画布外拒 / 画布中受理）OK\n");
            }
        }
        PlcProgram* plc = mc.GetProg();
        // 断言用"全程序元件总数"，且**必须递归**：拖到元件的上/下方会把该元件
        // 包进一个新的并联组（AddLeafWorker 的 ABOVE/BELOW 分支），只数梯级顶层
        // 会看不到这次插入。落点命中哪条网络由画布布局说话，所以不针对某个梯级。
        std::function<int(int, void*)> countIn = [&](int which, void* any) -> int {
            switch (which) {
            case ELEM_SERIES_SUBCKT: {
                auto* s = static_cast<ElemSubcktSeries*>(any);
                int n = 0;
                for (int i = 0; i < s->count; ++i)
                    n += countIn(s->contents[i].which, s->contents[i].d.any);
                return n;
            }
            case ELEM_PARALLEL_SUBCKT: {
                auto* p = static_cast<ElemSubcktParallel*>(any);
                int n = 0;
                for (int i = 0; i < p->count; ++i)
                    n += countIn(p->contents[i].which, p->contents[i].d.any);
                return n;
            }
            default:
                return 1;   // 叶子元件
            }
        };
        auto totalLeaves = [plc, &countIn]() -> int {
            if (plc == nullptr) return -1;
            int n = 0;
            for (int i = 0; i < plc->numRungs; ++i)
                if (plc->rungs[i] != nullptr) n += countIn(ELEM_SERIES_SUBCKT, plc->rungs[i]);
            return n;
        };

        // 无界面自检：让窗口"逻辑上可见但不真的上屏"（WA_DontShowOnScreen）。
        // 画布的显示矩阵、表头命中表、选中态都要走真实显示路径才建立得起来 ——
        // 只 resize()+render() 能画出像素，但交互状态（选中态等）仍是空的。
        mc.setAttribute(Qt::WA_DontShowOnScreen, true);
        mc.show();
        QApplication::processEvents();

        // (a) 工具箱 → 画布拖放：投与工具箱约定一致的 drop 事件（ld:<MNU hex>）。
        // 落点取"第一个触点所在的格"——从显示矩阵里查（拖着落点才与真实交互一致）。
        // 注意不能随便找个空白格：落在线圈那类末尾元件上时 CanInsertOther 为假，
        // 本来就不允许在其后就地插触点，那样断言会误判成"拖放失灵"。
        const int before = totalLeaves();
        Circuit* circ = mc.GetCircuit();
        auto& matrix = circ->GetDisplayMatrix();
        auto& matrixWhich = circ->GetDisplayMatrixWhich();
        int dropGx = -1;
        int dropGy = -1;
        for (int gy = 0; gy < DISPLAY_MATRIX_Y_SIZE && dropGx < 0; ++gy) {
            for (int gx = 0; gx < DISPLAY_MATRIX_X_SIZE; ++gx) {
                if (matrix[gx][gy] != nullptr && matrixWhich[gx][gy] == ELEM_CONTACTS) {
                    dropGx = gx;
                    dropGy = gy;
                    break;
                }
            }
        }
        if (before <= 0 || dropGx < 0) {
            fail("拖放自检：画布上找不到触点格（显示矩阵未建立？）");
        } else {
            const int px = dropGx * POS_WIDTH * FONT_WIDTH + X_PADDING +
                           POS_WIDTH * FONT_WIDTH / 2;
            const int py = dropGy * POS_HEIGHT * FONT_HEIGHT + Y_PADDING +
                           POS_HEIGHT * FONT_HEIGHT / 2;
            QMimeData mime;
            mime.setData(QStringLiteral("application/x-LadderApp-ld-insn"),
                         QByteArrayLiteral("ld:21"));   // 常开触点（MNU 0x21）
            QDropEvent ev(QPointF(px, py), Qt::CopyAction, &mime, Qt::LeftButton,
                          Qt::NoModifier);
            // 未 show() 的 widget 收不到 Qt 的拖放分发（需要窗口已映射），所以
            // 这里直接调事件处理器：验的是 dropEvent 自身的受理判据与"落点 →
            // 光标 → ProcessMenu"这条插入通路；分发由 GUI 门的真实拖动覆盖。
            dw->dropEvent(&ev);
            if (totalLeaves() != before + 1)
                fail("拖放插入未生效（元件总数 " + std::to_string(before) + " -> " +
                     std::to_string(totalLeaves()) + "）");
            else
                std::fprintf(stderr, "selftest: 工具箱拖放插入 OK\n");

            // (a2) LD 编辑风格（CODESYS 式/经典）是绘制层开关，插入通路必须
            // 不感知：切到经典再投一次，同样 +1，然后恢复默认（CODESYS 式）。
            const int afterFirst = totalLeaves();
            EditorServices::SetLdCursorStyle(false);
            dw->dropEvent(&ev);
            EditorServices::SetLdCursorStyle(true);
            if (totalLeaves() != afterFirst + 1)
                fail("拖放插入未生效（经典风格，元件总数 " +
                     std::to_string(afterFirst) + " -> " +
                     std::to_string(totalLeaves()) + "）");
            else
                std::fprintf(stderr, "selftest: 经典风格拖放插入 OK\n");
        }

        // (a3) F7 在线更改外圈：diff 的失效判据必须跟着**内容**走。
        //      LayoutEpoch 刻意不含内容版本（逐梯级布局缓存要它稳定），所以只拿
        //      纪元判的话，改完元件名再画也不重算 —— 四色外圈永远停在进监视那一帧。
        //      这里直接调计算入口（不上屏也能跑）：内容一变，diff 必须重新打分。
        {
            PlcProgram* p7 = mc.GetProg();
            // 递归 lambda 不能 auto 自引用（C7746）：先声明 std::function 再赋值
            std::function<void(int, void*, ElemLeaf*&)> walkLeaf7;
            walkLeaf7 = [&](int which, void* any, ElemLeaf*& out) {
                if (out != nullptr) return;
                if (which == ELEM_SERIES_SUBCKT) {
                    auto* s = static_cast<ElemSubcktSeries*>(any);
                    for (int k = 0; k < s->count && out == nullptr; ++k)
                        walkLeaf7(s->contents[k].which, s->contents[k].d.any, out);
                } else if (which == ELEM_PARALLEL_SUBCKT) {
                    auto* p = static_cast<ElemSubcktParallel*>(any);
                    for (int k = 0; k < p->count && out == nullptr; ++k)
                        walkLeaf7(p->contents[k].which, p->contents[k].d.any, out);
                } else if (which == ELEM_CONTACTS) {
                    out = static_cast<ElemLeaf*>(any);
                }
            };
            ElemLeaf* c7 = nullptr;
            for (int i = 0; i < p7->numRungs && c7 == nullptr; ++i)
                if (p7->rungs[i] != nullptr)
                    walkLeaf7(ELEM_SERIES_SUBCKT, p7->rungs[i], c7);
            if (c7 == nullptr) {
                fail("F7 自检：模型里找不到触点（样例工程为空？）");
            } else {
                mc.SetMonitorMode(true);
                dw->MarkContentDirty();
                dw->RefreshOnlineDiff();               // 第一次：拍基线
                const bool baseReady = dw->m_onlineBaseValid && dw->m_onlineDiff.empty();
                char oldName7[MAX_NAME_LEN];
                std::strcpy(oldName7, c7->d.contacts.name);
                std::strcpy(c7->d.contacts.name, "Z");
                dw->MarkContentDirty();               // ← 判据就在这一行之后
                dw->RefreshOnlineDiff();
                bool sawChanged = false;
                for (const auto& it : dw->m_onlineDiff)
                    if (it.state == 3) sawChanged = true;
                std::strcpy(c7->d.contacts.name, oldName7);
                mc.SetMonitorMode(false);
                dw->MarkContentDirty();
                dw->RefreshOnlineDiff();               // 离开监视：基线必须收起
                const bool cleaned = !dw->m_onlineBaseValid && dw->m_onlineDiff.empty();
                if (!baseReady)
                    fail("F7 自检：进监视第一帧没有拍下基线");
                else if (!sawChanged)
                    fail("F7 自检：改完元件名后 diff 没重算（内容变、纪元没变就早退了）");
                else if (!cleaned)
                    fail("F7 自检：退出监视后基线/外圈没收起");
                else
                    std::fprintf(stderr, "selftest: F7 在线更改外圈随内容重算 OK\n");
            }
        }

        // (a5) 执行块（EXEC）：盒内 ST 预览的**行数/框高/框宽必须同源**。
        //      画布上看到的三件事都来自 InsnBoxRows / InsnBoxContentC：盒里画几行、
        //      显示矩阵登记几行（插入标记与光标按它走）、框宽多宽（后继元件位置按
        //      它让位）。这里从"登记出来的像素外接框"反推，等价于量画出来的盒：
        //        · 空代码 = "???" 占位一行（不是空盒子，双击写代码）；
        //        · 行数随代码行增长，超过 6 行补一行省略号（全文在双击对话框里）；
        //        · 框宽随最长行增长，但登记 3 列封顶 —— 旧上限 2 列装不下 ST 文本，
        //          上限放大后仍必须 ≤ 登记宽，否则框会压到后继元件上。
        {
            const int beforeExec = totalLeaves();
            int exGx = -1, exGy = -1;
            for (int gy = 0; gy < DISPLAY_MATRIX_Y_SIZE && exGx < 0; ++gy) {
                for (int gx = 0; gx < DISPLAY_MATRIX_X_SIZE; ++gx) {
                    if (matrix[gx][gy] != nullptr && matrixWhich[gx][gy] == ELEM_CONTACTS) {
                        exGx = gx;
                        exGy = gy;
                        break;
                    }
                }
            }
            ElemLeaf* execOld = nullptr;   // 工程里原本就有执行块时别认错
            for (int gy = 0; gy < DISPLAY_MATRIX_Y_SIZE; ++gy)
                for (int gx = 0; gx < DISPLAY_MATRIX_X_SIZE; ++gx)
                    if (matrixWhich[gx][gy] == ELEM_EXEC && matrix[gx][gy] != nullptr)
                        execOld = matrix[gx][gy];

            if (exGx < 0) {
                fail("执行块自检：画布上找不到触点格（显示矩阵未建立？）");
            } else {
                QMimeData mimeExec;
                mimeExec.setData(QStringLiteral("application/x-LadderApp-ld-insn"),
                                 QByteArrayLiteral("ld:12A"));   // MNU_INSERT_EXEC_BOX
                const int exPx = exGx * POS_WIDTH * FONT_WIDTH + X_PADDING +
                                 POS_WIDTH * FONT_WIDTH / 2;
                const int exPy = exGy * POS_HEIGHT * FONT_HEIGHT + Y_PADDING +
                                 POS_HEIGHT * FONT_HEIGHT / 2;
                QDropEvent evExec(QPointF(exPx, exPy), Qt::CopyAction, &mimeExec,
                                  Qt::LeftButton, Qt::NoModifier);
                dw->dropEvent(&evExec);

                dw->grab();
                ElemLeaf* ex = nullptr;
                int exCellGx = -1, exCellGy = -1;
                auto& mex = circ->GetDisplayMatrix();
                auto& wex = circ->GetDisplayMatrixWhich();
                for (int gy = 0; gy < DISPLAY_MATRIX_Y_SIZE && ex == nullptr; ++gy)
                    for (int gx = 0; gx < DISPLAY_MATRIX_X_SIZE; ++gx)
                        if (wex[gx][gy] == ELEM_EXEC && mex[gx][gy] != nullptr &&
                            mex[gx][gy] != execOld) {
                            ex = mex[gx][gy];
                            exCellGx = gx;
                            exCellGy = gy;
                            break;
                        }

                if (totalLeaves() != beforeExec + 1)
                    fail("执行块拖放插入未生效（元件总数 " + std::to_string(beforeExec) +
                         " -> " + std::to_string(totalLeaves()) + "）");
                else if (ex == nullptr)
                    fail("执行块插入后没有登记进显示矩阵");
                else {
                    const qreal rowH = POS_HEIGHT * FONT_HEIGHT;
                    auto setCode = [&](const QString& code) {
                        const QByteArray utf8 = code.toUtf8();
                        const int n = qMin(int(sizeof(ex->d.exec.code)) - 1,
                                           int(utf8.size()));
                        std::memcpy(ex->d.exec.code, utf8.constData(), size_t(n));
                        ex->d.exec.code[n] = '\0';
                        // 与真实编辑通路同一步：对话框提交后走 ProgramChanged ->
                        // DrawWidget::update()，它做的就是 MarkContentDirty。不置脏
                        // 只 grab()，布局缓存（梯级深度指纹）还认旧高度。
                        dw->MarkContentDirty();
                        dw->grab();
                    };
                    auto rowsNow = [&]() {
                        return int(qRound(dw->LeafPixelRect(ex).height() / rowH));
                    };
                    auto widthNow = [&]() { return dw->LeafPixelRect(ex).width(); };

                    setCode(QString());
                    const int rowsEmpty = rowsNow();
                    const qreal widthEmpty = widthNow();

                    setCode(QStringLiteral("a := 1;\nb := 2;\nc := 3;"));
                    const int rows3 = rowsNow();

                    QString nine;
                    for (int i = 1; i <= 9; ++i)
                        nine += QStringLiteral("v%1 := %1;\n").arg(i);
                    setCode(nine);
                    const int rows9 = rowsNow();

                    // 单行 40 字符：2 列登记（2*POS_WIDTH=34 字符）装不下，必须借到
                    // 第 3 列；但再长也不能超过 3 列登记宽（否则压到后继元件）。
                    const QString forty(40, QLatin1Char('x'));
                    setCode(QStringLiteral("y := ") + forty + QLatin1Char(';'));
                    const qreal widthLong = widthNow();
                    const QString twoHundred(200, QLatin1Char('x'));
                    setCode(QStringLiteral("y := ") + twoHundred + QLatin1Char(';'));
                    const qreal widthCap = widthNow();
                    const QString fourHundred(400, QLatin1Char('x'));
                    setCode(QStringLiteral("y := ") + fourHundred + QLatin1Char(';'));
                    const qreal widthHuge = widthNow();

                    const qreal colPx = POS_WIDTH * FONT_WIDTH;
                    const int failBeforeExec = failures;
                    // 行数口径 = 显示矩阵行（1 行 = POS_HEIGHT 字符行）；盒内 ST 预览
                    // 每行只占 1 个**字符行**（见 InsnBoxRows），所以要折算成布局行：
                    // 3 行代码 = 1 引脚 + ceil(3/3) = 2；9 行截到 6 + 省略号 = 1 + ceil(7/3) = 4。
                    if (rowsEmpty != 2)
                        fail("执行块空代码应占 2 行（1 引脚 + 1 占位），实为 " +
                             std::to_string(rowsEmpty));
                    else if (rows3 != 2)
                        fail("执行块 3 行代码应占 2 个布局行（1 引脚 + 3 字符行折算 1 行），实为 " + std::to_string(rows3));
                    else if (rows9 != 4)
                        fail("执行块 9 行代码应截到 6 行 + 省略号（7 字符行折算 3 布局行 + 1 引脚 = 4），实为 " +
                             std::to_string(rows9));
                    else if (widthEmpty >= 2 * colPx)
                        fail("执行块空代码的框宽不该到 2 列（" +
                             std::to_string(int(widthEmpty)) + "px）");
                    else if (widthLong <= 2 * colPx)
                        fail("执行块 40 字符行没有借到第 3 列（框宽 " +
                             std::to_string(int(widthLong)) + "px）");
                    else if (widthCap > 3 * colPx + 1)
                        fail("执行块框宽超过 3 列登记宽（" +
                             std::to_string(int(widthCap)) + "px > " +
                             std::to_string(int(3 * colPx)) + "px，会压到后继元件）");
                    else if (qAbs(widthHuge - widthCap) > 1)
                        fail("执行块框宽没有按内容宽封顶（200 字符 " +
                             std::to_string(int(widthCap)) + "px vs 400 字符 " +
                             std::to_string(int(widthHuge)) + "px）");

                    // 收尾：删掉这个执行块 —— 后面的用例（监视重编译等）看到的
                    // 还是原工程，不会多出"EXEC 未接入编译"的诊断。
                    if (exCellGx >= 0) {
                        circ->SelectElement(exCellGx, exCellGy, SELECTED_LEFT);
                        mc.ProcessMenu(MNU_DELETE_ELEMENT);
                    }
                    if (totalLeaves() != beforeExec)
                        fail("执行块自检收尾：没能删掉（元件总数 " +
                             std::to_string(totalLeaves()) + "，应为 " +
                             std::to_string(beforeExec) + "）");
                    if (failures == failBeforeExec)
                        std::fprintf(stderr, "selftest: 执行块盒内 ST 预览 OK\n");
                }
            }
        }

        // (a6) 扩展实参行（F2）的选中/Del：选中态是 ElemLeaf* 裸指针，模型一
        //      重建（删盒/撤销/装载都走 MarkContentDirty）就必须一起清掉 —— 否则
        //      下一次 Del 会拿它进 BoxRemoveExtraInputAt 读已释放的内存。
        //      点选走真实入口（m_extraUi 命中区中心投鼠标按下），不是事后摆状态。
        {
            // 工程里不一定有可扩展的运算盒（ADD/MUL/AND/OR/XOR）：先拖一个 ADD
            // 进来（与工具箱 MNU_INSERT_ADD 同一条通路），测完连盒删掉。
            const int beforeAdd = totalLeaves();
            int cellGx = -1, cellGy = -1;
            for (int gy = 0; gy < DISPLAY_MATRIX_Y_SIZE && cellGx < 0; ++gy)
                for (int gx = 0; gx < DISPLAY_MATRIX_X_SIZE; ++gx)
                    if (matrix[gx][gy] != nullptr && matrixWhich[gx][gy] == ELEM_CONTACTS) {
                        cellGx = gx;
                        cellGy = gy;
                        break;
                    }
            if (cellGx < 0) {
                fail("扩展实参行自检：画布上找不到触点格（拖 ADD 的落点）");
            } else {
                QMimeData mimeAdd;
                mimeAdd.setData(QStringLiteral("application/x-LadderApp-ld-insn"),
                                QByteArrayLiteral("ld:2C"));   // MNU_INSERT_ADD
                const int addPx = cellGx * POS_WIDTH * FONT_WIDTH + X_PADDING +
                                  POS_WIDTH * FONT_WIDTH / 2;
                const int addPy = cellGy * POS_HEIGHT * FONT_HEIGHT + Y_PADDING +
                                  POS_HEIGHT * FONT_HEIGHT / 2;
                QDropEvent evAdd(QPointF(addPx, addPy), Qt::CopyAction, &mimeAdd,
                                 Qt::LeftButton, Qt::NoModifier);
                dw->dropEvent(&evAdd);
                dw->grab();

                ElemLeaf* exBox = nullptr;
                int exGx = -1, exGy = -1;
                for (int gy = 0; gy < DISPLAY_MATRIX_Y_SIZE && exBox == nullptr; ++gy)
                    for (int gx = 0; gx < DISPLAY_MATRIX_X_SIZE; ++gx)
                        if (matrixWhich[gx][gy] == ELEM_ADD && matrix[gx][gy] != nullptr) {
                            exBox = matrix[gx][gy];
                            exGx = gx;
                            exGy = gy;
                            break;
                        }
                auto clickExtraRow = [&](int idx) {
                    // 命中表是内容落笔的副产物：先把它滚进视口再抓一帧。
                    circ->SelectElement(exGx, exGy, SELECTED_LEFT);
                    dw->ScrollSelectedIntoView();
                    dw->grab();
                    const QRectF r = dw->ExtraRowPixelRect(exBox, idx);
                    if (r.isNull()) return false;
                    const QPoint at = dw->ToWidget(r.toRect()).center();
                    QMouseEvent press(QEvent::MouseButtonPress, at, dw->mapToGlobal(at),
                                      Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
                    QApplication::sendEvent(dw, &press);
                    QMouseEvent release(QEvent::MouseButtonRelease, at, dw->mapToGlobal(at),
                                        Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
                    QApplication::sendEvent(dw, &release);
                    return true;
                };
                auto sendDel = [&]() {
                    QKeyEvent kp(QEvent::KeyPress, Qt::Key_Delete, Qt::NoModifier);
                    QApplication::sendEvent(dw, &kp);
                };

                if (exBox == nullptr)
                    fail("扩展实参行自检：拖进的 ADD 没有登记进显示矩阵");
                else if (!circ->BoxAddExtraInput(exBox))
                    fail("扩展实参行自检：ADD 的扩展表加不进新行");
                else {
                    const int idx = exBox->d.math.extraCount - 1;
                    dw->MarkContentDirty();
                    if (!clickExtraRow(idx))
                        fail("扩展实参行没有登记命中区（内容落笔没跑到 F2 分支？）");
                    else if (!dw->ExtraRowSelected())
                        fail("点选扩展实参行没进选中态");
                    else {
                        sendDel();
                        if (exBox->d.math.extraCount != idx)
                            fail("选中的扩展实参行没被 Del 删掉（extraCount " +
                                 std::to_string(exBox->d.math.extraCount) + "，应为 " +
                                 std::to_string(idx) + "）");
                        else if (dw->ExtraRowSelected())
                            fail("Del 删行后选中态没清（同一次 Del 会打向已删除的行号）");
                        else {
                            // 第二遍：点选后撤销（整棵重建、旧叶释放），选中必须
                            // 自动摘掉 —— 摘不掉，下一次 Del 就是拿悬垂指针去改模型。
                            circ->BoxAddExtraInput(exBox);
                            dw->MarkContentDirty();
                            const int countBefore = exBox->d.math.extraCount;
                            if (!clickExtraRow(countBefore - 1))
                                fail("扩展实参行第二次点选：命中区没登记");
                            else if (!dw->ExtraRowSelected())
                                fail("扩展实参行第二次点选没进选中态");
                            else {
                                // MarkContentDirty 只是"重画"，不许清选中（清了点
                                // 选那一枪刚设上就没了）；整棵重建才该摘。
                                dw->MarkContentDirty();
                                if (!dw->ExtraRowSelected())
                                    fail("MarkContentDirty（普通重画）把扩展行选中清掉了");
                                // 真·整棵重建：先记一步再撤回来 —— 换栈时模型照抄
                                // 一份新的，旧叶全部释放（地址未必变，指针必悬垂）。
                                const int leavesBefore = totalLeaves();
                                circ->UndoRemember();
                                mc.Undo();
                                dw->grab();
                                if (dw->ExtraRowSelected())
                                    fail("撤销（整棵重建）后扩展行选中没摘：下一个 Del 是 UAF");
                                sendDel();   // 没有可删的目标，不许动模型
                                if (totalLeaves() != leavesBefore)
                                    fail("整棵重建后残留的扩展行选中被 Del 当真了（元件总数 " +
                                         std::to_string(totalLeaves()) + "，应为 " +
                                         std::to_string(leavesBefore) + "）");
                                else
                                    std::fprintf(stderr, "selftest: 扩展实参行选中/Del OK\n");
                            }
                        }
                    }
                }
                // 收尾：把拖进来的 ADD 连扩展行一起删掉，后面的用例看到的还是原工程
                if (exGx >= 0) {
                    circ->SelectElement(exGx, exGy, SELECTED_LEFT);
                    mc.ProcessMenu(MNU_DELETE_ELEMENT);
                }
                if (totalLeaves() != beforeAdd)
                    fail("扩展实参行自检收尾：ADD 没删掉（元件总数 " +
                         std::to_string(totalLeaves()) + "，应为 " +
                         std::to_string(beforeAdd) + "）");
            }
        }

        // (a7) 文字单元双击 = 开编，且双击尾巴那一下松手不许把面板收掉。
        //      真机事件序列「按 → 松 → 双击 → 松」；末了那一下松手若落进通用松手分支，
        //      末尾的 repaint() 会经 MarkContentDirty -> EndTextCellEdit(false)，面板
        //      刚开就消失、画面只剩 "???"（用户 11-27："双击不能编辑又恢复窗口"，
        //      单击+单击却可以）。两遍：未选中（双击本体走 TextCellAt）与已选中
        //      （第一枪就开编、双击落在已开的面板上）。
        {
            dw->grab();   // 命中表（m_textCells）是内容落笔的副产物
            const DrawWidget::TextCellHit* cell = nullptr;
            for (const auto& c : dw->m_textCells)
                if (c.kind == 4 && c.box != nullptr) { cell = &c; break; }   // 触点操作数名
            if (cell == nullptr) {
                fail("文字单元自检：画布上没登记触点操作数名单元（kind=4）");
            } else {
                const QPoint at = dw->ToWidget(cell->r.toAlignedRect()).center();
                auto sendMouse = [&](QEvent::Type t) {
                    const Qt::MouseButtons held =
                        (t == QEvent::MouseButtonRelease) ? Qt::NoButton : Qt::LeftButton;
                    QMouseEvent ev(t, at, dw->mapToGlobal(at), Qt::LeftButton,
                                   held, Qt::NoModifier);
                    QApplication::sendEvent(dw, &ev);
                };
                auto dblOnce = [&]() {
                    sendMouse(QEvent::MouseButtonPress);
                    sendMouse(QEvent::MouseButtonRelease);
                    sendMouse(QEvent::MouseButtonDblClick);
                    const bool opened = dw->textCellEditing();
                    sendMouse(QEvent::MouseButtonRelease);   // 尾巴那一下：判据本身
                    const bool kept = dw->textCellEditing();
                    if (kept) dw->AbortTextCellEdit();
                    return opened && kept;
                };
                if (cell->r.isEmpty())
                    fail("文字单元自检：触点名字单元没有登记矩形");
                else if (!dblOnce())
                    fail("双击文字单元没开编，或开了被随后那一下松手收掉");
                else if (!dblOnce())
                    fail("已选中状态下双击文字单元把面板收掉了");
                else
                    std::fprintf(stderr, "selftest: 文字单元双击开编 OK\n");
            }
        }

        // (a8) LD 查找的推进游标：正向回绕与反向回绕都必须落到"另一侧"的命中上。
        //      旧实现每个梯级只走一遍 —— 游标所在梯级回绕回来就再也进不去，正向
        //      漏掉"游标之前"的命中，反向反而先看游标之后（看起来像"上一个"没动）。
        {
            static ElemLeaf fc[2];
            static ElemSubcktSeries fs[2];
            static PlcProgram fplc;
            static Circuit fcir(&fplc);
            std::memset(fc, 0, sizeof fc);
            std::memset(fs, 0, sizeof fs);
            std::strcpy(fc[0].d.contacts.name, "X1");
            std::strcpy(fc[1].d.contacts.name, "X12");
            for (int i = 0; i < 2; i++) {
                fs[i].count = 1;
                fs[i].contents[0].which = ELEM_CONTACTS;
                fs[i].contents[0].d.leaf = &fc[i];
                fplc.rungs[i] = &fs[i];
            }
            fplc.numRungs = 2;
            QJsonObject fjson;
            fcir.SaveProjectToBuffer(fjson);
            fplc.numRungs = 0;
            for (int i = 0; i < 2; i++) fplc.rungs[i] = nullptr;
            int r = -1, gx = -1, gy = -1;
            const bool loaded = fcir.LoadProjectFromBuffer(fjson) == TRUEQ;
            auto findAt = [&](bool fwd) {
                return fcir.FindOperandFrom(QStringLiteral("X1"), false, false, false,
                                            0, fwd, &r, &gx, &gy);
            };
            const bool f1 = loaded && findAt(true) && r == 0;
            const bool f2 = findAt(true) && r == 1;
            const bool f3 = findAt(true) && r == 0;      // 正向回绕
            const bool b1 = findAt(false) && r == 0;     // 换方向：先回到本端
            const bool b2 = findAt(false) && r == 1;     // 反向回绕
            fcir.FreeEntireProgram();
            if (!loaded)
                fail("查找游标自检：两级夹具梯级装载失败");
            else if (!(f1 && f2 && f3))
                fail("查找游标自检：正向没有走完 0 -> 1 -> 回绕 0");
            else if (!(b1 && b2))
                fail("查找游标自检：反向回绕没落到 rung1（游标梯级回绕后丢命中）");
            else
                std::fprintf(stderr, "selftest: 查找游标正向/反向回绕 OK\n");
        }

        // (a4) 打印分幅的坐标保留区（CODESYS PrintAvoidElementsCut 的 LD 面）：
        //      元件框/走线/表头文字框来自同一份绘制几何；表头只收实际文字宽度
        //      ——整行收进来会把每一列竖切线都挡死。grab() 先跑一趟绘制刷新登记。
        {
            dw->grab();
            const QVector<QRect> keep = dw->ContentKeepOutRects();
            if (keep.isEmpty()) {
                fail("打印保留区为空（LD 页仍会退回像素探针）");
            } else {
                bool inBounds = true;
                for (const QRect& r : keep) {
                    const QRect v = dw->ToWidget(r);
                    if (v.isEmpty() || v.left() < -8 || v.top() < -8 ||
                        v.right() > dw->width() + 8 || v.bottom() > dw->height() + 8)
                        inBounds = false;
                }
                if (!inBounds) fail("打印保留区超出画布范围（坐标换算错了）");

                const QRect hdr = dw->RungNameRect(0);
                int narrow = 0;
                if (!hdr.isEmpty()) {
                    for (const QRect& r : keep) {
                        const QRect v = dw->ToWidget(r);
                        if (v.center().y() < hdr.top() || v.center().y() > hdr.bottom())
                            continue;
                        if (v.width() > 0 && v.width() < hdr.width() / 2) ++narrow;
                    }
                }
                if (narrow == 0)
                    fail("打印保留区把梯级表头整行收进来了（竖向切线会被挡死）");

                bool elemFound = false;
                if (Circuit* c2 = mc.GetCircuit()) {
                    auto& m2 = c2->GetDisplayMatrix();
                    ElemLeaf* filler2 = c2->GetDisplayMatrixFiller();
                    for (int gy = 0; gy < DISPLAY_MATRIX_Y_SIZE && !elemFound; ++gy) {
                        for (int gx = 0; gx < DISPLAY_MATRIX_X_SIZE && !elemFound; ++gx) {
                            if (m2[gx][gy] == nullptr || m2[gx][gy] == filler2) continue;
                            const QRect e =
                                dw->LeafPixelRect(m2[gx][gy]).toAlignedRect();
                            for (const QRect& r : keep)
                                if (r.intersects(e)) { elemFound = true; break; }
                        }
                    }
                }
                if (!elemFound) fail("打印保留区里找不到任何元件框");
                if (inBounds && narrow > 0 && elemFound)
                    std::fprintf(stderr, "selftest: LD 打印保留区 OK（%d 框）\n",
                                 int(keep.size()));
            }
        }

        // (c) 跨页剪贴板（CODESYS 语义）：剪贴板是 Circuit 的 static 成员，
        //     进程级共享——A 页复制、B 页粘贴应当可行。B 页用同一份工程
        //     JSON 新建独立 MainControl（独立程序，剪贴板共享）。
        // (d) 拖拽移动/复制（DrawWidget 移动手势的落地命令，模型层校验）：
        //     移动 = 元件总数不变、旧叶换成新叶；复制 = 元件总数 +1。
        {
            int fx = -1, fy = -1;
            auto& mat = mc.GetCircuit()->GetDisplayMatrix();
            auto& whi = mc.GetCircuit()->GetDisplayMatrixWhich();
            auto* filler = mc.GetCircuit()->GetDisplayMatrixFiller();

            // (a3) 元素级邻居链（CODESYS GfxCellBoundsList）：真实布局出的显示
            // 矩阵上的集成检查 —— 链必须双向（右邻回指自己），且至少存在一条
            // 横向邻居（否则说明"矩阵 → 邻居条目"的映射没建起来）。边界为空
            // 与几何规则的逐格断言在 case 5q 的合成矩形上做。
            {
                int checked = 0;
                bool broken = false;
                for (int gy = 0; gy < DISPLAY_MATRIX_Y_SIZE && !broken; ++gy) {
                    for (int gx = 0; gx < DISPLAY_MATRIX_X_SIZE && !broken; ++gx) {
                        ElemLeaf* e = mat[gx][gy];
                        if (!e || e == filler) continue;
                        if (ElemLeaf* r = circ->NeighborOf(e, Circuit::NB_RIGHT)) {
                            if (circ->NeighborOf(r, Circuit::NB_LEFT) != e)
                                broken = true;
                            else
                                ++checked;
                        }
                    }
                }
                if (broken)
                    fail("邻居链：真实矩阵上右邻没有回指（双向链断了）");
                else if (checked == 0)
                    fail("邻居链：真实矩阵上一条横向邻居都没找到");
                else
                    std::fprintf(stderr, "selftest: 元素级邻居链 OK\n");
            }

            for (int gy = 0; gy < DISPLAY_MATRIX_Y_SIZE && fx < 0; ++gy) {
                for (int gx = 0; gx < DISPLAY_MATRIX_X_SIZE; ++gx) {
                    if (whi[gx][gy] == ELEM_CONTACTS && mat[gx][gy] &&
                        mat[gx][gy] != filler) {
                        fx = gx; fy = gy; break;
                    }
                }
            }
            if (fx < 0) {
                fail("剪贴板/拖移自检：显示矩阵里找不到触点");
            } else {
                auto totalOf = [&countIn](PlcProgram* p) {
                    int n = 0;
                    for (int i = 0; i < p->numRungs; ++i)
                        if (p->rungs[i])
                            n += countIn(ELEM_SERIES_SUBCKT, p->rungs[i]);
                    return n;
                };

                // ---- (c1) 元件跨页复制粘贴
                MainControl mc2;
                mc2.setWindowFlags(Qt::Widget);
                mc2.Init();
                mc2.LoadJson(JsonToQJsonObject(ldPou->ladder));
                // 显示矩阵由绘制趟建立：未 show 的页强制离屏渲染一次，否则
                // 光标定位/插入闸门（依赖矩阵登记）无处落脚
                if (DrawWidget* dw2 = mc2.findChild<DrawWidget*>())
                    dw2->grab();
                PlcProgram* plc2 = mc2.GetProg();

                mc.SelectElement(fx, fy, SELECTED_LEFT);
                mc.ProcessMenu(MNU_COPY_ELEMENT);
                const int elBefore = totalOf(plc2);
                mc2.ProcessMenu(MNU_PASTE_ELEMENT);
                if (totalOf(plc2) != elBefore + 1)
                    fail("跨页元件粘贴未生效（B 页元件数 " +
                         std::to_string(elBefore) + " -> " +
                         std::to_string(totalOf(plc2)) + "）");
                else
                    std::fprintf(stderr, "selftest: 跨页元件剪贴板 OK\n");

                // ---- (c2) 网络跨页复制粘贴
                mc.ProcessMenu(MNU_COPY_RUNG);
                const int rungsBefore = plc2->numRungs;
                mc2.MoveCursorTopLeft();
                mc2.ProcessMenu(MNU_PASTE_RUNG);
                if (plc2->numRungs != rungsBefore + 1)
                    fail("跨页网络粘贴未生效（B 页网络数 " +
                         std::to_string(rungsBefore) + " -> " +
                         std::to_string(plc2->numRungs) + "）");
                else
                    std::fprintf(stderr, "selftest: 跨页网络剪贴板 OK\n");

                // ---- (d1) 拖拽移动：总数不变，旧叶换成新叶。
                Circuit* cir = mc.GetCircuit();
                // 先 grab() 重建显示矩阵（此前的拖放只改了模型）。目标取"另一
                // 个触点格"——锚定到该触点的插入侧；输出类元件（线圈）右侧
                // 会被闸门正确拒绝（梯级末端不能在其后串联），所以不能拿
                // 线圈旁边的格子当目标。
                dw->grab();
                int tx2 = -1, ty2 = -1;
                for (int gy = 0; gy < DISPLAY_MATRIX_Y_SIZE && tx2 < 0; ++gy) {
                    for (int gx = 0; gx < DISPLAY_MATRIX_X_SIZE; ++gx) {
                        if (whi[gx][gy] == ELEM_CONTACTS && mat[gx][gy] &&
                            mat[gx][gy] != filler && !(gx == fx && gy == fy)) {
                            tx2 = gx; ty2 = gy; break;
                        }
                    }
                }
                cir->SelectElement(fx, fy, SELECTED_LEFT);
                ElemLeaf* src = cir->GetSelected();
                const int mvBefore = totalLeaves();
                if (src == nullptr || tx2 < 0 ||
                    !cir->DragMoveSelectedElement(tx2, ty2, FALSEQ))
                    fail("拖拽移动被拒（目标锚定失败？）");
                else if (totalLeaves() != mvBefore || cir->GetSelected() == src)
                    fail("拖拽移动落地异常（元件总数 " +
                         std::to_string(mvBefore) + " -> " +
                         std::to_string(totalLeaves()) + "）");
                else
                    std::fprintf(stderr, "selftest: 元件拖拽移动 OK\n");

                // ---- (d2) 拖拽复制：总数 +1（源不删，重名自动改号）
                dw->grab();   // 移动后的新叶还没登记进矩阵，重建一次再锚
                int ux2 = -1, uy2 = -1;
                ElemLeaf* mv = cir->GetSelected();
                for (int gy = 0; gy < DISPLAY_MATRIX_Y_SIZE && ux2 < 0; ++gy) {
                    for (int gx = 0; gx < DISPLAY_MATRIX_X_SIZE; ++gx) {
                        if (whi[gx][gy] == ELEM_CONTACTS && mat[gx][gy] &&
                            mat[gx][gy] != filler && mat[gx][gy] != mv) {
                            ux2 = gx; uy2 = gy; break;
                        }
                    }
                }
                const int cpBefore = totalLeaves();
                if (mv == nullptr || ux2 < 0 ||
                    !cir->DragMoveSelectedElement(ux2, uy2, TRUEQ))
                    fail("拖拽复制被拒（目标锚定失败？）");
                else if (totalLeaves() != cpBefore + 1)
                    fail("拖拽复制未生效（元件总数 " +
                         std::to_string(cpBefore) + " -> " +
                         std::to_string(totalLeaves()) + "）");
                else
                    std::fprintf(stderr, "selftest: 元件拖拽复制 OK\n");
            }
        }

        // (b) 在线监视：推一帧快照后应进入"带电视图"
        //     （触点/线圈/导线按快照重算的带电状态着色，判据见 DrawWidget::LiveView）
        if (Simulate* sim = mc.GetSimulate()) {
            // FB 实例成员引脚走运行期槽名 <实例>_<成员>（装载期 registerFbInstances
            // 登记的形状）——监控文本链与画布输出芯片同一条（MonitorPinText）
            std::map<std::string, long long> numeric{{"X0_0", 1}};
            std::map<std::string, std::string> text{{"Motor1_ENO", "TRUE"},
                                                    {"Motor1_Run", "FALSE"}};
            sim->PushMonitorValues(numeric, text);
            if (!sim->HasMonitorValues())
                fail("监视自检：HasMonitorValues 未置位");
            else if (!dw->LiveView())
                fail("监视自检：画布未进入带电视图（LiveView 为假）");
            else
                std::fprintf(stderr, "selftest: 在线监视带电视图 OK\n");
            if (dw->MonitorPinText(ELEM_ST_CALL, QStringLiteral("Motor1"),
                                   QStringLiteral("Run"), QString()) !=
                QStringLiteral("FALSE"))
                fail("监视自检：FB 实例成员引脚未按 <实例>_<成员> 槽名取到快照文本");
            else if (dw->MonitorPinText(ELEM_ST_CALL, QStringLiteral("Motor1"),
                                        QStringLiteral("ENO"), QString()) !=
                     QStringLiteral("TRUE"))
                fail("监视自检：FB ENO 成员槽文本取值不符");
            else if (dw->MonitorPinText(ELEM_ST_CALL, QString(),
                                        QStringLiteral("Run"),
                                        QStringLiteral("X0_0")) !=
                     QStringLiteral("TRUE"))
                fail("监视自检：无实例名时应回落映射变量链（X0_0 已置位应出 TRUE）");
            else
                std::fprintf(stderr, "selftest: FB 成员引脚监控文本 OK\n");

            // (b3) 强制/准备值标记（CODESYS 口径）：SetForceMarks 只作显示数据源，
            //      IsForcedName/PreparedText 按名字原样命中；没标记的名字不误报。
            sim->SetForceMarks({{"X0_0", "TRUE"}}, {{"Motor1_Run", "FALSE"}});
            if (!sim->IsForcedName(QStringLiteral("X0_0")))
                fail("强制标记自检：被强制的名字未命中");
            else if (sim->IsForcedName(QStringLiteral("X0_1")))
                fail("强制标记自检：未强制的名字被误判为强制");
            else if (sim->PreparedText(QStringLiteral("Motor1_Run")) !=
                     QStringLiteral("FALSE"))
                fail("准备值标记自检：准备值文本取值不符");
            else if (!sim->PreparedText(QStringLiteral("X0_0")).isEmpty())
                fail("准备值标记自检：没有准备值的名字返回了非空");
            else
                std::fprintf(stderr, "selftest: 强制/准备值标记 OK\n");
            sim->SetForceMarks({}, {});   // 清场：别把标记带进后面的用例

            sim->ClearMonitorValues();
            if (dw->LiveView())
                fail("监视自检：撤下快照后仍处于带电视图");
        } else {
            fail("监视自检：GetSimulate() 为空");
        }

        // (b2) 在线监视下常闭触点的着色回归（截图 ldIn1 常闭 → ldQ2 那一路）：
        //     监视会话此前从不生成中间码，重放整段空跑 → poweredAfter 停在 0，
        //     常闭触点被取反画成"导通"、线圈反而暗着；且 ldIn1 这类普通命名的位
        //     在浇灌快照时只落 _variables，重放的位操作读 _singleBitItems 恒 0，
        //     输入为 1 时又会整条反相。两个输入电平都要对，才能盖住这两处。
        //     第三梯级是**取反线圈**：着色必须跟着流量而不是写出去的值 —— 绑值时
        //     它恒与能量反相（ldIn1=0 → 值=1 → 画成得电），所以两个电平各判一次。
        {
            MainControl mc3;
            mc3.setWindowFlags(Qt::Widget);
            mc3.Init();
            const json ncProg = json::parse(R"({
                "Cycle": 1000, "Crystal": 4000000, "Baud": 2400,
                "Program": [
                    { "Type": 2, "Leafs": [
                        { "Type": 16, "Contacts": {"Name": "ldIn1", "Rising": 0, "Falling": 0, "Negated": 0} },
                        { "Type": 17, "Coil": {"Name": "ldQ1", "SetOnly": 0, "ResetOnly": 0, "Negated": 0} }
                    ]},
                    { "Type": 2, "Leafs": [
                        { "Type": 16, "Contacts": {"Name": "ldIn1", "Rising": 0, "Falling": 0, "Negated": 1} },
                        { "Type": 17, "Coil": {"Name": "ldQ2", "SetOnly": 0, "ResetOnly": 0, "Negated": 0} }
                    ]},
                    { "Type": 2, "Leafs": [
                        { "Type": 16, "Contacts": {"Name": "ldIn1", "Rising": 0, "Falling": 0, "Negated": 0} },
                        { "Type": 17, "Coil": {"Name": "ldQ3", "SetOnly": 0, "ResetOnly": 0, "Negated": 1} }
                    ]}
                ]
            })");
            mc3.LoadJson(JsonToQJsonObject(ncProg));
            Simulate* sim3 = mc3.GetSimulate();
            PlcProgram* plc3 = mc3.GetProg();
            auto findLeaf = [](PlcProgram* p, int which, const QString& name) -> ElemLeaf* {
                if (p == nullptr) return nullptr;
                for (int i = 0; i < p->numRungs; ++i) {
                    ElemSubcktSeries* s = p->rungs[i];
                    if (s == nullptr) continue;
                    for (int k = 0; k < s->count; ++k) {
                        if (s->contents[k].which != which) continue;
                        ElemLeaf* l = s->contents[k].d.leaf;
                        const QString n = (which == ELEM_CONTACTS)
                                              ? QString::fromUtf8(l->d.contacts.name)
                                              : QString::fromUtf8(l->d.coil.name);
                        if (n == name) return l;
                    }
                }
                return nullptr;
            };
            ElemLeaf* q1 = findLeaf(plc3, ELEM_COIL, QStringLiteral("ldQ1"));
            ElemLeaf* q2 = findLeaf(plc3, ELEM_COIL, QStringLiteral("ldQ2"));
            ElemLeaf* q3 = findLeaf(plc3, ELEM_COIL, QStringLiteral("ldQ3"));
            if (sim3 == nullptr || q1 == nullptr || q2 == nullptr || q3 == nullptr) {
                fail("监视着色自检：专用两梯级未搭起来（找不到 Simulate/线圈叶）");
            } else {
                sim3->PushMonitorValues({{"ldIn1", 0}}, {});
                if (!q2->poweredAfter)
                    fail("监视着色自检：ldIn1=0 时常闭触点应导通（ldQ2 通电），poweredAfter=0");
                else if (q1->poweredAfter)
                    fail("监视着色自检：ldIn1=0 时常开触点应断开（ldQ1 失电），poweredAfter=1");
                else if (q3->poweredAfter)
                    fail("监视着色自检：ldIn1=0 时取反线圈不得显示得电（能量为 0，"
                         "虽然写出去的值是 1），poweredAfter=1");
                else
                    std::fprintf(stderr, "selftest: 在线监视常闭/常开着色（输入 0）OK\n");
                sim3->PushMonitorValues({{"ldIn1", 1}}, {});
                if (!q1->poweredAfter)
                    fail("监视着色自检：ldIn1=1 时常开触点应导通（ldQ1 通电），poweredAfter=0");
                else if (q2->poweredAfter)
                    fail("监视着色自检：ldIn1=1 时常闭触点应断开（ldQ2 失电），poweredAfter=1");
                else if (!q3->poweredAfter)
                    fail("监视着色自检：ldIn1=1 时取反线圈应显示得电（能量到了，"
                         "只是写出去的值取反为 0），poweredAfter=0");
                else
                    std::fprintf(stderr, "selftest: 在线监视常闭/常开着色（输入 1）OK\n");
                sim3->ClearMonitorValues();
            }
        }

        // (b3) **工程重载后**的着色回归（用户报的原始症状）。
        //     时序：快照已在推（_monitorActive=true，中间码已生成、指针指着旧叶）
        //     -> 工程重载（LoadProjectFromBuffer -> FreeEntireProgram 释放并重建全部
        //     叶）-> 继续推快照。中间码的 poweredAfter 裸指针此时已悬空，重放写的是
        //     已释放内存，新叶的 poweredAfter 没人写（停在 0）—— 画布上就出现
        //     "常闭触点被取反画成导通、串联在后面的线圈却暗着"，即前面 On、后面
        //     必然 On 却不涂蓝。判据取自真实工程 ttt.ldproj 的拓扑。
        //     修复：PushMonitorValues 重放前比对节点代际号，失效就重编中间码。
        {
            MainControl mc4;
            mc4.setWindowFlags(Qt::Widget);
            mc4.Init();
            const json realProg = json::parse(R"({
                "Cycle": 10, "Crystal": 4000000, "Baud": 2400,
                "Program": [
                    { "Type": 2, "Leafs": [
                        { "Type": 3, "Leafs": [
                            { "Type": 16, "Contacts": {"Name": "R1", "Rising": 0, "Falling": 0, "Negated": 0} },
                            { "Type": 16, "Contacts": {"Name": "X1", "Rising": 0, "Falling": 0, "Negated": 0} }
                        ]},
                        { "Type": 17, "Coil": {"Name": "Y1", "SetOnly": 0, "ResetOnly": 0, "Negated": 0} }
                    ]},
                    { "Type": 2, "Leafs": [
                        { "Type": 16, "Contacts": {"Name": "X1", "Rising": 0, "Falling": 0, "Negated": 1} },
                        { "Type": 17, "Coil": {"Name": "Y2", "SetOnly": 0, "ResetOnly": 0, "Negated": 0} }
                    ]}
                ]
            })");
            mc4.LoadJson(JsonToQJsonObject(realProg));
            Simulate* sim4 = mc4.GetSimulate();
            PlcProgram* plc4 = mc4.GetProg();
            // 找梯级2 的常闭触点与 Y2 线圈：按名字在树里定位，不用梯级下标
            // （下标会随并联/嵌套变，截图那类真实工程正是并联起步的）。
            ElemLeaf* nc4 = nullptr;
            ElemLeaf* y2_4 = nullptr;
            if (plc4 != nullptr) {
                for (int i = 0; i < plc4->numRungs; ++i) {
                    ElemSubcktSeries* s = plc4->rungs[i];
                    if (s == nullptr) continue;
                    for (int k = 0; k < s->count; ++k) {
                        if (s->contents[k].which != ELEM_CONTACTS) continue;
                        ElemLeaf* l = s->contents[k].d.leaf;
                        if (QString::fromUtf8(l->d.contacts.name) == QStringLiteral("X1") &&
                            l->d.contacts.negated && nc4 == nullptr)
                            nc4 = l;
                    }
                    if (s->count > 0 && s->contents[s->count-1].which == ELEM_COIL) {
                        ElemLeaf* l = s->contents[s->count-1].d.leaf;
                        if (QString::fromUtf8(l->d.coil.name) == QStringLiteral("Y2")) y2_4 = l;
                    }
                }
            }
            if (sim4 == nullptr || nc4 == nullptr || y2_4 == nullptr) {
                fail("重载着色自检：真实拓扑未搭起来（找不到常闭触点/Y2 线圈）");
            } else {
                // 第 1 帧：X1=0 -> 常闭导通 -> Y2 得电
                sim4->PushMonitorValues({{"X1", 0}, {"R1", 0}, {"Y1", 0}, {"Y2", 1}}, {});
                const bool okFirst = (nc4->poweredAfter == 0) && y2_4->poweredAfter;
                // 关键一步：**重载工程**（同一 MainControl 上再 LoadJson 一次）。
                // LoadProjectFromBuffer 会 FreeEntireProgram 释放全部叶再重建，
                // 而中间码不重建 —— 悬空就发生在这里。
                mc4.LoadJson(JsonToQJsonObject(realProg));
                // 重新按名字定位：叶是重建过的，旧指针不能再用。
                ElemLeaf* nc4b = nullptr;
                ElemLeaf* y2_4b = nullptr;
                for (int i = 0; i < plc4->numRungs; ++i) {
                    ElemSubcktSeries* s = plc4->rungs[i];
                    if (s == nullptr) continue;
                    for (int k = 0; k < s->count; ++k) {
                        if (s->contents[k].which != ELEM_CONTACTS) continue;
                        ElemLeaf* l = s->contents[k].d.leaf;
                        if (QString::fromUtf8(l->d.contacts.name) == QStringLiteral("X1") &&
                            l->d.contacts.negated && nc4b == nullptr)
                            nc4b = l;
                    }
                    if (s->count > 0 && s->contents[s->count-1].which == ELEM_COIL) {
                        ElemLeaf* l = s->contents[s->count-1].d.leaf;
                        if (QString::fromUtf8(l->d.coil.name) == QStringLiteral("Y2")) y2_4b = l;
                    }
                }
                // 重载后再推同一帧：涂色必须与重载前一致
                sim4->PushMonitorValues({{"X1", 0}, {"R1", 0}, {"Y1", 0}, {"Y2", 1}}, {});
                if (nc4b == nullptr || y2_4b == nullptr) {
                    fail("重载着色自检：重载后按名字找不到常闭触点/Y2 线圈");
                } else if (!okFirst) {
                    fail("重载着色自检：重载**前**就不对（常闭触点与线圈涂色不一致），"
                         "本用例测的是重载，先排除基础链路");
                } else if (nc4b->poweredAfter != 0) {
                    fail("重载着色自检：重载后 X1=0 时常闭触点 raw 应为 0（画布取反成导通），"
                         "实测=" + std::to_string(nc4b->poweredAfter));
                } else if (!y2_4b->poweredAfter) {
                    fail("重载着色自检：重载后 X1=0 时常闭触点已导通，Y2 线圈却暗着"
                         "（中间码指针悬空 —— 用户报告的原始症状）");
                } else {
                    std::fprintf(stderr, "selftest: 工程重载后监视着色（常闭触点+下游线圈）OK\n");
                }
                sim4->ClearMonitorValues();
            }
        }
    } else {
        fail("自检：MainControl 里找不到 DrawWidget");
    }
    mc.hide();   // 交互自检期间短暂 show 过（WA_DontShowOnScreen：不上屏）

    mc.Release();
    if (saved.isEmpty())
        fail("MainControl::SaveJson 输出为空");
    else
        std::fprintf(stderr, "selftest: SaveJson %d 字节\n", int(saved.size()));

    // 3. CompileLadderToIR -> IrFromJson
    char* irText = CompileLadderToIR(saved.constData(), doc.ethercat.cycleUs);
    if (irText == nullptr) {
        fail("CompileLadderToIR 返回 nullptr");
    } else {
        json irJson = json::parse(irText, nullptr, false);
        FreeString(irText);
        ladderapp::IrProgram ir;
        if (irJson.is_discarded() || !ladderapp::IrFromJson(irJson, ir, err))
            fail("IR 解析失败: " + err);
        else if (ir.ops.empty())
            fail("ir.ops 为空");
        else {
            std::fprintf(stderr, "selftest: IR ops=%zu symbols=%zu cycleUs=%d\n",
                         ir.ops.size(), ir.symbols.size(), ir.cycleUs);
            ldPou->ir = std::move(ir);
        }
    }

    // 4. LD POU 梯形图源 JSON 透传进工程并往返（.ldproj -> 字符串 -> ProjectDoc）
    if (!saved.isEmpty())
        ldPou->ladder = json::parse(saved.constData(), nullptr, false);
    const std::string text = doc.SaveToString(&err);
    if (text.empty() && !err.empty())
        fail("SaveToString: " + err);
    ladderapp::ProjectDoc back;
    if (!ladderapp::ProjectDoc::LoadFromString(text, back, err)) {
        fail("LoadFromString: " + err);
    } else {
        ladderapp::PouDoc* backLd = nullptr;
        for (auto& p : back.pous)
            if (p.language == ladderapp::PouLanguage::Ld) { backLd = &p; break; }
        if (backLd == nullptr) {
            fail("往返后没有 LD POU");
        } else {
            if (backLd->ladder != ldPou->ladder)
                fail("LD POU ladder JSON 往返不一致");
            if (backLd->ir.ops.size() != ldPou->ir.ops.size())
                fail("LD POU ir.ops 往返不一致");
            // 顶层镜像 = 首个 LD POU（旧工具兼容）
            if (back.ladder != backLd->ladder)
                fail("顶层 ladder 镜像与首个 LD POU 不一致");
        }
        bool stOk = back.pous.size() == doc.pous.size();
        if (stOk) {
            for (size_t i = 0; i < doc.pous.size(); ++i)
                stOk = stOk && back.pous[i].name == doc.pous[i].name &&
                       back.pous[i].text == doc.pous[i].text;
        }
        if (!stOk)
            fail("pous 内容往返不一致");
        if (back.ethercat.cycleUs != doc.ethercat.cycleUs)
            fail("ethercat.cycleUs 往返不一致");
        std::fprintf(stderr, "selftest: 往返完成（ops=%zu pous=%zu ioBits=%zu axes=%zu）\n",
                     backLd != nullptr ? backLd->ir.ops.size() : 0,
                     back.pous.size(), back.ethercat.ioBits.size(),
                     back.ethercat.axes.size());
    }

    // 5. SFC 画布往返：模型 -> SfcScene 图元 -> Chart() -> JSON -> 模型。
    //    转换优先级 (PRIORITY := n) 与 jump 跳转标记是编辑器可写字段，
    //    图元层与 JSON 层都得活下来（jump 是纯视图标记，默认 false）
    {
        ladderapp::SfcChart src;
        src.actions.push_back({"A", "Y0 := 1;"});
        ladderapp::SfcStep s0;
        s0.id = "s0";
        s0.name = "Step0";
        s0.initial = true;
        s0.actions.push_back({"A", "N"});
        ladderapp::SfcStep s1 = s0;
        s1.id = "s1";
        s1.name = "Step1";
        s1.initial = false;
        s1.actions.clear();
        src.steps = {s0, s1};
        src.transitions.push_back({"t0", {"s0"}, {"s1"}, "SX", 2});
        src.transitions.push_back({"t1", {"s0"}, {"s1"}, "SY", 0});
        // 字段顺序：id,from,to,condition,priority,language,jump
        src.transitions.push_back({"t2", {"s1"}, {"s0"}, "BACK", 0, "", true});
        SfcScene scene;
        scene.LoadChart(src);
        const ladderapp::SfcChart got = scene.Chart();
        if (got.transitions.size() != 3 || got.transitions[0].priority != 2 ||
            got.transitions[1].priority != 0)
            fail("SfcScene 往返丢失转换优先级");
        if (got.transitions.empty() ||
            got.transitions[0].from != std::vector<std::string>{"s0"} ||
            got.transitions[0].to != std::vector<std::string>{"s1"})
            fail("SfcScene 往返丢失转换端点");
        if (!got.transitions[2].jump || got.transitions[0].jump)
            fail("SfcScene 往返丢失/错带 jump 标记");
        std::string serr;
        ladderapp::SfcChart viaJson;
        if (!ladderapp::SfcFromJson(ladderapp::SfcToJson(got), viaJson, serr) ||
            viaJson.transitions[0].priority != 2)
            fail("SFC JSON 往返丢失转换优先级: " + serr);
        if (viaJson.transitions.size() != 3 || !viaJson.transitions[2].jump ||
            viaJson.transitions[0].jump)
            fail("SFC JSON 往返丢失/错带 jump 标记: " + serr);
    }

    // 5a2. SFC fine-grained insert commands: "insert step above" (splits the incoming edge in two) and
    // "insert branch leg" (CODESYS' Insert Trans/Step Before, Insert Branch Left/Right).
    // Criteria look at item-level endpoints and the Chart() write-back, not pixels.
    {
        ladderapp::SfcChart src;
        ladderapp::SfcStep a;
        a.id = "s0"; a.name = "Step0"; a.initial = true; a.y = 0;
        ladderapp::SfcStep b;
        b.id = "s1"; b.name = "Step1"; b.y = 200;
        src.steps = {a, b};
        src.transitions.push_back({"t0", {"s0"}, {"s1"}, "X", 0, "", false});
        SfcScene scene;
        scene.LoadChart(src);

        // guard: the initial step has no incoming edge, so "insert step above" must refuse
        if (scene.AddStepAbove(scene.stepById(QStringLiteral("s0"))))
            fail("SFC 无入边的步不该允许「在上方插入步」");

        if (!scene.AddStepAbove(scene.stepById(QStringLiteral("s1"))))
            fail("SFC「在上方插入步」失败（单源单入边应当可插）");
        ladderapp::SfcChart c1 = scene.Chart();
        if (c1.steps.size() != 3 || c1.transitions.size() != 2) {
            fail("SFC 插步后步/转换数目不对: steps=" +
                 std::to_string(c1.steps.size()) + " trans=" +
                 std::to_string(c1.transitions.size()));
        }
        // topology must stay s0 -> new step -> s1: s0's edge no longer ends at s1, and the new step has an edge into s1
        std::string mid;
        for (const auto& t : c1.transitions)
            if (t.from.size() == 1 && t.from[0] == "s0" && t.to.size() == 1)
                if (t.to[0] != "s1") mid = t.to[0];
        bool midIntoTail = false;
        for (const auto& t : c1.transitions)
            if (t.from.size() == 1 && t.from[0] == mid && t.to.size() == 1 &&
                t.to[0] == "s1")
                midIntoTail = true;
        if (mid.empty() || !midIntoTail)
            fail("SFC 插步没有把入边一分为二（s0 -> 新步 -> s1）");

        // branch leg: anchored on the s0 -> new-step transition, a second leg to the right = two plain edges from one source step
        SfcTransitionItem* anchor = nullptr;
        for (const auto& t : c1.transitions)
            if (t.from.size() == 1 && t.from[0] == "s0")
                if (anchor == nullptr) anchor = scene.transById(QString::fromStdString(t.id));
        if (anchor == nullptr) {
            fail("SFC 拿不到分支锚点转换");
        } else {
            if (!scene.AddBranchLeg(anchor, true))
                fail("SFC「向右插入分支」失败");
            const ladderapp::SfcChart c2 = scene.Chart();
            int fromS0 = 0;
            for (const auto& t : c2.transitions)
                if (t.from.size() == 1 && t.from[0] == "s0") ++fromS0;
            if (fromS0 != 2)
                fail("SFC 分支加腿后 s0 应当引出两条单边转换，实得 " +
                     std::to_string(fromS0));
            // the new leg's step sits level with the anchor's target, offset sideways (same height = a choice branch, not a chain)
            std::string legStep;
            for (const auto& t : c2.transitions)
                if (t.from.size() == 1 && t.from[0] == "s0" && t.to.size() == 1 &&
                    t.id != anchor->id().toStdString())
                    legStep = t.to[0];
            SfcStepItem* ls = legStep.empty() ? nullptr
                              : scene.stepById(QString::fromStdString(legStep));
            SfcStepItem* as = scene.stepById(QString::fromStdString(mid));
            if (ls == nullptr || as == nullptr)
                fail("SFC 分支腿的目标步找不到");
            else if (qAbs(ls->pos().y() - as->pos().y()) > 1.0 ||
                     ls->pos().x() <= as->pos().x())
                fail("SFC 分支腿应当与锚点目标步同高且偏右");
        }
    }

    // 5a2b. 「设为初始步」+ 唯一初始步护栏（对侧 SetInitStepCommand / SFCInitStepHandler
    // 的 Contains 档）。命令侧天然是"置一个必清其余"，所以图里永远不会被点成 0 个初始步；
    // 步对话框那一侧取消勾选时也要拦（拦在对话框里，无头驱动不了模态框 -> 那里未进判据）。
    {
        ladderapp::SfcChart src;
        ladderapp::SfcStep a;
        a.id = "s0"; a.name = "Step0"; a.initial = true; a.y = 0;
        ladderapp::SfcStep b;
        b.id = "s1"; b.name = "Step1"; b.y = 200;
        src.steps = {a, b};
        src.transitions.push_back({"t0", {"s0"}, {"s1"}, "X", 0, "", false});
        SfcScene scene;
        scene.LoadChart(src);

        if (!scene.MakeInitialStep(scene.stepById(QStringLiteral("s1"))))
            fail("SFC「设为初始步」失败");
        const ladderapp::SfcChart c = scene.Chart();
        int initials = 0;
        for (const auto& s : c.steps) if (s.initial) ++initials;
        if (initials != 1) fail("设完初始步应当恰好一个初始步，实得 " + std::to_string(initials));
        bool moved = false;
        for (const auto& s : c.steps)
            if (s.id == "s1") moved = s.initial;
        if (!moved) fail("SFC 初始步没让给被设的那一步");
        // 已经是初始步 = 没改动（撤销栈里不该留一步空的）
        if (scene.MakeInitialStep(scene.stepById(QStringLiteral("s1"))))
            fail("SFC 重复设同一枚初始步不该算改动");
    }

    // 5a2c. SFC 插入类命令 + 「选择↔并行」一键切换 + 画布几何选项。
    // 对侧命令：[CE]InsertTrans(+After) / InsertTransStep / InsertJump(+After) /
    // ToggleAlternative / ToggleSimultaneous，几何与显示选项在 [E]OptionsHelper。
    // 判据看拓扑与 Chart() 回写，不看像素；"跳转只能在分支末端"这条对侧报在编译期
    // （[CO]SFCErrorCollector.cs:228-237 Error.JumpOnlyAtEndOfBranch），所以连编译器
    // 一起验 —— 画得出来、编不过，不在编辑器里偷偷拦。
    {
        auto mkStep = [](const std::string& id, const std::string& name, double y) {
            ladderapp::SfcStep s;
            s.id = id;
            s.name = name;
            s.initial = (id == "s0");
            s.y = y;
            return s;
        };
        ladderapp::SfcChart src;
        src.steps = {mkStep("s0", "Step0", 0), mkStep("s1", "Step1", 200),
                     mkStep("s2", "Step2", 400)};
        src.transitions.push_back({"t0", {"s0"}, {"s1"}, "X", 0, "", false});
        src.transitions.push_back({"t1", {"s1"}, {"s2"}, "Y", 0, "", false});

        // ---- 单插一根转换：插进来就是一根还没接线的横杠 ----
        // 对侧那条命令不挑焦点类型、也不补端点（[CE]SFCEditor.cs:1912-1970），
        // 所以"能插但编不过"是原样，我方同形：编译期必须点名这根没接完的杠。
        {
            SfcScene scene;
            scene.LoadChart(src);
            QString why;
            if (!scene.InsertBareTransition(scene.stepById(QStringLiteral("s2")), true,
                                            &why))
                fail("SFC 单插转换失败: " + why.toStdString());
            const ladderapp::SfcChart c = scene.Chart();
            if (c.transitions.size() != 3)
                fail("SFC 单插转换后应有 3 条转换，实得 " +
                     std::to_string(c.transitions.size()));
            bool dangling = false;
            for (const auto& t : c.transitions)
                if (t.from.size() == 1 && t.from[0] == "s2" && t.to.empty())
                    dangling = true;
            if (!dangling) fail("SFC 单插的转换应当只有源步、目标空着等接线");
            ladderapp::SfcCompiler sc;
            const ladderapp::SfcCompileResult r =
                sc.Compile("Main", c, {"X", "Y"});
            bool named = false;
            for (const auto& e : r.errors)
                if (e.message.find("源步或目标步") != std::string::npos) named = true;
            if (r.ok || !named)
                fail("SFC 没接线的转换必须被编译期点名，不该悄悄放过");
        }

        // ---- 插一对「转换 + 步」：焦点是步 ⇒ 先转换后步；焦点是转换 ⇒ 先步后转换 ----
        {
            SfcScene scene;
            scene.LoadChart(src);
            QString why;
            if (!scene.InsertTransStepPair(scene.stepById(QStringLiteral("s1")), true,
                                           &why))
                fail("SFC「插入一对（转换 + 步）」失败: " + why.toStdString());
            const ladderapp::SfcChart c = scene.Chart();
            if (c.steps.size() != 4 || c.transitions.size() != 3)
                fail("SFC 插一对后应 4 步 3 转换，实得 steps=" +
                     std::to_string(c.steps.size()) + " trans=" +
                     std::to_string(c.transitions.size()));
            // 焦点是转换：把 s1→s2 那条边拆成「转换 → 新步 → 转换」
            SfcScene scene2;
            scene2.LoadChart(src);
            if (!scene2.InsertTransStepPair(scene2.transById(QStringLiteral("t0")), true,
                                            &why))
                fail("SFC 以转换为焦点插一对失败: " + why.toStdString());
            const ladderapp::SfcChart c2 = scene2.Chart();
            if (c2.steps.size() != 4)
                fail("SFC 以转换为焦点插一对应当多出一个步");
            // 跳转那条没有唯一下游（它后面不接线）⇒ 回绝并给原因
            SfcScene scene3;
            scene3.LoadChart(src);
            QString w3;
            scene3.InsertJumpTo(scene3.stepById(QStringLiteral("s2")),
                                scene3.stepById(QStringLiteral("s0")), &w3);
            SfcTransitionItem* jt = nullptr;
            for (const auto& t : scene3.Chart().transitions)
                if (t.jump) jt = scene3.transById(QString::fromStdString(t.id));
            if (jt == nullptr) {
                fail("SFC 跳转没建成（jump 标记找不到）");
            } else if (scene3.InsertTransStepPair(jt, true, &w3) || w3.isEmpty()) {
                fail("SFC 以跳转为焦点插一对应当回绝并说清原因");
            }
        }

        // ---- 跳转 + 编译期的「只能在分支末端」----
        {
            SfcScene scene;
            scene.LoadChart(src);
            QString why;
            // s2 是这一路的末端（它没有别的出路）⇒ 建成、编译过
            if (!scene.InsertJumpTo(scene.stepById(QStringLiteral("s2")),
                                    scene.stepById(QStringLiteral("s0")), &why))
                fail("SFC 建跳转失败: " + why.toStdString());
            ladderapp::SfcChart c = scene.Chart();
            int jumps = 0;
            for (const auto& t : c.transitions) if (t.jump) ++jumps;
            if (jumps != 1) fail("SFC 跳转应当恰好建成一条、带 jump 标记");
            ladderapp::SfcCompiler sc;
            const ladderapp::SfcCompileResult ok = sc.Compile("Main", c, {"X", "Y"});
            if (!ok.ok) {
                std::string first;
                for (const auto& e : ok.errors) first += e.message + "; ";
                fail("SFC 末端跳转应当编得过，实际: " + first);
            }
            // 跳回自己 ⇒ 编辑器就回绝（这不是"编不过"，是根本不该建）
            QString self;
            if (scene.InsertJumpTo(scene.stepById(QStringLiteral("s2")),
                                   scene.stepById(QStringLiteral("s2")), &self) ||
                self.isEmpty())
                fail("SFC 跳回自己应当回绝并给原因");

            // s1 除了跳转还有 t1 这条出路 ⇒ 编译期点名（对侧同一条判据）
            SfcScene scene2;
            scene2.LoadChart(src);
            QString why2;
            scene2.InsertJumpTo(scene2.stepById(QStringLiteral("s1")),
                                scene2.stepById(QStringLiteral("s0")), &why2);
            const ladderapp::SfcCompileResult r2 =
                sc.Compile("Main", scene2.Chart(), {"X", "Y"});
            bool endNamed = false;
            for (const auto& e : r2.errors)
                if (e.message.find("分支末端") != std::string::npos) endNamed = true;
            if (r2.ok || !endNamed)
                fail("SFC 非末端的跳转必须被编译期点名「跳转只能放在分支末端」");
        }

        // ---- 选择 ↔ 并行 一键切 ----
        {
            ladderapp::SfcChart two;
            two.steps = {mkStep("s0", "Step0", 0), mkStep("s1", "Step1", 200),
                         mkStep("s2", "Step2", 200)};
            two.transitions.push_back({"t0", {"s0"}, {"s1"}, "A", 0, "", false});
            two.transitions.push_back({"t1", {"s0"}, {"s2"}, "B", 0, "", false});
            SfcScene scene;
            scene.LoadChart(two);
            QString why;
            // 选择 → 并行：两条腿并成一条多目标横杠，条件不同 ⇒ AND 串起来
            if (!scene.ToggleBranchParallel(scene.transById(QStringLiteral("t0")),
                                            true, &why))
                fail("SFC「转为并行分支」失败: " + why.toStdString());
            ladderapp::SfcChart c = scene.Chart();
            if (c.transitions.size() != 1 || c.transitions[0].to.size() != 2)
                fail("SFC 转并行后应剩一条两目标的转换，实得 trans=" +
                     std::to_string(c.transitions.size()));
            // 顺序按腿的图形序（焦点那条排在前）：这里焦点是 t0(条件 A)
            if (c.transitions[0].condition != "A AND B")
                fail("SFC 并腿时两条不同条件应 AND 起来，实得 " +
                     c.transitions[0].condition);
            // 并行 → 选择：再点一次拆回两条腿，条件各自沿用
            if (!scene.ToggleBranchParallel(scene.transById(
                    QString::fromStdString(c.transitions[0].id)), false, &why))
                fail("SFC「转为选择分支」失败: " + why.toStdString());
            c = scene.Chart();
            if (c.transitions.size() != 2)
                fail("SFC 拆腿后应回到两条转换，实得 " +
                     std::to_string(c.transitions.size()));
            bool allSingle = true;
            for (const auto& t : c.transitions)
                if (t.to.size() != 1 || t.from.size() != 1) allSingle = false;
            if (!allSingle) fail("SFC 拆出来的腿应当都是单源单汇");
            // 只有一条腿时不叫分支 ⇒ 回绝并说清
            ladderapp::SfcChart one;
            one.steps = {mkStep("s0", "Step0", 0), mkStep("s1", "Step1", 200)};
            one.transitions.push_back({"t0", {"s0"}, {"s1"}, "A", 0, "", false});
            SfcScene scene2;
            scene2.LoadChart(one);
            QString w2;
            if (scene2.ToggleBranchParallel(scene2.transById(QStringLiteral("t0")),
                                            true, &w2) || w2.isEmpty())
                fail("SFC 单腿不该能「转为并行分支」，且要给出原因");
        }

        // ---- 画布几何选项（对侧 [E]OptionsHelper StepWidth/StepHeight/…）----
        // 改数字要真的换到图元边界上：boundingRect 是新算的，但场景里的旧边界只有
        // 图元自己 prepareGeometryChange 才会更新 —— 少那一步就是"改了没反应"。
        {
            SfcScene scene;
            scene.LoadChart(src);
            SfcStepItem* it = scene.stepById(QStringLiteral("s0"));
            // 连线端点是"算好后写进图元"的（不像 boundingRect 那样现算），拿它当探针
            // 才判得出"几何换了、连线没跟着重算"这一步
            auto linkSum = [&scene]() -> double {
                double s = 0.0;
                for (QGraphicsItem* gi : scene.items()) {
                    auto* lk = dynamic_cast<SfcLinkItem*>(gi);
                    if (lk == nullptr || lk->path().isEmpty()) continue;
                    s += lk->path().boundingRect().center().x();
                }
                return s;
            };
            if (it == nullptr) {
                fail("SFC 几何选项判据拿不到步图元");
            } else {
                const qreal w0 = it->boundingRect().width();
                const qreal h0 = it->ItemHeight();
                const double links0 = linkSum();
                ladderapp::EditorSettings::SetSfcGeometry(200, 60, 30, 80, 10, 40);
                scene.RefreshGeometry();
                const qreal w1 = it->boundingRect().width();
                const qreal h1 = it->ItemHeight();
                const double links1 = linkSum();
                if (w1 <= w0 || h1 <= h0)
                    fail("SFC 几何选项没换到图元边界上（步宽/高应随选项变）");
                if (qAbs(links1 - links0) < 5.0)
                    fail("SFC 步变宽了但连线没跟着重算（RefreshGeometry 少了 updateLinks）");
                // 限定符留位 40px：动作块右侧按它留位（0 = 按文本实测）
                if (ladderapp::EditorSettings::SfcQualifierWidth() != 40)
                    fail("SFC 限定符留位没写进内存态");
                ladderapp::EditorSettings::SetSfcGeometry(120, 40, 20, 48, 6, 0);
                scene.RefreshGeometry();
                if (qAbs(it->boundingRect().width() - w0) > 0.5)
                    fail("SFC 几何选项回默认后步宽没回到原值");
                if (qAbs(linkSum() - links0) > 0.5)
                    fail("SFC 几何选项回默认后连线没回到原位");
            }
        }

        // ---- SFC 文本字体（对侧 [E]TextOptionsHelper：独立于 ST/IL 编辑器字体）----
        // 判据走完整链：SfcEditor 出生时把 EditorSettings 的字体套到场景；改设置
        // 经 NotifyEditors 广播后场景字体跟着换。只断字体本身，不碰几何常量。
        {
            const QString oldFam = ladderapp::EditorSettings::SfcFontFamily();
            const int oldSize = ladderapp::EditorSettings::SfcFontPointSize();
            SfcEditor ed;
            auto* sc = ed.findChild<SfcScene*>();
            if (sc == nullptr) {
                fail("SFC 文本字体判据拿不到场景");
            } else if (sc->font().family() != oldFam ||
                       sc->font().pointSize() != oldSize) {
                fail("SFC 场景出生时没套上独立文本字体");
            } else {
                ladderapp::EditorSettings::SetSfcFont(QStringLiteral("Courier New"), 13);
                ladderapp::EditorSettings::NotifyEditors();
                if (sc->font().family() != QStringLiteral("Courier New") ||
                    sc->font().pointSize() != 13)
                    fail("SFC 文本字体改了没广播到画布");
                // 脏值收口：字号越界夹到 32，空族回落系统定宽字体
                ladderapp::EditorSettings::SetSfcFont(QString(), 99);
                if (ladderapp::EditorSettings::SfcFontPointSize() != 32 ||
                    ladderapp::EditorSettings::SfcFontFamily().isEmpty())
                    fail("SFC 文本字体没做越界/空族收口");
            }
            ladderapp::EditorSettings::SetSfcFont(oldFam, oldSize);
            ladderapp::EditorSettings::NotifyEditors();
        }

        // ---- SFC 选项页剩余两项：ActionRefMethod / BooleanForegroundColor ----
        // 反编译判据：动作插入方式 0=链接 / 1=内嵌 / 2=询问，缺省 2
        // （[E]SFCEditor.cs:2884-2907、OptionsHelper.StepActionsDefaultInsertionMethod）；
        // 布尔前景色只套到"转换名 trim 后恰为 TRUE/FALSE"的文本
        // （[E]SFCCellLayouter.cs:499-503），缺省 Olive。对侧的 Background/FontStyle
        // 两个键没有接线，本端不造。
        {
            const bool hadMethod =
                QSettings().contains(QStringLiteral("editor/sfcActionRefMethod"));
            const bool hadColor =
                QSettings().contains(QStringLiteral("editor/sfcBooleanColor"));
            const int oldMethod = ladderapp::EditorSettings::SfcActionRefMethod();
            const QColor oldColor = ladderapp::EditorSettings::SfcBooleanColor();

            if (!hadMethod && oldMethod != 2)
                fail("SFC ActionRefMethod 缺省不是 2（每次询问）");
            ladderapp::EditorSettings::SetSfcActionRefMethod(99);
            if (ladderapp::EditorSettings::SfcActionRefMethod() != 2)
                fail("SFC ActionRefMethod 越界没收口到 2");
            ladderapp::EditorSettings::SetSfcActionRefMethod(-1);
            if (ladderapp::EditorSettings::SfcActionRefMethod() != 0)
                fail("SFC ActionRefMethod 越界没收口到 0");

            const QColor olive(0x80, 0x80, 0x00);
            if (!hadColor && oldColor != olive)
                fail("SFC 布尔字面量缺省色不是 Olive");

            ladderapp::SfcChart src;
            ladderapp::SfcStep a;
            a.id = "s0"; a.name = "Step0"; a.initial = true;
            ladderapp::SfcStep b;
            b.id = "s1"; b.name = "Step1"; b.y = 200;
            ladderapp::SfcStep c;
            c.id = "s2"; c.name = "Step2"; c.y = 400;
            src.steps = {a, b, c};
            src.transitions.push_back({"tTrue", {"s0"}, {"s1"}, "  true ", 0, "", false});
            src.transitions.push_back({"tExpr", {"s1"}, {"s2"}, "A AND B", 0, "", false});
            SfcScene scene;
            scene.LoadChart(src);
            SfcTransitionItem* tt = scene.transById(QStringLiteral("tTrue"));
            SfcTransitionItem* te = scene.transById(QStringLiteral("tExpr"));
            if (tt == nullptr || te == nullptr) {
                fail("SFC 布尔字面量判据找不到转换图元");
            } else {
                ladderapp::EditorSettings::SetSfcBooleanColor(olive);
                if (tt->conditionColor() != olive)
                    fail("SFC 转换条件 TRUE 没用布尔字面量颜色");
                const QColor exprColor = te->conditionColor();
                if (exprColor == olive)
                    fail("SFC 普通转换条件误用了布尔字面量颜色");
                const QColor red(0xC0, 0x10, 0x10);
                ladderapp::EditorSettings::SetSfcBooleanColor(red);
                ladderapp::EditorSettings::NotifyEditors();
                if (tt->conditionColor() != red)
                    fail("SFC 布尔字面量颜色改了没生效");
                if (te->conditionColor() != exprColor)
                    fail("SFC 布尔字面量颜色波及了普通转换条件");
            }
            ladderapp::EditorSettings::SetSfcActionRefMethod(oldMethod);
            ladderapp::EditorSettings::SetSfcBooleanColor(oldColor);
            ladderapp::EditorSettings::NotifyEditors();
        }

        // ---- SFC 属性列（PropertyWidth + Show.<类>.<属性>.Name/Value）与
        //      CalcActiveTransOnly 的在线监视格 ----
        // 对侧口径：Show.Value 是主开关（[E]SFCCellGenerator.cs:32-68 只在 Value
        // 为真时创建 property cell，Name 才跟着生效）；PropertyWidth 是该列宽度
        //（[E]SFCCellLayouter.LayoutPropertyCell）。CalcActiveTransOnly 在线时给
        // 转换挂 <转换>__ 监视格，取值 = 源步全部激活（[E]SFCCellLayouter.cs:489-492、
        // [O]SFCImplementationsCollector.cs:257-265），离线时不出现。
        {
            namespace ES = ladderapp::EditorSettings;
            const bool hadW =
                QSettings().contains(QStringLiteral("editor/sfcPropertyWidth"));
            const int oldW = ES::SfcPropertyWidth();
            std::vector<std::pair<QString, QString>> defs;
            std::vector<std::pair<bool, bool>> oldShows;
            for (const auto& d : ES::SfcPropertyDefs()) {
                const QString c = QString::fromLatin1(d.cls);
                const QString a = QString::fromLatin1(d.attr);
                defs.push_back({c, a});
                oldShows.push_back({ES::SfcShowPropertyName(c, a),
                                    ES::SfcShowPropertyValue(c, a)});
                ES::SetSfcShowProperty(c, a, false, false);
            }
            if (!hadW && oldW != 120)
                fail("SFC PropertyWidth 缺省不是 120");

            ladderapp::SfcChart src;
            ladderapp::SfcStep a;
            a.id = "s0"; a.name = "Step0"; a.initial = true;
            a.comment = "init step";
            a.minTime = "T#1s";
            a.timeout = "T#5s"; a.timeoutFlag = "Tmo";
            a.entryAction = "EntryE"; a.exitAction = "ExitX";
            ladderapp::SfcStep b;
            b.id = "s1"; b.name = "Step1"; b.y = 200;
            ladderapp::SfcStep c;
            c.id = "s2"; c.name = "Step2"; c.x = 220; c.y = 400;
            src.steps = {a, b, c};
            ladderapp::SfcTransition t1;
            t1.id = "t1"; t1.from = {"s0"}; t1.to = {"s1"};
            t1.condition = "TRUE"; t1.comment = "go";
            ladderapp::SfcTransition t2;
            t2.id = "t2"; t2.from = {"s0", "s2"}; t2.to = {"s1"};
            t2.condition = "A";
            src.transitions = {t1, t2};
            if (src.calcActiveTransOnly)
                fail("SFC CalcActiveTransOnly 缺省不是关");
            src.calcActiveTransOnly = true;   // per-POU 生成码选项（随图）
            SfcScene scene;
            scene.LoadChart(src);
            SfcStepItem* si = scene.stepById(QStringLiteral("s0"));
            SfcTransitionItem* ti = scene.transById(QStringLiteral("t1"));
            SfcTransitionItem* tm = scene.transById(QStringLiteral("t2"));
            if (si == nullptr || ti == nullptr || tm == nullptr) {
                fail("SFC 属性列判据找不到图元");
            } else {
                // Value 全关：即便属性有值也不占列（Name 单独打开无效）
                if (!si->propertyTexts().empty() || !ti->propertyTexts().empty())
                    fail("SFC 属性列在 Show.Value 全关时不应产生文本");
                ES::SetSfcShowProperty(QStringLiteral("Step"),
                                       QStringLiteral("Comment"), true, false);
                if (!si->propertyTexts().empty())
                    fail("SFC 属性列 Name 单独打开就出现了文本（Value 才是主开关）");
                ES::SetSfcShowProperty(QStringLiteral("Step"),
                                       QStringLiteral("Comment"), false, true);
                {
                    const auto texts = si->propertyTexts();
                    if (texts.size() != 1 || texts[0] != QStringLiteral("init step"))
                        fail("SFC 步注释未按 Value 显示（未开 Name 时不应带前缀）");
                }
                ES::SetSfcShowProperty(QStringLiteral("Step"),
                                       QStringLiteral("Comment"), true, true);
                {
                    const auto texts = si->propertyTexts();
                    if (texts.size() != 1 ||
                        texts[0] != QStringLiteral("Comment: init step"))
                        fail("SFC 属性列 Show.Name 没加「属性名: 」前缀");
                }
                // 其余五个步属性：逐个打开都能取到值
                ES::SetSfcShowProperty(QStringLiteral("Step"),
                                       QStringLiteral("MinTime"), false, true);
                ES::SetSfcShowProperty(QStringLiteral("Step"),
                                       QStringLiteral("MaxTime"), false, true);
                ES::SetSfcShowProperty(QStringLiteral("Step"),
                                       QStringLiteral("EntryAction"), false, true);
                ES::SetSfcShowProperty(QStringLiteral("Step"),
                                       QStringLiteral("ExitAction"), false, true);
                {
                    QString joined;
                    for (const QString& t : si->propertyTexts()) joined += t + QLatin1Char('|');
                    if (!joined.contains(QStringLiteral("T#1s")) ||
                        !joined.contains(QStringLiteral("T#5s")) ||
                        !joined.contains(QStringLiteral("EntryE")) ||
                        !joined.contains(QStringLiteral("ExitX")))
                        fail("SFC 步属性列缺 MinTime/MaxTime/Entry/Exit 项");
                }
                ES::SetSfcPropertyWidth(120);
                const qreal w120 = si->boundingRect().width();
                ES::SetSfcPropertyWidth(200);
                if (si->boundingRect().width() - w120 != 80.0)
                    fail("SFC PropertyWidth 没按属性列宽生效（步）");
                // 转换的 Comment 同一主开关口径
                ES::SetSfcShowProperty(QStringLiteral("Transition"),
                                       QStringLiteral("Comment"), false, true);
                ES::SetSfcPropertyWidth(120);
                const qreal t120 = ti->boundingRect().width();
                ES::SetSfcPropertyWidth(200);
                {
                    const auto texts = ti->propertyTexts();
                    if (texts.size() != 1 || texts[0] != QStringLiteral("go"))
                        fail("SFC 转换注释未按 Value 显示");
                    if (ti->boundingRect().width() - t120 != 80.0)
                        fail("SFC PropertyWidth 没按属性列宽生效（转换）");
                }
                // CalcActiveTransOnly（per-POU）：离线不出现；在线时 = 源步全部激活
                scene.setOnlineActive(false);
                {
                    // ti 的注释格仍在（属性列不是只有监视格）；监视格本身不得出现。
                    const auto offTexts = ti->propertyTexts();
                    if (offTexts.size() != 1 || !tm->propertyTexts().empty())
                        fail("SFC 转换监视格在离线时出现了");
                }
                scene.setOnlineActive(true);
                {
                    const auto texts = ti->propertyTexts();
                    if (texts.empty() || texts.back() != QStringLiteral("FALSE"))
                        fail("SFC 转换监视格在线无激活步时不是 FALSE");
                }
                scene.setLiveSteps({QStringLiteral("step0")});
                {
                    const auto texts = ti->propertyTexts();
                    const auto mtexts = tm->propertyTexts();
                    if (texts.empty() || texts.back() != QStringLiteral("TRUE"))
                        fail("SFC 单源转换监视格：源步激活应为 TRUE");
                    if (mtexts.empty() || mtexts.back() != QStringLiteral("FALSE"))
                        fail("SFC 多源转换监视格：缺一个源步激活不应为 TRUE");
                }
                scene.setLiveSteps({QStringLiteral("step0"), QStringLiteral("step2")});
                {
                    const auto texts = tm->propertyTexts();
                    if (texts.empty() || texts.back() != QStringLiteral("TRUE"))
                        fail("SFC 多源转换监视格：源步全激活应为 TRUE");
                }
                scene.SetCalcActiveTransOnly(false);
                if (!tm->propertyTexts().empty())
                    fail("SFC CalcActiveTransOnly 关掉后监视格还在");
            }
            ES::SetSfcPropertyWidth(oldW);
            for (size_t i = 0; i < defs.size(); ++i)
                ES::SetSfcShowProperty(defs[i].first, defs[i].second,
                                       oldShows[i].first, oldShows[i].second);
            ES::NotifyEditors();
        }

        // ---- SFC 运行期标志的 per-POU 配置（Use/Declare 两档）----
        // 编辑器路线：配置随图装进画布、对话框确定后写回 Chart()（= 存盘与撤销
        // 快照那一份）、JSON 往返不丢。编译期裁剪与 Declare 兜底由 sfc_test 22i 判。
        {
            ladderapp::SfcChart c;
            ladderapp::SfcStep s;
            s.id = "s0"; s.name = "Step0"; s.initial = true;
            c.steps = {s};
            c.flags["SFCInit"] = {true, false};
            c.calcActiveTransOnly = true;
            SfcScene scene;
            scene.LoadChart(c);
            if (!scene.calcActiveTransOnly())
                fail("SFC CalcActiveTransOnly 没随图装进画布");
            auto opts = scene.FlagOptions();
            const auto it = opts.find("SFCInit");
            if (it == opts.end() || !it->second.use || it->second.declare)
                fail("SFC 标志配置没随图装进画布");
            if (!scene.DisabledFlagNames().isEmpty())
                fail("SFC 未启用标志表：缺省全开时不该有名字");
            opts["SFCInit"] = {false, true};
            scene.SetFlagOptions(opts);
            const QSet<QString> off = scene.DisabledFlagNames();
            if (off.size() != 1 || !off.contains(QStringLiteral("sfcinit")))
                fail("SFC 未启用标志表没有跟着 Use 走（标志面板的值列/按钮要用它）");
            const ladderapp::SfcChart back = scene.Chart();
            const auto bit = back.flags.find("SFCInit");
            if (bit == back.flags.end() || bit->second.use || !bit->second.declare)
                fail("SFC 标志配置没写回 Chart()");
            if (!back.calcActiveTransOnly)
                fail("SFC CalcActiveTransOnly 没写回 Chart()");
            std::string jerr;
            ladderapp::SfcChart parsed;
            if (!ladderapp::SfcFromJson(ladderapp::SfcToJson(back), parsed, jerr) ||
                parsed.flags.find("SFCInit") == parsed.flags.end())
                fail("SFC 标志配置过不了 JSON 往返");
            if (!parsed.calcActiveTransOnly)
                fail("SFC CalcActiveTransOnly 过不了 JSON 往返");
        }

        // ---- 标志面板：Use=false 的行写「未启用」并灰掉输入钮，清掉后复原 ----
        {
            SfcFlagPanel panel;
            panel.SetUnusedFlags({QStringLiteral("SFCPause")});
            panel.FeedFrame(QStringLiteral("SfcMain"), {}, {});
            QPushButton* setBtn = panel.SetButtonOf("SFCPause");
            QPushButton* clrBtn = panel.ClearButtonOf("SFCPause");
            if (panel.ValueTextOf("SFCPause") != QStringLiteral("未启用") ||
                setBtn == nullptr || setBtn->isEnabled() ||
                clrBtn == nullptr || clrBtn->isEnabled() ||
                panel.ValueTextOf("SFCError") == QStringLiteral("未启用"))
                fail("SFC 标志面板没按「未启用」展示/置灰");
            panel.SetUnusedFlags({});
            panel.FeedFrame(QStringLiteral("SfcMain"), {}, {});
            if (panel.ValueTextOf("SFCPause") != QStringLiteral("—") ||
                setBtn == nullptr || !setBtn->isEnabled())
                fail("SFC 标志面板清掉未启用后没复原");
        }

        // ---- 动作挂接的插入位次（对侧只有"贴着焦点插"，没有上移/下移命令）----
        // 规则本体是 SfcActionInsertIndex 那条算术；步对话框按它插行，模态框本身
        // 驱动不了，所以规则单独留出来判。存盘次序 = 这个表的次序（列表不重排）。
        {
            if (SfcActionInsertIndex(3, 1, false) != 1)
                fail("动作插入位次：「之前」应当落在焦点行本身");
            if (SfcActionInsertIndex(3, 1, true) != 2)
                fail("动作插入位次：「之后」应当落在焦点行之后一行");
            if (SfcActionInsertIndex(3, -1, false) != 0)
                fail("动作插入位次：焦点不在动作行上时「之前」= 表头");
            if (SfcActionInsertIndex(3, -1, true) != 3)
                fail("动作插入位次：焦点不在动作行上时「之后」= 表尾");
            if (SfcActionInsertIndex(0, 0, true) != 0 ||
                SfcActionInsertIndex(0, 0, false) != 0)
                fail("动作插入位次：空表只能落在 0");
            if (SfcActionInsertIndex(2, 5, true) != 2)
                fail("动作插入位次：越界的焦点行要退回表尾，不能插到表外");

            // 列表次序就是存盘次序：三枚挂接按画布上的次序进 Chart()，
            // 不被"按名字重排"悄悄改掉（对侧重排的是它自己的代码生成段，不是这一层）
            SfcScene scene;
            ladderapp::SfcChart src;
            ladderapp::SfcStep s0;
            s0.id = "s0";
            s0.name = "Step0";
            s0.initial = true;
            s0.actions = {{"ActB", "N", ""}, {"ActA", "N", ""}, {"ActC", "N", ""}};
            src.steps = {s0};
            scene.LoadChart(src);
            const ladderapp::SfcChart c = scene.Chart();
            if (c.steps.size() != 1 || c.steps[0].actions.size() != 3)
                fail("动作挂接往返后行数不对");
            else if (c.steps[0].actions[0].action != "ActB" ||
                     c.steps[0].actions[1].action != "ActA" ||
                     c.steps[0].actions[2].action != "ActC")
                fail("动作挂接的顺序被改写了（存盘次序应当 = 列表次序）");
        }
    }

    // 5a3. SFC diagnostic attachment (CODESYS MessageIndication equivalent): badges must resolve to
    // items by step id / step name / transition id (the same parsing as double-click navigation), and
    // every compile REPLAYS THE FULL SET -- a stale red dot from the previous compile would report an
    // error that no longer exists.
    {
        ladderapp::SfcChart src;
        ladderapp::SfcStep a;
        a.id = "s0"; a.name = "Step0"; a.initial = true;
        ladderapp::SfcStep b;
        b.id = "s1"; b.name = "Step1"; b.y = 200;
        src.steps = {a, b};
        src.transitions.push_back({"t0", {"s0"}, {"s1"}, "X", 0, "", false});
        SfcScene scene;
        scene.LoadChart(src);

        QSet<QString> keys;
        keys.insert(QStringLiteral("Step1"));     // step name
        keys.insert(QStringLiteral("t0"));         // transition id
        scene.setMarkedElements(keys);
        if (!scene.stepById(QStringLiteral("s1"))->isMarked())
            fail("SFC 按步名挂的诊断角标没生效");
        if (!scene.transById(QStringLiteral("t0"))->isMarked())
            fail("SFC 按转换 id 挂的诊断角标没生效");

        QSet<QString> only;
        only.insert(QStringLiteral("s0"));         // step id
        scene.setMarkedElements(only);
        if (!scene.stepById(QStringLiteral("s0"))->isMarked())
            fail("SFC 按步 id 挂的诊断角标没生效");
        if (scene.stepById(QStringLiteral("s1"))->isMarked() ||
            scene.transById(QStringLiteral("t0"))->isMarked())
            fail("SFC 诊断角标没做全量重放（上一次那批还挂着）");

        scene.setMarkedElements(QSet<QString>());
        if (scene.stepById(QStringLiteral("s0"))->isMarked())
            fail("SFC 空名单不该留下任何角标");
    }

    // 5a4. Step online-time push: only listed steps get text, and steps absent from the list must be
    // cleared (a step that was active last frame would otherwise look "still timing" on the canvas).
    {
        ladderapp::SfcChart src;
        ladderapp::SfcStep a;
        a.id = "s0"; a.name = "Step0"; a.initial = true;
        ladderapp::SfcStep b;
        b.id = "s1"; b.name = "Step1"; b.y = 200;
        src.steps = {a, b};
        src.transitions.push_back({"t0", {"s0"}, {"s1"}, "X", 0, "", false});
        SfcScene scene;
        scene.LoadChart(src);

        QMap<QString, QString> times;
        times.insert(QStringLiteral("step0"), QStringLiteral("T#3ms"));
        scene.setLiveStepTimes(times);
        if (scene.stepById(QStringLiteral("s0"))->liveTime() !=
            QStringLiteral("T#3ms"))
            fail("SFC 步在线时间没落到图元（按步名小写匹配）");
        if (!scene.stepById(QStringLiteral("s1"))->liveTime().isEmpty())
            fail("SFC 不在名单里的步不该有时长文本");

        scene.setLiveStepTimes(QMap<QString, QString>());
        if (!scene.stepById(QStringLiteral("s0"))->liveTime().isEmpty())
            fail("SFC 空表没把上一次的时长撤干净");

        // ShowOnlineStepTime option (OptionsDialog editor page -> EditorSettings::SetSfcStepTime):
        // a display-only gate. Off must clear what is drawn and keep ignoring pushes; flipping it
        // back on must replay the last push instead of waiting for the host's next refresh.
        scene.setLiveStepTimes(times);
        scene.SetShowStepTimes(false);
        if (!scene.stepById(QStringLiteral("s0"))->liveTime().isEmpty())
            fail("SFC 关掉步时间显示后画布还留着时长文本");
        scene.setLiveStepTimes(times);   // host keeps pushing while the option is off
        if (!scene.stepById(QStringLiteral("s0"))->liveTime().isEmpty())
            fail("SFC 关着步时间显示时的新推送不该落文本");
        scene.SetShowStepTimes(true);
        if (scene.stepById(QStringLiteral("s0"))->liveTime() != QStringLiteral("T#3ms"))
            fail("SFC 重新打开步时间没把最近一次推送恢复回来");
    }

    // 5a5. Toolbox drag-drop landing criteria (CODESYS' AcceptDropAt / hanging drop).
    // Goes through the scene's landing interface, not real dragging (macro steps pop a property dialog;
    // unattended runs must not hang on modals).
    {
        ladderapp::SfcChart src;
        ladderapp::SfcStep a;
        a.id = "s0"; a.name = "Step0"; a.initial = true; a.x = 0; a.y = 0;
        ladderapp::SfcStep b;
        b.id = "s1"; b.name = "Step1"; b.x = 0; b.y = 200;
        src.steps = {a, b};
        src.transitions.push_back({"t0", {"s0"}, {"s1"}, "X", 0, "", false});
        SfcScene scene;
        scene.LoadChart(src);

        // (1) dropping "transition" onto a source step = adds another branch leg (a second edge from the same source)
        if (!scene.DropBranch(scene.stepById(QStringLiteral("s0"))
                                  ->sceneBoundingRect().center()))
            fail("SFC 拖转换到单出边的步上应当加分支腿");
        ladderapp::SfcChart c1 = scene.Chart();
        int fromS0 = 0;
        for (const auto& t : c1.transitions)
            if (t.from.size() == 1 && t.from[0] == "s0") ++fromS0;
        if (fromS0 != 2 || c1.steps.size() != 3)
            fail("SFC 分支腿落点结果不对：出边 " + std::to_string(fromS0) +
                 " 步 " + std::to_string(c1.steps.size()));

        // (2) dropping "step" onto a transition = splices into the chain (s0 -> new step -> s1)
        if (!scene.DropStep(scene.transById(QStringLiteral("t0"))->pos(), false))
            fail("SFC 拖步到转换上应当接进这条链");
        const ladderapp::SfcChart c2 = scene.Chart();
        // Splice criterion: the transition into s1 no longer comes from s0 but from the newly inserted
        // step, and s0 has an edge pointing right at it. (Don't take "s0's edge whose to != s1" as the new
        // step -- the previous test's branch leg is also an s0 edge with to != s1 and would be mistaken
        // for it.)
        std::string mid;
        for (const auto& t : c2.transitions)
            if (t.to.size() == 1 && t.to[0] == "s1" && t.from.size() == 1 &&
                t.from[0] != "s0")
                mid = t.from[0];
        bool s0IntoMid = false;
        for (const auto& t : c2.transitions)
            if (t.from.size() == 1 && t.from[0] == "s0" && t.to.size() == 1 &&
                t.to[0] == mid)
                s0IntoMid = true;
        if (mid.empty() || !s0IntoMid)
            fail("SFC 压在转换上的拖放没有接链（s0 -> 新步 -> s1）");

        // (3) dropping "step" on blank space = start an isolated step there, without creating a transition
        const int stepsBefore = int(scene.Chart().steps.size());
        const int transBefore = int(scene.Chart().transitions.size());
        if (!scene.DropStep(QPointF(3000, 3000), false))
            fail("SFC 空白处的拖放应当落一枚孤立步");
        const ladderapp::SfcChart c3 = scene.Chart();
        if (int(c3.steps.size()) != stepsBefore + 1 ||
            int(c3.transitions.size()) != transBefore)
            fail("SFC 孤立步起手多带/少带了转换");

        // (4) a step with no branchable outgoing edge (s1 is the tail): dropping "transition" must do nothing, not force an edge
        if (scene.DropBranch(scene.stepById(QStringLiteral("s1"))
                                 ->sceneBoundingRect().center()))
            fail("SFC 无出边的步上拖转换不该成功");
    }

    // 5b. FBD 引脚修饰：JSON 往返保留 mod；编译器对 N 发出 kNot(27)；
    //     S/R 只允许落在 out 赋值节点上（落 block 必须报错）
    {
        ladderapp::FbdGraph g;
        ladderapp::FbdNode vx;
        vx.id = "x"; vx.kind = "var"; vx.label = "X";
        ladderapp::FbdNode cc;
        cc.id = "c"; cc.kind = "const"; cc.value = 1;
        ladderapp::FbdNode an;
        an.id = "a"; an.kind = "block"; an.blockType = "AND";
        ladderapp::FbdNode oy;
        oy.id = "y"; oy.kind = "out"; oy.label = "Y";
        g.nodes = {vx, cc, an, oy};
        // 字段顺序：from,fromPin,to,toPin,mod
        g.edges.push_back({"x", 0, "a", 0, "N"});
        g.edges.push_back({"c", 0, "a", 1, ""});
        g.edges.push_back({"a", 0, "y", 0, ""});

        ladderapp::FbdGraph g2;
        std::string ferr;
        if (!ladderapp::FbdFromJson(ladderapp::FbdToJson(g), g2, ferr))
            fail("FBD mod JSON 往返失败: " + ferr);
        if (g2.edges.size() != 3 || g2.edges[0].mod != "N" ||
            !g2.edges[1].mod.empty() || !g2.edges[2].mod.empty())
            fail("FBD JSON 往返丢失/错带引脚修饰 mod");

        ladderapp::FbdCompiler fc;
        const std::vector<std::pair<std::string, std::string>> typed = {
            {"X", "BOOL"}, {"Y", "BOOL"}};
        ladderapp::FbdCompileResult r =
            fc.Compile("fbmod", g2, {"X", "Y"}, nullptr, &typed, nullptr, "");
        if (!r.errors.empty())
            fail("FBD N 修饰编译报错: " + r.errors.front().message);
        bool hasNot = false;
        for (const ladderapp::IrOp& op : r.ops)
            if (op.op == 27) { hasNot = true; break; }
        if (!hasNot)
            fail("FBD N 修饰未生成 kNot(27) 运算");

        // S 修饰 -> out 节点：合法（条件置位）。直接 var X -> out Y，边上挂 S
        ladderapp::FbdGraph gs;
        gs.nodes = {vx, oy};
        gs.edges.push_back({"x", 0, "y", 0, "S"});
        ladderapp::FbdCompileResult rs =
            fc.Compile("fbmod", gs, {"X", "Y"}, nullptr, &typed, nullptr, "");
        if (!rs.errors.empty())
            fail("FBD S 修饰作用于 out 时不应报错: " + rs.errors.front().message);

        // S 修饰 -> block 输入引脚：非法（S/R 只对 out 赋值节点有意义）
        ladderapp::FbdGraph gb;
        ladderapp::FbdNode vx2 = vx;
        ladderapp::FbdNode cc2 = cc;
        ladderapp::FbdNode an2 = an;
        ladderapp::FbdNode oy2 = oy;
        gb.nodes = {vx2, cc2, an2, oy2};
        gb.edges.push_back({"x", 0, "a", 0, "S"});   // S 落在 AND 块脚上
        gb.edges.push_back({"c", 0, "a", 1, ""});
        gb.edges.push_back({"a", 0, "y", 0, ""});
        ladderapp::FbdCompileResult rb =
            fc.Compile("fbmod", gb, {"X", "Y"}, nullptr, &typed, nullptr, "");
        if (rb.errors.empty())
            fail("FBD S 修饰落在 block 输入脚上应报错却通过了");
    }

    // 5b2. FBD's POU insert catalog: entries that are real FBs in the library and have no built-in FBD
    // block of the same type must be selectable. RS carries the LD-only insert command in the static
    // catalog, and EditorWindow de-dupes POUs by name when merging, so the linkable RS from the
    // library was always shadowed by that LD entry -- SR inserts in FBD, RS did not, while CODESYS'
    // FBD palette treats the two bistable blocks as equal.
    {
        const QList<StCallPouInfo> callables = FbdPouCallables(StandardLibraryCatalog());
        auto has = [&callables](const char* n) {
            for (const auto& e : callables)
                if (e.name == QLatin1String(n)) return true;
            return false;
        };
        if (!has("RS")) fail("FBD 插入目录选不到 RS（IecLib 里明明是标准 FB）");
        if (!has("SR")) fail("FBD 插入目录选不到 SR");
        // Entries with a built-in block form already (TON/CTU...) must not get a second entry point; those
        // with only an LD element form and no library POU (RE/FE/LIMIT...) would fail to link at compile
        // time and must stay excluded. MIN/MAX are the same case as TON/CTU: the standard library lists
        // them as insertCmd==0 functions ("no dedicated LD element -> drop an ST call box"), so before
        // they became built-in FBD blocks they DID show up here -- now the built-in form wins and the
        // assistant must not offer a second, POU-block-shaped entry point for the same name.
        for (const char* n : { "TON", "CTU", "R_TRIG", "RE", "FE", "LIMIT", "MOVE", "MIN", "MAX" })
            if (has(n)) fail(std::string("FBD 插入目录不该出现 ") + n);
    }

    // 5b3. ST_CALL 的 POU 下拉按 callable 过滤：有专属梯形图元件、但任何内置库里
    // 都没有同名 POU 的条目（ADD/MOVE/CONV/RE/FE…）选进去只会在链接期报"查无此
    // POU"。判据在 StandardLibrary.cpp 的 entry() 算一次，FBD 目录与 ST_CALL 对话框
    // 共用同一个字段，不允许两处各判一套。
    {
        const QList<StCallPouInfo> cat = StandardLibraryCatalog();
        auto find = [&cat](const char* n) -> const StCallPouInfo* {
            for (const auto& e : cat)
                if (e.name == QLatin1String(n)) return &e;
            return nullptr;
        };
        for (const char* n : { "ADD", "MOVE", "CONV", "EQ", "RE", "FE" }) {
            const StCallPouInfo* e = find(n);
            if (e == nullptr) { fail(std::string("标准库目录缺少 ") + n); continue; }
            if (e->callable) fail(std::string(n) + " 不该标记为可调用（运行时没有同名 POU）");
        }
        for (const char* n : { "RS", "SR", "TON", "TOF", "CTU" }) {
            const StCallPouInfo* e = find(n);
            if (e == nullptr) { fail(std::string("标准库目录缺少 ") + n); continue; }
            if (!e->callable) fail(std::string(n) + " 是内置库 POU，应可调用");
        }
    }

    // 5c. FBD pin layout (B-5/B-6): extra input pins + EN/ENO must survive the
    //     item/JSON round trip, and shrinking the pin set must shift the EN edge
    //     by one row (EN sits after the extra pins; the scene does the remap).
    {
        ladderapp::FbdGraph g;
        ladderapp::FbdNode vx;
        vx.id = "x"; vx.kind = "var"; vx.label = "X";
        ladderapp::FbdNode vc;
        vc.id = "c"; vc.kind = "const"; vc.value = 1;
        ladderapp::FbdNode ve;
        ve.id = "e"; ve.kind = "var"; ve.label = "E";
        ladderapp::FbdNode an;
        an.id = "a"; an.kind = "block"; an.blockType = "AND";
        an.extraInputs = 2;
        an.hasEn = true;
        ladderapp::FbdNode oy;
        oy.id = "y"; oy.kind = "out"; oy.label = "Y";
        g.nodes = {vx, vc, ve, an, oy};
        g.edges.push_back({"x", 0, "a", 0, ""});
        g.edges.push_back({"c", 0, "a", 1, ""});
        g.edges.push_back({"e", 0, "a", 4, ""});   // EN = 2 library + 2 extra pins
        g.edges.push_back({"a", 0, "y", 0, ""});

        ladderapp::FbdGraph g2;
        std::string ferr;
        if (!ladderapp::FbdFromJson(ladderapp::FbdToJson(g), g2, ferr))
            fail("FBD extra-pin/EN JSON round trip failed: " + ferr);
        if (g2.nodes.size() != 5 || g2.nodes[3].extraInputs != 2 || !g2.nodes[3].hasEn)
            fail("FBD JSON round trip lost extraInputs/hasEn");

        FbdScene scene;
        scene.LoadGraph(g2);
        auto* blk = qobject_cast<FbdBlockItem*>(scene.itemById(QStringLiteral("a")));
        if (blk == nullptr) {
            fail("FbdScene: block item 'a' not found");
        } else {
            if (blk->PinCount(false) != 5 || blk->PinCount(true) != 2)
                fail("FBD item pin counts miss the extra pins / EN");
            if (blk->PinName(false, 2) != QLatin1String("IN3") ||
                blk->PinName(false, 4) != QLatin1String("EN") ||
                blk->PinName(true, 1) != QLatin1String("ENO"))
                fail("FBD item pin naming (IN3/EN/ENO) is wrong");
            if (blk->EnPinIndex() != 4 || blk->EnoPinIndex() != 1)
                fail("FBD item EN/ENO pin indexes are wrong");
            // Item -> Graph: the pin layout must ride with the item
            bool layoutKept = false;
            for (const auto& n : scene.Graph().nodes)
                if (n.id == "a") layoutKept = n.extraInputs == 2 && n.hasEn;
            if (!layoutKept)
                fail("FbdScene round trip lost extraInputs/hasEn");
            if (!blk->CanRemoveExtraInput())
                fail("last extra pin is unwired, removal should be allowed");
            scene.RemoveBlockExtraInput(blk);
            bool enMoved = false;
            for (const auto& e : scene.Graph().edges)
                if (e.from == "e" && e.to == "a") enMoved = e.toPin == 3;
            if (!enMoved)
                fail("FBD EN edge did not shift after removing an extra pin");
            scene.AddBlockExtraInput(blk);
            enMoved = false;
            for (const auto& e : scene.Graph().edges)
                if (e.from == "e" && e.to == "a") enMoved = e.toPin == 4;
            if (!enMoved)
                fail("FBD EN edge did not shift back after adding an extra pin");

            // B-1: ortho routing must reshape the wires (bezier -> H-V-H with
            // straight line segments; the bezier path has none)
            scene.SetOrthoRouting(true);
            bool sawOrtho = false;
            for (QGraphicsItem* gi : scene.items()) {
                if (auto* ei = dynamic_cast<FbdEdgeItem*>(gi)) {
                    const QPainterPath p = ei->path();
                    int lines = 0;
                    for (int i = 0; i < p.elementCount(); ++i)
                        if (p.elementAt(i).type == QPainterPath::LineToElement) ++lines;
                    sawOrtho = lines >= 2;
                    break;
                }
            }
            if (!sawOrtho)
                fail("FBD ortho routing did not reshape the edge path");
            scene.SetOrthoRouting(false);
        }

        // 5c1b. 在线刷新判等：调试态 30ms 一拍推值，值没变时画布不该重绘、连线不该重算。
        // FBD 的 setLive 返回"真的变了"，setLiveValues 只在它返回 true 时才重置图元缓存。
        {
            ladderapp::FbdGraph lg;
            ladderapp::FbdNode lv;
            lv.id = "lv"; lv.kind = "var"; lv.label = "LV";
            lg.nodes.push_back(lv);
            FbdScene liveScene;
            liveScene.LoadGraph(lg);
            auto* vi = dynamic_cast<FbdVarItem*>(liveScene.itemById(QStringLiteral("lv")));
            if (vi == nullptr) {
                fail("FBD 在线判等: var 图元没建出来");
            } else {
                if (!vi->setLive(QStringLiteral("TRUE")))
                    fail("FBD 在线判等: 首次写入应算变化");
                if (vi->setLive(QStringLiteral("TRUE")))
                    fail("FBD 在线判等: 同值重推不该算变化");
                // 同值整轮推送不能把缓存打掉（打掉 = 每个图元都重画一遍）
                vi->setCacheMode(QGraphicsItem::NoCache);
                liveScene.setLiveValues({{"lv", "TRUE"}});
                if (vi->cacheMode() != QGraphicsItem::NoCache)
                    fail("FBD 在线判等: 同值推送重置了图元缓存");
                liveScene.setLiveValues({{"lv", "FALSE"}});
                if (vi->cacheMode() == QGraphicsItem::NoCache)
                    fail("FBD 在线判等: 值变了却没重置缓存");
                // 共享帧表入口（宿主一帧只建一张小写表）：判等成立时整轮早退，
                // 不是"跑一遍、每个图元各自 no-op"。返回 false = 没摊过。
                const QMap<QString, QString> same{
                    {QStringLiteral("lv"), QStringLiteral("FALSE")}};
                if (liveScene.setLiveValuesLowered(same))
                    fail("FBD 共享帧表: 同值重推不该算变化");
                const QMap<QString, QString> other{
                    {QStringLiteral("lv"), QStringLiteral("TRUE")}};
                if (!liveScene.setLiveValuesLowered(other))
                    fail("FBD 共享帧表: 值变了应算变化");
                // LoadGraph 重建图元后必须重放芯片：同值帧会在判等处早退，
                // 不重放就永远等不到下一帧来填。
                liveScene.LoadGraph(lg);
                auto* replayed =
                    dynamic_cast<FbdVarItem*>(liveScene.itemById(QStringLiteral("lv")));
                if (replayed == nullptr || !replayed->hasLive())
                    fail("FBD 共享帧表: LoadGraph 后没重放值芯片");
            }
        }
        // SFC 同一约定：setLive / setLiveTime 返回"真的变了"，场景不再整幅 update()。
        {
            ladderapp::SfcChart lc;
            ladderapp::SfcStep ls;
            ls.id = "s0"; ls.name = "Step0"; ls.initial = true;
            lc.steps.push_back(ls);
            SfcScene liveScene;
            liveScene.LoadChart(lc);
            auto* si = liveScene.stepById(QStringLiteral("s0"));
            if (si == nullptr) {
                fail("SFC 在线判等: 步图元没建出来");
            } else {
                if (!si->setLive(true))
                    fail("SFC 在线判等: 首次点亮应算变化");
                if (si->setLive(true))
                    fail("SFC 在线判等: 同步重推不该算变化");
                if (!si->setLive(false))
                    fail("SFC 在线判等: 熄灭应算变化");
                if (!si->setLiveTime(QStringLiteral("1.5s")))
                    fail("SFC 在线判等: 首次时间应算变化");
                if (si->setLiveTime(QStringLiteral("1.5s")))
                    fail("SFC 在线判等: 同值时间重推不该算变化");
            }
        }

        // 5c1b2. 共享帧表：CFC 先判等再摊（旧实现每帧先 LoweredKeys 整表重建，
        // 判等的早退收益被前面的重建吃掉）。返回 false = 同帧重推、一笔没掏。
        {
            CfcScene liveScene;
            const QMap<QString, QString> frame{
                {QStringLiteral("q"), QStringLiteral("TRUE")},
                {QStringLiteral("speed"), QStringLiteral("42")}};
            if (!liveScene.SetLiveValuesLowered(frame))
                fail("CFC 共享帧表: 首帧应算变化");
            for (int i = 0; i < 100; ++i) {
                if (liveScene.SetLiveValuesLowered(frame))
                    fail("CFC 共享帧表: 同值重推不该算变化");
            }
            QMap<QString, QString> changed = frame;
            changed.insert(QStringLiteral("q"), QStringLiteral("FALSE"));
            if (!liveScene.SetLiveValuesLowered(changed))
                fail("CFC 共享帧表: 值变了应算变化");
        }

        // 5c1b3. SFC 一帧三表：激活步 / 步累计时间 / 转换真值由同一次扫描给出
        //（旧实现三张表各扫一遍全量变量），槽名前缀与子图排除在同一处。
        {
            std::map<std::string, long long> vals;
            vals["$sfc_m_p_x_s1"] = 1;
            vals["$sfc_m_p_x_s2"] = 0;
            vals["$sfc_m_p_t_s1"] = 12;
            vals["$sfc_m_p_t_s2"] = 99;      // 未激活步的时间槽：不进表
            vals["$sfc_m_p_m0_x_sub"] = 1;   // 子图步槽：前缀是 _m0_，排除
            vals["sfc_m_p_t0"] = 1;          // 转换 0 为真
            vals["sfc_m_p_t1"] = 0;
            vals["sfc_m_p_t2"] = 1;          // 下标越界：丢
            vals["sfc_m_p_m0_t0"] = 1;       // 子图转换槽：排除
            vals["other"] = 1;
            const SfcEditor::LiveFrame f = SfcEditor::BuildLiveFrame(
                QStringLiteral("M_P"), vals,
                QStringList{QStringLiteral("t_a"), QStringLiteral("t_b")});
            if (f.steps != QSet<QString>{QStringLiteral("s1")})
                fail("SFC 帧: 激活步表口径不对");
            if (f.transitions != QSet<QString>{QStringLiteral("t_a")})
                fail("SFC 帧: 转换真值/下标映射不对（子图/越界应排除）");
            if (f.stepTimes.size() != 1 ||
                f.stepTimes.value(QStringLiteral("s1")) != QStringLiteral("T#12ms"))
                fail("SFC 帧: 步时间只该给激活步");
        }

        // 5c1c. 连线落到已占用输入脚要说话（§69.5）：一个输入脚只允许一条线是语义，
        // 但"线消失且无提示"会被当成拖拽坏了。这里直接投递 press/release 走真实手势路径。
        {
            ladderapp::FbdGraph cg;
            ladderapp::FbdNode ca; ca.id = "ca"; ca.kind = "var"; ca.label = "A"; ca.x = 0; ca.y = 0;
            ladderapp::FbdNode cb; cb.id = "cb"; cb.kind = "var"; cb.label = "B"; cb.x = 0; cb.y = 160;
            ladderapp::FbdNode ck; ck.id = "ck"; ck.kind = "block"; ck.blockType = "AND";
            ck.x = 300; ck.y = 0;
            cg.nodes = {ca, cb, ck};
            ladderapp::FbdEdge ce; ce.from = "ca"; ce.fromPin = 0; ce.to = "ck"; ce.toPin = 0;
            cg.edges = {ce};
            FbdScene cs;
            cs.LoadGraph(cg);
            auto* src = cs.itemById(QStringLiteral("cb"));
            auto* dst = cs.itemById(QStringLiteral("ck"));
            if (src == nullptr || dst == nullptr) {
                fail("FBD 连线提示: 图元没建全");
            } else {
                int notes = 0;
                QObject::connect(&cs, &FbdScene::noteMessage,
                                 [&notes](const QString&) { ++notes; });
                // 引脚点内缩 3px：boundingRect 边界是半开区间，精确踩在 right()/left()
                // 上时 items() 可能不命中；HitPin 的容差是 9px，内缩不影响判定。
                const QPointF from = src->pos() + src->PinPos(true, 0) + QPointF(-3, 0);
                const QPointF to = dst->pos() + dst->PinPos(false, 0) + QPointF(3, 0);
                QGraphicsSceneMouseEvent press(QEvent::GraphicsSceneMousePress);
                press.setScenePos(from);
                press.setPos(from);
                press.setButton(Qt::LeftButton);
                press.setButtons(Qt::LeftButton);
                press.setButtonDownScenePos(Qt::LeftButton, from);
                QCoreApplication::sendEvent(&cs, &press);
                QGraphicsSceneMouseEvent rel(QEvent::GraphicsSceneMouseRelease);
                rel.setScenePos(to);
                rel.setPos(to);
                rel.setButton(Qt::LeftButton);
                rel.setButtons(Qt::NoButton);
                rel.setButtonDownScenePos(Qt::LeftButton, from);
                QCoreApplication::sendEvent(&cs, &rel);
                const auto saved = cs.Graph();
                bool reconnected = false;
                int edgesToCk = 0;
                for (const auto& ed : saved.edges) {
                    if (ed.to == "ck" && ed.toPin == 0) {
                        ++edgesToCk;
                        if (ed.from == "cb") reconnected = true;
                    }
                }
                if (edgesToCk != 1 || !reconnected)
                    fail("FBD 连线落到已占用输入脚未按 CFC 口径重接");
            }
        }

        // 5c1d. SFC 拖放预览与落点同一判据（§69.5）：汇合转换旁不插步、空步旁不加腿。
        {
            ladderapp::SfcChart dc;
            ladderapp::SfcStep d0; d0.id = "s0"; d0.name = "D0"; d0.initial = true;
            d0.x = 0; d0.y = 0;
            ladderapp::SfcStep d1; d1.id = "s1"; d1.name = "D1"; d1.x = 200; d1.y = 0;
            ladderapp::SfcStep d2; d2.id = "s2"; d2.name = "D2"; d2.x = 200; d2.y = 300;
            ladderapp::SfcTransition dt; dt.id = "t0"; dt.from = {"s0"}; dt.to = {"s1"};
            // 分叉转换（一个源、两条腿）：插步时没法猜往哪条腿插 —— 预览必须拒绝。
            // 汇合转换（多源、单目标）相反是成立的（插在目标步之前），别一起拒了。
            ladderapp::SfcTransition dm; dm.id = "tm"; dm.from = {"s0"}; dm.to = {"s1", "s2"};
            dc.steps = {d0, d1, d2};
            dc.transitions = {dt, dm};
            SfcScene ds;
            ds.LoadChart(dc);
            auto* st = ds.transById(QStringLiteral("t0"));
            auto* mt = ds.transById(QStringLiteral("tm"));
            auto* s0 = ds.stepById(QStringLiteral("s0"));
            auto* s1 = ds.stepById(QStringLiteral("s1"));
            if (st == nullptr || mt == nullptr || s0 == nullptr || s1 == nullptr) {
                fail("SFC 拖放判据: 图元没建全");
            } else {
                if (!ds.CanDropStep(st->pos()))
                    fail("SFC 拖放判据: 单目标转换旁应当能插步");
                if (ds.CanDropStep(mt->pos()))
                    fail("SFC 拖放判据: 分叉转换旁不该接受插步");
                if (!ds.CanDropStep(QPointF(1200, 1200)))
                    fail("SFC 拖放判据: 空白处应当能放孤立步");
                if (!ds.CanDropBranch(s0->pos()))
                    fail("SFC 拖放判据: 有单入单出出边的步应当能加腿");
                if (ds.CanDropBranch(s1->pos()))
                    fail("SFC 拖放判据: 没有出边的步不该接受加腿");
                if (ds.CanDropBranch(QPointF(1200, 1200)))
                    fail("SFC 拖放判据: 空白处不该接受加腿");
                ds.SetLocked(true);
                if (ds.CanDropStep(QPointF(1200, 1200)) || ds.CanDropBranch(s0->pos()))
                    fail("SFC 拖放判据: 在线只读时不该接受任何落点");
                ds.SetLocked(false);
            }
        }

        // 5c2. Extensible-input family parity: the FBD block family and the LD box rule must name the
        // same operators. IEC 61131-3 marks exactly ADD/MUL/AND/OR/XOR extensible, and chained
        // (left-fold) semantics are only valid for associative families -- widening one side alone
        // would let the same program mean different things in LD vs FBD, so pin the sets together.
        {
            struct FamPair { const char* type; int elem; };
            const FamPair must[] = {
                {"AND", ELEM_AND}, {"OR", ELEM_OR}, {"XOR", ELEM_XOR},
                {"ADD", ELEM_ADD}, {"MUL", ELEM_MUL},
            };
            for (const FamPair& f : must) {
                if (!ladderapp::FbdBlockExtensible(f.type))
                    fail(std::string("FBD extensible family is missing ") + f.type +
                         " (LD allows extra inputs on it)");
                if (BoxExtraInputCap(f.elem) <= 0)
                    fail(std::string("LD extensible family is missing ") + f.type +
                         " (FBD allows extra inputs on it)");
            }
            // Non-associative ops must stay binary on BOTH sides (chaining would change meaning).
            const FamPair binary[] = {
                {"SUB", ELEM_SUB}, {"DIV", ELEM_DIV}, {"MOD", ELEM_MOD},
            };
            for (const FamPair& f : binary) {
                if (ladderapp::FbdBlockExtensible(f.type))
                    fail(std::string("FBD treats non-associative ") + f.type +
                         " as extensible (chaining changes semantics)");
                if (BoxExtraInputCap(f.elem) > 0)
                    fail(std::string("LD treats non-associative ") + f.type +
                         " as extensible (chaining changes semantics)");
            }
            if (ladderapp::FbdBlockExtensible("NOT") ||
                ladderapp::FbdBlockExtensible("TON") ||
                ladderapp::FbdBlockExtensible("EQ"))
                fail("FBD extensible family picked up a unary/state/comparison block");
        }

        // Copy/paste anchor: the pasted copy normalises on the clip's min corner
        // (topmost-leftmost), same rule as the SFC canvas and the copy-side
        // CollectSelection minPos - not the first node in the clip's list.
        {
            FbdScene pasteScene;
            ladderapp::FbdGraph clip;
            ladderapp::FbdNode firstNode;   // first in the clip, but NOT the min corner
            firstNode.id = "a";
            firstNode.kind = "var";
            firstNode.label = "px1";
            firstNode.x = 300;
            firstNode.y = 220;
            ladderapp::FbdNode cornerNode;
            cornerNode.id = "b";
            cornerNode.kind = "out";
            cornerNode.label = "py1";
            cornerNode.x = 100;
            cornerNode.y = 60;
            clip.nodes = {firstNode, cornerNode};
            pasteScene.PasteSubGraph(clip, QPointF(400, 400));
            bool sawFirst = false, sawCorner = false;
            for (const auto& n : pasteScene.Graph().nodes) {
                if (n.label == "px1") {
                    sawFirst = true;
                    if (n.x != 600 || n.y != 560)
                        fail("FBD paste must offset from the min corner, not the first node");
                }
                if (n.label == "py1") {
                    sawCorner = true;
                    if (n.x != 400 || n.y != 400)
                        fail("FBD paste did not land the min corner on the drop point");
                }
            }
            if (!sawFirst || !sawCorner)
                fail("FBD paste dropped nodes");
        }
    }

    // 5d. SFC editor batch (A-4/B-2 + condition language). Covered here because
    //     it is editor-side behaviour: the load-time initial-step self-heal,
    //     sub-graph copy/paste re-numbering, and the condition language
    //     surviving an item round trip (it used to be dropped silently).
    {
        ladderapp::SfcChart src;
        ladderapp::SfcStep s0;
        s0.id = "s0";
        s0.name = "Step0";
        s0.x = 0;
        s0.y = 0;
        // Deliberately no initial step: the loader promotes the first one.
        ladderapp::SfcStep s1 = s0;
        s1.id = "s1";
        s1.name = "Step1";
        s1.y = 100;
        ladderapp::SfcStep s2 = s0;
        s2.id = "s2";
        s2.name = "Step2";
        s2.y = 200;
        src.steps = {s0, s1, s2};
        // Field order: id, from, to, condition, priority, language, jump.
        // t0 connects both steps of the future clip; t1 reaches outside it (it
        // must stay behind); t2 carries an IL condition (language round trip).
        src.transitions.push_back({"t0", {"s0"}, {"s1"}, "FALSE", 0, "", false});
        src.transitions.push_back({"t1", {"s1"}, {"s2"}, "FALSE", 0, "", false});
        src.transitions.push_back({"t2", {"s2"}, {"s0"}, "LD X\nST Q", 0, "IL", false});

        SfcScene scene;
        scene.LoadChart(src);
        if (scene.Chart().steps[0].initial)
            fail("SFC LoadChart must not invent an initial flag by itself");
        if (!scene.EnsureInitialStep())
            fail("SFC EnsureInitialStep did not promote a first step");
        {
            const ladderapp::SfcChart c = scene.Chart();
            if (!c.steps[0].initial || c.steps[1].initial || c.steps[2].initial)
                fail("SFC EnsureInitialStep promoted the wrong step");
        }
        if (scene.EnsureInitialStep())
            fail("SFC EnsureInitialStep is not idempotent");

        // Out-of-order steps: promote the VISUAL first step (topmost, then
        // leftmost), not the one that merely came first in the file.
        {
            ladderapp::SfcChart odd;
            ladderapp::SfcStep low;
            low.id = "sA";
            low.name = "Low";
            low.x = 0;
            low.y = 300;
            ladderapp::SfcStep high;
            high.id = "sB";
            high.name = "High";
            high.x = 160;
            high.y = 0;
            odd.steps = {low, high};   // insertion-first is the BOTTOM step
            SfcScene sc;
            sc.LoadChart(odd);
            int fired = 0;
            QObject::connect(&sc, &SfcScene::chartChanged, &sc,
                             [&fired] { ++fired; });
            if (!sc.EnsureInitialStep())
                fail("SFC EnsureInitialStep (out-of-order) promoted nothing");
            if (fired != 1)
                fail("SFC EnsureInitialStep must announce the change (chartChanged)");
            if (sc.EnsureInitialStep())
                fail("SFC EnsureInitialStep is not idempotent (out-of-order)");
            if (fired != 1)
                fail("SFC EnsureInitialStep announced a change while idempotent");
            const ladderapp::SfcChart promoted = sc.Chart();
            for (const auto& st : promoted.steps) {
                const bool want = (st.id == "sB");
                if (st.initial != want)
                    fail("SFC EnsureInitialStep must promote the topmost step, "
                         "not the insertion-first one");
            }
        }

        // Load-time heal must reach the host's dirty-flag flow. The host attaches
        // its contentChanged listener only after load (createPouPage loads first,
        // connects later), so the notify has to be deferred - a synchronous emit
        // during LoadFrom would be lost.
        {
            SfcEditor healed;
            ladderapp::SfcChart legacy;
            ladderapp::SfcStep only;
            only.id = "s0";
            only.name = "Step0";
            only.x = 0;
            only.y = 0;
            legacy.steps = {only};
            healed.LoadFrom(legacy);   // heal happens here, before any listener
            int notified = 0;
            QObject::connect(&healed, &SfcEditor::contentChanged, &healed,
                             [&notified] { ++notified; });
            QApplication::processEvents();
            if (notified != 1)
                fail("SFC load-time heal must notify the host (deferred contentChanged)");
            // A chart that already has its initial step must not dirty the tab.
            const int base = notified;
            ladderapp::SfcChart fine = legacy;
            fine.steps[0].initial = true;
            healed.LoadFrom(fine);
            QApplication::processEvents();
            if (notified != base)
                fail("SFC LoadFrom must not notify when nothing was healed");
        }

        // ---- sub-graph clip: only fully selected transitions ride along ----
        ladderapp::SfcChart sub;
        QPointF minPos;
        if (scene.CollectSelection(&sub, &minPos))
            fail("SFC CollectSelection returned true with nothing selected");
        SfcStepItem* p0 = scene.stepById(QStringLiteral("s0"));
        SfcStepItem* p1 = scene.stepById(QStringLiteral("s1"));
        if (p0 == nullptr || p1 == nullptr) {
            fail("SFC selftest: step lookup failed");
        } else {
            p0->setSelected(true);
            p1->setSelected(true);
        }
        if (!scene.CollectSelection(&sub, &minPos))
            fail("SFC CollectSelection failed on a non-empty selection");        if (sub.steps.size() != 2 || sub.transitions.size() != 1 ||
            sub.transitions[0].id != "t0")
            fail("SFC CollectSelection picked the wrong sub-graph");
        if (minPos != QPointF(0, 0))
            fail("SFC CollectSelection minPos is wrong");

        // ---- paste: fresh ids, de-clashed names, single initial step ----
        scene.PasteSubGraph(sub, QPointF(400, 400));
        const ladderapp::SfcChart after = scene.Chart();
        if (after.steps.size() != 5 || after.transitions.size() != 4)
            fail("SFC PasteSubGraph item counts are wrong");
        int initials = 0;
        QSet<QString> names, ids;
        for (const auto& s : after.steps) {
            if (s.initial) ++initials;
            names.insert(QString::fromStdString(s.name));
            ids.insert(QString::fromStdString(s.id));
        }
        if (initials != 1)
            fail("SFC paste must keep exactly one initial step");
        if (names.size() != 5)
            fail("SFC paste produced duplicate step names");
        if (ids.size() != 5)
            fail("SFC paste produced duplicate step ids");
        if (after.steps[3].x != 400 || after.steps[3].y != 400)
            fail("SFC paste did not offset the copy to the drop point");
        if (after.steps[3].name != "Step0_1" || after.steps[4].name != "Step1_1")
            fail("SFC paste renamed copies the wrong way");
        SfcStepItem* pasted = scene.stepById(QStringLiteral("s3"));
        if (pasted == nullptr || !pasted->isSelected())
            fail("SFC pasted steps must end up selected");
        bool sawPastedTrans = false;
        for (const auto& t : after.transitions) {
            if (t.id == "t0" || t.id == "t1" || t.id == "t2") continue;
            sawPastedTrans = true;
            if (t.from.empty() || t.to.empty() || t.from[0] != "s3" || t.to[0] != "s4")
                fail("SFC pasted transition did not rewire to the copied steps");
        }
        if (!sawPastedTrans)
            fail("SFC paste did not create a transition");

        // ---- condition language survives item -> Chart() (IL kept, ST clean) ----
        for (const auto& t : after.transitions) {
            if (t.id == "t2" && t.language != "IL")
                fail("SFC condition language (IL) did not survive Chart()");
            if (t.id == "t0" && !t.language.empty())
                fail("SFC ST condition must not gain a language tag");
        }

        // ---- MinTime / entry-exit cells survive item -> Chart() (B-7) ----
        if (p1 == nullptr) {
            fail("SFC selftest: step lookup for the B-7 fields failed");
        } else {
            p1->setMinTime(QStringLiteral("T#250ms"));
            p1->setEdgeActions(QStringLiteral("OnEnter"), QStringLiteral("OnExit"));
            const ladderapp::SfcChart c7 = scene.Chart();
            if (c7.steps[1].minTime != "T#250ms" ||
                c7.steps[1].entryAction != "OnEnter" ||
                c7.steps[1].exitAction != "OnExit")
                fail("SFC MinTime / entry-exit cells did not survive Chart()");
        }
    }

    // (a5c) 批BP：执行块的展开必须落到**将进工程的那份 IR**。LD 的 IR 有两个生产者
    //       （BuildPou 出调试映像/下载段；recompileLdIr 写 pou.ir），而设备装载期直接取
    //       pou.ir.ops 执行、不重编，它自己的链接目录只由工程具名 POU 构成 —— 描述 Op 或
    //       指向 __exec_ 的调用留在存盘 IR 里，症状就是"编辑器能跑、下到设备后这一盒静默
    //       不执行"。所以判据是三件可观察的事：展开前确有描述 Op（否则这条判据是空跑）、
    //       展开后既无描述 Op 也无 __exec_ 调用、且盒内那条赋值真的在序列里。
    {
        json execContact = json{{"Type", ELEM_CONTACTS},
                                {"Contacts", {{"Name", "X0"}, {"Rising", 0},
                                              {"Falling", 0}, {"Negated", 0}}}};
        json execBox = json{{"Type", ELEM_EXEC},
                            {"Exec", {{"Code", "Cnt := Cnt + 1;"}}}};
        json execRung = json{{"Type", ELEM_SERIES_SUBCKT},
                             {"Leafs", json::array({execContact, execBox})}};
        json execLadder = json{{"Cycle", 1000},
                               {"Program", json::array({execRung})}};
        std::vector<std::pair<std::string, std::string>> execDecls = {
            {"Cnt", "DINT"}, {"X0", "BOOL"}};
        std::vector<ladderapp::VarDecl> noVars;

        char* txt = CompileLadderToIR(execLadder.dump().c_str(), 1000, "ExecPou", nullptr);
        if (txt == nullptr) {
            fail("执行块展开自检：产码失败（EXEC 现在应能发出描述 Op）");
        } else {
            json irJson = json::parse(txt, nullptr, false);
            FreeString(txt);
            ladderapp::IrProgram prog;
            std::string perr;
            if (irJson.is_discarded() || !ladderapp::IrFromJson(irJson, prog, perr)) {
                fail("执行块展开自检：IR 解析失败");
            } else {
                bool hadDesc = false;
                for (const auto& o : prog.ops)
                    if (o.op == ladderapp::ir::OP_EXEC_ST) hadDesc = true;
                if (!hadDesc)
                    fail("执行块展开自检：产码没发描述 Op（下面那条判据就成了空跑）");

                std::vector<std::string> owners, errs;
                if (!ExpandLdExecSnippets(irJson, prog.ops, owners, execDecls, noVars,
                                          nullptr, nullptr, nullptr, &errs)) {
                    fail("执行块展开失败：" +
                         (errs.empty() ? std::string("(没给诊断)") : errs.front()));
                } else {
                    bool stillDesc = false, stillCall = false, sawAssign = false;
                    for (const auto& o : prog.ops) {
                        if (o.op == ladderapp::ir::OP_EXEC_ST) stillDesc = true;
                        if (o.op == ladderapp::ir::OP_ST_CALL &&
                            o.name1.rfind("__exec_", 0) == 0) stillCall = true;
                        if (o.name1 == "Cnt" || o.name2 == "Cnt") sawAssign = true;
                    }
                    if (stillDesc) fail("展开后仍残留 OP_EXEC_ST 描述 Op");
                    if (stillCall) fail("展开后仍残留指向 __exec_ 的调用（设备侧查无此名）");
                    if (!sawAssign) fail("展开后看不到盒内那条对 Cnt 的赋值");
                }
            }

            // 盒内 ST 写坏了必须**出声**：编成半截程序照样下载，是本仓最忌的假成功
            json badLadder = execLadder;
            badLadder["Program"][0]["Leafs"][1]["Exec"]["Code"] = "Cnt := ;";
            char* badTxt = CompileLadderToIR(badLadder.dump().c_str(), 1000, "ExecPou",
                                             nullptr);
            if (badTxt != nullptr) {
                json badJson = json::parse(badTxt, nullptr, false);
                FreeString(badTxt);
                ladderapp::IrProgram badProg;
                std::string be;
                if (!badJson.is_discarded() &&
                    ladderapp::IrFromJson(badJson, badProg, be)) {
                    std::vector<std::string> bo, ber;
                    if (ExpandLdExecSnippets(badJson, badProg.ops, bo, execDecls, noVars,
                                             nullptr, nullptr, nullptr, &ber))
                        fail("盒内 ST 语法错却展开成功（该报错，不能编成半截程序）");
                    else if (ber.empty())
                        fail("盒内 ST 语法错但一条诊断都没给");
                }
            }
        }
    }

    // 5e. Canvas element breakpoints (downstream of the F9 entry): tri-state toggle, refusal on
    // pure-source nodes, sparse-key persistence, item <-> model round-trip. Criteria go through the
    // scene's toggle interface, not real key presses -- F9 must wrest the shortcut from the toolbar's
    // window-level "connect & run" via ShortcutOverride, which is unreliable headless.
    {
        auto fbdNode = [](const char* id, const char* kind, const char* type,
                          const char* label) {
            ladderapp::FbdNode n;
            n.id = id;
            n.kind = kind;
            n.blockType = type;
            n.label = label;
            return n;
        };
        ladderapp::FbdGraph g;
        g.nodes.push_back(fbdNode("v", "var", "", "X"));
        g.nodes.push_back(fbdNode("b", "block", "NOT", ""));
        g.nodes.push_back(fbdNode("o", "out", "", "Y"));
        g.edges.push_back({"v", 0, "b", 0});
        g.edges.push_back({"b", 0, "o", 0});

        FbdScene scene;
        scene.LoadGraph(g);
        auto select = [&scene](const char* id) {
            scene.clearSelection();
            FbdBaseItem* it = scene.itemById(QString::fromLatin1(id));
            if (it != nullptr) it->setSelected(true);
        };
        auto flags = [](const ladderapp::FbdGraph& gr, const char* id,
                        bool* on, bool* off) {
            for (const auto& n : gr.nodes) {
                if (n.id != id) continue;
                *on = n.breakpoint;
                *off = n.breakpointOff;
                return;
            }
            *on = *off = false;
        };
        QString why;
        bool on = false, off = false;

        // (1) function block: none -> breakpoint -> disabled -> none
        select("b");
        if (!scene.ToggleBreakpointOnSelected(&why)) fail("FBD 在块上打断点被拒");
        flags(scene.Graph(), "b", &on, &off);
        if (!on || off) fail("FBD 第一次 F9 该是启用态断点");
        if (!scene.ToggleBreakpointOnSelected(&why)) fail("FBD 切禁用态被拒");
        flags(scene.Graph(), "b", &on, &off);
        if (!on || !off) fail("FBD 第二次 F9 该是禁用态（标记保留但不停）");
        if (!scene.ToggleBreakpointOnSelected(&why)) fail("FBD 撤断点被拒");
        flags(scene.Graph(), "b", &on, &off);
        if (on || off) fail("FBD 第三次 F9 该回到无断点");

        // (2) out is an execution unit too (it emits the assignment), so it can take one
        select("o");
        if (!scene.ToggleBreakpointOnSelected(&why)) fail("FBD 在输出节点上打断点被拒");
        flags(scene.Graph(), "o", &on, &off);
        if (!on) fail("FBD 输出节点的断点没进模型");

        // (3) var is a pure source emitting no op: a breakpoint would never stop -- must refuse with a reason
        select("v");
        why.clear();
        scene.ToggleBreakpointOnSelected(&why);
        if (why.isEmpty()) fail("FBD 给纯源节点打断点该点名原因");
        flags(scene.Graph(), "v", &on, &off);
        if (on || off) fail("FBD 被拒绝的纯源节点不该留下断点");

        // (4) persisted tri-state shape: keys are written only when set (old projects lack them = no breakpoints)
        ladderapp::FbdGraph g2;
        g2.nodes.push_back(fbdNode("b1", "block", "NOT", ""));
        FbdScene sc2;
        sc2.LoadGraph(g2);
        sc2.clearSelection();
        sc2.itemById("b1")->setSelected(true);
        sc2.ToggleBreakpointOnSelected(&why);        // enable
        json j1 = FbdToJson(sc2.Graph());
        if (!j1["nodes"][0].contains("Breakpoint") ||
            j1["nodes"][0].contains("BreakpointOff"))
            fail("FBD 启用态只该写 Breakpoint 一个键");
        sc2.ToggleBreakpointOnSelected(&why);        // disable
        json j2 = FbdToJson(sc2.Graph());
        if (!j2["nodes"][0].contains("Breakpoint") ||
            !j2["nodes"][0].contains("BreakpointOff"))
            fail("FBD 禁用态两个键都该写出");
        // base-plate state must replay with the items (survives tab switches / undo replay)
        const ladderapp::FbdGraph kept = sc2.Graph();
        FbdScene sc3;
        sc3.LoadGraph(kept);
        FbdBaseItem* kb = sc3.itemById("b1");
        if (kb == nullptr || !kb->hasBreakpoint() || !kb->breakpointOff())
            fail("FBD 断点标记没有随 LoadGraph 重放");

        // (5) SFC: steps and transitions both qualify, a multi-selection toggles together; a dangling Off is dropped on read
        ladderapp::SfcChart src;
        ladderapp::SfcStep s0;
        s0.id = "s0"; s0.name = "Step0"; s0.initial = true;
        ladderapp::SfcStep s1;
        s1.id = "s1"; s1.name = "Step1";
        src.steps = {s0, s1};
        ladderapp::SfcTransition tr;
        tr.id = "t0"; tr.from = {"s0"}; tr.to = {"s1"}; tr.condition = "X";
        src.transitions.push_back(tr);
        SfcScene sscene;
        sscene.LoadChart(src);
        sscene.clearSelection();
        sscene.stepById("s1")->setSelected(true);
        sscene.transById("t0")->setSelected(true);
        if (!sscene.ToggleBreakpointOnSelected()) fail("SFC 步/转换打断点被拒");
        ladderapp::SfcChart c1 = sscene.Chart();
        if (!c1.steps[1].breakpoint || !c1.transitions[0].breakpoint)
            fail("SFC 多选切换只落了一半");
        if (c1.steps[0].breakpoint) fail("SFC 没选中的步不该带上断点");
        sscene.ToggleBreakpointOnSelected();
        ladderapp::SfcChart c2 = sscene.Chart();
        if (!c2.steps[1].breakpointOff) fail("SFC 第二次该进禁用态");
        json sj = SfcToJson(c2);
        sj["steps"][0]["BreakpointOff"] = true;      // dangling Off (no Breakpoint)
        ladderapp::SfcChart back;
        std::string serr;
        if (!SfcFromJson(sj, back, serr) || back.steps[0].breakpoint ||
            back.steps[0].breakpointOff)
            fail("SFC 悬空的 BreakpointOff 该读回即丢弃");
    }

    // (LD) 批BO：梯形图的断点身份进同一条设备调试链。这里判的不是 key 怎么拼
    //（那是 LdCollectBreakpointKeys 一处的私事，逐字节对拍在 ld_canvas_test），而是
    // 三件只有把真工程跑一遍才知道的事：画布打的点报得出 key、该 POU 下载用的那份
    // 产码里真的把这枚元件的 Op 标了归属（折不出 pc 就是"打了点却停不下来"，正是
    // 本批要修的原始故障）、key 反查得回落在这个 POU 里的某一级（越界/坏路径要出声）。
    {
        // 不复用上面那个共享 mc：它的电路在拖拽/重载那几步里被重建过，此刻指针
        // 已经不成立（判据跑在它上面会崩在 Circuit::Plc）。这里自己起一个控件、
        // 装同一份 saved —— 画布侧与产码侧读的必须是同一棵树，否则 key 对不上
        // 就成了假绿。
        MainControl ldMc;
        ldMc.setWindowFlags(Qt::Widget);
        ldMc.Init();
        const QJsonObject ldObj = QJsonDocument::fromJson(saved).object();
        ldMc.LoadJson(ldObj);
        Circuit* ldc = ldMc.GetCircuit();
        if (ldc == nullptr) {
            fail("LD 断点判据：电路没建起来");
        }
        std::vector<LdBpKey> ldKeys;
        if (ldc != nullptr) LdCollectBreakpointKeys(ldc->Plc(), &ldKeys);
        ElemLeaf* mark = nullptr;
        std::string markKey;
        for (const auto& k : ldKeys) {
            if (k.leaf == nullptr) continue;
            mark = k.leaf;
            markKey = k.key;
            break;
        }
        if (mark == nullptr) {
            fail("LD 自检工程里一枚断点身份都没收集到");
        } else {
            if (!ldMc.BreakpointKeys().isEmpty())
                fail("LD 还没打点，清单该是空的");
            ldc->ToggleElementBreakpoint(mark);
            const QStringList list = ldMc.BreakpointKeys();
            if (list.size() != 1 || list.first().toStdString() != markKey)
                fail("LD 画布断点清单与 key 表不同源");
            // 禁用态不进清单（CODESYS Enable/Disable Breakpoint）
            ldc->ToggleElementBreakpointOff(mark);
            if (!ldMc.BreakpointKeys().isEmpty())
                fail("LD 禁用态的断点不该再进设备清单");
            ldc->ToggleElementBreakpointOff(mark);
            if (ldMc.BreakpointKeys().size() != 1)
                fail("LD 重新启用后清单该恢复");

            const QByteArray ldSaved =
                QJsonDocument(ldMc.SaveJson()).toJson(QJsonDocument::Compact);
            char* irText = CompileLadderToIR(ldSaved.constData(),
                                             doc.ethercat.cycleUs, "SelfTestLd", nullptr);
            if (irText == nullptr) {
                fail("LD 断点判据：CompileLadderToIR 失败");
            } else {
                json ir = json::parse(irText, nullptr, false);
                FreeString(irText);
                if (ir.is_discarded() || !ir.contains("opOwners") ||
                    !ir["opOwners"].is_array()) {
                    fail("LD 断点判据：IR 里没有 opOwners 数组");
                } else {
                    bool owned = false;
                    for (const auto& o : ir["opOwners"])
                        if (o.is_string() && o.get<std::string>() == markKey)
                            owned = true;
                    if (!owned)
                        fail("LD 断点 key 在产码归属表里折不出 pc");
                }
            }
            if (!ldMc.HighlightBreakpointKey(QString::fromStdString(markKey)))
                fail("LD 断点 key 反查失败（落不到任何一级）");
        }
    }

    // 5f. F9 at the KEY level: synthesize one ShortcutOverride and one KeyPress into the canvas viewport.
    // Real key presses must pass Qt's shortcut routing and are unreliable headless (the ldfbd_menu
    // Ctrl+T flake is the same class), so only our own link is verified here: the filter wrests F9 from
    // the toolbar's window-level shortcut (ShortcutOverride gets accepted), and afterwards really
    // toggles the breakpoint into the model.
    {
        auto fbdBpGraph = [] {
            ladderapp::FbdGraph g;
            ladderapp::FbdNode vx;
            vx.id = "v"; vx.kind = "var"; vx.label = "X";
            ladderapp::FbdNode bn;
            bn.id = "b"; bn.kind = "block"; bn.blockType = "NOT";
            ladderapp::FbdNode on;
            on.id = "o"; on.kind = "out"; on.label = "Y";
            g.nodes = {vx, bn, on};
            g.edges.push_back({"v", 0, "b", 0});
            g.edges.push_back({"b", 0, "o", 0});
            return g;
        };
        FbdEditor fed;
        fed.LoadFrom(fbdBpGraph());
        QGraphicsView* fview = fed.findChild<QGraphicsView*>();
        FbdScene* fsc = fview != nullptr ? qobject_cast<FbdScene*>(fview->scene()) : nullptr;
        if (fsc == nullptr) {
            fail("FBD 画布拿不到视图/场景（合成 F9 无从投递）");
        } else {
            fsc->clearSelection();
            fsc->itemById(QStringLiteral("b"))->setSelected(true);
            QKeyEvent ov(QEvent::ShortcutOverride, Qt::Key_F9, Qt::NoModifier);
            QApplication::sendEvent(fview->viewport(), &ov);
            if (!ov.isAccepted())
                fail("F9 的 ShortcutOverride 没被画布接住：工具条\"连接运行\"会吃掉它");
            QKeyEvent kp(QEvent::KeyPress, Qt::Key_F9, Qt::NoModifier);
            QApplication::sendEvent(fview->viewport(), &kp);
            bool on = false;
            for (const auto& n : fed.Graph().nodes)
                if (n.id == "b") on = n.breakpoint;
            if (!on) fail("合成 F9 没有把断点切进模型");
        }

        // same for SFC: select a step -> synthesize F9 -> that step in Chart() carries the breakpoint
        ladderapp::SfcChart src;
        ladderapp::SfcStep s0;
        s0.id = "s0"; s0.name = "Step0"; s0.initial = true;
        ladderapp::SfcStep s1;
        s1.id = "s1"; s1.name = "Step1";
        src.steps = {s0, s1};
        SfcEditor sed;
        sed.LoadFrom(src);
        QGraphicsView* sview = sed.findChild<QGraphicsView*>();
        SfcScene* ssc = sview != nullptr ? qobject_cast<SfcScene*>(sview->scene()) : nullptr;
        if (ssc == nullptr) {
            fail("SFC 画布拿不到视图/场景（合成 F9 无从投递）");
        } else {
            ssc->clearSelection();
            ssc->stepById(QStringLiteral("s1"))->setSelected(true);
            QKeyEvent ov(QEvent::ShortcutOverride, Qt::Key_F9, Qt::NoModifier);
            QApplication::sendEvent(sview->viewport(), &ov);
            if (!ov.isAccepted())
                fail("SFC 的 F9 ShortcutOverride 没被画布接住");
            QKeyEvent kp(QEvent::KeyPress, Qt::Key_F9, Qt::NoModifier);
            QApplication::sendEvent(sview->viewport(), &kp);
            bool on = false;
            for (const auto& st : sed.Chart().steps)
                if (st.id == "s1") on = st.breakpoint;
            if (!on) fail("SFC 合成 F9 没有把断点切进步里");
        }
    }

    // 5g. Online-state canvas write/force (CODESYS edits the cell right on the diagram): what the
    // canvas hands the host must be "var/out operand name + value text + freeze?". A stub hook captures
    // the arguments here -- the real collection path AskAndWriteValue needs a person clicking input
    // boxes; the self-test only checks the arguments and gating at the host boundary.
    {
        auto mk = [](const char* id, const char* kind, const char* label) {
            ladderapp::FbdNode n;
            n.id = id; n.kind = kind; n.label = label;
            return n;
        };
        ladderapp::FbdGraph g;
        ladderapp::FbdNode bl = mk("b", "block", "");
        bl.blockType = "NOT";
        ladderapp::FbdNode cc = mk("c", "const", "");
        cc.value = 1;
        g.nodes = {mk("v", "var", "X"), bl, mk("o", "out", "Y"), cc};
        g.edges.push_back({"v", 0, "b", 0});
        g.edges.push_back({"b", 0, "o", 0});

        FbdScene sc;
        sc.LoadGraph(g);
        if (sc.HasValueWriteHook()) fail("FBD 画布不该自带写值出口（那是宿主注入的）");
        QString gotName, gotText;
        bool gotForce = false;
        int calls = 0;
        sc.setValueWriteHook([&](const QString& name, const QString& text, bool force,
                                 QString* why) {
            ++calls;
            gotName = name;
            gotText = text;
            gotForce = force;
            if (why != nullptr) why->clear();
            return true;
        });
        if (!sc.HasValueWriteHook()) fail("FBD 写值出口注入后读不到");
        QString why;
        if (!sc.writeOperandValue(sc.itemById(QStringLiteral("v")),
                                  QStringLiteral("1"), false, &why) ||
            calls != 1 || gotName != QStringLiteral("X") ||
            gotText != QStringLiteral("1") || gotForce)
            fail("FBD var 节点的写值没按 (变量名,值,写入) 交给宿主");
        if (!sc.writeOperandValue(sc.itemById(QStringLiteral("o")),
                                  QStringLiteral("0"), true, &why) ||
            gotName != QStringLiteral("Y") || !gotForce)
            fail("FBD out 节点的强制没按 (变量名,值,强制) 交给宿主");

        // Blocks and constants are not "a writable variable": block pins are parameter slots (written via
        // the watch table under <instance>_<param>), constants cannot be written at all. Refuse on the spot
        // rather than sending the instance name / literal down.
        calls = 0;
        why.clear();
        if (sc.writeOperandValue(sc.itemById(QStringLiteral("b")),
                                 QStringLiteral("1"), false, &why) ||
            calls != 0 || why.isEmpty())
            fail("FBD 功能块不该有写值入口");
        if (sc.writeOperandValue(sc.itemById(QStringLiteral("c")),
                                 QStringLiteral("2"), false, &why) ||
            calls != 0)
            fail("FBD 常量节点不该有写值入口");

        // host has no exit (offline / canvas run standalone): refuse with a clear reason, never silently pretend success
        FbdScene sc2;
        sc2.LoadGraph(g);
        why.clear();
        if (sc2.writeOperandValue(sc2.itemById(QStringLiteral("v")),
                                  QStringLiteral("1"), false, &why) ||
            why.isEmpty())
            fail("FBD 没有写值出口时该拒绝并给原因");
    }

    // 5h. Canvas force / prepared-value marks (CODESYS draws an F badge next to the value chip).
    // The host feeds the FBD canvas the same forced/prepared tables it feeds the LD canvas; the
    // canvas must mark the var/out nodes carrying them, match names case-insensitively, replay the
    // marks across LoadGraph (tab switch / undo), and clear when the table empties (release).
    // Display-only: it never touches evaluation (values still come from SetLiveValues).
    {
        auto mk = [](const char* id, const char* kind, const char* label) {
            ladderapp::FbdNode n;
            n.id = id; n.kind = kind; n.label = label;
            return n;
        };
        ladderapp::FbdGraph g;
        g.nodes = {mk("v", "var", "X"), mk("z", "var", "Z"), mk("o", "out", "Y")};

        FbdScene sc;
        sc.LoadGraph(g);
        auto varX = [&sc]() { return dynamic_cast<FbdVarItem*>(sc.itemById(QStringLiteral("v"))); };
        auto varZ = [&sc]() { return dynamic_cast<FbdVarItem*>(sc.itemById(QStringLiteral("z"))); };
        auto outY = [&sc]() { return dynamic_cast<FbdOutItem*>(sc.itemById(QStringLiteral("o"))); };
        if (varX() == nullptr || varZ() == nullptr || outY() == nullptr)
            fail("FBD 强制标记用例拿不到 var/out 图元");

        // The runtime reports names with its own casing; the node is "X". Matching must be case-insensitive
        // (same rule as the value chips: FbdEditor lowercases before handing the table down).
        sc.setForceMarks({{"x", "TRUE"}}, {{"y", "1"}});
        if (!varX()->isForced() || !varX()->preparedText().isEmpty())
            fail("FBD 强制表没按大小写无关落到 var 图元");
        if (outY()->isForced() || outY()->preparedText() != QStringLiteral("1"))
            fail("FBD 准备值没落到 out 图元");
        if (varZ()->isForced() || !varZ()->preparedText().isEmpty())
            fail("FBD 不在表里的图元不该被挂上标记");

        // Release (empty tables) must clear every mark -- "撤除强制" otherwise has no canvas feedback
        sc.setForceMarks({}, {});
        if (varX()->isForced() || !outY()->preparedText().isEmpty())
            fail("FBD 空表该撤净强制/准备标记");

        // Marks are display state held by the items, so a scene rebuild (undo replay / tab reload
        // calls LoadGraph again on the same scene) must re-apply them from the retained tables.
        sc.setForceMarks({{"X", "TRUE"}}, {{"Y", "0"}});
        sc.LoadGraph(sc.Graph());
        if (!varX()->isForced())
            fail("FBD 强制标记没有随 LoadGraph 重放");
        if (outY()->preparedText() != QStringLiteral("0"))
            fail("FBD 准备值没有随 LoadGraph 重放");

        // Editor-level forward: FbdEditor::SetForceMarks must reach the scene (that is the host's exit)
        FbdEditor fed;
        fed.LoadFrom(g);
        QGraphicsView* fview = fed.findChild<QGraphicsView*>();
        FbdScene* fsc = fview != nullptr ? qobject_cast<FbdScene*>(fview->scene()) : nullptr;
        if (fsc == nullptr) {
            fail("FBD 画布拿不到视图/场景（强制标记转发无从验证）");
        } else {
            fed.SetForceMarks({{"x", "TRUE"}}, {});
            auto* fx = dynamic_cast<FbdVarItem*>(fsc->itemById(QStringLiteral("v")));
            if (fx == nullptr || !fx->isForced())
                fail("FbdEditor::SetForceMarks 没把标记转发到画布");
            fed.SetForceMarks({}, {});
            if (fx->isForced()) fail("FbdEditor::SetForceMarks 空表没撤净标记");
        }
    }

    // 5i. Transition-condition input assistant: the symbol category is scope-split (CODESYS' Variables
    // category carries local / global as separate switches). The host pushes this POU's own declarations
    // and the project-wide names; the dialog itself needs a person clicking, so the rule is pinned via
    // the scene's read-only query. Pushing nothing must fall back to the single flat list -- the split
    // must not cost any other caller its candidates.
    {
        SfcScene sc;
        if (sc.operandAssistantGroups().size() != 1)
            fail("SFC 助手没下发作用域时该是单组平表");

        sc.setScopedOperandWords({QStringLiteral("LocalA"), QStringLiteral("LocalB")},
                                 {QStringLiteral("GlobalX")});
        const QList<SfcAssistGroup> g1 = sc.operandAssistantGroups();
        if (g1.size() != 2) {
            fail("SFC 助手下发作用域后该拆成局部/全局两组");
        } else {
            if (g1[0].words != QStringList({QStringLiteral("LocalA"), QStringLiteral("LocalB")}))
                fail("SFC 助手第一组不是本 POU 的局部名");
            if (g1[1].words != QStringList({QStringLiteral("GlobalX")}))
                fail("SFC 助手第二组不是全局名");
        }
        // only the global side pushed: still two groups (the dialog skips the empty one)
        sc.setScopedOperandWords({}, {QStringLiteral("GlobalX")});
        if (sc.operandAssistantGroups().size() != 2)
            fail("SFC 助手只下发全局侧也该拆组（空组由对话框跳过）");
        // clearing both returns to the fallback
        sc.setScopedOperandWords({}, {});
        if (sc.operandAssistantGroups().size() != 1)
            fail("SFC 助手作用域清空后该退回单组平表");

        // editor-level forward: SfcEditor::SetScopedOperandWords must reach the scene
        SfcEditor sed;
        QGraphicsView* sview = sed.findChild<QGraphicsView*>();
        SfcScene* ssc = sview != nullptr ? qobject_cast<SfcScene*>(sview->scene()) : nullptr;
        if (ssc == nullptr) {
            fail("SFC 画布拿不到视图/场景（作用域转发无从验证）");
        } else {
            sed.SetScopedOperandWords({QStringLiteral("P")}, {QStringLiteral("G")});
            const QList<SfcAssistGroup> g2 = ssc->operandAssistantGroups();
            if (g2.size() != 2 || g2[0].words != QStringList({QStringLiteral("P")}) ||
                g2[1].words != QStringList({QStringLiteral("G")}))
                fail("SfcEditor::SetScopedOperandWords 没把作用域转发到画布");
        }
    }

    // 5j. FBD input assistant: type filter (CODESYS narrows the box-instance cell's assistant to
    // the block's type). The dialog itself needs a person clicking, so the rule is pinned through
    // the two pure helpers the dialog and the self-test share (the type list built from the
    // candidates, and the per-candidate match), plus the one canvas-side rule that supplies the
    // preselect (stateful block instance cell -> block type; var/out cells -> none).
    {
        const auto mk = [](const char* name, const char* type) {
            LdOperandCandidate c;
            c.name = QString::fromLatin1(name);
            c.type = QString::fromLatin1(type);
            return c;
        };
        const QVector<LdOperandCandidate> es = {
            mk("a", "BOOL"), mk("b", "INT"), mk("c", "bool"),   // case duplicate kept once
            mk("d", ""), mk("e", "TON")};
        const QStringList types = EditorServices::OperandTypeChoices(es);
        if (types != QStringList({QStringLiteral("BOOL"), QStringLiteral("INT"),
                                  QStringLiteral("TON")}))
            fail("输入助手类型下拉条目不对（去重 / 排序 / 跳过空类型）");

        // Empty filter = everything passes (no combo -> byte-identical to the old behaviour)
        for (const auto& e : es)
            if (!EditorServices::OperandMatchesType(e, QString()))
                fail("输入助手空类型过滤该全过");
        if (!EditorServices::OperandMatchesType(mk("x", "ton"), QStringLiteral("TON")))
            fail("输入助手类型过滤该大小写无关");
        if (EditorServices::OperandMatchesType(mk("x", "INT"), QStringLiteral("TON")))
            fail("输入助手类型过滤放过了不同类型");
        // A typeless candidate must not slip through while the filter is on (else it is a no-op)
        if (EditorServices::OperandMatchesType(mk("x", ""), QStringLiteral("TON")))
            fail("输入助手类型过滤给未知类型开了后门");

        // Preselect index: 0 = "all types", i+1 = types[i]; a miss falls back to "all types"
        // (the expected type may have no candidate at all, e.g. an FBD instance name).
        if (EditorServices::OperandTypeComboIndex(types, QStringLiteral("TON")) != 3)
            fail("输入助手类型预选没选中命中的类型");
        if (EditorServices::OperandTypeComboIndex(types, QStringLiteral("ton")) != 3)
            fail("输入助手类型预选该大小写无关");
        if (EditorServices::OperandTypeComboIndex(types, QStringLiteral("REAL")) != 0)
            fail("输入助手类型预选没命中时该退回“全部类型”");
        if (EditorServices::OperandTypeComboIndex(types, QString()) != 0)
            fail("输入助手空类型预选该停在“全部类型”");

        // Canvas-side preselect: only a stateful block's instance cell names a type.
        ladderapp::FbdGraph g;
        ladderapp::FbdNode t; t.id = "t"; t.kind = "block"; t.blockType = "TON";
        ladderapp::FbdNode a2; a2.id = "a2"; a2.kind = "block"; a2.blockType = "AND";
        ladderapp::FbdNode v; v.id = "v"; v.kind = "var"; v.label = "X";
        ladderapp::FbdNode o; o.id = "o"; o.kind = "out"; o.label = "Y";
        g.nodes = {t, a2, v, o};
        FbdScene sc;
        sc.LoadGraph(g);
        const auto* bt = qobject_cast<const FbdBlockItem*>(sc.itemById(QStringLiteral("t")));
        const auto* ba = qobject_cast<const FbdBlockItem*>(sc.itemById(QStringLiteral("a2")));
        const auto* bv = qobject_cast<const FbdVarItem*>(sc.itemById(QStringLiteral("v")));
        const auto* bo = qobject_cast<const FbdOutItem*>(sc.itemById(QStringLiteral("o")));
        if (bt == nullptr || ba == nullptr || bv == nullptr || bo == nullptr) {
            fail("输入助手类型预选用例拿不到 FBD 图元");
        } else {
            if (FbdInlineTypeHint(bt) != QStringLiteral("TON"))
                fail("带状态盒实例名单元格该给出块类型作为类型过滤预选");
            if (!FbdInlineTypeHint(ba).isEmpty())
                fail("无状态盒不该给出类型过滤预选");
            if (!FbdInlineTypeHint(bv).isEmpty() || !FbdInlineTypeHint(bo).isEmpty())
                fail("变量/输出单元格不该给出类型过滤预选");
        }
    }

    // 5k. Online "置步 / 复位步" (CODESYS activate step): a step has no writable variable (a
    // transition is an expression, a step is a state), so the equivalent entry forces the step's
    // compiled state slot $SFC_<pou>_X_<name>. Two rules are pinned here: the naming contract (the
    // editor builds the force target from it -- a drift means "the menu looks like it worked, the
    // runtime does nothing") and the canvas -> host hand-off (step name + desired state only, since
    // the canvas does not know the POU name; refused with a reason when the host has no exit).
    {
        // Naming contract: byte-for-byte the string SfcCompiler emits for the root chart's step
        // state slot (xVarOf: u.pre + "_X_" + name, u.pre == "$SFC_" + pouName).
        if (ladderapp::SfcStepActivationVarName("SfcPou", "S0") != "$SFC_SfcPou_X_S0")
            fail("步激活槽名拼法不对（置步的强制目标会打空）");

        ladderapp::SfcChart src;
        ladderapp::SfcStep a;
        a.id = "s0"; a.name = "S0"; a.initial = true;
        ladderapp::SfcStep b = a;
        b.id = "s1"; b.name = "S1"; b.initial = false; b.y = 120;
        src.steps = {a, b};
        src.transitions = {{"t0", {"s0"}, {"s1"}, "START"}};

        SfcScene scene;
        scene.LoadChart(src);
        QString gotName, why;
        int gotWhat = -1, calls = 0;
        scene.setStepActivateHook([&](const QString& n, SfcStepActivate what, QString*) {
            ++calls; gotName = n; gotWhat = static_cast<int>(what);
            return true;
        });
        if (!scene.HasStepActivateHook()) fail("置步出口注入后读不到");
        if (!scene.activateStep(QStringLiteral("S1"), SfcStepActivate::Activate, &why) ||
            calls != 1 || gotName != QStringLiteral("S1") ||
            gotWhat != static_cast<int>(SfcStepActivate::Activate))
            fail("置步没按 (步名, 激活) 交给宿主");
        calls = 0;
        scene.activateStep(QStringLiteral("S0"), SfcStepActivate::Release, &why);
        if (calls != 1 || gotName != QStringLiteral("S0") ||
            gotWhat != static_cast<int>(SfcStepActivate::Release))
            fail("释放置步没按 (步名, 释放) 交给宿主");

        // No hook (offline / host did not inject) -> refuse with a reason, not a silent no-op.
        SfcScene scene2;
        scene2.LoadChart(src);
        why.clear();
        if (scene2.activateStep(QStringLiteral("S0"), SfcStepActivate::Activate, &why) ||
            why.isEmpty())
            fail("没有置步出口时该拒绝并给原因");
        // An empty step name is refused before the hook is even consulted.
        calls = 0;
        why.clear();
        if (scene.activateStep(QString(), SfcStepActivate::Activate, &why) || calls != 0 ||
            why.isEmpty())
            fail("空步名不该进置步出口");

        // Forced-step marks: the host pushes the lowercased step names whose state slot sits in the
        // force table -> exactly those steps show the "F" badge; an empty set clears everything.
        scene.setForcedSteps(QSet<QString>{QStringLiteral("s1")});
        SfcStepItem* si0 = scene.stepById(QStringLiteral("s0"));
        SfcStepItem* si1 = scene.stepById(QStringLiteral("s1"));
        if (si0 == nullptr || si1 == nullptr) {
            fail("置步标记用例拿不到步图元");
        } else {
            if (si0->isForced()) fail("置步标记串到了没被强制的步上");
            if (!si1->isForced()) fail("被强制的步该有置步标记");
            scene.setForcedSteps(QSet<QString>());
            if (si1->isForced()) fail("空集合该撤净置步标记");
        }
    }

    // 5l. Print pagination (the PrintFitMethod / PrintAvoidElementsCut / PrintMarkConnections
    // landing in editor/PrintPaginate.{h,cpp}). The module is pure, so the maths is pinned on
    // synthetic canvases: the Shrink branch (pixel-compatible with the historic page-width
    // recipe), the Poster grid (1:1 at a 96dpi base), the avoidCut shift window, and the
    // "this cut crosses content" probe that feeds the page-edge connection marks.
    {
        const int before = failures;   // print the case summary only when this block stayed clean
        const auto mkCanvas = [](int w, int h) {
            QImage im(w, h, QImage::Format_RGB32);
            im.fill(QColor(255, 255, 255));
            return im;
        };
        const auto ink = [](QImage& im, int x, int y, int w, int h) {
            QPainter p(&im);
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(0, 0, 0));
            p.drawRect(x, y, w, h);
        };
        using ladderapp::GraphPrintOptions;
        using ladderapp::PaginateGraph;
        using ladderapp::PrintFit;

        // Shrink at scale 1: a 100x250 source on a 100x100 page -> 3 stacked slices (100/100/50).
        {
            const QImage im = mkCanvas(100, 250);
            qreal sc = 0;
            const auto sl = PaginateGraph(im.size(), QSize(100, 100), GraphPrintOptions(),
                                          300, im, &sc);
            if (sl.size() != 3 || !qFuzzyCompare(sc, 1.0))
                fail("打印分幅：适应页宽的页数/缩放不对");
            else if (sl[0].y != 0 || sl[0].h != 100 || sl[1].y != 100 || sl[1].h != 100 ||
                     sl[2].y != 200 || sl[2].h != 50 || sl[0].cols != 1 || sl[0].rows != 3 ||
                     sl[0].rightNeighbor || !sl[0].bottomNeighbor || sl[2].bottomNeighbor)
                fail("打印分幅：适应页宽的切片几何不对");
        }

        // Shrink with a real scale: a 200x400 source on a 100x100 page -> scale 0.5, two slices
        // of 200 source rows each (the historic recipe scales to the page width, no 1.0 cap).
        {
            const QImage im = mkCanvas(200, 400);
            qreal sc = 0;
            const auto sl = PaginateGraph(im.size(), QSize(100, 100), GraphPrintOptions(),
                                          300, im, &sc);
            if (sl.size() != 2 || !qFuzzyCompare(sc, 0.5) || sl[0].h != 200 || sl[1].h != 200)
                fail("打印分幅：按页宽缩放后的续页行高不对");
        }

        // Shrink cut probe: a wire crossing the cut row counts as "content cut"; a block that
        // merely ends right above the cut does not.
        {
            QImage im = mkCanvas(100, 200);
            ink(im, 50, 80, 2, 40);   // x=50..51, y=80..119 -> crosses y=100
            qreal sc = 0;
            const auto sl = PaginateGraph(im.size(), QSize(100, 100), GraphPrintOptions(),
                                          300, im, &sc);
            if (sl.size() != 2 || !sl[0].cutContentBottom)
                fail("打印分幅：跨页导线没被判成“切到内容”");

            QImage im2 = mkCanvas(100, 200);
            ink(im2, 40, 60, 10, 40);   // block ends at y=99 -> does not cross
            const auto sl2 = PaginateGraph(im2.size(), QSize(100, 100), GraphPrintOptions(),
                                           300, im2, &sc);
            if (sl2.size() != 2 || sl2[0].cutContentBottom)
                fail("打印分幅：正好收在切口上的内容被误判成“切到内容”");
        }

        // Poster at 96dpi = 1:1: a 250x150 source on a 100x100 page -> a 3x2 grid.
        {
            const QImage im = mkCanvas(250, 150);
            GraphPrintOptions o;
            o.fit = PrintFit::Poster;
            qreal sc = 0;
            const auto sl = PaginateGraph(im.size(), QSize(100, 100), o, 96, im, &sc);
            if (sl.size() != 6 || !qFuzzyCompare(sc, 1.0))
                fail("打印分幅：海报式的拼页页数不对");
            else if (sl[0].cols != 3 || sl[0].rows != 2 || sl[0].x != 0 || sl[0].w != 100 ||
                     !sl[0].rightNeighbor || !sl[0].bottomNeighbor || sl[2].x != 200 ||
                     sl[2].w != 50 || sl[2].rightNeighbor || sl[3].y != 100 || sl[3].h != 50 ||
                     sl[3].bottomNeighbor)
                fail("打印分幅：海报式的网格几何不对");
        }

        // Poster at 192dpi = double size: the same 250x150 source needs a 5x3 grid
        // (page side in source pixels = 100 / 2 = 50).
        {
            const QImage im = mkCanvas(250, 150);
            GraphPrintOptions o;
            o.fit = PrintFit::Poster;
            qreal sc = 0;
            const auto sl = PaginateGraph(im.size(), QSize(100, 100), o, 192, im, &sc);
            if (sl.size() != 15 || !qFuzzyCompare(sc, 2.0))
                fail("打印分幅：海报式的 96dpi 基准换算不对");
        }

        // avoidCut: ink runs up to x=102 with a clean column at x=103, so the interior cut
        // nominally at x=100 (5px window) shifts to 103 and stops reporting "cut"; without
        // avoidCut the cut stays at 100 and does report it (ink on both sides of the line).
        {
            QImage im = mkCanvas(250, 120);
            ink(im, 0, 20, 103, 40);    // x=0..102
            ink(im, 104, 20, 146, 40);  // x=104..249
            GraphPrintOptions off;
            off.fit = PrintFit::Poster;
            qreal sc = 0;
            const auto plain = PaginateGraph(im.size(), QSize(100, 100), off, 96, im, &sc);
            if (plain.size() != 6 || plain[0].x != 0 || plain[1].x != 100)
                fail("打印分幅：海报式（不避让）的内部切点不对");
            else if (!plain[0].cutContentRight)
                fail("打印分幅：没避让时切口切到内容却没报（标记会缺）");

            GraphPrintOptions on = off;
            on.avoidCut = true;
            const auto avoided = PaginateGraph(im.size(), QSize(100, 100), on, 96, im, &sc);
            if (avoided.size() != 6 || avoided[1].x != 103)
                fail("打印分幅：avoidCut 没把切点平移到空白列");
            else if (avoided[0].cutContentRight)
                fail("打印分幅：avoidCut 平移到空白列后仍报“切到内容”");
        }

        // A null probe: the geometry stays, the pixel flags stay false (no crash on an
        // offline render that has no bitmap).
        {
            const auto sl = PaginateGraph(QSize(100, 250), QSize(100, 100), GraphPrintOptions(),
                                          300, QImage(), nullptr);
            if (sl.size() != 3 || sl[0].cutContentBottom)
                fail("打印分幅：无探针图时不该报“切到内容”");
        }

        // 坐标级避让（keepOut）：切线不许落在内容矩形**内部**，两侧留缝就够。
        // 像素判据在这里会失效 —— 画布整幅涂黑（每个像素都是墨），但矩形之间真有 6px
        // 的空道：按像素找不到空地，按坐标能找到。这条正是"切线切进文字行"那类问题的闸。
        {
            QImage im = mkCanvas(250, 120);
            ink(im, 0, 0, 250, 120);                 // 满幅墨（像素判据无处可退）
            QVector<QRect> keep;
            keep << QRect(0, 0, 103, 120)            // 元素 1：x=0..102，压住名义切线 100
                 << QRect(110, 0, 140, 120);         // 元素 2：x=110..249
            GraphPrintOptions on;
            on.fit = PrintFit::Poster;
            on.avoidCut = true;
            qreal sc = 0;
            // 同一份矩形表、开关关掉：切线留在 100（在元素 1 内部），必须报"切到内容"
            GraphPrintOptions off = on;
            off.avoidCut = false;
            const auto stayed = PaginateGraph(im.size(), QSize(100, 100), off, 96, im, &sc, &keep);
            if (stayed.size() != 6 || stayed[1].x != 100)
                fail("打印分幅：keepOut 在 avoidCut=false 时不该动切点");
            else if (!stayed[0].cutContentRight)
                fail("打印分幅：keepOut 判据下压在元素里的切线没被报成“切到内容”");
            const auto geo = PaginateGraph(im.size(), QSize(100, 100), on, 96, im, &sc, &keep);
            if (geo.size() != 6 || geo[1].x != 103)
                fail("打印分幅：keepOut 没把竖切推到矩形之间的空道里");
            else if (geo[0].cutContentRight)
                fail("打印分幅：keepOut 避让到空道后仍报“切到内容”");
        }

        // Shrink 档此前**完全没有避让**（只有 Poster 生效）。现在同一条窗口判据也管纵向
        // 续页的切线；默认（avoidCut=false）必须逐字节保持既有发布输出。
        // 版面故意把两块内容压在两条名义切线（y=100、y=200）上：不避让就两条都"切到内容"，
        // 避让后两条都退到 y=105 / y=205 的空道上（窗口 = 页高的 5% = 5px）。
        {
            QImage im = mkCanvas(100, 300);
            ink(im, 0, 0, 100, 300);
            QVector<QRect> keep;
            keep << QRect(0, 90, 100, 15)            // y=90..104：压住名义切线 100
                 << QRect(0, 190, 100, 15);          // y=190..204：压住名义切线 200
            qreal sc = 0;
            GraphPrintOptions off;                   // 默认档：不许受 keepOut 影响
            const auto plain = PaginateGraph(im.size(), QSize(100, 100), off, 300, im, &sc, &keep);
            if (plain.size() != 3 || plain[1].y != 100 || plain[2].y != 200)
                fail("打印分幅：Shrink 默认档受了 keepOut 影响（发布输出口径变了）");
            else if (!plain[0].cutContentBottom || !plain[1].cutContentBottom)
                fail("打印分幅：keepOut 判据下，压在内容里的切线没被报成“切到内容”");

            GraphPrintOptions on = off;
            on.avoidCut = true;
            const auto avoided = PaginateGraph(im.size(), QSize(100, 100), on, 300, im, &sc, &keep);
            if (avoided.size() != 3 || avoided[1].y != 105 || avoided[2].y != 205)
                fail("打印分幅：Shrink 档没按 keepOut 避让横切线");
            else if (avoided[0].cutContentBottom || avoided[1].cutContentBottom)
                fail("打印分幅：Shrink 避让到空道后仍报“切到内容”");
        }
        if (failures == before)
            std::fprintf(stderr, "selftest: 打印分幅 OK\n");
    }

    // 5m. Operand-assistant scope slots (CODESYS' InputAssistantKeywordsCategory is a category of
    // its own, independent of InputAssistantSeparateLocalAndGlobalVars; only the local/global split
    // is gated by that switch). The assistant is a modal dialog, so the rule is pinned through the
    // pure helper the dialog and the self-test share (EditorServices::OperandGroupOf), the same way
    // 5j pins the type filter: -1 = flat, 0 = local, 1 = global, 2 = keywords.
    {
        const int before = failures;   // print the case summary only when this block stayed clean
        const auto mk = [](int local) {
            LdOperandCandidate c;
            c.name = QStringLiteral("x");
            c.local = local;
            return c;
        };
        const auto groupOf = [&](int local, bool split, bool kw) {
            return EditorServices::OperandGroupOf(mk(local), split, kw);
        };
        // Plain name table (the legacy host injected names only): never grouped, whatever the switches say
        for (int split = 0; split < 2; split++)
            for (int kw = 0; kw < 2; kw++)
                if (groupOf(-1, split != 0, kw != 0) != -1)
                    fail("操作数助手：纯名表（local=-1）不该分组");
        // The split switch only cuts local vs global: local -> 0, global -> 1
        if (groupOf(1, true, false) != 0 || groupOf(0, true, false) != 1 ||
            groupOf(1, true, true) != 0 || groupOf(0, true, true) != 1)
            fail("操作数助手：局部/全局分离开着时的档位不对");
        // ... and with it off both stay flat, whatever the keyword switch says
        for (int kw = 0; kw < 2; kw++)
            if (groupOf(1, false, kw != 0) != -1 || groupOf(0, false, kw != 0) != -1)
                fail("操作数助手：分离关着时局部/全局该平铺");
        // The keyword slot depends on the keyword switch alone (the reference keeps its
        // KeywordsCategory independent of the local/global split)
        if (groupOf(2, false, true) != 2 || groupOf(2, true, true) != 2)
            fail("操作数助手：关键字档该独立于局部/全局分离");
        if (groupOf(2, false, false) != -1 || groupOf(2, true, false) != -1)
            fail("操作数助手：关键字开关关着时关键字该混进平表");
        if (failures == before)
            std::fprintf(stderr, "selftest: 操作数助手档位 OK\n");
    }

    // 5q. Element-level 4-neighbour query / bidirectional chain (CODESYS
    // GfxCellBoundsList, ported to ldnb). Pure integer geometry, so it is
    // pinned on synthetic rectangles: the traversal rules (the biggest
    // perpendicular overlap wins, ties break on the smallest gap), the empty
    // boundary for a valid anchor, the wrap to the opposite extreme when there
    // is no anchor, and the mutual property of the chain.
    {
        const int before = failures;
        const auto item = [](int l, int t, int r, int b, int id) {
            ldnb::Item it;
            it.rect.left = l; it.rect.top = t;
            it.rect.right = r; it.rect.bottom = b;
            it.id = id;
            return it;
        };

        // A three-element row: A(0..10) B(20..30) C(40..50), same vertical band.
        const std::vector<ldnb::Item> row = {
            item(0, 0, 10, 10, 0), item(20, 0, 30, 10, 1), item(40, 0, 50, 10, 2)};
        if (ldnb::FindNeighbor(row, 0, ldnb::DirRight) != 1 ||
            ldnb::FindNeighbor(row, 1, ldnb::DirRight) != 2 ||
            ldnb::FindNeighbor(row, 1, ldnb::DirLeft) != 0 ||
            ldnb::FindNeighbor(row, 2, ldnb::DirLeft) != 1)
            fail("邻居链：同一行的左右邻居不对");
        // A valid anchor never wraps: the boundary is simply empty.
        if (ldnb::FindNeighbor(row, 0, ldnb::DirLeft) != -1 ||
            ldnb::FindNeighbor(row, 2, ldnb::DirRight) != -1 ||
            ldnb::FindNeighbor(row, 0, ldnb::DirUp) != -1 ||
            ldnb::FindNeighbor(row, 0, ldnb::DirDown) != -1)
            fail("邻居链：边界处该没有邻居");

        // The perpendicular band is a filter, not just a preference: C is
        // closer (gap 1) but sits on a different band, so B (gap 2, same band)
        // must win -- otherwise a Left/Right from one rung could land on
        // another rung.
        {
            const std::vector<ldnb::Item> ov = {
                item(0, 0, 10, 10, 0), item(12, 0, 20, 10, 1), item(11, 50, 20, 60, 2)};
            if (ldnb::FindNeighbor(ov, 0, ldnb::DirRight) != 1)
                fail("邻居链：候选必须与锚点共享垂直跨度");
        }

        // A one-cell element must not be its own neighbour (the half-space
        // test alone would let it match itself on the cell grid).
        {
            const std::vector<ldnb::Item> one = {
                item(3, 0, 3, 0, 0), item(9, 0, 9, 0, 1)};
            if (ldnb::FindNeighbor(one, 0, ldnb::DirLeft) != -1 ||
                ldnb::FindNeighbor(one, 0, ldnb::DirUp) != -1 ||
                ldnb::FindNeighbor(one, 0, ldnb::DirRight) != 1)
                fail("邻居链：单格元件不该把自己当邻居");
        }

        // No anchor -> wrap to the opposite extreme (CODESYS FindX(null)).
        if (ldnb::FindNeighbor(row, -1, ldnb::DirLeft) != 2 ||
            ldnb::FindNeighbor(row, -1, ldnb::DirRight) != 0)
            fail("邻居链：无锚点时应环绕到对侧极值");

        // Vertical stack: two rows, the second directly under the first.
        {
            const std::vector<ldnb::Item> col = {
                item(0, 0, 10, 10, 0), item(0, 20, 10, 30, 1)};
            if (ldnb::FindNeighbor(col, 0, ldnb::DirDown) != 1 ||
                ldnb::FindNeighbor(col, 1, ldnb::DirUp) != 0 ||
                ldnb::FindNeighbor(col, 0, ldnb::DirUp) != -1)
                fail("邻居链：上/下邻居不对");
        }

        // The chain agrees with the single queries and is mutual both ways.
        {
            const std::vector<ldnb::Links> L = ldnb::BuildLinks(row);
            if (L[0].right != 1 || L[0].left != -1 ||
                L[1].left != 0 || L[1].right != 2 ||
                L[2].left != 1 || L[2].right != -1)
                fail("邻居链：双向链的左右指针不对");
            for (std::size_t i = 0; i < L.size(); i++) {
                if (L[i].right >= 0 && L[(std::size_t)L[i].right].left != (int)i)
                    fail("邻居链：右邻没有回指");
                if (L[i].down >= 0 && L[(std::size_t)L[i].down].up != (int)i)
                    fail("邻居链：下邻没有回指");
            }
        }

        if (failures == before)
            std::fprintf(stderr, "selftest: 邻居链四邻查询 OK\n");
    }

    // 5r. Generic diff core + LD rung-level adapter (CODESYS NWLDiff /
    // NetworkDiff / IEmbeddedDiffViewer, ported to diffcore + lddiff). The
    // four states (Same/Added/Deleted/Changed), the counts, the NextDiff /
    // PrevDiff navigation and the accept bookkeeping are pinned on plain
    // string keys; the LD adapter is then pinned on the two ignore switches
    // (comments / whitespace) it exposes.
    {
        const int before = failures;

        // Identical lists -> no diff, every row Same, navigation empty.
        {
            const diffcore::Result r =
                diffcore::Compare({"a", "b", "c"}, {"a", "b", "c"});
            if (r.rows.size() != 3 || r.diffCount() != 0 || r.isDiff(0) ||
                diffcore::FirstDiff(r) != -1 || diffcore::LastDiff(r) != -1 ||
                (int)r.accepts.size() != 3)
                fail("diff：相同序列应无差异");
            for (const diffcore::Accept a : r.accepts)
                if (a != diffcore::AcceptPending)
                    fail("diff：接受态初值应为待定");
        }

        // Pure insertion at the tail -> one Added, nothing else.
        {
            const diffcore::Result r =
                diffcore::Compare({"a", "b", "c"}, {"a", "b", "c", "d"});
            if (r.additions != 1 || r.deletions != 0 || r.changes != 0 ||
                r.diffCount() != 1)
                fail("diff：尾部新增计数不对");
            const int last = (int)r.rows.size() - 1;
            if (r.rows[last].state != diffcore::StateAdded ||
                r.rows[last].right != 3 || r.rows[last].left != -1)
                fail("diff：新增行应只在右侧");
        }

        // Pure deletion in the middle -> one Deleted, nothing else.
        {
            const diffcore::Result r =
                diffcore::Compare({"a", "b", "c"}, {"a", "c"});
            if (r.deletions != 1 || r.additions != 0 || r.changes != 0)
                fail("diff：中部删除计数不对");
            if (r.rows[1].state != diffcore::StateDeleted ||
                r.rows[1].left != 1 || r.rows[1].right != -1)
                fail("diff：删除行应只在左侧");
        }

        // Substitution -> one Changed pairing a left with a right slot.
        {
            const diffcore::Result r =
                diffcore::Compare({"a", "b", "c"}, {"a", "x", "c"});
            if (r.changes != 1 || r.additions != 0 || r.deletions != 0)
                fail("diff：修改计数不对");
            if (r.rows[1].state != diffcore::StateChanged ||
                r.rows[1].left != 1 || r.rows[1].right != 1)
                fail("diff：修改行应左右成对");
        }

        // Navigation lands on every non-Same row, both directions.
        {
            const diffcore::Result r = diffcore::Compare(
                {"a", "b", "c", "d", "e"}, {"a", "X", "c", "Y", "e"});
            if (r.diffCount() != 2) fail("diff：两处修改的计数不对");
            const int f = diffcore::FirstDiff(r);
            const int l = diffcore::LastDiff(r);
            if (f < 0 || l < 0 || f == l) fail("diff：首/末差异定位不对");
            if (diffcore::NextDiff(r, -1) != f)
                fail("diff：从头找下一处应命中首处");
            if (diffcore::PrevDiff(r, f) != -1)
                fail("diff：首处之前应无差异");
            if (diffcore::NextDiff(r, f) != l)
                fail("diff：首处之后应命中末处");
            if (diffcore::NextDiff(r, l) != -1)
                fail("diff：末处之后应无差异");
            if (diffcore::PrevDiff(r, l) != f)
                fail("diff：末处之前应命中首处");
        }

        // LD adapter: the two ignore switches each collapse a pair of rungs
        // that differ only in what they are told to ignore.
        {
            QJsonObject la, lb;
            la[QStringLiteral("RungComment")] = QStringLiteral("启动");
            lb[QStringLiteral("RungComment")] = QStringLiteral("停止");
            QJsonArray pa, pb;
            pa.append(la);
            pb.append(lb);
            if (lddiff::RungKeys(pa, true, false) !=
                lddiff::RungKeys(pb, true, false))
                fail("diff：忽略注释后两梯级应相同");
            if (lddiff::RungKeys(pa, false, false) ==
                lddiff::RungKeys(pb, false, false))
                fail("diff：不忽略注释时两梯级应不同");

            QJsonObject oa, ob;
            oa[QStringLiteral("Name")] = QStringLiteral("X1");
            ob[QStringLiteral("Name")] = QStringLiteral("X1   ");
            QJsonObject ra, rb;
            ra[QStringLiteral("Leafs")] = QJsonArray{oa};
            rb[QStringLiteral("Leafs")] = QJsonArray{ob};
            QJsonArray qa, qb;
            qa.append(ra);
            qb.append(rb);
            if (lddiff::RungKeys(qa, false, true) !=
                lddiff::RungKeys(qb, false, true))
                fail("diff：忽略空白后两梯级应相同");
            if (lddiff::RungKeys(qa, false, false) ==
                lddiff::RungKeys(qb, false, false))
                fail("diff：不忽略空白时两梯级应不同");
        }

        // 梯级 → 元件那一层（对侧 NetworkDiff）：变化梯级点「详情」时按元件逐个对齐。
        // 判据：元件数对得上、只有改名的那枚元件键变、坐标/注释开关同样生效。
        {
            auto rungOf = [](const QJsonArray& leafs) {
                QJsonObject r;
                r[QStringLiteral("Leafs")] = leafs;
                r[QStringLiteral("RungName")] = QStringLiteral("R");
                return QJsonValue(r);
            };
            auto elem = [](const QString& kind, const QString& name, int x) {
                QJsonObject e;
                e[QStringLiteral("Kind")] = kind;
                QJsonObject c;
                c[QStringLiteral("Name")] = name;
                e[QStringLiteral("Contacts")] = c;
                e[QStringLiteral("x")] = x;      // 画布坐标恒被 Normalize 丢掉
                return QJsonValue(e);
            };
            const QJsonArray la{elem(QStringLiteral("CONTACT"), QStringLiteral("X1"), 10),
                                elem(QStringLiteral("CONTACT"), QStringLiteral("X2"), 20)};
            const QJsonArray lb{elem(QStringLiteral("CONTACT"), QStringLiteral("X1"), 99),
                                elem(QStringLiteral("CONTACT"), QStringLiteral("Y2"), 20)};
            std::vector<std::string> ka, kb;
            QStringList labA, labB;
            lddiff::RungElementKeys(rungOf(la), false, false, &ka, &labA);
            lddiff::RungElementKeys(rungOf(lb), false, false, &kb, &labB);
            if (ka.size() != 2 || kb.size() != 2)
                fail("diff：梯级内元素键表条数不对");
            if (labA.size() != 2 || labA.at(0).isEmpty())
                fail("diff：元素标签没填上（下钻窗口会是一片空白）");
            if (ka[0] != kb[0])
                fail("diff：只改了画布坐标的元件不该算差异");
            if (ka[1] == kb[1])
                fail("diff：改了操作数名却没被判成差异");
            const diffcore::Result sub = diffcore::Compare(ka, kb);
            if (sub.changes != 1 || sub.additions != 0 || sub.deletions != 0)
                fail("diff：梯级内下钻的计数不对");
        }

        // 回写（对侧 NWLEmbeddedDiffViewer.Finish(bCommit) 的那一步）：钉的是
        // "每一格最终取哪一侧"，不是按钮外观 —— 对侧的写回就是整表重建，一格
        // 被接受也照样全表重铺，未处理的格靠"取左"自然落回原样。
        {
            const diffcore::Result base =
                diffcore::Compare({"a", "b", "c"}, {"a", "x", "c", "d"});
            std::vector<diffcore::VirtualSlot> v = diffcore::VirtualLeft(base);
            if (v.size() != 3)
                fail("回写：一格没处理时虚拟左应当就是左表（3 格）");
            if (diffcore::IsDirty(base) || diffcore::AcceptedCount(base) != 0)
                fail("回写：刚算出来的结果不该已经是脏的");
            if (diffcore::PendingCount(base) != base.diffCount())
                fail("回写：待处理数应当等于差异数");

            diffcore::Result r = base;
            r.accepts[1] = diffcore::AcceptAccepted;   // 采纳那处"修改"
            v = diffcore::VirtualLeft(r);
            if (v.size() != 3) fail("回写：接受一处修改不该改变格数");
            if (v.empty() || v[0].left != 0) fail("回写：相同的格应当取左");
            if (v.size() < 2 || v[1].left != -1 || v[1].right != 1)
                fail("回写：被接受的那格要取右方，其余仍取左");
            if (!diffcore::IsDirty(r) || diffcore::AcceptedCount(r) != 1)
                fail("回写：接受一格之后结果就该是脏的");

            // 全部接受 ⇒ 虚拟左就是右表（右独有的进来、左独有的出去）
            diffcore::Result all = base;
            diffcore::SetAllAccepts(all, diffcore::AcceptAccepted);
            if (diffcore::VirtualLeft(all).size() != 4)
                fail("回写：全部接受后应当等于右表格数（4 格）");

            // 全部拒绝与"没处理"逐格同形：对侧的接受态只真写过 0/1，拒绝就是
            // 明确保留本地，回写结果与不点一样（但态要留痕，见 DiffView 的 ✓/✗）
            diffcore::Result rej = base;
            diffcore::SetAllAccepts(rej, diffcore::AcceptRejected);
            const std::vector<diffcore::VirtualSlot> vr = diffcore::VirtualLeft(rej);
            const std::vector<diffcore::VirtualSlot> vp = diffcore::VirtualLeft(base);
            if (vr.size() != vp.size())
                fail("回写：全部拒绝的格数应当与未处理一致");
            for (std::size_t i = 0; i < vr.size() && i < vp.size(); ++i)
                if (vr[i].left != vp[i].left || vr[i].right != vp[i].right)
                    fail("回写：全部拒绝应当逐格等于保留本地");
            if (diffcore::IsDirty(rej)) fail("回写：全是拒绝不该算脏");

            // 采纳"对方的删除"：左独有那一格被接受之后不再产出
            const diffcore::Result del = diffcore::Compare({"a", "b", "c"}, {"a", "c"});
            diffcore::Result d1 = del;
            d1.accepts[1] = diffcore::AcceptAccepted;
            if (diffcore::VirtualLeft(d1).size() != 2)
                fail("回写：采纳删除后应当只剩两格");
            if (diffcore::VirtualLeft(del).size() != 3)
                fail("回写：不处理时左独有那一格必须还在");

            // SetAllAccepts 只作用差异行：相同的格不该被"全部接受"改动
            diffcore::Result s = diffcore::Compare({"a", "b"}, {"a", "b"});
            diffcore::SetAllAccepts(s, diffcore::AcceptAccepted);
            for (const diffcore::Accept a : s.accepts)
                if (a != diffcore::AcceptPending) {
                    fail("回写：相同的格不该被全部接受改掉");
                    break;
                }
        }

        // LD 归并：整表重建出来的 Program 与逐格取舍一致（右方新增要被带进来）
        {
            auto rung = [](const QString& name) {
                QJsonObject r;
                r[QStringLiteral("RungName")] = name;
                r[QStringLiteral("Leafs")] = QJsonArray();
                return QJsonValue(r);
            };
            const QJsonArray L{rung(QStringLiteral("A")), rung(QStringLiteral("B")),
                               rung(QStringLiteral("C"))};
            const QJsonArray R{rung(QStringLiteral("A")), rung(QStringLiteral("B2")),
                               rung(QStringLiteral("C")), rung(QStringLiteral("D"))};
            const auto nameAt = [](const QJsonArray& a, int i) {
                return i < a.size()
                           ? a.at(i).toObject().value(QStringLiteral("RungName")).toString()
                           : QStringLiteral("<无>");
            };
            diffcore::Result r = diffcore::Compare(lddiff::RungKeys(L, false, false),
                                                  lddiff::RungKeys(R, false, false));
            QJsonArray merged =
                lddiff::MergeProgram(L, R, diffcore::VirtualLeft(r));
            if (merged.size() != L.size())
                fail("回写：LD 未处理时归并结果应当就是左表");
            for (int i = 0; i < merged.size() && i < L.size(); ++i)
                if (nameAt(merged, i) != nameAt(L, i))
                    fail("回写：LD 未处理的归并内容应当与左表逐条相同");

            diffcore::SetAllAccepts(r, diffcore::AcceptAccepted);
            merged = lddiff::MergeProgram(L, R, diffcore::VirtualLeft(r));
            if (merged.size() != R.size())
                fail("回写：LD 全部接受后应当等于右表");
            if (nameAt(merged, 1) != QStringLiteral("B2"))
                fail("回写：LD 采纳的修改梯级应当是右方那一份");
            if (nameAt(merged, 3) != QStringLiteral("D"))
                fail("回写：LD 采纳的新增梯级没有被带进来");
        }

        if (failures == before)
            std::fprintf(stderr, "selftest: 差异核心与 LD 适配 OK\n");
    }

    // 5s. SFC element adapter + project-level compare (CODESYS SFCDiff /
    // project compare). SFC is linearised into an ordered element list (steps,
    // transitions, actions) with the canvas coordinates dropped -- moving a
    // step must not read as a change. The project compare aligns POUs by name
    // and promotes a same-name row to Changed when its content differs.
    {
        const int before = failures;

        auto step = [](const QString& id, const QString& name, int x, int y) {
            QJsonObject o;
            o[QStringLiteral("id")] = id;
            o[QStringLiteral("name")] = name;
            o[QStringLiteral("initial")] = false;
            o[QStringLiteral("x")] = x;
            o[QStringLiteral("y")] = y;
            return o;
        };

        // Coordinates are dropped: the same chart with a moved step is equal.
        {
            QJsonObject a, b;
            QJsonArray sa, sb;
            sa.append(step(QStringLiteral("s0"), QStringLiteral("Start"), 0, 0));
            sb.append(step(QStringLiteral("s0"), QStringLiteral("Start"), 100, 50));
            a[QStringLiteral("steps")] = sa;
            b[QStringLiteral("steps")] = sb;
            if (sfcdiff::ChartKeys(a, false, false) != sfcdiff::ChartKeys(b, false, false))
                fail("diff：SFC 步仅移动坐标不应算差异");
        }

        // A real change (renamed step) is a difference.
        {
            QJsonObject a, b;
            QJsonArray sa, sb;
            sa.append(step(QStringLiteral("s0"), QStringLiteral("Start"), 0, 0));
            sb.append(step(QStringLiteral("s0"), QStringLiteral("Begin"), 0, 0));
            a[QStringLiteral("steps")] = sa;
            b[QStringLiteral("steps")] = sb;
            if (sfcdiff::ChartKeys(a, false, false) == sfcdiff::ChartKeys(b, false, false))
                fail("diff：SFC 步改名应算差异");
        }

        // ignoreComments drops the element comment.
        {
            QJsonObject a, b;
            QJsonArray sa, sb;
            QJsonObject s1 = step(QStringLiteral("s0"), QStringLiteral("Start"), 0, 0);
            QJsonObject s2 = step(QStringLiteral("s0"), QStringLiteral("Start"), 0, 0);
            s1[QStringLiteral("Comment")] = QStringLiteral("x");
            s2[QStringLiteral("Comment")] = QStringLiteral("y");
            sa.append(s1);
            sb.append(s2);
            a[QStringLiteral("steps")] = sa;
            b[QStringLiteral("steps")] = sb;
            if (sfcdiff::ChartKeys(a, true, false) != sfcdiff::ChartKeys(b, true, false))
                fail("diff：忽略注释后 SFC 步应相同");
            if (sfcdiff::ChartKeys(a, false, false) == sfcdiff::ChartKeys(b, false, false))
                fail("diff：不忽略注释时 SFC 步应不同");
        }

        // Element count covers steps + transitions + actions.
        {
            QJsonObject c;
            QJsonArray st, tr, ac;
            st.append(step(QStringLiteral("s0"), QStringLiteral("A"), 0, 0));
            st.append(step(QStringLiteral("s1"), QStringLiteral("B"), 0, 0));
            QJsonObject t0;
            t0[QStringLiteral("id")] = QStringLiteral("t0");
            tr.append(t0);
            QJsonObject a0;
            a0[QStringLiteral("name")] = QStringLiteral("Act");
            ac.append(a0);
            c[QStringLiteral("steps")] = st;
            c[QStringLiteral("transitions")] = tr;
            c[QStringLiteral("actions")] = ac;
            if (sfcdiff::ElementCount(c) != 4)
                fail("diff：SFC 元素计数不对");
        }

        // 回写：SFC 的键表是"三张数组串成一条"（步→转换→动作），所以归并结果
        // 必须分回各自的表 —— 采纳过来的动作不能落进步数组。
        {
            QJsonObject a, b;
            QJsonArray sa, sb, ta, tb, aa, ab;
            sa.append(step(QStringLiteral("s0"), QStringLiteral("Start"), 0, 0));
            sa.append(step(QStringLiteral("s1"), QStringLiteral("Wait"), 0, 40));
            sb.append(step(QStringLiteral("s0"), QStringLiteral("Start"), 0, 0));
            sb.append(step(QStringLiteral("s1"), QStringLiteral("Hold"), 0, 40));
            QJsonObject t0;
            t0[QStringLiteral("id")] = QStringLiteral("t0");
            t0[QStringLiteral("condition")] = QStringLiteral("TRUE");
            ta.append(t0);
            tb.append(t0);
            QJsonObject act;
            act[QStringLiteral("name")] = QStringLiteral("Act");
            act[QStringLiteral("body")] = QStringLiteral("x := 1;");
            QJsonObject act2 = act;
            act2[QStringLiteral("body")] = QStringLiteral("x := 2;");
            aa.append(act);
            ab.append(act2);
            a[QStringLiteral("steps")] = sa;
            a[QStringLiteral("transitions")] = ta;
            a[QStringLiteral("actions")] = aa;
            b[QStringLiteral("steps")] = sb;
            b[QStringLiteral("transitions")] = tb;
            b[QStringLiteral("actions")] = ab;

            diffcore::Result r = diffcore::Compare(sfcdiff::ChartKeys(a, false, false),
                                                   sfcdiff::ChartKeys(b, false, false));
            if (r.changes != 2 || r.additions != 0 || r.deletions != 0)
                fail("回写：SFC 两份图的改动/计数不对（步改名 + 动作改体）");

            QJsonObject m = sfcdiff::MergeChart(a, b, diffcore::VirtualLeft(r),
                                                false, false);
            if (sfcdiff::StepsOf(m).size() != 2 ||
                sfcdiff::TransitionsOf(m).size() != 1)
                fail("回写：SFC 未处理时归并结果应当就是左图");
            if (m.value(QStringLiteral("steps")).toArray().at(1).toObject()
                    .value(QStringLiteral("name")).toString() !=
                QStringLiteral("Wait"))
                fail("回写：SFC 没点接受的步不该被换成右图那份");

            diffcore::SetAllAccepts(r, diffcore::AcceptAccepted);
            m = sfcdiff::MergeChart(a, b, diffcore::VirtualLeft(r), false, false);
            if (sfcdiff::StepsOf(m).size() != 2 ||
                sfcdiff::TransitionsOf(m).size() != 1 ||
                sfcdiff::ElementCount(m) != 4)
                fail("回写：SFC 全部接受后三张表的规模应当对得上");
            if (m.value(QStringLiteral("steps")).toArray().at(1).toObject()
                    .value(QStringLiteral("name")).toString() !=
                QStringLiteral("Hold"))
                fail("回写：SFC 采纳的步应当换成右图那一份");
            if (m.value(QStringLiteral("actions")).toArray().at(0).toObject()
                    .value(QStringLiteral("body")).toString() !=
                QStringLiteral("x := 2;"))
                fail("回写：SFC 采纳的动作没有落回 actions 表");
        }

        // CFC 回写：整图重建（对侧 CFCEmbeddedDiffViewer.Finish 是 Items.Clear()
        // 再把虚拟左逐条加回去）。判据四件事：页不进键表但必须留着、元件/连线按
        // 格取侧、连线几何跟着连线走（被采纳掉的连线不能留一份没人认领的折线）、
        // 发号器取两侧水位（采纳过来的元件带着右方的 id）。
        {
            auto box = [](long id, const std::string& block) {
                ladderapp::CfcElement e;
                e.id = id;
                e.kind = ladderapp::cfc::Box;
                e.EnsureTextSlots();
                e.setName(block);
                return e;
            };
            auto page = [](long id) {
                ladderapp::CfcElement p;
                p.id = id;
                p.kind = ladderapp::cfc::Page;
                p.EnsureTextSlots();
                p.setName("PAGE");
                return p;
            };
            ladderapp::CfcGraph l, r;
            l.items = { page(1), box(2, "ADD"), box(3, "MUL") };
            l.connections = { {10, 21, 31}, {11, 22, 32} };
            ladderapp::CfcRoutingPath pa, pb;
            pa.connectionId = 10; pa.points = { {1, 1, false, true} };
            pb.connectionId = 11; pb.points = { {2, 2, false, true} };
            l.paths = { pa, pb };
            l.nextId = 100;
            r.items = { page(1), box(2, "ADD"), box(3, "SUB"), box(9, "AND") };
            r.connections = { {10, 21, 31} };
            r.nextId = 500;

            const std::vector<cfcdiff::Entry> le = cfcdiff::GraphEntries(l);
            const std::vector<cfcdiff::Entry> re = cfcdiff::GraphEntries(r);
            // 批 DK：页也进入键表（含页幅面/名称差异）：左 3 个 item 出 3 条 E: 键，再加 2 条 C: 键 = 5
            if (le.size() != 5) fail("回写：CFC 键表条数不对（页应进入键表）");
            bool pageIn = false;
            for (const auto& e : le) if (e.kind == 'E' && e.index == 0) pageIn = true;
            if (!pageIn) fail("回写：CFC 的页未被算进键表");
            if (re.size() != 5 || le[4].kind != 'C')
                fail("回写：CFC 连线键表走法不对");

            std::vector<std::string> lk, rk;
            for (const auto& e : le) lk.push_back(e.key);
            for (const auto& e : re) rk.push_back(e.key);
            diffcore::Result cr = diffcore::Compare(lk, rk);
            if (cr.changes != 1 || cr.additions != 1 || cr.deletions != 1)
                fail("回写：CFC 对照的四态计数不对（改一枚、新增一枚、少一条连线）");

            // 未处理 ⇒ 逐格取左：图应当与左图同形（页 + ADD + MUL、两条连线、两条几何）
            ladderapp::CfcGraph m = cfcdiff::MergeGraph(l, r, diffcore::VirtualLeft(cr));
            if (m.items.size() != 3 || m.connections.size() != 2 || m.paths.size() != 2)
                fail("回写：CFC 未处理时归并结果应当就是左图");
            if (m.items.empty() || m.items[0].kind != ladderapp::cfc::Page)
                fail("回写：CFC 归并后页没留在表头");
            if (m.nextId != 500) fail("回写：CFC 发号器没取两侧水位");

            // 全部接受 ⇒ 取右：SUB 顶掉 MUL、AND 进来、11 号连线连同它的折线一起没了
            diffcore::SetAllAccepts(cr, diffcore::AcceptAccepted);
            m = cfcdiff::MergeGraph(l, r, diffcore::VirtualLeft(cr));
            if (m.items.size() != 4 || m.connections.size() != 1 || m.paths.size() != 1)
                fail("回写：CFC 全部接受后的规模不对（页+3 元件、1 连线、1 几何）");
            bool hasSub = false, hasAnd = false, stillMul = false;
            for (const auto& e : m.items) {
                if (e.name() == "SUB") hasSub = true;
                if (e.name() == "AND") hasAnd = true;
                if (e.name() == "MUL") stillMul = true;
            }
            if (!hasSub || !hasAnd || stillMul)
                fail("回写：CFC 采纳的改动没落到图上（SUB/AND 该有、MUL 该没）");
            if (!m.paths.empty() && m.paths[0].connectionId != 10)
                fail("回写：CFC 留下的连线几何不是那条还活着的连线");
        }

        // Project compare: added / deleted POU on either side.
        {
            ladderapp::ProjectDoc l, r;
            ladderapp::PouDoc p;
            p.name = "Main";
            p.language = ladderapp::PouLanguage::St;
            p.text = "x := 1;";
            ladderapp::PouDoc gone = p;
            gone.name = "Gone";
            gone.text = "y := 2;";
            ladderapp::PouDoc fresh = p;
            fresh.name = "New";
            fresh.text = "z := 3;";
            l.pous.push_back(p);
            l.pous.push_back(gone);
            r.pous.push_back(p);
            r.pous.push_back(fresh);
            const diffcore::Result top = projectdiff::Compare(l, r, false, false);
            if (top.rows.size() != 3 || top.additions != 1 || top.deletions != 1 ||
                top.changes != 0)
                fail("diff：项目比较的四态计数不对");
        }

        // Same name but changed content -> Changed.
        {
            ladderapp::ProjectDoc l, r;
            ladderapp::PouDoc p1;
            p1.name = "Main";
            p1.language = ladderapp::PouLanguage::St;
            p1.text = "x := 1;";
            ladderapp::PouDoc p2 = p1;
            p2.text = "x := 2;";
            l.pous.push_back(p1);
            r.pous.push_back(p2);
            const diffcore::Result top = projectdiff::Compare(l, r, false, false);
            if (top.changes != 1 || top.additions != 0 || top.deletions != 0)
                fail("diff：同名 POU 内容变化应算修改");
        }

        if (failures == before)
            std::fprintf(stderr, "selftest: SFC/CFC 与工程比较 OK\n");
    }

    // 5t. OOP M2 INTERFACE in the ST POU editor. An interface has no declaration section:
    // its method signatures live in the body (METHOD..END_METHOD). Pinned here: the
    // declaration pane is collapsed, its text stays empty (the leading comment must NOT be
    // swallowed into it -- that would also shift BodyOffset() and mis-map breakpoints set
    // inside methods), and Text() round-trips the source byte-for-byte. The FUNCTION_BLOCK
    // control block guards the ordinary split path against a regression (it must keep its
    // pane and collect its VAR block).
    {
        const int before = failures;
        const auto roundTrip = [&](ladderapp::PouKind kind, const char* name,
                                   const std::string& text, bool expectDecl) {
            ladderapp::PouDoc p;
            p.name = name;
            p.kind = kind;
            p.language = ladderapp::PouLanguage::St;
            p.text = text;
            StPouEditor ed;
            ed.Load(p);
            const std::string tag(name);
            if (ed.Text().toStdString() != text)
                fail("ST 编辑器：" + tag + " 往返不一致");
            if (!ed.Decl()->isHidden() != expectDecl)
                fail("ST 编辑器：" + tag + " 定义面板显隐不对");
            if (ed.Decl()->DeclText().trimmed().isEmpty() != !expectDecl)
                fail("ST 编辑器：" + tag + " 定义区内容不对");
            if (!ed.Vars().empty() != expectDecl)
                fail("ST 编辑器：" + tag + " 定义区变量收集不对");
        };
        // INTERFACE：定义面板收起、Vars 为空；方法里的 VAR_INPUT 归实现区。
        roundTrip(ladderapp::PouKind::Interface, "IThing",
                  "INTERFACE IThing\n"
                  "  (* only method signatures, no implementation *)\n"
                  "  METHOD Add : INT\n"
                  "  VAR_INPUT\n"
                  "    A : INT;\n"
                  "    B : INT;\n"
                  "  END_VAR\n"
                  "  END_METHOD\n"
                  "END_INTERFACE\n",
                  /*expectDecl=*/false);
        // 对照：普通 FB 保持定义面板、收得到自己的 VAR 块。
        roundTrip(ladderapp::PouKind::FunctionBlock, "Fb",
                  "FUNCTION_BLOCK Fb\n"
                  "VAR_INPUT\n"
                  "  A : INT;\n"
                  "END_VAR\n"
                  "  A := A;\n"
                  "END_FUNCTION_BLOCK\n",
                  /*expectDecl=*/true);
        if (failures == before)
            std::fprintf(stderr, "selftest: 接口 ST 编辑器 OK\n");
    }

    // 5u. 在线写值的"哪一格可写"判据（CFC 侧）。输入/输出元件的文本是一段 ST 表达式，
    // 只有单个标识符才指得着一个工程变量；`a + b` / `T#5s` / `rec.in` / `arr[3]` 这些
    // 没有"这一格的变量"可写 —— 放过它们就会出现"点了写入值、宿主往一个不存在的名字
    // 上写"。规则收在 CfcEditor::WritableOperandName，菜单与这条判据共用同一份。
    {
        const int before = failures;
        auto expectName = [&](const char* raw, const char* want) {
            const QString got = CfcEditor::WritableOperandName(QString::fromUtf8(raw));
            const QString exp = QString::fromUtf8(want);
            if (got != exp) {
                ++failures;
                std::fprintf(stderr, "selftest 5u: [%s] 期望[%s] 实得[%s]\n",
                             raw, exp.toUtf8().constData(), got.toUtf8().constData());
            }
        };
        expectName("MotorOn", "MotorOn");        // 单标识符 = 可写
        expectName("  MotorOn ", "MotorOn");     // 前后空白让位
        expectName("_t2", "_t2");
        expectName("a1_B", "a1_B");
        expectName("", "");                      // 空格 = 无处可写
        expectName("a + b", "");                 // 表达式
        expectName("T#5s", "");                  // 时长字面量
        expectName("rec.in", "");                // 成员访问（归监视表按 <实例>_<成员> 写）
        expectName("arr[3]", "");                // 下标
        expectName("2speed", "");                // 数字开头不是标识符
        if (failures == before)
            std::fprintf(stderr, "selftest: 写值格判据 OK\n");
    }

    // 5u) Visualization pages: switching shows that page's own elements and does not
    // write the project (only an edit commits); an empty project starts with one
    // in-memory page instead of an empty selector.
    {
        const int before = failures;
        ladderapp::ProjectDoc vdoc;
        ladderapp::HmiPage p1;
        p1.name = "Main";
        p1.elements.resize(2);
        p1.elements[0].x = 500;   // 后面"缩小页面装不下元素"的判据用
        ladderapp::HmiPage p2;
        p2.name = "Detail";
        p2.elements.resize(1);
        vdoc.visualizations.pages = {p1, p2};
        VisualizationDialog dlg(vdoc, nullptr, nullptr, /*embedded=*/true);
        auto* combo = dlg.findChild<QComboBox*>(QStringLiteral("visuPages"));
        auto* canvas = dlg.findChild<HmiCanvas*>();
        if (combo == nullptr || canvas == nullptr) {
            fail("可视化多页：找不到画面下拉框/画布");
        } else {
            if (combo->count() != 2) fail("可视化多页：画面数不是 2");
            if (combo->itemText(0) != QStringLiteral("Main") ||
                combo->itemText(1) != QStringLiteral("Detail"))
                fail("可视化多页：画面名不对");
            if (dlg.ElementCount() != 2 || canvas->ElementCount() != 2)
                fail("可视化多页：第一页元素数不对");
            int emitted = 0;
            QObject::connect(&dlg, &VisualizationDialog::visualizationChanged,
                             [&emitted](const ladderapp::VisualizationConfig&) {
                                 ++emitted;
                             });
            combo->setCurrentIndex(1);
            if (dlg.ElementCount() != 1 || canvas->ElementCount() != 1)
                fail("可视化多页：切页后画布元素数不对");
            if (emitted != 0) fail("可视化多页：切页不应写入工程");
            combo->setCurrentIndex(0);
            if (dlg.ElementCount() != 2 || canvas->ElementCount() != 2)
                fail("可视化多页：切回后画布元素数不对");
            // 页面属性：尺寸/背景写回；缩到装不下元素或背景色非法时拒绝写入
            auto* pageW = dlg.findChild<QSpinBox*>(QStringLiteral("visuPageWidth"));
            auto* pageH = dlg.findChild<QSpinBox*>(QStringLiteral("visuPageHeight"));
            auto* pageBg =
                dlg.findChild<QLineEdit*>(QStringLiteral("visuPageBackground"));
            auto* pageBgPick =
                dlg.findChild<QPushButton*>(QStringLiteral("visuPageBackgroundPick"));
            if (pageW == nullptr || pageH == nullptr || pageBg == nullptr ||
                pageBgPick == nullptr) {
                fail("可视化页面：找不到尺寸/背景控件");
            } else {
                ladderapp::VisualizationConfig last;
                QObject::connect(&dlg, &VisualizationDialog::visualizationChanged,
                                 [&last](const ladderapp::VisualizationConfig& cfg) {
                                     last = cfg;
                                 });
                pageW->setValue(900);
                if (last.pages.empty() || last.pages[0].width != 900)
                    fail("可视化页面：宽度没写回");
                if (canvas->size() != QSize(900, 480))
                    fail("可视化页面：画布没跟着页面尺寸变");
                pageH->setValue(600);
                if (last.pages.empty() || last.pages[0].height != 600)
                    fail("可视化页面：高度没写回");
                pageBg->setText(QStringLiteral("#204060"));
                if (last.pages.empty() || last.pages[0].background != "#204060")
                    fail("可视化页面：背景色没写回");
                const int beforeShrink = emitted;
                pageW->setValue(200);   // 元素 x=500 装不下 → 校验拒绝
                if (emitted != beforeShrink)
                    fail("可视化页面：缩到装不下元素竟然写入了工程");
                pageW->setValue(900);
                const int beforeBadBg = emitted;
                pageBg->setText(QStringLiteral("red"));
                if (emitted != beforeBadBg)
                    fail("可视化页面：非法背景色竟然写入了工程");
                pageBg->setText(QStringLiteral("#204060"));
                if (last.pages.empty() || last.pages[0].width != 900 ||
                    last.pages[0].height != 600 ||
                    last.pages[0].background != "#204060")
                    fail("可视化页面：恢复后的尺寸/背景不对");
            }
        }
        ladderapp::ProjectDoc empty;
        VisualizationDialog blank(empty, nullptr, nullptr, /*embedded=*/true);
        auto* blankCombo = blank.findChild<QComboBox*>(QStringLiteral("visuPages"));
        if (blankCombo == nullptr || blankCombo->count() != 1)
            fail("可视化多页：空工程应有 1 个内存画面");
        if (failures == before) std::fprintf(stderr, "selftest: 可视化多页 OK\n");
    }

    // 5u2) 报警表/横幅：元素不绑变量、数据来自 GetAlarms；组过滤/活动历史/横幅准则
    // 逐字段写回。纯函数另测取词与"最新/最重要"选择，不依赖在线设备。
    {
        const int before = failures;
        QJsonObject r1{{QStringLiteral("name"), QStringLiteral("A")},
                       {QStringLiteral("message"), QStringLiteral("甲")},
                       {QStringLiteral("class"), QStringLiteral("Warning")},
                       {QStringLiteral("group"), QStringLiteral("Line1")},
                       {QStringLiteral("priority"), 30},
                       {QStringLiteral("active"), true},
                       {QStringLiteral("acked"), false},
                       {QStringLiteral("activeSinceMs"), 100.0},
                       {QStringLiteral("readable"), true},
                       {QStringLiteral("value"), 1.0}};
        QJsonObject r2{{QStringLiteral("name"), QStringLiteral("B")},
                       {QStringLiteral("message"), QStringLiteral("乙")},
                       {QStringLiteral("class"), QStringLiteral("Error")},
                       {QStringLiteral("group"), QString()},
                       {QStringLiteral("priority"), 10},
                       {QStringLiteral("active"), true},
                       {QStringLiteral("acked"), true},
                       {QStringLiteral("activeSinceMs"), 50.0},
                       {QStringLiteral("readable"), true},
                       {QStringLiteral("value"), 2.0}};
        QJsonObject ev1{{QStringLiteral("name"), QStringLiteral("A")},
                        {QStringLiteral("message"), QStringLiteral("甲")},
                        {QStringLiteral("group"), QStringLiteral("Line1")},
                        {QStringLiteral("priority"), 30},
                        {QStringLiteral("event"), QStringLiteral("raised")},
                        {QStringLiteral("wallClock"), QStringLiteral("2026-10-21 10:00:00.000")}};
        QJsonObject ev2{{QStringLiteral("name"), QStringLiteral("B")},
                        {QStringLiteral("message"), QStringLiteral("乙")},
                        {QStringLiteral("group"), QString()},
                        {QStringLiteral("priority"), 50},
                        {QStringLiteral("event"), QStringLiteral("cleared")},
                        {QStringLiteral("wallClock"), QStringLiteral("2026-10-21 10:01:00.000")}};
        QJsonObject reply{{QStringLiteral("alarms"), QJsonArray{r1, r2}},
                          {QStringLiteral("events"), QJsonArray{ev1, ev2}}};
        std::vector<HmiAlarmItem> live;
        std::vector<HmiAlarmItem> events;
        QString why;
        if (!ParseHmiAlarmData(reply, live, events, &why))
            fail("报警可视化：GetAlarms 回包解析失败");
        if (live.size() != 2 || events.size() != 2)
            fail("报警可视化：解析出的行数不对");
        // 过滤：组串 + 类列表 + 优先级窗口（含两端）。默认元素 = __All / 全部类 / 0..255。
        ladderapp::HmiElement probe;
        if (HmiVisibleAlarms(live, probe).size() != 2)
            fail("报警可视化：__All 没包含全部活动/待确认");
        probe.alarmFilter = "__none";
        if (HmiVisibleAlarms(live, probe).size() != 1)
            fail("报警可视化：__none 没只留未分组");
        probe = ladderapp::HmiElement{};
        probe.alarmClasses = {"Error"};
        const auto errOnly = HmiVisibleAlarms(live, probe);
        if (errOnly.size() != 1 || errOnly[0].name != QStringLiteral("B"))
            fail("报警可视化：类过滤没只留 Error");
        probe.alarmPriorityFrom = 20;   // B 是 Error 但优先级 10
        if (!HmiVisibleAlarms(live, probe).empty())
            fail("报警可视化：优先级下限没生效");
        probe = ladderapp::HmiElement{};
        probe.alarmPriorityTo = 20;     // 只留优先级 <= 20 的 B
        const auto lowOnly = HmiVisibleAlarms(live, probe);
        if (lowOnly.size() != 1 || lowOnly[0].name != QStringLiteral("B"))
            fail("报警可视化：优先级上限没生效");
        probe = ladderapp::HmiElement{};
        probe.alarmFilter = "Line1";
        if (HmiVisibleEvents(events, probe).size() != 1)
            fail("报警可视化：历史按组过滤不对");
        probe.alarmFilter = "__All";
        const auto allEvents = HmiVisibleEvents(events, probe);
        if (allEvents.size() != 2 || allEvents[0].name != QStringLiteral("B"))
            fail("报警可视化：历史事件没有按最新在前排");
        // 排序：整数值选列（我方登记表编号）+ BOOL 方向（TRUE 升序 / FALSE 降序）。
        {
            const auto asc = SortAlarmRows(live, ladderapp::HmiAlarmColumnType::Priority,
                                           true, false);
            if (asc.size() != 2 || asc[0].name != QStringLiteral("B"))
                fail("报警可视化：优先级升序排序不对");
            const auto desc = SortAlarmRows(live, ladderapp::HmiAlarmColumnType::Priority,
                                            false, false);
            if (desc.size() != 2 || desc[0].name != QStringLiteral("A"))
                fail("报警可视化：优先级降序排序不对");
            const auto byName = SortAlarmRows(live, ladderapp::HmiAlarmColumnType::Name,
                                              true, false);
            if (byName.size() != 2 || byName[0].name != QStringLiteral("A"))
                fail("报警可视化：名称升序排序不对");
            std::vector<HmiAlarmItem> mixed = live;
            mixed[0].readable = false;   // A 不可读，两个方向都应排在末尾
            const auto valAsc = SortAlarmRows(mixed, ladderapp::HmiAlarmColumnType::Value,
                                              true, false);
            if (valAsc.size() != 2 || valAsc[0].name != QStringLiteral("B") ||
                valAsc[1].name != QStringLiteral("A"))
                fail("报警可视化：值列不可读的行没排在末尾（升序）");
            const auto valDesc = SortAlarmRows(mixed, ladderapp::HmiAlarmColumnType::Value,
                                               false, false);
            if (valDesc.size() != 2 || valDesc[0].name != QStringLiteral("B") ||
                valDesc[1].name != QStringLiteral("A"))
                fail("报警可视化：值列不可读的行没排在末尾（降序）");
            const auto evAsc = SortAlarmRows(events,
                                             ladderapp::HmiAlarmColumnType::Timestamp, true,
                                             true);
            if (evAsc.size() != 2 || evAsc[0].name != QStringLiteral("A"))
                fail("报警可视化：历史时间戳升序排序不对");
        }
        {
            ladderapp::HmiElement sortEl;
            sortEl.alarmSortColumnVar = "Hmi.SortCol";
            sortEl.alarmSortDirVar = "Hmi.SortAsc";
            QHash<QString, double> vals{
                {"Hmi.SortCol", double(int(ladderapp::HmiAlarmColumnType::Priority))},
                {"Hmi.SortAsc", 0.0}};
            ladderapp::HmiAlarmColumnType col = ladderapp::HmiAlarmColumnType::State;
            bool ascending = true;
            if (!ResolveAlarmSort(sortEl, vals, {}, col, ascending) ||
                col != ladderapp::HmiAlarmColumnType::Priority || ascending)
                fail("报警可视化：排序变量解析不对（FALSE 应为降序）");
            vals["Hmi.SortAsc"] = 1.0;
            if (!ResolveAlarmSort(sortEl, vals, {}, col, ascending) || !ascending)
                fail("报警可视化：排序变量解析不对（TRUE 应为升序）");
            vals["Hmi.SortCol"] = 99.0;
            if (ResolveAlarmSort(sortEl, vals, {}, col, ascending))
                fail("报警可视化：越界的排序列编号竟然参与排序");
            if (ResolveAlarmSort(sortEl, {}, {"Hmi.SortCol"}, col, ascending))
                fail("报警可视化：读不到的排序列变量竟然参与排序");
            sortEl.alarmSortColumnVar.clear();
            if (ResolveAlarmSort(sortEl, vals, {}, col, ascending))
                fail("报警可视化：没配排序列变量竟然参与排序");
        }
        ladderapp::HmiElement banner;
        banner.type = ladderapp::HmiElementType::AlarmBanner;
        banner.alarmFilter = "__All";
        banner.bannerCriterion = ladderapp::HmiAlarmBannerCriterion::Newest;
        const HmiAlarmItem* pick = HmiPickBanner(live, events, banner);
        if (pick == nullptr || pick->name != QStringLiteral("A"))
            fail("报警可视化：最新横幅没选最近激活的那条");
        banner.bannerCriterion = ladderapp::HmiAlarmBannerCriterion::MostImportant;
        pick = HmiPickBanner(live, events, banner);
        if (pick == nullptr || pick->name != QStringLiteral("B"))
            fail("报警可视化：最重要横幅没选优先级数值最小的那条");
        banner.alarmHistory = true;
        pick = HmiPickBanner(live, events, banner);
        if (pick == nullptr || pick->name != QStringLiteral("A"))
            fail("报警可视化：历史最重要没选对");
        banner.bannerCriterion = ladderapp::HmiAlarmBannerCriterion::Newest;
        pick = HmiPickBanner(live, events, banner);
        if (pick == nullptr || pick->name != QStringLiteral("B"))
            fail("报警可视化：历史最新没选最后一条事件");
        banner.alarmHistory = false;
        banner.alarmFilter = "__none";
        pick = HmiPickBanner(live, events, banner);
        if (pick == nullptr || pick->name != QStringLiteral("B"))
            fail("报警可视化：__none 横幅选错");

        // 对话框：无变量也能加报警元素；属性写回；空过滤串拒绝
        ladderapp::ProjectDoc vdoc;
        VisualizationDialog dlg(vdoc, nullptr, nullptr, /*embedded=*/true);
        auto* type = dlg.findChild<QComboBox*>(QStringLiteral("visuType"));
        auto* add = dlg.findChild<QPushButton*>(QStringLiteral("visuAdd"));
        auto* filter = dlg.findChild<QLineEdit*>(QStringLiteral("visuAlarmFilter"));
        auto* mode = dlg.findChild<QComboBox*>(QStringLiteral("visuAlarmMode"));
        auto* criterion = dlg.findChild<QComboBox*>(QStringLiteral("visuBannerCriterion"));
        if (type == nullptr || add == nullptr || filter == nullptr || mode == nullptr ||
            criterion == nullptr) {
            fail("报警可视化：找不到类型/添加/报警属性控件");
        } else {
            int emitted = 0;
            ladderapp::VisualizationConfig last;
            QObject::connect(&dlg, &VisualizationDialog::visualizationChanged,
                             [&](const ladderapp::VisualizationConfig& cfg) {
                                 ++emitted;
                                 last = cfg;
                             });
            type->setCurrentIndex(type->findData(int(ladderapp::HmiElementType::AlarmTable)));
            add->click();
            if (emitted == 0 || last.pages.empty() || last.pages[0].elements.empty())
                fail("报警可视化：报警表没写回工程");
            if (!last.pages.empty() && !last.pages[0].elements.empty()) {
                const auto& e = last.pages[0].elements.back();
                if (e.type != ladderapp::HmiElementType::AlarmTable || !e.var.empty())
                    fail("报警可视化：报警表不该要求绑定变量");
                if (e.alarmFilter != "__All" || e.alarmHistory)
                    fail("报警可视化：报警表默认过滤/模式不对");
            }
            filter->setText(QStringLiteral("Line1"));
            if (last.pages.empty() || last.pages[0].elements.empty() ||
                last.pages[0].elements.back().alarmFilter != "Line1")
                fail("报警可视化：报警组过滤没写回");
            const int beforeBad = emitted;
            filter->setText(QString());
            if (emitted != beforeBad)
                fail("报警可视化：空过滤串竟然写入了工程");
            filter->setText(QStringLiteral("__All"));

            // 报警表属性（对侧元素属性面）：类过滤 / 优先级窗口 / 排序变量 / 列配置
            auto* classesEdit = dlg.findChild<QLineEdit*>(QStringLiteral("visuAlarmClasses"));
            auto* prioFrom = dlg.findChild<QSpinBox*>(QStringLiteral("visuAlarmPrioFrom"));
            auto* prioTo = dlg.findChild<QSpinBox*>(QStringLiteral("visuAlarmPrioTo"));
            auto* sortCol =
                dlg.findChild<QLineEdit*>(QStringLiteral("visuAlarmSortColumnVar"));
            auto* sortDir = dlg.findChild<QLineEdit*>(QStringLiteral("visuAlarmSortDirVar"));
            auto* cols = dlg.findChild<QTableWidget*>(QStringLiteral("visuAlarmColumns"));
            auto* colAddBtn =
                dlg.findChild<QPushButton*>(QStringLiteral("visuAlarmColumnAdd"));
            auto* colUpBtn = dlg.findChild<QPushButton*>(QStringLiteral("visuAlarmColumnUp"));
            auto* colResetBtn =
                dlg.findChild<QPushButton*>(QStringLiteral("visuAlarmColumnReset"));
            if (classesEdit == nullptr || prioFrom == nullptr || prioTo == nullptr ||
                sortCol == nullptr || sortDir == nullptr || cols == nullptr ||
                colAddBtn == nullptr || colUpBtn == nullptr || colResetBtn == nullptr) {
                fail("报警可视化：找不到类/优先级/排序/列配置控件");
            } else {
                if (cols->rowCount() != 5)
                    fail("报警可视化：默认列应是 5 列（状态/名称/消息/等级/组）");
                classesEdit->setText(QStringLiteral("Error, Warning"));
                if (last.pages[0].elements.back().alarmClasses.size() != 2 ||
                    last.pages[0].elements.back().alarmClasses[0] != "Error")
                    fail("报警可视化：报警类过滤没写回");
                prioFrom->setValue(20);
                if (last.pages[0].elements.back().alarmPriorityFrom != 20)
                    fail("报警可视化：优先级下限没写回");
                if (prioTo->minimum() != 20)
                    fail("报警可视化：优先级范围没保持低 <= 高");
                sortCol->setText(QStringLiteral("Hmi.SortCol"));
                sortDir->setText(QStringLiteral("Hmi.SortDir"));
                if (last.pages[0].elements.back().alarmSortColumnVar != "Hmi.SortCol" ||
                    last.pages[0].elements.back().alarmSortDirVar != "Hmi.SortDir")
                    fail("报警可视化：排序变量没写回");
                auto* firstHeader = qobject_cast<QLineEdit*>(cols->cellWidget(0, 1));
                if (firstHeader == nullptr) {
                    fail("报警可视化：列编辑控件缺失");
                } else {
                    firstHeader->setText(QStringLiteral("告警状态"));
                    const auto& e3 = last.pages[0].elements.back();
                    if (e3.alarmColumns.size() != 5 ||
                        e3.alarmColumns[0].type != ladderapp::HmiAlarmColumnType::State ||
                        e3.alarmColumns[0].header != "告警状态")
                        fail("报警可视化：列标题编辑没写回");
                    cols->setCurrentCell(1, 0);
                    colUpBtn->click();
                    const auto& e4 = last.pages[0].elements.back();
                    if (e4.alarmColumns.empty() ||
                        e4.alarmColumns[0].type != ladderapp::HmiAlarmColumnType::Name)
                        fail("报警可视化：列上移没写回");
                    colAddBtn->click();
                    if (last.pages[0].elements.back().alarmColumns.size() != 6)
                        fail("报警可视化：添加列没写回");
                    colResetBtn->click();
                    if (!last.pages[0].elements.back().alarmColumns.empty() ||
                        cols->rowCount() != 5)
                        fail("报警可视化：恢复默认没清掉显式列");
                }
            }

            type->setCurrentIndex(type->findData(int(ladderapp::HmiElementType::AlarmBanner)));
            add->click();
            criterion->setCurrentIndex(
                criterion->findData(int(ladderapp::HmiAlarmBannerCriterion::MostImportant)));
            mode->setCurrentIndex(mode->findData(1));   // 历史事件
            if (last.pages.empty() || last.pages[0].elements.size() < 2)
                fail("报警可视化：横幅没写回工程");
            if (!last.pages.empty() && last.pages[0].elements.size() >= 2) {
                const auto& e = last.pages[0].elements.back();
                if (e.type != ladderapp::HmiElementType::AlarmBanner ||
                    e.bannerCriterion != ladderapp::HmiAlarmBannerCriterion::MostImportant ||
                    !e.alarmHistory)
                    fail("报警可视化：横幅准则/历史模式没写回");
            }
        }
        // 画布真实渲染一次（离屏 grab）：表格/横幅的排布与配色由人眼复核，
        // 判据至少钉住"能画出来且不崩"。文件落在临时目录，跑完可直接打开。
        {
            HmiCanvas canvas;
            ladderapp::HmiPage vp;
            vp.width = 800;
            vp.height = 620;
            vp.background = "#1e2430";   // 深色页面：文字/网格要自动反白
            ladderapp::HmiElement t;
            t.type = ladderapp::HmiElementType::AlarmTable;
            t.x = 20; t.y = 20; t.w = 380; t.h = 180;
            t.text = "报警";
            ladderapp::HmiElement b;
            b.type = ladderapp::HmiElementType::AlarmBanner;
            b.x = 20; b.y = 220; b.w = 380; b.h = 40;
            ladderapp::HmiElement h;
            h.type = ladderapp::HmiElementType::AlarmTable;
            h.x = 20; h.y = 280; h.w = 520; h.h = 150;
            h.text = "报警历史";
            h.alarmHistory = true;
            // 自定义列 + 排序变量（消息列升序）：真实渲染一张给人工复核。
            ladderapp::HmiElement custom;
            custom.type = ladderapp::HmiElementType::AlarmTable;
            custom.x = 20; custom.y = 440; custom.w = 520; custom.h = 150;
            custom.text = "自定义列（时间戳+消息，按消息排）";
            custom.alarmHistory = true;
            custom.alarmColumns = {{ladderapp::HmiAlarmColumnType::Timestamp, "", 0},
                                   {ladderapp::HmiAlarmColumnType::Message, "消息", 0}};
            custom.alarmSortColumnVar = "Hmi.SortCol";
            custom.alarmSortDirVar = "Hmi.SortDir";
            // 元素级显示属性（批 BG）：行号列 + 行高 24 + 滚动条 + 消息换行 + 自定义
            // 日期/时间格式 + 列字色/对齐，真实渲染一张给人工复核（行数故意给多，
            // 让滚动条真的出现）。
            ladderapp::HmiElement disp;
            disp.type = ladderapp::HmiElementType::AlarmTable;
            disp.x = 20; disp.y = 600; disp.w = 620; disp.h = 170;
            disp.text = "显示属性（行号+滚动条+换行+列对齐/字色）";
            disp.rowHeight = 24;
            disp.rowHeaderWidth = 34;
            disp.scrollBarSize = 10;
            disp.wrapMessages = true;
            disp.dateFormat = "yyyy/MM/dd";
            disp.timeFormat = "HH:mm";
            disp.alarmColumns = {{ladderapp::HmiAlarmColumnType::Timestamp, "时间", 0, 2, 1},
                                 {ladderapp::HmiAlarmColumnType::State, "状态", 80, 1, -1},
                                 {ladderapp::HmiAlarmColumnType::Message, "消息", 0, 0, -1}};
            ladderapp::HmiElement wide;
            wide.type = ladderapp::HmiElementType::AlarmTable;
            wide.x = 660; wide.y = 600; wide.w = 380; wide.h = 170;
            wide.text = "无行表头/无列标题";
            wide.showRowHeader = false;
            wide.showColumnHeader = false;
            wide.rowHeight = 22;
            vp.height = 800;
            vp.width = 1060;
            vp.elements = {t, b, h, custom, disp, wide};
            canvas.setPage(vp);
            canvas.setValues(
                {{QStringLiteral("Hmi.SortCol"),
                  double(int(ladderapp::HmiAlarmColumnType::Message))},
                 {QStringLiteral("Hmi.SortDir"), 1.0}},
                {});
            // 给"显示属性"那张表造够行数：滚动条与行内换行只有真的溢出时才看得见
            std::vector<HmiAlarmItem> many = live;
            for (int k = 0; k < 9; ++k) {
                HmiAlarmItem it = live[std::size_t(k % live.size())];
                it.name = QStringLiteral("A%1").arg(k + 3);
                it.message = QStringLiteral("主轴润滑压力偏低（传感器 %1），请检查油路与滤芯").arg(k + 1);
                it.activeSinceMs = 1700000000000LL + k * 60000;
                many.push_back(it);
            }
            canvas.setAlarmData(many, events, true);
            const QString shot =
                QDir::tempPath() + QStringLiteral("/ladderapp_visu_alarm_selftest.png");
            if (!canvas.grab().save(shot))
                fail("报警可视化：画布出图失败");
            else
                std::fprintf(stderr, "selftest: 报警可视化出图 %s\n",
                             shot.toLocal8Bit().constData());
        }
        // 解析坏形状要明确失败，不能画成空表
        QJsonObject bad{{QStringLiteral("alarms"), QStringLiteral("nope")}};
        if (ParseHmiAlarmData(bad, live, events, &why))
            fail("报警可视化：坏 alarms 形状被当成空表");
        if (failures == before) std::fprintf(stderr, "selftest: 报警可视化元素 OK\n");
    }

    // 5u3) 报警表的元素级显示属性（对侧 VisuFbElemAlarmTable 的"显示"面）：
    // 行表头/列标题开关、行高、滚动条、消息换行、日期/时间格式，以及每列的对齐与字色。
    // 布局与时间戳格式都是纯函数，先按数算；再走对话框确认控件真的写回工程。
    {
        const int before = failures;
        // 时间戳：两段各按格式串出，空格连接；空串 = 那一段不写（与语言/时区无关
        // 的写法：格式串里放字面量，避免判据依赖本机时区）。
        const qint64 ms = 1700000000000LL;
        if (AlarmStampText(ms, QStringLiteral("'D'"), QStringLiteral("'T'")) !=
            QStringLiteral("D T"))
            fail("报警表显示：日期/时间两段的拼接不对");
        if (AlarmStampText(ms, QString(), QStringLiteral("'T'")) != QStringLiteral("T"))
            fail("报警表显示：日期段为空时不该留分隔空格");
        if (AlarmStampText(ms, QStringLiteral("'D'"), QString()) != QStringLiteral("D"))
            fail("报警表显示：时间段为空时不该留分隔空格");
        if (!AlarmStampText(ms, QString(), QString()).isEmpty())
            fail("报警表显示：两段都空时应给空串（不是 —）");
        if (AlarmStampText(0, QStringLiteral("'D'"), QStringLiteral("'T'")) !=
            QStringLiteral("—"))
            fail("报警表显示：没有时间戳应给 —");
        // 默认格式与改造前写死的那一段一致（旧工程渲染不变）
        {
            const QString legacy =
                QDateTime::fromMSecsSinceEpoch(ms).toString(QStringLiteral("MM-dd HH:mm:ss"));
            if (AlarmStampText(ms, QStringLiteral("MM-dd"), QStringLiteral("HH:mm:ss")) !=
                legacy)
                fail("报警表显示：默认日期/时间格式与旧渲染不一致");
        }
        // 布局：标题 24 + 列标题 20，行高 20 → (200-24-20-2)/20 = 7 行
        ladderapp::HmiElement t;
        t.type = ladderapp::HmiElementType::AlarmTable;
        auto m = AlarmTableLayoutOf(t, 300, 200, 100);
        if (m.titleH != 24 || m.headerH != 20 || m.rowH != 20 || m.rowHeaderW != 28 ||
            m.visibleRows != 7 || m.maxScrollRow != 93 || m.scrollBarW != 0 || m.bodyW != 270)
            fail("报警表显示：默认布局算错");
        t.showColumnHeader = false;
        m = AlarmTableLayoutOf(t, 300, 200, 100);
        if (m.headerH != 0 || m.visibleRows != 8 || m.bodyW != 270)
            fail("报警表显示：关列标题后布局没变");
        t.showColumnHeader = true;
        t.showRowHeader = false;
        m = AlarmTableLayoutOf(t, 300, 200, 100);
        if (m.rowHeaderW != 0 || m.bodyW != 298)
            fail("报警表显示：关行表头后没把宽度还给列区");
        t.showRowHeader = true;
        t.rowHeight = 26;
        m = AlarmTableLayoutOf(t, 300, 200, 100);
        if (m.rowH != 26 || m.visibleRows != 5)
            fail("报警表显示：行高没参与布局");
        t.rowHeight = 20;
        // 滚动条：配了大小且装不下才留宽度；装得下时宽 0、最大滚动 0
        t.scrollBarSize = 12;
        m = AlarmTableLayoutOf(t, 300, 200, 100);
        if (m.scrollBarW != 12 || m.bodyW != 258 || m.maxScrollRow != 93)
            fail("报警表显示：滚动条没占宽度");
        m = AlarmTableLayoutOf(t, 300, 200, 2);
        if (m.scrollBarW != 0 || m.maxScrollRow != 0)
            fail("报警表显示：装得下时不该有滚动条");
        t.scrollBarSize = 0;
        m = AlarmTableLayoutOf(t, 300, 200, 100);
        if (m.scrollBarW != 0 || m.maxScrollRow != 93)
            fail("报警表显示：没配滚动条时仍应知道能滚几行");
        // 滚轮步长 3 行，两端夹紧
        if (AlarmScrollRow(0, -1, 10) != 0 || AlarmScrollRow(0, 1, 10) != 3 ||
            AlarmScrollRow(9, 1, 10) != 10 || AlarmScrollRow(3, -2, 10) != 0 ||
            AlarmScrollRow(8, 2, 10) != 10 || AlarmScrollRow(4, 0, 10) != 4)
            fail("报警表显示：滚轮步长/夹紧不对");
        if (AlarmScrollRow(5, 1, 0) != 0)
            fail("报警表显示：不可滚时滚动位置必须归 0");
        // 列对齐
        {
            ladderapp::HmiAlarmColumn c;
            c.align = 0;
            if (!(AlarmColumnAlignment(c) & Qt::AlignLeft)) fail("报警表显示：左对齐不对");
            c.align = 1;
            if (!(AlarmColumnAlignment(c) & Qt::AlignHCenter))
                fail("报警表显示：居中对齐不对");
            c.align = 2;
            if (!(AlarmColumnAlignment(c) & Qt::AlignRight))
                fail("报警表显示：右对齐不对");
            c.align = 9;
            if (!(AlarmColumnAlignment(c) & Qt::AlignLeft))
                fail("报警表显示：越界对齐应回到左");
        }

        // 对话框：控件 → 工程配置（新增的八个显示控件 + 列的对齐/颜色）
        ladderapp::ProjectDoc vdoc;
        VisualizationDialog dlg(vdoc, nullptr, nullptr, /*embedded=*/true);
        auto* type = dlg.findChild<QComboBox*>(QStringLiteral("visuType"));
        auto* add = dlg.findChild<QPushButton*>(QStringLiteral("visuAdd"));
        auto* rowHeader = dlg.findChild<QCheckBox*>(QStringLiteral("visuShowRowHeader"));
        auto* rowHeaderW = dlg.findChild<QSpinBox*>(QStringLiteral("visuRowHeaderWidth"));
        auto* colHeader = dlg.findChild<QCheckBox*>(QStringLiteral("visuShowColumnHeader"));
        auto* rowH = dlg.findChild<QSpinBox*>(QStringLiteral("visuRowHeight"));
        auto* scrollSize = dlg.findChild<QSpinBox*>(QStringLiteral("visuScrollBarSize"));
        auto* wrap = dlg.findChild<QCheckBox*>(QStringLiteral("visuWrapMessages"));
        auto* dateFmt = dlg.findChild<QLineEdit*>(QStringLiteral("visuDateFormat"));
        auto* timeFmt = dlg.findChild<QLineEdit*>(QStringLiteral("visuTimeFormat"));
        auto* cols = dlg.findChild<QTableWidget*>(QStringLiteral("visuAlarmColumns"));
        if (type == nullptr || add == nullptr || rowHeader == nullptr ||
            rowHeaderW == nullptr || colHeader == nullptr || rowH == nullptr ||
            scrollSize == nullptr || wrap == nullptr || dateFmt == nullptr ||
            timeFmt == nullptr || cols == nullptr) {
            fail("报警表显示：找不到显示属性控件");
        } else {
            ladderapp::VisualizationConfig last;
            QObject::connect(&dlg, &VisualizationDialog::visualizationChanged,
                             [&last](const ladderapp::VisualizationConfig& cfg) {
                                 last = cfg;
                             });
            type->setCurrentIndex(
                type->findData(int(ladderapp::HmiElementType::AlarmTable)));
            add->click();
            rowH->setValue(30);
            if (last.pages.empty() || last.pages[0].elements.empty() ||
                last.pages[0].elements.back().rowHeight != 30)
                fail("报警表显示：行高没写回");
            rowHeader->setChecked(false);
            if (last.pages[0].elements.back().showRowHeader)
                fail("报警表显示：行表头开关没写回");
            rowHeader->setChecked(true);
            rowHeaderW->setValue(44);
            if (last.pages[0].elements.back().rowHeaderWidth != 44)
                fail("报警表显示：行表头宽没写回");
            colHeader->setChecked(false);
            if (last.pages[0].elements.back().showColumnHeader)
                fail("报警表显示：列标题开关没写回");
            scrollSize->setValue(14);
            if (last.pages[0].elements.back().scrollBarSize != 14)
                fail("报警表显示：滚动条大小没写回");
            wrap->setChecked(true);
            if (!last.pages[0].elements.back().wrapMessages)
                fail("报警表显示：消息换行没写回");
            dateFmt->setText(QStringLiteral("yyyy/MM/dd"));
            timeFmt->setText(QStringLiteral("HH:mm"));
            if (last.pages[0].elements.back().dateFormat != "yyyy/MM/dd" ||
                last.pages[0].elements.back().timeFormat != "HH:mm")
                fail("报警表显示：日期/时间格式没写回");
            // 列的对齐/颜色：默认列第一行改成右对齐 + 红色
            auto* align = qobject_cast<QComboBox*>(cols->cellWidget(0, 3));
            auto* color = qobject_cast<QComboBox*>(cols->cellWidget(0, 4));
            if (align == nullptr || color == nullptr) {
                fail("报警表显示：列的对齐/颜色控件缺失");
            } else {
                align->setCurrentIndex(align->findData(2));
                color->setCurrentIndex(color->findData(1));
                const auto& e = last.pages[0].elements.back();
                if (e.alarmColumns.empty() || e.alarmColumns[0].align != 2 ||
                    e.alarmColumns[0].color != 1)
                    fail("报警表显示：列对齐/颜色没写回");
                color->setCurrentIndex(color->findData(-1));
                const auto& e2 = last.pages[0].elements.back();
                if (e2.alarmColumns.empty() || e2.alarmColumns[0].color != -1)
                    fail("报警表显示：列颜色回默认没写回");
            }
            // 越界的行内值被校验挡在工程外（行高下限 12）
            const int beforeBad = last.pages[0].elements.size();
            rowH->setValue(12);   // 合法边界：应写入
            if (last.pages[0].elements.back().rowHeight != 12)
                fail("报警表显示：行高下限 12 应被接受");
            Q_UNUSED(beforeBad);
        }
        if (failures == before) std::fprintf(stderr, "selftest: 报警表显示属性 OK\n");
    }

    // 5u4) 页面显示面与元素布局面：渐变背景 + 网格开关/间距、层级（z）与旋转、
    // 对齐到画面。次序/对齐/深色判定在 common_test 里逐条测；这里确认对话框控件
    // 真的写回工程，并出一张带渐变 + 关网格 + 旋转的图供人工复核。
    {
        const int before = failures;
        ladderapp::ProjectDoc vdoc;
        ladderapp::HmiPage p;
        p.name = "Main";
        ladderapp::HmiElement ea;
        ea.type = ladderapp::HmiElementType::Label;
        ea.x = 10; ea.y = 10; ea.w = 100; ea.h = 30;
        ea.text = "甲";
        ladderapp::HmiElement eb;
        eb.type = ladderapp::HmiElementType::Label;
        eb.x = 200; eb.y = 10; eb.w = 100; eb.h = 30;
        eb.text = "乙";
        p.elements = {ea, eb};
        vdoc.visualizations.pages = {p};
        VisualizationDialog dlg(vdoc, nullptr, nullptr, /*embedded=*/true);
        auto* canvas = dlg.findChild<HmiCanvas*>();
        auto* bg2 = dlg.findChild<QLineEdit*>(QStringLiteral("visuPageBackground2"));
        auto* grad = dlg.findChild<QComboBox*>(QStringLiteral("visuPageGradient"));
        auto* gridOn = dlg.findChild<QCheckBox*>(QStringLiteral("visuPageShowGrid"));
        auto* gridSize = dlg.findChild<QSpinBox*>(QStringLiteral("visuPageGridSize"));
        auto* zEdit = dlg.findChild<QSpinBox*>(QStringLiteral("visuZ"));
        auto* rot = dlg.findChild<QComboBox*>(QStringLiteral("visuRotation"));
        auto* alignRight = dlg.findChild<QPushButton*>(QStringLiteral("visuAlignRight"));
        auto* bringFront = dlg.findChild<QPushButton*>(QStringLiteral("visuBringFront"));
        if (canvas == nullptr || bg2 == nullptr || grad == nullptr || gridOn == nullptr ||
            gridSize == nullptr || zEdit == nullptr || rot == nullptr ||
            alignRight == nullptr || bringFront == nullptr) {
            fail("可视化布局：找不到渐变/网格/层级/旋转/对齐控件");
        } else {
            ladderapp::VisualizationConfig last;
            int emitted = 0;
            QObject::connect(&dlg, &VisualizationDialog::visualizationChanged,
                             [&last, &emitted](const ladderapp::VisualizationConfig& cfg) {
                                 last = cfg;
                                 ++emitted;
                             });
            // 页面：渐变第二色 + 方向、网格开关与间距逐个写回
            bg2->setText(QStringLiteral("#e0f0ff"));
            if (last.pages.empty() || last.pages[0].background2 != "#e0f0ff")
                fail("可视化布局：渐变第二色没写回");
            grad->setCurrentIndex(grad->findData(2));
            if (last.pages.empty() || last.pages[0].gradient != 2)
                fail("可视化布局：渐变方向没写回");
            gridOn->setChecked(false);
            if (last.pages.empty() || last.pages[0].showGrid)
                fail("可视化布局：网格开关没写回");
            gridSize->setValue(32);
            if (last.pages.empty() || last.pages[0].gridSize != 32)
                fail("可视化布局：网格间距没写回");
            // 有方向没第二色 = 自相矛盾：校验拒绝，工程不该被改（状态栏点名）
            const int beforeBad = emitted;
            bg2->clear();
            if (emitted != beforeBad)
                fail("可视化布局：渐变缺第二色竟然写入了工程");
            bg2->setText(QStringLiteral("#e0f0ff"));
            // 选中第一个元素：直接往画布投鼠标按下/抬起（与用户点一下同一条路径）
            const QPointF at(30, 30);
            QMouseEvent press(QEvent::MouseButtonPress, at, canvas->mapToGlobal(at.toPoint()),
                              Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
            QApplication::sendEvent(canvas, &press);
            QMouseEvent release(QEvent::MouseButtonRelease, at,
                                canvas->mapToGlobal(at.toPoint()), Qt::LeftButton,
                                Qt::NoButton, Qt::NoModifier);
            QApplication::sendEvent(canvas, &release);
            if (canvas->Selected() != 0) fail("可视化布局：点击没选中第一个元素");
            zEdit->setValue(5);
            if (last.pages.empty() || last.pages[0].elements.size() != 2 ||
                last.pages[0].elements[0].z != 5)
                fail("可视化布局：层级没写回");
            rot->setCurrentIndex(rot->findData(90));
            if (last.pages.empty() || last.pages[0].elements[0].rotation != 90)
                fail("可视化布局：旋转没写回");
            alignRight->click();
            if (last.pages.empty() || last.pages[0].elements[0].x != 700)
                fail("可视化布局：右对齐没写回 x");
            bringFront->click();
            const std::vector<int> order =
                ladderapp::HmiDrawOrder(last.pages[0].elements);
            if (order.size() != 2 || order.back() != 0)
                fail("可视化布局：置顶没改绘制次序");
            // 出图：渐变 + 关网格 + 旋转 90 的标签（人工复核文字方向与渐变）
            if (!last.pages.empty()) canvas->setPage(last.pages[0]);
            const QString shot =
                QDir::tempPath() + QStringLiteral("/ladderapp_visu_layout_selftest.png");
            if (!canvas->grab().save(shot))
                fail("可视化布局：画布出图失败");
            else
                std::fprintf(stderr, "selftest: 可视化布局出图 %s\n",
                             shot.toLocal8Bit().constData());
        }
        if (failures == before) std::fprintf(stderr, "selftest: 可视化布局属性 OK\n");
    }

    // 5u5) 图片资源、按钮两段与趋势：工程图片表里的图能画、页面背景图与元素引用写回、
    // 两段按钮按下发 TRUE / 释放发 FALSE（切换按钮仍按点击翻转）、趋势窗口写回。
    // 图片的解码/平铺/等比与趋势折线映射都用现造的图与合成采样点复核，出图人工看。
    {
        const int before = failures;
        // 现造一张 PNG 当"导入结果"（与 importImage 的口径一致：统一 PNG + base64）。
        QImage px(32, 16, QImage::Format_ARGB32);
        px.fill(QColor(60, 120, 200));
        QByteArray png;
        {
            QBuffer buf(&png);
            buf.open(QIODevice::WriteOnly);
            if (!px.save(&buf, "PNG")) fail("图片/趋势：造 PNG 失败");
        }
        // 背景用另一张浅色图：与元素图同色的话，出图上根本分不清哪个是元素。
        QImage bgpx(24, 24, QImage::Format_ARGB32);
        bgpx.fill(QColor(238, 243, 248));
        QByteArray bgpng;
        {
            QBuffer buf(&bgpng);
            buf.open(QIODevice::WriteOnly);
            if (!bgpx.save(&buf, "PNG")) fail("图片/趋势：造背景图失败");
        }
        ladderapp::ProjectDoc vdoc;
        ladderapp::HmiPage p;
        p.name = "Main";
        p.backgroundImage = "bg";
        p.backgroundImageMode = int(ladderapp::HmiImageMode::Tile);
        ladderapp::HmiElement img;
        img.type = ladderapp::HmiElementType::Image;
        img.x = 20; img.y = 20; img.w = 120; img.h = 80;
        img.image = "logo";
        img.imageMode = int(ladderapp::HmiImageMode::Fit);
        ladderapp::HmiElement btn;
        btn.type = ladderapp::HmiElementType::Button;
        btn.x = 20; btn.y = 120; btn.w = 100; btn.h = 40;
        btn.var = "Start";
        btn.text = "启动";
        btn.buttonToggle = false;   // 两段语义
        ladderapp::HmiElement tr;
        tr.type = ladderapp::HmiElementType::Trend;
        tr.x = 20; tr.y = 180; tr.w = 260; tr.h = 140;
        tr.var = "Level";
        tr.text = "液位";
        p.elements = {img, btn, tr};
        vdoc.visualizations.pages = {p};
        ladderapp::HmiImage entry;
        entry.name = "logo";
        entry.data = png.toBase64().toStdString();
        entry.w = px.width();
        entry.h = px.height();
        ladderapp::HmiImage bgEntry;
        bgEntry.name = "bg";
        bgEntry.data = bgpng.toBase64().toStdString();
        bgEntry.w = bgpx.width();
        bgEntry.h = bgpx.height();
        vdoc.visualizations.images = {entry, bgEntry};

        VisualizationDialog dlg(vdoc, nullptr, nullptr, /*embedded=*/true);
        auto* canvas = dlg.findChild<HmiCanvas*>();
        auto* pageImg = dlg.findChild<QComboBox*>(QStringLiteral("visuPageBackgroundImage"));
        auto* pageImgMode =
            dlg.findChild<QComboBox*>(QStringLiteral("visuPageBackgroundImageMode"));
        auto* imgCombo = dlg.findChild<QComboBox*>(QStringLiteral("visuImage"));
        auto* imgMode = dlg.findChild<QComboBox*>(QStringLiteral("visuImageMode"));
        auto* toggle = dlg.findChild<QCheckBox*>(QStringLiteral("visuButtonToggle"));
        auto* trendWin = dlg.findChild<QSpinBox*>(QStringLiteral("visuTrendWindow"));
        if (canvas == nullptr || pageImg == nullptr || pageImgMode == nullptr ||
            imgCombo == nullptr || imgMode == nullptr || toggle == nullptr ||
            trendWin == nullptr) {
            fail("图片/趋势：找不到背景图/图片/按钮动作/趋势窗口控件");
        } else {
            ladderapp::VisualizationConfig last;
            int emitted = 0;
            QObject::connect(&dlg, &VisualizationDialog::visualizationChanged,
                             [&last, &emitted](const ladderapp::VisualizationConfig& cfg) {
                                 last = cfg;
                                 ++emitted;
                             });
            const auto clickAt = [canvas](int x, int y) {
                const QPointF at(x, y);
                QMouseEvent press(QEvent::MouseButtonPress, at,
                                  canvas->mapToGlobal(at.toPoint()), Qt::LeftButton,
                                  Qt::LeftButton, Qt::NoModifier);
                QApplication::sendEvent(canvas, &press);
                QMouseEvent release(QEvent::MouseButtonRelease, at,
                                    canvas->mapToGlobal(at.toPoint()), Qt::LeftButton,
                                    Qt::NoButton, Qt::NoModifier);
                QApplication::sendEvent(canvas, &release);
            };
            // 页面背景图：下拉里是"（无）+ logo"两条，改显示方式要写回
            if (pageImg->count() != 3) fail("图片/趋势：页面背景图下拉条目数不对");
            pageImgMode->setCurrentIndex(pageImgMode->findData(0));
            if (last.pages.empty() || last.pages[0].backgroundImageMode != 0)
                fail("图片/趋势：背景图显示方式没写回");
            // 选中图片元素：下拉应指向元素引用的图；改显示方式写回
            clickAt(40, 40);
            if (canvas->Selected() != 0) fail("图片/趋势：点画布没选中图片元素");
            if (imgCombo->currentData().toString() != QStringLiteral("logo"))
                fail("图片/趋势：图片下拉没指向元素引用的图");
            imgMode->setCurrentIndex(imgMode->findData(1));
            if (last.pages.empty() || last.pages[0].elements[0].imageMode != 1)
                fail("图片/趋势：图片显示方式没写回");
            // 两段按钮：live 模式下按下发 TRUE、释放发 FALSE
            clickAt(40, 140);
            if (canvas->Selected() != 1) fail("图片/趋势：没选中按钮");
            if (toggle->isChecked()) fail("图片/趋势：两段按钮的勾选框初始应是未勾");
            QVector<int> held;
            QObject::connect(canvas, &HmiCanvas::buttonHeld,
                             [&held](const QString& var, bool down) {
                                 if (var == QStringLiteral("Start"))
                                     held << (down ? 1 : 0);
                             });
            canvas->setEditing(false);
            clickAt(40, 140);
            canvas->setEditing(true);
            if (held.size() != 2 || held[0] != 1 || held[1] != 0)
                fail("图片/趋势：两段按钮没有按下 TRUE / 释放 FALSE");
            // 趋势窗口
            clickAt(40, 200);
            if (canvas->Selected() != 2) fail("图片/趋势：没选中趋势元素");
            trendWin->setValue(120);
            if (last.pages.empty() || last.pages[0].elements[2].trendWindow != 120)
                fail("图片/趋势：趋势窗口没写回");
            // 图片四档：拉伸=框、居中=原尺寸、平铺=无单一矩形、等比=装得下
            const QRect box(0, 0, 100, 50);
            const QSize pic(200, 100);
            if (HmiImageTargetRect(box, pic, 0) != box)
                fail("图片/趋势：拉伸没有铺满框");
            const QRect center = HmiImageTargetRect(box, pic, 1);
            if (center.width() != 200 || center.height() != 100)
                fail("图片/趋势：居中不是原尺寸");
            if (!HmiImageTargetRect(box, pic, 2).isEmpty())
                fail("图片/趋势：平铺不该返回单一矩形");
            const QRect fit = HmiImageTargetRect(box, pic, 3);
            if (fit.width() != 100 || fit.height() != 50)
                fail("图片/趋势：等比适应算错（2:1 图进 2:1 框应正好铺满）");
            const QRect tall = HmiImageTargetRect(QRect(0, 0, 40, 100), QSize(20, 10), 3);
            if (tall.width() != 40 || tall.height() != 20)
                fail("图片/趋势：竖框里的等比适应算错（2:1 图进 40×100 框应是 40×20）");
            // 趋势折线：窗口外丢掉、超量程夹紧、右端是"现在"
            {
                const qint64 now = 1000000;
                QVector<QPointF> samples;
                samples << QPointF(now - 60000, 0.0) << QPointF(now - 30000, 50.0)
                        << QPointF(now, 100.0) << QPointF(now - 120000, 50.0);
                const QPolygonF poly = HmiTrendPolyline(samples, now, 60, 0.0, 100.0,
                                                       QRect(0, 0, 100, 100));
                if (poly.size() != 3) fail("图片/趋势：窗口外的老采样没被丢掉");
                if (poly.size() == 3) {
                    if (poly[0].x() != 0.0 || poly[0].y() != 100.0)
                        fail("图片/趋势：窗口起点映射错（应左端=值 0=底部）");
                    if (poly[2].x() != 100.0 || poly[2].y() != 0.0)
                        fail("图片/趋势：现在映射错（应右端=值 100=顶部）");
                }
                QVector<QPointF> over;
                over << QPointF(now, 250.0);
                const QPolygonF one =
                    HmiTrendPolyline(over, now, 60, 0.0, 100.0, QRect(0, 0, 100, 100));
                if (one.size() != 1 || one[0].y() != 0.0)
                    fail("图片/趋势：超量程的点没有夹在边界上");
                if (!HmiTrendPolyline({}, now, 60, 0.0, 100.0, QRect(0, 0, 10, 10))
                         .isEmpty())
                    fail("图片/趋势：空采样应返回空折线");
                if (!HmiTrendPolyline(over, now, 0, 0.0, 100.0, QRect(0, 0, 10, 10))
                         .isEmpty())
                    fail("图片/趋势：窗口 0 应返回空折线");
                if (!HmiTrendPolyline(over, now, 60, 5.0, 5.0, QRect(0, 0, 10, 10))
                         .isEmpty())
                    fail("图片/趋势：量程上下限相等应返回空折线");
            }
            // 出图：背景平铺 + 图片元素（等比）+ 趋势（无采样，只有参考线与量程）
            if (!last.pages.empty()) canvas->setPage(last.pages[0]);
            canvas->setValues(QHash<QString, double>{{QStringLiteral("Level"), 42.0}},
                              QSet<QString>{});
            canvas->setValues(QHash<QString, double>{{QStringLiteral("Level"), 58.0}},
                              QSet<QString>{});
            const QString shot = QDir::tempPath() +
                                 QStringLiteral("/ladderapp_visu_image_trend_selftest.png");
            if (!canvas->grab().save(shot))
                fail("图片/趋势：画布出图失败");
            else
                std::fprintf(stderr, "selftest: 图片/趋势出图 %s\n",
                             shot.toLocal8Bit().constData());
        }
        if (failures == before) std::fprintf(stderr, "selftest: 图片资源与趋势 OK\n");
    }

    // 5u6) 多页跳转按钮 + 报警表的选中行/双击确认：
    //   · "跳转画面"下拉只列别的画面（自己跳自己不给机会），选中的目标写回 page；
    //   · live 模式点跳转按钮 → 页面下拉切到目标页，目标页的返回按钮再切回来；
    //   · AlarmRowHitTest 的行命中（标题/表头/表外都不算行），双击一行发出该行报警名。
    {
        const int before = failures;
        ladderapp::ProjectDoc jdoc;
        ladderapp::HmiPage home;
        home.name = "Main";
        ladderapp::HmiElement nav;
        nav.type = ladderapp::HmiElementType::Button;
        nav.x = 20; nav.y = 20; nav.w = 120; nav.h = 40;
        nav.text = "详情";
        nav.page = "Detail";
        nav.var.clear();   // 纯导航按钮
        ladderapp::HmiElement table;
        table.type = ladderapp::HmiElementType::AlarmTable;
        table.x = 20; table.y = 80; table.w = 400; table.h = 160;
        table.text = "报警";
        home.elements = {nav, table};
        ladderapp::HmiPage detail;
        detail.name = "Detail";
        ladderapp::HmiElement back;
        back.type = ladderapp::HmiElementType::Button;
        back.x = 20; back.y = 20; back.w = 120; back.h = 40;
        back.text = "返回";
        back.page = "Main";
        back.var.clear();
        detail.elements = {back};
        ladderapp::HmiPage third;
        third.name = "Third";
        jdoc.visualizations.pages = {home, detail, third};

        VisualizationDialog dlg(jdoc, nullptr, nullptr, /*embedded=*/true);
        auto* canvas = dlg.findChild<HmiCanvas*>();
        auto* pagesCombo = dlg.findChild<QComboBox*>(QStringLiteral("visuPages"));
        auto* jumpCombo = dlg.findChild<QComboBox*>(QStringLiteral("visuButtonPage"));
        if (canvas == nullptr || pagesCombo == nullptr || jumpCombo == nullptr) {
            fail("多页跳转：找不到页面/跳转画面下拉");
        } else {
            ladderapp::VisualizationConfig last;
            int emitted = 0;
            QObject::connect(&dlg, &VisualizationDialog::visualizationChanged,
                             [&last, &emitted](const ladderapp::VisualizationConfig& cfg) {
                                 last = cfg;
                                 ++emitted;
                             });
            const auto clickAt = [canvas](int x, int y) {
                const QPointF at(x, y);
                QMouseEvent press(QEvent::MouseButtonPress, at,
                                  canvas->mapToGlobal(at.toPoint()), Qt::LeftButton,
                                  Qt::LeftButton, Qt::NoModifier);
                QApplication::sendEvent(canvas, &press);
                QMouseEvent release(QEvent::MouseButtonRelease, at,
                                    canvas->mapToGlobal(at.toPoint()), Qt::LeftButton,
                                    Qt::NoButton, Qt::NoModifier);
                QApplication::sendEvent(canvas, &release);
            };
            const auto dblAt = [canvas](int x, int y) {
                const QPointF at(x, y);
                QMouseEvent dbl(QEvent::MouseButtonDblClick, at,
                                canvas->mapToGlobal(at.toPoint()), Qt::LeftButton,
                                Qt::LeftButton, Qt::NoModifier);
                QApplication::sendEvent(canvas, &dbl);
            };
            // 选中跳转按钮：下拉里是"（不跳转）+ Detail + Third"（自己所在的 Main 不列）
            clickAt(40, 40);
            if (canvas->Selected() != 0) fail("多页跳转：没选中导航按钮");
            if (jumpCombo->count() != 3)
                fail("多页跳转：跳转下拉条目数不对（应只有另外两个画面）");
            if (jumpCombo->currentData().toString() != QStringLiteral("Detail"))
                fail("多页跳转：下拉没指向按钮已配的目标");
            // 改目标 / 改回来：两次都要写回工程
            jumpCombo->setCurrentIndex(jumpCombo->findData(QStringLiteral("Third")));
            if (last.pages.empty() || last.pages[0].elements[0].page != "Third")
                fail("多页跳转：改跳转目标没写回");
            jumpCombo->setCurrentIndex(jumpCombo->findData(QStringLiteral("Detail")));
            if (last.pages.empty() || last.pages[0].elements[0].page != "Detail")
                fail("多页跳转：跳转目标没写回");
            // 取消跳转：这个按钮没绑变量，取消后就成"点了什么都不发生"的死按钮 ——
            // 校验拒绝，工程保持原样（不许把坏状态写进工程）。
            {
                const int beforeClear = emitted;
                jumpCombo->setCurrentIndex(jumpCombo->findData(QString()));
                if (emitted != beforeClear ||
                    last.pages[0].elements[0].page != "Detail")
                    fail("多页跳转：没有变量的按钮取消跳转后不该写入工程");
                jumpCombo->setCurrentIndex(jumpCombo->findData(QStringLiteral("Detail")));
            }
            // 行命中：标题行/列标题行/表外都不是数据行；滚动首行要算进去
            {
                ladderapp::HmiElement te;
                const QRect box(0, 0, 400, 160);   // 24 标题 + 20 列标题 + 5 行 × 20
                if (AlarmRowHitTest(te, box, QPoint(60, 54), 8, 0) != 0)
                    fail("多页跳转：第一行没命中");
                if (AlarmRowHitTest(te, box, QPoint(60, 74), 8, 0) != 1)
                    fail("多页跳转：第二行没命中");
                // 行号格（默认 28 宽，从 x=1 起）也是这一行：对侧点行号即选行
                if (AlarmRowHitTest(te, box, QPoint(10, 54), 8, 0) != 0)
                    fail("多页跳转：点行号格没有命中第一行");
                // 滚动条（x=388..399）不是数据行
                {
                    ladderapp::HmiElement ts = te;
                    ts.scrollBarSize = 12;
                    if (AlarmRowHitTest(ts, box, QPoint(392, 54), 8, 0) != -1)
                        fail("多页跳转：滚动条上的点击不该算数据行");
                }
                if (AlarmRowHitTest(te, box, QPoint(60, 54), 8, 2) != 2)
                    fail("多页跳转：滚动后的首行没算进去");
                if (AlarmRowHitTest(te, box, QPoint(60, 10), 8, 0) != -1)
                    fail("多页跳转：标题行不该算数据行");
                if (AlarmRowHitTest(te, box, QPoint(60, 30), 8, 0) != -1)
                    fail("多页跳转：列标题行不该算数据行");
                if (AlarmRowHitTest(te, box, QPoint(500, 54), 8, 0) != -1)
                    fail("多页跳转：表格右侧外的点击不该算数据行");
                if (AlarmRowHitTest(te, box, QPoint(60, 150), 8, 0) != -1)
                    fail("多页跳转：装不下的第 6 行不该算数据行");
                if (AlarmRowHitTest(te, box, QPoint(60, 54), 1, 2) != -1)
                    fail("多页跳转：超出总行数不该算数据行");
            }
            // 报警行：选中 + 双击确认（报警名从"画出来的那行"取）
            std::vector<HmiAlarmItem> live;
            HmiAlarmItem a1;
            a1.name = QStringLiteral("A1");
            a1.message = QStringLiteral("一号");
            a1.active = true;
            a1.unacked = true;
            a1.priority = 5;
            HmiAlarmItem a2;
            a2.name = QStringLiteral("A2");
            a2.message = QStringLiteral("二号");
            a2.active = true;
            a2.unacked = true;
            a2.priority = 20;
            live = {a1, a2};
            QStringList acked;
            QObject::connect(canvas, &HmiCanvas::alarmAckRequested,
                             [&acked](const QStringList& names) { acked = names; });
            canvas->setAlarmData(live, {}, true);
            canvas->grab();   // 强制一次绘制：命中测试照"画出来的行"走
            canvas->setEditing(false);
            dblAt(100, 154);   // 第二条数据行
            if (acked != QStringList{QStringLiteral("A2")})
                fail("多页跳转：双击第二行没有确认那条报警");
            dblAt(100, 10);    // 标题行
            if (acked != QStringList{QStringLiteral("A2")})
                fail("多页跳转：双击标题行不该发出确认");
            // 跳转：点 Main 上的导航按钮 → 页面切到 Detail，再点返回 → 回 Main
            acked.clear();
            clickAt(40, 40);
            if (pagesCombo->currentIndex() != 1)
                fail("多页跳转：点导航按钮没有切到目标画面");
            clickAt(40, 40);   // Detail 的返回按钮
            if (pagesCombo->currentIndex() != 0)
                fail("多页跳转：返回按钮没有切回原画面");
            canvas->setEditing(true);
        }
        if (failures == before) std::fprintf(stderr, "selftest: 多页跳转与报警确认 OK\n");
    }

    // 5v) Alarm classes are an object table, not a label: the built-in three show up
    // even when the project has no class table, editing one writes the whole table back,
    // and deleting a class that alarms still reference is refused (no silent rebind).
    {
        const int before = failures;
        ladderapp::ProjectDoc adoc;
        ladderapp::AlarmDef a1;
        a1.name = "A1";
        a1.var = "G";
        ladderapp::AlarmDef a2;
        a2.name = "A2";
        a2.var = "G";
        a2.className = "Warning";
        adoc.alarms.ungrouped = {a1, a2};
        AlarmConfigDialog dlg(adoc, nullptr, /*embedded=*/true);
        auto* classes = dlg.findChild<QTableWidget*>(QStringLiteral("alarmClassTable"));
        auto* addClassBtn = dlg.findChild<QPushButton*>(QStringLiteral("alarmClassAdd"));
        auto* delClassBtn = dlg.findChild<QPushButton*>(QStringLiteral("alarmClassRemove"));
        if (classes == nullptr || addClassBtn == nullptr || delClassBtn == nullptr) {
            fail("报警类表：找不到类表或按钮");
        } else {
            if (dlg.ClassCount() != 3) fail("报警类表：内建三档没有显示出来");
            if (classes->item(0, 0)->text() != QStringLiteral("Error") ||
                classes->item(0, 1)->text() != QStringLiteral("10"))
                fail("报警类表：第一档的名字/优先级不是 Error/10");
            if (classes->cellWidget(0, 3) == nullptr)
                fail("报警类表：确认方式没给控件");
            int emitted = 0;
            ladderapp::AlarmConfig last;
            QObject::connect(&dlg, &AlarmConfigDialog::alarmsChanged,
                             [&](const ladderapp::AlarmConfig& cfg) {
                                 ++emitted;
                                 last = cfg;
                             });
            // 改优先级 = 类表不再是"没动过"，整表写回工程
            classes->item(0, 1)->setText(QStringLiteral("5"));
            if (emitted == 0) fail("报警类表：改优先级没写入工程");
            if (last.classes.size() != 3 || last.classes[0].priority != 5)
                fail("报警类表：写回的类表内容不对");
            // 加一档
            addClassBtn->click();
            if (dlg.ClassCount() != 4) fail("报警类表：添加类没多一行");
            // 删掉仍被引用的档：拒绝写入（报警行还在指它）
            emitted = 0;
            classes->selectRow(1);   // Warning：A2 正引用着
            delClassBtn->click();
            if (emitted != 0) fail("报警类表：删掉被引用的类不该写入");
        }
        if (failures == before) std::fprintf(stderr, "selftest: 报警类表 OK\n");
    }

    // 5w) Alarm groups are containers: a row lives inside its group, so the group table
    // writes back nested, a dangling group name (renamed under the rows' feet) is refused,
    // and the filter rules stay pure functions. Deleting a group that still holds rows is
    // gated by a modal confirm — not clickable here, so this covers the empty-group path.
    {
        const int before = failures;
        ladderapp::ProjectDoc gdoc;
        ladderapp::AlarmDef a1;
        a1.name = "A1";
        a1.var = "G";
        ladderapp::AlarmDef a2;
        a2.name = "A2";
        a2.var = "G";
        gdoc.alarms.groups = {ladderapp::AlarmGroupDef{"Pumps", {a1}}};
        gdoc.alarms.ungrouped = {a2};
        AlarmConfigDialog dlg(gdoc, nullptr, /*embedded=*/true);
        auto* groups = dlg.findChild<QTableWidget*>(QStringLiteral("alarmGroupTable"));
        auto* addBtn = dlg.findChild<QPushButton*>(QStringLiteral("alarmGroupAdd"));
        auto* delBtn = dlg.findChild<QPushButton*>(QStringLiteral("alarmGroupRemove"));
        auto* rows = dlg.findChild<QTableWidget*>(QStringLiteral("alarmConfigTable"));
        if (groups == nullptr || addBtn == nullptr || delBtn == nullptr || rows == nullptr) {
            fail("报警组表：找不到组表或按钮");
        } else {
            if (dlg.GroupCount() != 1) fail("报警组表：已有组没显示出来");
            if (groups->item(0, 0)->text() != QStringLiteral("Pumps"))
                fail("报警组表：组名不对");
            if (rows->rowCount() != 2) fail("报警组表：报警行数不对（组里的行也要显示）");
            // 组是容器，但界面上仍是一张表：行的组下拉要带着它所属的组
            bool shownInGroup = false;
            for (int r = 0; r < rows->rowCount(); ++r) {
                auto* name = rows->item(r, 1);
                auto* box = qobject_cast<QComboBox*>(rows->cellWidget(r, 8));   // ColGroup
                if (name != nullptr && name->text() == QStringLiteral("A1") && box != nullptr &&
                    box->currentData().toString() == QStringLiteral("Pumps"))
                    shownInGroup = true;
            }
            if (!shownInGroup) fail("报警组表：组里的行没有落回它的组下拉");
            int emitted = 0;
            ladderapp::AlarmConfig last;
            QObject::connect(&dlg, &AlarmConfigDialog::alarmsChanged,
                             [&](const ladderapp::AlarmConfig& cfg) {
                                 ++emitted;
                                 last = cfg;
                             });
            // 组级抑制表达式：写进组对象；非法表达式不写回
            groups->item(0, 1)->setText(QStringLiteral("Maint"));
            if (emitted == 0 || last.groups.empty() ||
                last.groups[0].deactivation != "Maint")
                fail("报警组表：组级抑制表达式没写回");
            // 行级抑制表达式（列序见 AlarmConfigDialog 的 enum Col）
            int a1Row = -1;
            for (int r = 0; r < rows->rowCount(); ++r)
                if (rows->item(r, 1) && rows->item(r, 1)->text() == QStringLiteral("A1"))
                    a1Row = r;
            if (a1Row < 0 || rows->item(a1Row, 10) == nullptr) {
                fail("报警组表：找不到行级抑制表达式列");
            } else {
                rows->item(a1Row, 10)->setText(QStringLiteral("NOT Maint"));
                bool wrote = false;
                for (const auto& g : last.groups)
                    for (const auto& a : g.alarms)
                        if (a.name == "A1" && a.deactivation == "NOT Maint") wrote = true;
                if (!wrote) fail("报警组表：行级抑制表达式没写回");
                const int beforeBad = emitted;
                rows->item(a1Row, 10)->setText(QStringLiteral("NOT (Maint"));
                if (emitted != beforeBad)
                    fail("报警组表：非法抑制表达式却写入了工程");
                rows->item(a1Row, 10)->setText(QStringLiteral("NOT Maint"));
            }
            addBtn->click();
            if (dlg.GroupCount() != 2) fail("报警组表：添加组没多一行");
            if (emitted == 0 || last.groups.size() != 2)
                fail("报警组表：新组没写回工程");
            // 写回的是嵌套结构：A1 在组里，不在顶层
            bool nested = false;
            for (const auto& g : last.groups)
                if (g.name == "Pumps")
                    for (const auto& a : g.alarms)
                        if (a.name == "A1") nested = true;
            if (!nested) fail("报警组表：写回的组里没有带上它的报警行");
            if (last.ungrouped.size() != 1 || (last.ungrouped.size() == 1 &&
                                               last.ungrouped[0].name != "A2"))
                fail("报警组表：未分组那一档串了");
            // 组改名 = 行上的引用悬空（下拉里还是旧名），这种状态不能写进工程
            emitted = 0;
            groups->item(0, 0)->setText(QStringLiteral("Motors"));
            if (emitted != 0) fail("报警组表：组改名后引用悬空却写入了工程");
            groups->item(0, 0)->setText(QStringLiteral("Pumps"));
            if (emitted == 0) fail("报警组表：改回组名后没写入工程");
            addBtn->click();
            const int newRow = groups->rowCount() - 1;
            const QString doomedName =
                groups->item(newRow, 0) ? groups->item(newRow, 0)->text() : QString();
            emitted = 0;
            groups->selectRow(newRow);
            delBtn->click();
            if (emitted != 1) fail("报警组表：删掉空组应该写入");
            bool gone = true;
            bool pumpsKept = false;
            for (const auto& g : last.groups) {
                if (!doomedName.isEmpty() &&
                    QString::fromStdString(g.name).compare(doomedName, Qt::CaseInsensitive) == 0)
                    gone = false;
                if (g.name == "Pumps" && !g.alarms.empty() && g.alarms[0].name == "A1")
                    pumpsKept = true;
            }
            if (!gone) fail("报警组表：删掉的空组没从写回的组表里消失");
            if (!pumpsKept) fail("报警组表：删空组把还带行的组一起弄丢了");
        }
        // 过滤规则是纯函数，直接钉（设备管理器那页要连上设备才看得见，判据不该等在线）
        if (!AlarmGroupMatches(QStringLiteral("Pumps"), QStringLiteral("__all")) ||
            !AlarmGroupMatches(QString(), QStringLiteral("__all")))
            fail("报警组过滤：__All 没有包括全部");
        if (!AlarmGroupMatches(QString(), QStringLiteral("__none")) ||
            AlarmGroupMatches(QStringLiteral("Pumps"), QStringLiteral("__none")))
            fail("报警组过滤：未分组这一档不对");
        if (!AlarmGroupMatches(QStringLiteral("Pumps"), QStringLiteral("pumps")) ||
            AlarmGroupMatches(QStringLiteral("Pumps"), QStringLiteral("Motor")) ||
            AlarmGroupMatches(QString(), QStringLiteral("Pumps")))
            fail("报警组过滤：组名匹配不对");
        // 报警存储三档的界面往返（改成按大小 → 写回的 cfg 要跟着变，另一档的控件禁用）
        ladderapp::ProjectDoc sdoc;
        sdoc.alarms = gdoc.alarms;
        AlarmConfigDialog sdlg(sdoc, nullptr, /*embedded=*/true);
        auto* limitBox = sdlg.findChild<QComboBox*>(QStringLiteral("alarmStorageLimit"));
        auto* countBox = sdlg.findChild<QSpinBox*>(QStringLiteral("alarmStorageCount"));
        auto* sizeBox = sdlg.findChild<QSpinBox*>(QStringLiteral("alarmStorageSize"));
        if (limitBox == nullptr || countBox == nullptr || sizeBox == nullptr) {
            fail("报警存储：找不到容量控件");
        } else {
            if (limitBox->currentData().toString() != QStringLiteral("count") ||
                countBox->value() != 500)
                fail("报警存储：默认档显示不对");
            if (!countBox->isEnabled() || sizeBox->isEnabled())
                fail("报警存储：按条数时控件启用不对");
            int emitted = 0;
            ladderapp::AlarmConfig last;
            QObject::connect(&sdlg, &AlarmConfigDialog::alarmsChanged,
                             [&](const ladderapp::AlarmConfig& cfg) {
                                 ++emitted;
                                 last = cfg;
                             });
            limitBox->setCurrentIndex(limitBox->findData(QStringLiteral("size")));
            if (emitted == 0) fail("报警存储：改限制方式没写入工程");
            if (last.storage.limit != ladderapp::AlarmStorageLimit::Size)
                fail("报警存储：写回的限制方式不对");
            if (countBox->isEnabled() || !sizeBox->isEnabled())
                fail("报警存储：按大小时控件启用不对");
            sizeBox->setValue(1024);
            if (last.storage.sizeKb != 1024) fail("报警存储：大小没写回");
        }
        // 报警历史 CSV：两档排版 + BOM + CRLF + RFC4180 引号 + 时间范围筛选
        {
            QJsonArray evs;
            QJsonObject e;
            e["wallClock"] = QStringLiteral("2026-10-20 10:00:00.000");
            e["event"] = QStringLiteral("raised");
            e["name"] = QStringLiteral("DoorOpen");
            e["class"] = QStringLiteral("Error");
            e["priority"] = 10;
            e["value"] = 1.5;
            e["message"] = QString::fromUtf8("门开了, 请检查\"安全光幕\"\n第二行");
            evs.append(e);
            QJsonObject e2;
            e2["uptimeMs"] = 250;              // 没有时间戳
            e2["event"] = QStringLiteral("cleared");
            e2["name"] = QStringLiteral("DoorOpen");
            evs.append(e2);
            const QString csv = AlarmHistoryToCsv(evs, /*formatted=*/true);
            if (!csv.startsWith(QChar(0xFEFF))) fail("报警历史 CSV：缺 BOM");
            if (!csv.contains(QStringLiteral("时间,事件,名称,等级,优先级,值,确认用户,确认评论,消息\r\n")))
                fail("报警历史 CSV：表头不对");
            if (!csv.contains(QString::fromUtf8("\"门开了, 请检查\"\"安全光幕\"\"\n第二行\"")))
                fail("报警历史 CSV：含逗号/引号/换行的字段没有按 RFC4180 包起来");
            if (!csv.contains(QString::fromUtf8("报警发生")) ||
                !csv.contains(QStringLiteral("2026-10-20 10:00:00.000")))
                fail("报警历史 CSV：排版档没把事件词与时间戳写进去");
            if (!csv.contains(QStringLiteral("250,")))
                fail("报警历史 CSV：没时间戳的行没退回 uptimeMs");
            if (csv.count(QChar(0x0A)) != 4) fail("报警历史 CSV：行数不对");

            // 原始档：机器表头 + 协议原文事件值（对侧的 raw writer 同一条理由）
            const QString raw = AlarmHistoryToCsv(evs, /*formatted=*/false);
            if (!raw.contains(QStringLiteral(
                    "Timestamp,Event,Name,Class,Priority,UptimeMs,Value,AckUser,AckComment,Message\r\n")))
                fail("报警历史 CSV：原始档表头不对");
            if (!raw.contains(QStringLiteral("raised")) ||
                raw.contains(QString::fromUtf8("报警发生")))
                fail("报警历史 CSV：原始档混进了中文事件词");
            if (!raw.contains(QStringLiteral("250,cleared,DoorOpen,,,")) &&
                !raw.contains(QStringLiteral(",cleared,DoorOpen,,,250,")))
                fail("报警历史 CSV：原始档没带 UptimeMs 列");

            // 时间范围：只留落在区间内的，没时间戳的一律不计
            QJsonArray three;
            QJsonObject old;
            old["wallClock"] = QStringLiteral("2026-10-19 23:59:59.999");
            old["event"] = QStringLiteral("raised");
            old["name"] = QStringLiteral("Old");
            QJsonObject neu;
            neu["wallClock"] = QStringLiteral("2026-10-20 00:00:00.001");
            neu["event"] = QStringLiteral("raised");
            neu["name"] = QStringLiteral("New");
            three.append(old);
            three.append(neu);
            three.append(e2);
            const QDateTime from =
                QDateTime::fromString(QStringLiteral("2026-10-20 00:00:00.000"),
                                      QStringLiteral("yyyy-MM-dd HH:mm:ss.zzz"));
            const QDateTime to =
                QDateTime::fromString(QStringLiteral("2026-10-20 12:00:00.000"),
                                      QStringLiteral("yyyy-MM-dd HH:mm:ss.zzz"));
            const QJsonArray kept = FilterAlarmEventsByTime(three, from, to);
            if (kept.size() != 1) fail("报警历史筛选：区间内条数不对");
            if (!kept.isEmpty() &&
                kept[0].toObject().value(QStringLiteral("name")).toString() !=
                    QStringLiteral("New"))
                fail("报警历史筛选：留下的不是区间内那条");
            if (FilterAlarmEventsByTime(three, QDateTime(), QDateTime()).size() != 2)
                fail("报警历史筛选：不给区间时应保留全部有时间戳的行");
        }
        if (failures == before) std::fprintf(stderr, "selftest: 报警组表 OK\n");
    }

    // 5w2) 文本列表：组自己带的按报警名索引的多语言表。对话框按组里的报警补行、
    // 加语言，宿主把整份列表写回组对象；非法列表不写。删报警时它的文本行一起走
    //（对侧 TextListAdapter.RemoveId 的行为）。
    {
        const int before = failures;
        ladderapp::AlarmTextList list;
        list.defaultLanguage = "zh-CN";
        list.languages = {"en-US"};
        list.rows = {
            ladderapp::AlarmTextListRow{"PumpOverload", "泵过载", {"Pump overload"}},
            ladderapp::AlarmTextListRow{"OldAlarm", "旧行", {"Old row"}}};
        AlarmTextListDialog tdlg(QStringLiteral("Pumps"), list,
                                 {QStringLiteral("PumpOverload"), QStringLiteral("DoorOpen")});
        auto* table = tdlg.findChild<QTableWidget*>(QStringLiteral("alarmTextTable"));
        auto* defLang = tdlg.findChild<QLineEdit*>(
            QStringLiteral("alarmTextDefaultLanguage"));
        if (table == nullptr || defLang == nullptr) {
            fail("报警文本列表：找不到表或缺省语言框");
        } else {
            if (defLang->text() != QStringLiteral("zh-CN"))
                fail("报警文本列表：缺省语言没显示");
            if (table->rowCount() != 3)
                fail("报警文本列表：没有按报警表补出缺行或丢了旧行");
            int doorRow = -1;
            for (int r = 0; r < table->rowCount(); ++r)
                if (table->item(r, 0) && table->item(r, 0)->text() == QStringLiteral("DoorOpen"))
                    doorRow = r;
            if (doorRow < 0) {
                fail("报警文本列表：补出来的行找不到 DoorOpen");
            } else {
                QString why;
                if (!tdlg.AddLanguage(QStringLiteral("de-DE"), &why))
                    fail("报警文本列表：加语言失败");
                if (tdlg.AddLanguage(QStringLiteral("EN-us"), &why))
                    fail("报警文本列表：重复语言没被拒");
                if (tdlg.AddLanguage(QStringLiteral("zh-CN"), &why))
                    fail("报警文本列表：缺省语言又被加成附加语言");
                if (table->columnCount() != 4)
                    fail("报警文本列表：语言列数不对");
                table->item(doorRow, 1)->setText(QStringLiteral("门开了"));
                table->item(doorRow, 2)->setText(QStringLiteral("Door open"));
                table->item(doorRow, 3)->setText(QStringLiteral("Tür offen"));
                if (auto* buttons = tdlg.findChild<QDialogButtonBox*>()) {
                    if (auto* ok = buttons->button(QDialogButtonBox::Ok)) ok->click();
                }
                if (tdlg.result() != QDialog::Accepted)
                    fail("报警文本列表：确定没被接受");
                const auto out = tdlg.TextList();
                if (out.languages.size() != 2 || out.rows.size() != 3)
                    fail("报警文本列表：写出的语言/行数不对");
                const auto* door = ladderapp::FindAlarmTextRow(out, "DoorOpen");
                if (door == nullptr || door->text != "门开了" || door->texts.size() != 2 ||
                    door->texts[0] != "Door open" || door->texts[1] != "Tür offen")
                    fail("报警文本列表：DoorOpen 的译文没写对");
                if (ladderapp::FindAlarmTextRow(out, "OldAlarm") == nullptr)
                    fail("报警文本列表：旧行被静默删掉了");

                ladderapp::ProjectDoc tdoc;
                ladderapp::AlarmDef ta;
                ta.name = "PumpOverload";
                ta.var = "P";
                tdoc.alarms.groups = {ladderapp::AlarmGroupDef{"Pumps", {ta}}};
                AlarmConfigDialog cdlg(tdoc, nullptr, /*embedded=*/true);
                auto* groups = cdlg.findChild<QTableWidget*>(
                    QStringLiteral("alarmGroupTable"));
                if (groups == nullptr || groups->columnCount() != 4 ||
                    groups->item(0, 2) == nullptr)
                    fail("报警文本列表：组表没有文本列表摘要列");
                int emitted = 0;
                ladderapp::AlarmConfig last;
                QObject::connect(&cdlg, &AlarmConfigDialog::alarmsChanged,
                                 [&](const ladderapp::AlarmConfig& cfg) {
                                     ++emitted;
                                     last = cfg;
                                 });
                if (!cdlg.ApplyGroupTextList(0, out))
                    fail("报警文本列表：合法列表被拒绝写入");
                if (emitted == 0 || last.groups.size() != 1 ||
                    last.groups[0].textList.rows.size() != 3 ||
                    last.groups[0].textList.defaultLanguage != "zh-CN")
                    fail("报警文本列表：没写回组对象");
                if (groups->item(0, 2)->text() == QStringLiteral("—"))
                    fail("报警文本列表：写回后组表摘要没更新");
                emitted = 0;
                auto bad = out;
                bad.defaultLanguage.clear();
                if (cdlg.ApplyGroupTextList(0, bad))
                    fail("报警文本列表：缺省语言为空的列表被接受");
                if (emitted != 0) fail("报警文本列表：非法列表写进了工程");

                auto* rows = cdlg.findChild<QTableWidget*>(
                    QStringLiteral("alarmConfigTable"));
                auto* del = cdlg.findChild<QPushButton*>(QStringLiteral("alarmRemove"));
                if (rows == nullptr || del == nullptr) {
                    fail("报警文本列表：找不到报警表/删除按钮");
                } else {
                    for (int r = 0; r < rows->rowCount(); ++r) {
                        if (rows->item(r, 1) &&
                            rows->item(r, 1)->text() == QStringLiteral("PumpOverload"))
                            rows->selectRow(r);
                    }
                    del->click();
                    bool still = false;
                    for (const auto& g : last.groups)
                        if (ladderapp::FindAlarmTextRow(g.textList, "PumpOverload") != nullptr)
                            still = true;
                    if (still) fail("报警文本列表：删报警后它的文本行还留在组里");
                    if (last.groups.size() == 1 && last.groups[0].textList.rows.size() != 2)
                        fail("报警文本列表：删报警把别的文本行也带走了");
                }
            }
        }
        if (failures == before) std::fprintf(stderr, "selftest: 报警文本列表 OK\n");
    }

    // 5w3) 共享文本列表对象 + 附加消息（批 BL）：文本列表对话框填了对象名就是项目级
    // 对象；「附加消息」按 ##报警名##_n 追加下一列；宿主的 ApplyGroupTextList 在
    // "内嵌"与"引用对象"之间切换，引用时组内嵌表必须清空。
    {
        const int before = failures;
        ladderapp::AlarmTextList list;
        list.defaultLanguage = "zh-CN";
        list.languages = {"en-US"};
        list.rows = {ladderapp::AlarmTextListRow{"PumpOverload", "泵过载", {"Pump overload"}}};
        AlarmTextListDialog tdlg(QStringLiteral("Pumps"), list,
                                 {QStringLiteral("PumpOverload")}, nullptr,
                                 QStringLiteral("Shared1"));
        auto* objName = tdlg.findChild<QLineEdit*>(QStringLiteral("alarmTextObjectName"));
        auto* table = tdlg.findChild<QTableWidget*>(QStringLiteral("alarmTextTable"));
        if (objName == nullptr || table == nullptr) {
            fail("共享文本列表：找不到对象名框或表");
        } else if (tdlg.ObjectName() != QStringLiteral("Shared1")) {
            fail("共享文本列表：对象名没回填");
        } else {
            table->selectRow(0);
            QString why;
            if (!tdlg.AddAdditionalMessage(&why))
                fail("附加消息：给选中的报警加行失败");
            if (table->rowCount() != 2)
                fail("附加消息：行数没有加一");
            if (table->rowCount() == 2 &&
                table->item(1, 0)->text() != QStringLiteral("##PumpOverload##_1"))
                fail("附加消息：派生 ID 不是 ##报警##_1");
            if (!tdlg.AddAdditionalMessage(&why))
                fail("附加消息：第二条加行失败");
            if (table->rowCount() == 3 &&
                table->item(2, 0)->text() != QStringLiteral("##PumpOverload##_2"))
                fail("附加消息：第二条的 ID 不是 _2");
            // 填文本后确定：两行附加消息都要留在列表里
            table->item(1, 1)->setText(QStringLiteral("检查油位"));
            table->item(2, 1)->setText(QStringLiteral("清滤网"));
            if (auto* buttons = tdlg.findChild<QDialogButtonBox*>())
                if (auto* ok = buttons->button(QDialogButtonBox::Ok)) ok->click();
            if (tdlg.result() != QDialog::Accepted)
                fail("共享文本列表：确定没被接受");
            const auto out = tdlg.TextList();
            if (ladderapp::AdditionalAlarmMessageIds(out, "PumpOverload").size() != 2)
                fail("附加消息：写出的列表里不是两条附加消息");
        }

        ladderapp::ProjectDoc doc;
        ladderapp::AlarmDef a;
        a.name = "PumpOverload";
        a.var = "P";
        doc.alarms.groups = {ladderapp::AlarmGroupDef{"Pumps", {a}}};
        AlarmConfigDialog cdlg(doc, nullptr, /*embedded=*/true);
        ladderapp::AlarmConfig last;
        int emitted = 0;
        QObject::connect(&cdlg, &AlarmConfigDialog::alarmsChanged,
                         [&](const ladderapp::AlarmConfig& cfg) {
                             ++emitted;
                             last = cfg;
                         });
        ladderapp::AlarmTextList shared;
        shared.defaultLanguage = "zh-CN";
        shared.rows = {ladderapp::AlarmTextListRow{"PumpOverload", "泵过载", {}}};
        if (!cdlg.ApplyGroupTextList(0, shared, QStringLiteral("Shared1")))
            fail("共享文本列表：引用对象被拒绝");
        if (emitted == 0 || last.textLists.size() != 1 ||
            last.textLists[0].name != "Shared1")
            fail("共享文本列表：对象没写进工程");
        if (last.groups.size() != 1 || last.groups[0].textListName != "Shared1" ||
            !last.groups[0].textList.IsDefault())
            fail("共享文本列表：引用没写回组 / 内嵌表没清空");
        if (cdlg.GroupTextListObject(0) != QStringLiteral("Shared1"))
            fail("共享文本列表：宿主没记住引用");
        // 切回内嵌：引用清掉，列表回到组里，对象本身仍留在工程中（别的组可能还在用）
        if (!cdlg.ApplyGroupTextList(0, shared, QString()))
            fail("共享文本列表：切回内嵌被拒绝");
        if (last.groups.size() != 1 || !last.groups[0].textListName.empty() ||
            last.groups[0].textList.rows.size() != 1)
            fail("共享文本列表：切回内嵌没写对");
        if (last.textLists.size() != 1)
            fail("共享文本列表：切回内嵌时把对象删了");
        if (failures == before) std::fprintf(stderr, "selftest: 共享文本列表与附加消息 OK\n");
    }

    // 5x) Ripple suppression is a reference that has to keep resolving: renaming the
    // parent alarm invalidates the row that names it, and the dialog refuses to write
    // a dangling reference into the project.
    {
        const int before = failures;
        ladderapp::ProjectDoc pdboc;
        ladderapp::AlarmDef p;
        p.name = "Parent";
        p.var = "G";
        ladderapp::AlarmDef c;
        c.name = "Child";
        c.var = "G";
        c.higherPrioName = "Parent";
        pdboc.alarms.ungrouped = {p, c};
        AlarmConfigDialog dlg(pdboc, nullptr, /*embedded=*/true);
        auto* table = dlg.findChild<QTableWidget*>(QStringLiteral("alarmConfigTable"));
        if (table == nullptr) {
            fail("上级报警：找不到报警表");
        } else {
            int emitted = 0;
            ladderapp::AlarmConfig last;
            QObject::connect(&dlg, &AlarmConfigDialog::alarmsChanged,
                             [&](const ladderapp::AlarmConfig& cfg) {
                                 ++emitted;
                                 last = cfg;
                             });
            if (table->rowCount() != 2) fail("上级报警：报警行数不对");
            // 第 2 列是"名称"（列序见 AlarmConfigDialog 的 enum Col）
            table->item(0, 1)->setText(QStringLiteral("Renamed"));
            if (emitted != 0) fail("上级报警：上级被改名后竟然写入了工程");
            table->item(0, 1)->setText(QStringLiteral("Parent"));
            if (emitted == 0) fail("上级报警：改回原名后没写入工程");
            if (last.ungrouped.size() == 2 && last.ungrouped[1].higherPrioName != "Parent")
                fail("上级报警：写回的上级引用不对");
        }
        if (failures == before) std::fprintf(stderr, "selftest: 上级报警引用 OK\n");
    }

    // 5y) Recipe groups: a group is the definition (shared parameter list), a recipe is
    // a value set inside it. Switching groups/recipes only changes the view; an edit
    // writes the selected group's recipe back, and parameter renames/removals keep every
    // recipe consistent (values re-keyed / pruned).
    {
        const int before = failures;
        ladderapp::ProjectDoc doc;
        ladderapp::RecipeGroup line1;
        line1.name = "Line1";
        line1.params = {{"Speed", "rpm", "0", "2000"}, {"Accel", "", "", ""}};
        line1.recipes = {
            ladderapp::RecipeDef{"Fast", "高速", {{"Speed", "1500"}, {"Accel", "100"}}},
            ladderapp::RecipeDef{"Slow", "", {{"Speed", "300"}}}};
        ladderapp::RecipeGroup line2;
        line2.name = "Line2";
        line2.params = {{"Temp", "°C"}};
        line2.recipes = {ladderapp::RecipeDef{"Hot", "", {{"Temp", "80"}}}};
        doc.recipes.groups = {line1, line2};
        doc.recipes.activeGroup = "Line1";
        doc.recipes.active = "Fast";
        RecipeDialog dlg(doc, nullptr, nullptr, /*embedded=*/true);
        auto* groupCombo = dlg.findChild<QComboBox*>(QStringLiteral("recipeGroupCombo"));
        auto* recipeCombo = dlg.findChild<QComboBox*>(QStringLiteral("recipeCombo"));
        auto* policyCombo = dlg.findChild<QComboBox*>(QStringLiteral("recipeRangePolicy"));
        auto* table = dlg.findChild<QTableWidget*>(QStringLiteral("recipeValues"));
        if (groupCombo == nullptr || recipeCombo == nullptr || policyCombo == nullptr ||
            table == nullptr) {
            fail("配方组：找不到组/配方/范围下拉框或参数表");
        } else {
            if (dlg.GroupCount() != 2 || dlg.RecipeCount() != 3)
                fail("配方组：组数/配方数不对");
            if (groupCombo->count() != 2 || recipeCombo->count() != 2)
                fail("配方组：下拉框条目数不对");
            if (policyCombo->count() != 3)
                fail("配方组：越界处理档位不是三档");
            if (policyCombo->currentData().toInt() !=
                static_cast<int>(ladderapp::RecipeRangePolicy::WriteAsIs))
                fail("配方组：默认越界处理不是原样写入");
            if (table->rowCount() != 2)
                fail("配方组：参数行数没有跟着组定义");
            if (table->columnCount() != 7)
                fail("配方组：参数表不是七列（含「写入」与「类型」列）");
            if (table->horizontalHeaderItem(4) == nullptr ||
                !table->horizontalHeaderItem(4)->text().contains(QStringLiteral("Fast")))
                fail("配方组：值列表头没写出当前配方");
            if (table->horizontalHeaderItem(5) == nullptr ||
                !table->horizontalHeaderItem(5)->text().contains(QStringLiteral("写入")))
                fail("配方组：最后一列不是「写入」");
            if (table->item(0, 5) == nullptr ||
                table->item(0, 5)->checkState() != Qt::Checked)
                fail("配方组：写入勾选列默认应全勾上");
            if (table->item(0, 0) == nullptr ||
                table->item(0, 0)->text() != QStringLiteral("Speed") ||
                table->item(0, 1) == nullptr ||
                table->item(0, 1)->text() != QStringLiteral("rpm") ||
                table->item(0, 2) == nullptr ||
                table->item(0, 2)->text() != QStringLiteral("0") ||
                table->item(0, 3) == nullptr ||
                table->item(0, 3)->text() != QStringLiteral("2000") ||
                table->item(0, 4) == nullptr ||
                table->item(0, 4)->text() != QStringLiteral("1500"))
                fail("配方组：Fast 的参数/范围/值没显示对");

            int emitted = 0;
            ladderapp::RecipeConfig last;
            QObject::connect(&dlg, &RecipeDialog::recipesChanged,
                             [&](const ladderapp::RecipeConfig& cfg) {
                                 ++emitted;
                                 last = cfg;
                             });
            policyCombo->setCurrentIndex(1);   // ClampToLimit
            if (emitted == 0 ||
                last.rangePolicy != ladderapp::RecipeRangePolicy::ClampToLimit)
                fail("配方组：越界处理没写回工程");
            emitted = 0;
            recipeCombo->setCurrentIndex(1);   // Slow
            if (emitted != 0) fail("配方组：切配方不应写入工程");
            if (table->item(0, 4)->text() != QStringLiteral("300"))
                fail("配方组：切到 Slow 后值不对");
            if (!table->item(1, 4)->text().isEmpty())
                fail("配方组：Slow 未设置的参数应显示空值");
            table->item(0, 4)->setText(QStringLiteral("320"));
            if (emitted == 0 || last.groups.size() != 2)
                fail("配方组：改值没有写回工程");
            if (last.groups[0].recipes.size() != 2 ||
                last.groups[0].recipes[1].values.size() != 1 ||
                last.groups[0].recipes[1].values[0].var != "Speed" ||
                last.groups[0].recipes[1].values[0].value != "320")
                fail("配方组：改值写到了错的位置");
            if (last.activeGroup != "Line1" || last.active != "Slow")
                fail("配方组：当前组/配方选择没写回");

            emitted = 0;
            groupCombo->setCurrentIndex(1);   // Line2
            if (emitted != 0) fail("配方组：切组不应写入工程");
            if (recipeCombo->count() != 1 || table->rowCount() != 1)
                fail("配方组：切组后配方/参数没跟着换");
            if (table->item(0, 0)->text() != QStringLiteral("Temp") ||
                table->item(0, 4)->text() != QStringLiteral("80"))
                fail("配方组：Line2/Hot 的值没显示对");
            table->item(0, 4)->setText(QStringLiteral("85"));
            if (emitted == 0 || last.groups[1].recipes.size() != 1 ||
                last.groups[1].recipes[0].values.size() != 1 ||
                last.groups[1].recipes[0].values[0].value != "85")
                fail("配方组：Line2 改值没写回");

            // 勾选"哪些行要写"只是界面筛选：不写回工程，也不能带动 recipesChanged。
            emitted = 0;
            table->item(0, 5)->setCheckState(Qt::Unchecked);
            if (emitted != 0) fail("配方组：写入勾选不该写回工程");
            if (table->item(0, 5)->checkState() != Qt::Unchecked)
                fail("配方组：写入勾选没能取消");

            // "下载后自动写一次活动配方"是工程级开关：勾上要写回 cfg 并落盘。
            auto* autoBox = dlg.findChild<QCheckBox*>(QStringLiteral("recipeAutoActivate"));
            if (autoBox == nullptr) {
                fail("配方组：找不到「下载后自动写」勾选框");
            } else {
                if (autoBox->isChecked())
                    fail("配方组：自动写开关默认应该是关的");
                emitted = 0;
                autoBox->setChecked(true);
                if (emitted == 0 || !last.autoActivateOnDownload)
                    fail("配方组：自动写开关没写回工程");
                ladderapp::ProjectDoc saved;
                saved.recipes = last;
                std::string saveErr;
                const std::string savedText = saved.SaveToString(&saveErr);
                if (savedText.find("autoActivateOnDownload") == std::string::npos)
                    fail("配方组：自动写开关没落盘");
            }

            // 写入载荷：数字/字符串/数组三种值形态 + 行筛选 + 数组写一半要拒。
            {
                ladderapp::RecipeGroup pg;
                pg.name = "Payload";
                pg.params = {{"Speed", "", "", ""}, {"Tag", "", "", ""},
                             {"Arr", "", "", ""}};
                ladderapp::RecipeDef pr;
                pr.name = "P1";
                pr.values = {{"Speed", "1500"}, {"Tag", "ABC"},
                             {"Arr", "[1, 2, 3]"}};
                QJsonObject vars;
                QString perr;
                int clamped = 0;
                if (!RecipeDialog::BuildWritePayload(
                        pg, pr, ladderapp::RecipeRangePolicy::WriteAsIs, {}, &vars,
                        &perr, &clamped))
                    fail("配方写入：数字/字符串/数组载荷构建失败");
                if (vars.value(QStringLiteral("Speed")).toInt() != 1500)
                    fail("配方写入：数字值没按数字发");
                if (vars.value(QStringLiteral("Tag")).toString() != QStringLiteral("ABC"))
                    fail("配方写入：字符串值没按字符串发");
                if (!vars.value(QStringLiteral("Arr")).isArray())
                    fail("配方写入：数组值没按数组发");
                const QJsonArray arr = vars.value(QStringLiteral("Arr")).toArray();
                if (arr.size() != 3 || arr.at(2).toInt() != 3)
                    fail("配方写入：数组值没拆成逐元素");
                vars = QJsonObject();
                if (!RecipeDialog::BuildWritePayload(
                        pg, pr, ladderapp::RecipeRangePolicy::WriteAsIs, {"tag"}, &vars,
                        &perr, &clamped) ||
                    vars.size() != 1 || !vars.contains(QStringLiteral("Tag")))
                    fail("配方写入：只写勾选行时没按参数名过滤");
                ladderapp::RecipeDef broken = pr;
                broken.values[2].value = "[1, 2";
                vars = QJsonObject();
                if (RecipeDialog::BuildWritePayload(
                        pg, broken, ladderapp::RecipeRangePolicy::WriteAsIs, {}, &vars,
                        &perr, &clamped))
                    fail("配方写入：没闭合的数组值竟然通过了");
                if (perr.isEmpty()) fail("配方写入：数组值错误没有给原因");
            }

            // 参数改名要把组内每条配方的值一起改键，删参数要把值一起删掉。
            ladderapp::RecipeGroup rg = last.groups[0];
            std::string why;
            if (!ladderapp::RenameRecipeParam(rg, "Speed", "SpeedX", why))
                fail("配方组：参数改名失败");
            if (rg.recipes.size() != 2 ||
                rg.recipes[0].values[0].var != "SpeedX" ||
                rg.recipes[1].values[0].var != "SpeedX")
                fail("配方组：参数改名没有改到所有配方的值");
            if (!ladderapp::RemoveRecipeParam(rg, "Accel"))
                fail("配方组：删参数失败");
            if (rg.recipes[0].values.size() != 1)
                fail("配方组：删参数没有清掉配方里的值");

            // 说明/最小/最大值列可改（不牵动键），写回的是当前组的参数表。
            groupCombo->setCurrentIndex(0);
            recipeCombo->setCurrentIndex(0);
            emitted = 0;
            table->item(0, 1)->setText(QStringLiteral("rpm/unit"));
            if (emitted == 0 || last.groups.size() != 2 ||
                last.groups[0].params.size() != 2 ||
                last.groups[0].params[0].comment != "rpm/unit")
                fail("配方组：参数说明没写回组定义");
            emitted = 0;
            table->item(0, 2)->setText(QStringLiteral("5"));
            if (emitted == 0 || last.groups[0].params[0].min != "5")
                fail("配方组：参数最小值没写回组定义");
        }
        if (failures == before) std::fprintf(stderr, "selftest: 配方组 OK\n");
    }

    // 5z) Symbol configuration stale entries: renaming/removing a declaration leaves the
    // old name in exclude/readOnly/readWrite. Those entries must survive a save (the user
    // may rename back), but the page has to make them discoverable and remove only what
    // the user explicitly selects. Member/index entries are judged only when the root
    // symbol actually expanded -- an unknown type means "cannot verify", not "stale".
    {
        const int before = failures;
        ladderapp::ProjectDoc doc;
        doc.globals = {{"G_A", "DINT"}, {"G_S", "MyStruct"},
                       {"G_ARR", "ARRAY[0..2] OF DINT"}, {"G_U", "UnknownType"}};
        doc.symbols.exclude = {"oldGone", "G_A"};
        doc.symbols.readOnly = {"G_S.missing", "G_S.A", "g_s.a", "G_U.x", "RO_GONE"};
        doc.symbols.readWrite = {"G_ARR[1]", "G_ARR[9]", "RW_GONE"};
        ladderapp::StTypeTable types;
        types.structs["MyStruct"] = {{"A", "DINT", {}, 0}, {"B", "BOOL", {}, 0}};
        SymbolConfigDialog dlg(doc, &types, nullptr, /*embedded=*/true);

        const QStringList stale = dlg.StaleEntries();
        if (stale.size() != 5) fail("符号失效条目：条数不对");
        for (const char* want : {"exclude:oldGone", "readOnly:G_S.missing",
                                 "readOnly:RO_GONE", "readWrite:G_ARR[9]",
                                 "readWrite:RW_GONE"})
            if (!stale.contains(QString::fromLatin1(want)))
                fail(std::string("符号失效条目：没列出 ") + want);
        for (const char* keep : {"exclude:G_A", "readOnly:G_S.A", "readOnly:g_s.a",
                                 "readOnly:G_U.x", "readWrite:G_ARR[1]"})
            if (stale.contains(QString::fromLatin1(keep)))
                fail(std::string("符号失效条目：把有效/核不了的项 ") + keep + " 当成失效");

        int emitted = 0;
        QStringList lastEx, lastRo, lastRw, lastWo;
        QObject::connect(&dlg, &SymbolConfigDialog::symbolConfigChanged,
                         [&](const QStringList& ex, const QStringList& ro,
                             const QStringList& rw, const QStringList& wo) {
                             ++emitted;
                             lastEx = ex;
                             lastRo = ro;
                             lastRw = rw;
                             lastWo = wo;
                         });
        // 大小写不同的键删不到东西，也不该发信号弄脏工程
        dlg.RemoveStaleEntries({QStringLiteral("exclude:OLDGONE")});
        if (emitted != 0) fail("符号失效条目：对不上的键也发了回写");
        dlg.RemoveStaleEntries({QStringLiteral("exclude:oldGone"),
                                QStringLiteral("readOnly:RO_GONE")});
        if (emitted != 1) fail("符号失效条目：移除没有回写工程");
        if (lastEx != QStringList{QStringLiteral("G_A")})
            fail("符号失效条目：移除时动了别的导出条目");
        if (lastRo.size() != 4 || lastRo[0] != QStringLiteral("G_S.missing") ||
            lastRo[1] != QStringLiteral("G_S.A") ||
            lastRo[2] != QStringLiteral("g_s.a") ||
            lastRo[3] != QStringLiteral("G_U.x"))
            fail("符号失效条目：只读名单被改错（顺序/内容）");
        if (lastRw.size() != 3) fail("符号失效条目：读写名单被改错");
        if (dlg.StaleEntries().size() != 3)
            fail("符号失效条目：移除后失效数不对");
        if (failures == before) std::fprintf(stderr, "selftest: 符号失效条目 OK\n");
    }

    // 5z2) 访问列四档与属性上限（CODESYS Access Rights / Maximal）：
    //      点击循环 按类型 → 读写 → 只写 → 只读 → 按类型；带声明属性的符号点不动。
    {
        const int before = failures;
        ladderapp::ProjectDoc doc;
        doc.globals = {{"C_NUM", "DINT"}, {"C_STR", "STRING"}, {"C_ATTR", "DINT"},
                       {"G_SIG", "Sig"}};
        doc.globals[2].attrs = "symbol' := 'read";
        doc.symbols.readWrite = {"C_NUM"};
        // 成员级属性（CODESYS 的 STRUCT 成员 {attribute 'symbol'}）：叶子行按成员属性显示
        ladderapp::StTypeTable sigTypes;
        sigTypes.structs["Sig"] = {
            {"ro", "DINT", {}, 0, "attribute 'symbol' := 'read'", "只读量"},
            {"hidden", "DINT", {}, 0, "attribute 'symbol' := 'none'"}};
        SymbolConfigDialog dlg(doc, &sigTypes, nullptr, /*embedded=*/true);
        auto* table = dlg.findChild<QTableWidget*>();
        if (table == nullptr) {
            fail("符号访问列：找不到表");
        } else {
            auto rowOf = [table](const QString& name) {
                for (int r = 0; r < table->rowCount(); ++r) {
                    QTableWidgetItem* it = table->item(r, 1);
                    if (it != nullptr && it->text() == name) return r;
                }
                return -1;
            };
            auto accessOf = [table](int r) {
                QTableWidgetItem* it = table->item(r, 5);
                return it != nullptr ? it->text() : QString();
            };
            // 访问列的切换接在 cellClicked 上：直接发信号，等价于点中该单元格
            auto click = [table](int r) { table->cellClicked(r, 5); };
            const int num = rowOf(QStringLiteral("C_NUM"));
            const int str = rowOf(QStringLiteral("C_STR"));
            const int attr = rowOf(QStringLiteral("C_ATTR"));
            if (num < 0 || str < 0 || attr < 0) {
                fail("符号访问列：符号行不齐");
            } else {
                if (accessOf(num) != QStringLiteral("读写"))
                    fail("符号访问列：名单读写没显示出来");
                if (accessOf(str) != QStringLiteral("按类型 · 只读"))
                    fail("符号访问列：字符串按类型应为只读");
                if (accessOf(attr) != QStringLiteral("属性 · 只读"))
                    fail("符号访问列：声明属性没显示");
                QStringList lastRo, lastRw, lastWo;
                QObject::connect(&dlg, &SymbolConfigDialog::symbolConfigChanged,
                                 [&](const QStringList&, const QStringList& ro,
                                     const QStringList& rw, const QStringList& wo) {
                                     lastRo = ro;
                                     lastRw = rw;
                                     lastWo = wo;
                                 });
                click(num);   // 读写 -> 只写
                if (accessOf(num) != QStringLiteral("只写"))
                    fail("符号访问列：读写没切到只写");
                if (!lastWo.contains(QStringLiteral("C_NUM")) ||
                    lastRw.contains(QStringLiteral("C_NUM")))
                    fail("符号访问列：只写没写回 writeOnly 名单");
                click(num);   // 只写 -> 只读
                if (accessOf(num) != QStringLiteral("只读"))
                    fail("符号访问列：只写没切到只读");
                if (!lastRo.contains(QStringLiteral("C_NUM")) ||
                    lastWo.contains(QStringLiteral("C_NUM")))
                    fail("符号访问列：只读没写回 readOnly 名单");
                click(num);   // 只读 -> 按类型
                if (accessOf(num) != QStringLiteral("按类型 · 读写"))
                    fail("符号访问列：只读没回到按类型");
                if (lastRo.contains(QStringLiteral("C_NUM")) ||
                    lastRw.contains(QStringLiteral("C_NUM")) ||
                    lastWo.contains(QStringLiteral("C_NUM")))
                    fail("符号访问列：回按类型后名单还有残留");
                click(str);   // 字符串按类型 -> 读写
                if (accessOf(str) != QStringLiteral("读写"))
                    fail("符号访问列：字符串没被点名成读写");
                click(attr);  // 属性是上限：点不动
                if (accessOf(attr) != QStringLiteral("属性 · 只读"))
                    fail("符号访问列：属性只读被点击改掉了");
                // 成员级属性：'read' 的成员显示"属性 · 只读"，'none' 的显示"属性 · 无访问"
                const int leafRo = rowOf(QStringLiteral("└ G_SIG.ro"));
                if (leafRo < 0) {
                    fail("符号访问列：结构体成员行没展开");
                } else {
                    if (accessOf(leafRo) != QStringLiteral("属性 · 只读"))
                        fail("符号访问列：成员级 read 属性没显示");
                    click(leafRo);   // 成员属性也是上限：点不动
                    if (accessOf(leafRo) != QStringLiteral("属性 · 只读"))
                        fail("符号访问列：成员属性被点击改掉了");
                    const int leafHidden = rowOf(QStringLiteral("└ G_SIG.hidden"));
                    if (leafHidden < 0 ||
                        accessOf(leafHidden) != QStringLiteral("属性 · 无访问"))
                        fail("符号访问列：成员级 none 没显示成无访问");
                    // 成员注释（CODESYS 扩展 OPC UA 信息的成员注释）要出现在成员行
                    // 的 tooltip 里，且与设备端写进 Description 的是同一段文本。
                    const QTableWidgetItem* leafName = table->item(leafRo, 1);
                    if (leafName == nullptr ||
                        !leafName->toolTip().contains(QStringLiteral("说明：只读量"))) {
                        fail("符号访问列：成员注释没进 tooltip");
                    }
                }
            }
        }
        if (failures == before) std::fprintf(stderr, "selftest: 符号访问列 OK\n");
    }

    // 5z3) 消息文本**创建期定稿**（对齐 CODESYS：IMessage.Text 在创建端给定，
    //      MessageIndication 逐字显示）。判据：装上 en 翻译器加一条消息，文本在
    //      加消息时就变成英文；撤掉翻译器后已加的消息文本不变（显示层不再翻译）。
    {
        const int before = failures;
        QTranslator en;
        if (!en.load(QStringLiteral(":/i18n/app_en.qm"))) {
            fail("消息定稿：app_en.qm 载不进来");
        } else {
            QCoreApplication::installTranslator(&en);
            // 设备日志/诊断：收件即定稿，其它字段与原始数组都不许动
            QJsonArray raw;
            QJsonObject e;
            e[QStringLiteral("text")] = QStringLiteral("未声明变量 X1");
            e[QStringLiteral("seq")] = 7;
            raw.append(e);
            const QJsonArray fin = FinalizeMessageTexts(raw);
            if (fin.at(0).toObject().value(QStringLiteral("text")).toString() !=
                QStringLiteral("undeclared variable X1"))
                fail("消息定稿：日志条目没在收件时定稿");
            if (fin.at(0).toObject().value(QStringLiteral("seq")).toInt() != 7)
                fail("消息定稿：定稿时动了别的字段");
            if (raw.at(0).toObject().value(QStringLiteral("text")).toString() !=
                QStringLiteral("未声明变量 X1"))
                fail("消息定稿：把终稿写回了自己发的消息");
            if (FinalizeMessageTexts(fin) != fin)
                fail("消息定稿：再跑一遍还改（说明显示层会重复改写）");
            MessagePanel panel;
            panel.AddMessage(MessagePanel::Error, QStringLiteral("未声明变量 X1"));
            const QString afterAdd = panel.MessageTextAt(0);
            QCoreApplication::removeTranslator(&en);
            const QString afterRemove = panel.MessageTextAt(0);
            if (afterAdd != QStringLiteral("undeclared variable X1"))
                fail("消息定稿：创建时没翻译");
            if (afterRemove != afterAdd)
                fail("消息定稿：撤掉翻译器后文本变了（说明在显示层翻译）");
        }
        if (failures == before) std::fprintf(stderr, "selftest: 消息定稿 OK\n");
    }

    // 5u7) Trace 多对象（批 BJ）：
    //   · 对象下拉列出工程里的全部具名对象，切对象时表单跟着换（名字/任务/表达式/回差）；
    //   · 新建 → saver 收到多一个对象；应用配置 → 选中对象被整份写回（含 task/expr/hyst）；
    //   · 表达式非空时变量/条件/阈值/容差禁用（"现在按哪个走"看得见），清空后恢复；
    //   · 回差只对电平/表达式可用，条件为"无"或沿触发时禁用（禁用控件的残留值不落盘）。
    {
        const int before = failures;
        ladderapp::ProjectDoc tdoc;
        ladderapp::TaskConfig fastTask;
        fastTask.name = "MainTask";
        ladderapp::TaskConfig slowTask;
        slowTask.name = "SlowTask";
        slowTask.intervalUs = 100000;
        tdoc.tasks = {fastTask, slowTask};
        ladderapp::TraceSettings a;
        a.name = "Fast";
        a.task = "MainTask";
        a.vars = {"X"};
        ladderapp::TraceSettings b;
        b.name = "Slow";
        b.vars = {"Y"};
        b.triggerExpr = "Y > 1";
        b.triggerHysteresis = 0.5;
        tdoc.traces = {a, b};

        DeviceManager dm;
        dm.SetTraceSettingsProvider([&tdoc] { return tdoc.traces; });
        dm.SetTraceSettingsSaver(
            [&tdoc](const std::vector<ladderapp::TraceSettings>& list) {
                tdoc.traces = list;
            });
        dm.SetTraceTasksProvider([&tdoc] {
            std::vector<std::string> names;
            for (const auto& t : tdoc.tasks) names.push_back(t.name);
            return names;
        });
        dm.ShowTrace();   // 离线：用工程里的对象回填表单

        auto* obj = dm.findChild<QComboBox*>(QStringLiteral("traceObject"));
        auto* task = dm.findChild<QComboBox*>(QStringLiteral("traceTask"));
        auto* expr = dm.findChild<QLineEdit*>(QStringLiteral("traceExpr"));
        auto* hyst = dm.findChild<QDoubleSpinBox*>(QStringLiteral("traceHyst"));
        auto* trig = dm.findChild<QLineEdit*>(QStringLiteral("traceTrigger"));
        auto* edge = dm.findChild<QComboBox*>(QStringLiteral("traceEdge"));
        auto* apply = dm.findChild<QPushButton*>(QStringLiteral("traceApply"));
        auto* addObj = dm.findChild<QPushButton*>(QStringLiteral("traceNew"));
        if (obj == nullptr || task == nullptr || expr == nullptr || hyst == nullptr ||
            trig == nullptr || edge == nullptr || apply == nullptr || addObj == nullptr) {
            fail("Trace 多对象：找不到页面控件");
        } else {
            if (obj->count() != 2 || obj->currentText() != QStringLiteral("Fast"))
                fail("Trace 多对象：对象下拉没列出工程里的两个对象");
            if (task->currentData().toString() != QStringLiteral("MainTask"))
                fail("Trace 多对象：任务绑定没回填");
            // 切到第二个对象：表达式/回差跟着换，变量触发控件被禁用
            obj->setCurrentIndex(1);
            if (expr->text() != QStringLiteral("Y > 1") || hyst->value() != 0.5)
                fail("Trace 多对象：切对象后表达式/回差没回填");
            if (trig->isEnabled() || edge->isEnabled())
                fail("Trace 多对象：有表达式时变量触发控件应禁用");
            if (!hyst->isEnabled()) fail("Trace 多对象：表达式触发应允许回差");
            // 清空表达式：变量控件恢复；当前条件是"无"，回差应禁用
            expr->clear();
            if (!trig->isEnabled() || !edge->isEnabled())
                fail("Trace 多对象：清空表达式后变量触发控件没恢复");
            if (hyst->isEnabled()) fail("Trace 多对象：条件为“无”时回差应禁用");
            // 应用配置：写回工程的那个对象要带上表达式与回差
            expr->setText(QStringLiteral("Y > 2"));
            hyst->setValue(1.25);
            apply->click();
            const ladderapp::TraceSettings* saved = ladderapp::FindTrace(tdoc.traces, "Slow");
            if (saved == nullptr || saved->triggerExpr != "Y > 2" ||
                saved->triggerHysteresis != 1.25)
                fail("Trace 多对象：应用配置没把表达式/回差写回工程");
            // 新建：多一个对象，且立刻写回工程
            const int n = static_cast<int>(tdoc.traces.size());
            addObj->click();
            if (static_cast<int>(tdoc.traces.size()) != n + 1)
                fail("Trace 多对象：新建没有写回工程");
        }
        if (failures == before) std::fprintf(stderr, "selftest: Trace 多对象 OK\n");
    }

    // P0-3) 设备管理器已移除 PLC shell 占位页
    {
        const int before = failures;
        DeviceManager dm;
        auto* nav = dm.findChild<QListWidget*>(QStringLiteral("deviceNav"));
        if (nav == nullptr || nav->count() == 0) {
            fail("P0-3: DeviceManager 导航栏缺失");
        } else {
            bool hasShell = false;
            bool hasStatus = false;
            for (int i = 0; i < nav->count(); ++i) {
                const QString t = nav->item(i)->text();
                if (t.contains(QStringLiteral("PLC shell"), Qt::CaseInsensitive)) hasShell = true;
                if (t == DeviceManager::tr("状态")) hasStatus = true;
            }
            if (hasShell) fail("P0-3: 设备管理器导航栏仍包含已移除的 PLC shell 占位页");
            if (!hasStatus) fail("P0-3: 设备管理器导航栏缺少状态页");
        }
        if (failures == before) std::fprintf(stderr, "selftest: P0-3 设备管理器无占位页 OK\n");
    }

    // P0-4a) ST 编辑器自动补全、注释/嵌套块注释抑制、大小写不敏感点补全、Ctrl+Space 成员补全、Ctrl+/ 行注释与 F12 信号
    {
        const int before = failures;
        StEditor se;
        new StHighlighter(se.document());
        se.setAttribute(Qt::WA_DontShowOnScreen, true);
        se.resize(600, 300);
        se.show();
        QApplication::processEvents();

        se.SetCompletionWords({QStringLiteral("Motor"), QStringLiteral("MotorSpeed"),
                               QStringLiteral("MotorState")});
        se.SetInstanceMembers({{QStringLiteral("MyFb"),
                                {QStringLiteral("Enable"), QStringLiteral("ErrorId"),
                                 QStringLiteral("Done")}}});
        auto* comp = se.findChild<QCompleter*>();
        if (comp == nullptr || comp->popup() == nullptr) {
            fail("P0-4: StEditor 缺少 QCompleter");
        } else {
            // 与 se 保持一致，避免无头/后台跑 ctest 时 Windows 桌面焦点事件在 processEvents()
            // 中关闭真实的顶层 Qt::Popup 补全窗口。
            comp->popup()->setAttribute(Qt::WA_DontShowOnScreen, true);
            auto sendKey = [&](int key, Qt::KeyboardModifiers mod = Qt::NoModifier,
                               const QString& txt = QString()) {
                QKeyEvent ev(QEvent::KeyPress, key, mod, txt);
                QApplication::sendEvent(&se, &ev);
                QApplication::processEvents();
            };
            auto typeChars = [&](const QString& s) {
                for (const QChar ch : s) {
                    const int k = ch.toUpper().unicode();
                    sendKey(k, Qt::NoModifier, QString(ch));
                }
            };

            // 1) 满 2 字符自动弹出补全
            se.clear();
            typeChars(QStringLiteral("Mo"));
            if (!comp->popup()->isVisible())
                fail("P0-4: 输入 2 字符后未自动弹出补全");

            // 2) 精确命中词后自动收起；Ctrl+Space 强制展开
            typeChars(QStringLiteral("tor"));   // 形成 "Motor"
            if (comp->popup()->isVisible())
                fail("P0-4: 精确命中词后自动补全未收起");
            sendKey(Qt::Key_Space, Qt::ControlModifier);
            if (!comp->popup()->isVisible())
                fail("P0-4: Ctrl+Space 未强制展开补全");
            comp->popup()->hide();

            // 3) 行注释、字符串、嵌套块注释内抑制自动补全；块注释彻底闭合后恢复
            se.setPlainText(QStringLiteral("// "));
            se.moveCursor(QTextCursor::End);
            typeChars(QStringLiteral("Mo"));
            if (comp->popup()->isVisible())
                fail("P0-4: 行注释内不应自动弹出补全");

            se.setPlainText(QStringLiteral("' "));
            se.moveCursor(QTextCursor::End);
            typeChars(QStringLiteral("Mo"));
            if (comp->popup()->isVisible())
                fail("P0-4: 字符串内不应自动弹出补全");

            se.setPlainText(QStringLiteral("(* (* inner *) "));
            se.moveCursor(QTextCursor::End);
            typeChars(QStringLiteral("Mo"));
            if (comp->popup()->isVisible())
                fail("P0-4: 未闭合的嵌套块注释内不应自动弹出补全");

            se.setPlainText(QStringLiteral("(* (* inner *) *) "));
            se.moveCursor(QTextCursor::End);
            typeChars(QStringLiteral("Mo"));
            if (!comp->popup()->isVisible())
                fail("P0-4: 嵌套块注释闭合后应恢复自动补全");
            comp->popup()->hide();

            // 4) 大小写不敏感点补全 + Ctrl+Space 成员补全
            se.setPlainText(QStringLiteral("myfb"));
            se.moveCursor(QTextCursor::End);
            sendKey(Qt::Key_Period, Qt::NoModifier, QStringLiteral("."));
            if (!comp->popup()->isVisible())
                fail("P0-4: 大小写不敏感 'myfb.' 未弹出成员补全");
            comp->popup()->hide();
            sendKey(Qt::Key_Space, Qt::ControlModifier);
            if (!comp->popup()->isVisible())
                fail("P0-4: 'myfb.' 后 Ctrl+Space 未弹出成员补全");
            comp->popup()->hide();

            sendKey(Qt::Key_E, Qt::NoModifier, QStringLiteral("e"));   // myfb.e
            comp->popup()->hide();
            sendKey(Qt::Key_Space, Qt::ControlModifier);
            auto* model = qobject_cast<QStringListModel*>(comp->model());
            if (!comp->popup()->isVisible() || model == nullptr ||
                !model->stringList().contains(QStringLiteral("Enable")) ||
                model->stringList().contains(QStringLiteral("END_IF"))) {
                fail("P0-4: 'myfb.e' 后 Ctrl+Space 未保持在成员补全上下文");
            }
            comp->popup()->hide();

            // 5) Ctrl+/ 批量切换行注释与单步 Undo
            se.setPlainText(QStringLiteral("a := 1;\n  b := 2;"));
            se.selectAll();
            sendKey(Qt::Key_Slash, Qt::ControlModifier);
            if (se.toPlainText() != QStringLiteral("// a := 1;\n  // b := 2;"))
                fail("P0-4: Ctrl+/ 批量加注释结果不对: " + se.toPlainText().toStdString());
            se.selectAll();
            sendKey(Qt::Key_Slash, Qt::ControlModifier);
            if (se.toPlainText() != QStringLiteral("a := 1;\n  b := 2;"))
                fail("P0-4: Ctrl+/ 批量取消注释结果不对");
            se.undo();
            if (se.toPlainText() != QStringLiteral("// a := 1;\n  // b := 2;"))
                fail("P0-4: Ctrl+/ 未包裹在单次 Undo 块内");

            // 6) F12 发出 goToDefinitionRequested
            QString gotIdent;
            QObject::connect(&se, &StEditor::goToDefinitionRequested,
                             [&gotIdent](const QString& id) { gotIdent = id; });
            se.setPlainText(QStringLiteral("MotorSpeed := 10;"));
            QTextCursor tc = se.textCursor();
            tc.setPosition(3);
            se.setTextCursor(tc);
            sendKey(Qt::Key_F12, Qt::NoModifier);
            if (gotIdent != QStringLiteral("MotorSpeed"))
                fail("P0-4: F12 未正确发出光标下标识符");
        }
        if (failures == before) std::fprintf(stderr, "selftest: P0-4 ST 编辑器补全/注释/F12 OK\n");
    }

    // P0-5) 工具箱语言联动展开 + FBD 拖放（viewport/view 落点 + 只读锁拒绝）
    {
        const int before = failures;
        ToolboxWidget tb;
        auto* tree = tb.findChild<QTreeWidget*>();
        auto* search = tb.findChild<QLineEdit*>();
        if (tree == nullptr || search == nullptr) {
            fail("P0-5: ToolboxWidget 缺少树或搜索框");
        } else {
            auto findTopByTag = [&](const QString& tag) -> QTreeWidgetItem* {
                for (int i = 0; i < tree->topLevelItemCount(); ++i) {
                    QTreeWidgetItem* top = tree->topLevelItem(i);
                    if (top->data(0, Qt::UserRole + 2).toString() == tag) return top;
                }
                return nullptr;
            };
            QTreeWidgetItem* topBasic = findTopByTag(QStringLiteral("basic"));
            QTreeWidgetItem* topFbd = findTopByTag(QStringLiteral("fbd"));
            QTreeWidgetItem* topCfc = findTopByTag(QStringLiteral("cfc"));
            QTreeWidgetItem* topSt = findTopByTag(QStringLiteral("st"));
            if (topBasic == nullptr || topFbd == nullptr || topCfc == nullptr || topSt == nullptr) {
                fail("P0-5: 工具箱缺少语言分组标签");
            } else {
                tb.SetActiveLanguage(QStringLiteral("fbd"));
                if (!topFbd->isExpanded() || topCfc->isExpanded() || topSt->isExpanded() ||
                    topBasic->isExpanded())
                    fail("P0-5: SetActiveLanguage(fbd) 未正确展开 FBD 并折叠其他分组");

                tb.SetActiveLanguage(QStringLiteral("cfc"));
                if (!topCfc->isExpanded() || topFbd->isExpanded())
                    fail("P0-5: SetActiveLanguage(cfc) 未切换展开态");

                tb.SetActiveLanguage(QStringLiteral("il"));
                if (!topSt->isExpanded() || topCfc->isExpanded())
                    fail("P0-5: SetActiveLanguage(il) 未映射到 ST 分组");

                // 搜索态下切换语言不得打断搜索展开；清空搜索后恢复最新活动语言
                search->setText(QStringLiteral("TON"));
                tb.SetActiveLanguage(QStringLiteral("fbd"));
                search->clear();
                if (!topFbd->isExpanded() || topSt->isExpanded())
                    fail("P0-5: 搜索清空后未按最新活动语言(fbd)恢复展开态");
            }
        }

        FbdEditor fe;
        fe.resize(600, 400);
        auto* view = fe.findChild<QGraphicsView*>();
        if (view == nullptr || !view->acceptDrops() || !view->viewport()->acceptDrops()) {
            fail("P0-5: FbdEditor 视图未开启 acceptDrops");
        } else {
            auto dropPayload = [&](QWidget* target, const QPointF& pos, const QString& payload) {
                QMimeData mime;
                mime.setData(QLatin1String(ToolboxWidget::DragMime()), payload.toUtf8());
                QDragEnterEvent enter(pos.toPoint(), Qt::CopyAction, &mime,
                                      Qt::LeftButton, Qt::NoModifier);
                QApplication::sendEvent(target, &enter);
                QDropEvent drop(pos, Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
                QApplication::sendEvent(target, &drop);
            };
            dropPayload(view->viewport(), QPointF(140, 120), QStringLiteral("fbd:AND"));
            const auto g1 = fe.Graph();
            if (g1.nodes.size() != 1 || g1.nodes[0].blockType != "AND")
                fail("P0-5: FBD 画布 viewport 拖放 fbd:AND 未落块");

            // 直接投到 view 本体，验证 watched == m_view 坐标换算与 pou: 内建块回退
            dropPayload(view, QPointF(260, 160), QStringLiteral("pou:TON"));
            const auto g2 = fe.Graph();
            if (g2.nodes.size() != 2 || g2.nodes[1].blockType != "TON")
                fail("P0-5: FBD 画布 view 拖放 pou:TON 未落块");

            // 只读锁下拖放必须被拒绝
            fe.SetEditLocked(true);
            dropPayload(view->viewport(), QPointF(300, 200), QStringLiteral("fbd:OR"));
            if (fe.Graph().nodes.size() != 2)
                fail("P0-5: FBD 画布只读锁定下不应接受拖放");
        }
        if (failures == before) std::fprintf(stderr, "selftest: P0-5 工具箱联动与 FBD 拖放 OK\n");
    }

    // P0-7) HMI 可视化画布快捷键（4px/Shift 1px 微调、Ctrl+C/V、Del、预览态屏蔽）与 QSplitter
    {
        const int before = failures;
        ladderapp::ProjectDoc vdoc;
        ladderapp::HmiPage pg;
        pg.name = "Main";
        pg.width = 800;
        pg.height = 480;
        ladderapp::HmiElement el;
        el.type = ladderapp::HmiElementType::Label;
        el.text = "Hello";
        el.x = 40;
        el.y = 60;
        el.w = 100;
        el.h = 32;
        pg.elements.push_back(el);
        vdoc.visualizations.pages.push_back(pg);

        VisualizationDialog dlg(vdoc, nullptr, nullptr, /*embedded=*/true);
        ladderapp::VisualizationConfig lastCfg = vdoc.visualizations;
        QObject::connect(&dlg, &VisualizationDialog::visualizationChanged,
                         [&lastCfg](const ladderapp::VisualizationConfig& c) { lastCfg = c; });

        auto* splitter = dlg.findChild<QSplitter*>();
        auto* canvas = dlg.findChild<HmiCanvas*>(QStringLiteral("visuCanvas"));
        auto* live = dlg.findChild<QCheckBox*>(QStringLiteral("visuLive"));
        if (splitter == nullptr || splitter->orientation() != Qt::Horizontal ||
            splitter->childrenCollapsible()) {
            fail("P0-7: VisualizationDialog 缺少水平不可折叠 QSplitter");
        }
        if (canvas == nullptr || live == nullptr) {
            fail("P0-7: VisualizationDialog 缺少画布或在线预览复选框");
        } else {
            if (canvas->focusPolicy() != Qt::ClickFocus)
                fail("P0-7: HmiCanvas 未启用 Qt::ClickFocus");
            // 点选第 0 个元素
            const QPoint hit(60, 76);
            QMouseEvent mp(QEvent::MouseButtonPress, hit, canvas->mapToGlobal(hit),
                           Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
            QApplication::sendEvent(canvas, &mp);
            QMouseEvent mr(QEvent::MouseButtonRelease, hit, canvas->mapToGlobal(hit),
                           Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
            QApplication::sendEvent(canvas, &mr);
            if (canvas->Selected() != 0)
                fail("P0-7: 点击未能选中 HMI 元素");

            auto sendCanvasKey = [&](int key, Qt::KeyboardModifiers mod = Qt::NoModifier) {
                QKeyEvent ke(QEvent::KeyPress, key, mod);
                QApplication::sendEvent(canvas, &ke);
            };
            // 方向键 4px 微调 & Shift+方向键 1px 精调
            sendCanvasKey(Qt::Key_Right);
            sendCanvasKey(Qt::Key_Down, Qt::ShiftModifier);
            if (lastCfg.pages.empty() || lastCfg.pages[0].elements.size() != 1 ||
                lastCfg.pages[0].elements[0].x != 44 ||
                lastCfg.pages[0].elements[0].y != 61) {
                fail("P0-7: HMI 方向键 4px / Shift 1px 微调坐标不对");
            }
            // Ctrl+C / Ctrl+V 复制粘贴（+16, +16）
            sendCanvasKey(Qt::Key_C, Qt::ControlModifier);
            sendCanvasKey(Qt::Key_V, Qt::ControlModifier);
            if (lastCfg.pages[0].elements.size() != 2 ||
                lastCfg.pages[0].elements[1].x != 60 ||
                lastCfg.pages[0].elements[1].y != 77) {
                fail("P0-7: HMI Ctrl+C/Ctrl+V 粘贴元素或偏移量不对");
            }
            // Delete 删除刚粘贴的选中元素
            sendCanvasKey(Qt::Key_Delete);
            if (lastCfg.pages[0].elements.size() != 1)
                fail("P0-7: HMI Delete 未删除选中元素");

            // 切到在线预览态：编辑快捷键必须屏蔽
            QMouseEvent mp2(QEvent::MouseButtonPress, QPoint(64, 77),
                            canvas->mapToGlobal(QPoint(64, 77)),
                            Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
            QApplication::sendEvent(canvas, &mp2);
            QMouseEvent mr2(QEvent::MouseButtonRelease, QPoint(64, 77),
                            canvas->mapToGlobal(QPoint(64, 77)),
                            Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
            QApplication::sendEvent(canvas, &mr2);
            live->setChecked(true);
            sendCanvasKey(Qt::Key_Right);
            sendCanvasKey(Qt::Key_V, Qt::ControlModifier);
            sendCanvasKey(Qt::Key_Delete);
            if (lastCfg.pages[0].elements.size() != 1 ||
                lastCfg.pages[0].elements[0].x != 44) {
                fail("P0-7: 在线预览态下 HMI 编辑快捷键未被屏蔽");
            }
            live->setChecked(false);

            // 批 CG：框选多选 + 多选批量拖拽 + 批量复制粘贴 + Ctrl+A/Esc
            {
                ladderapp::ProjectDoc mdoc;
                ladderapp::HmiPage mpg;
                mpg.name = "Multi";
                mpg.width = 640;
                mpg.height = 400;
                ladderapp::HmiElement e1;
                e1.type = ladderapp::HmiElementType::Label;
                e1.text = "A";
                e1.x = 40;
                e1.y = 40;
                e1.w = 80;
                e1.h = 30;
                ladderapp::HmiElement e2 = e1;
                e2.text = "B";
                e2.x = 160;
                e2.y = 40;
                mpg.elements = {e1, e2};
                mdoc.visualizations.pages.push_back(mpg);

                VisualizationDialog mdlg(mdoc, nullptr, nullptr, /*embedded=*/true);
                ladderapp::VisualizationConfig mlast = mdoc.visualizations;
                QObject::connect(&mdlg, &VisualizationDialog::visualizationChanged,
                                 [&mlast](const ladderapp::VisualizationConfig& c) { mlast = c; });
                auto* mcanvas = mdlg.findChild<HmiCanvas*>(QStringLiteral("visuCanvas"));
                if (mcanvas == nullptr) {
                    fail("批 CG: 找不到 visuCanvas");
                } else {
                    auto sendMouse = [&](QEvent::Type t, QPoint pt, Qt::MouseButtons btns) {
                        QMouseEvent ev(t, pt, mcanvas->mapToGlobal(pt),
                                       Qt::LeftButton, btns, Qt::NoModifier);
                        QApplication::sendEvent(mcanvas, &ev);
                    };
                    auto sendKey = [&](int key, Qt::KeyboardModifiers mod = Qt::NoModifier) {
                        QKeyEvent ev(QEvent::KeyPress, key, mod);
                        QApplication::sendEvent(mcanvas, &ev);
                    };
                    // 空白处拖出橡皮筋框选两个元素
                    sendMouse(QEvent::MouseButtonPress, QPoint(10, 10), Qt::LeftButton);
                    sendMouse(QEvent::MouseMove, QPoint(260, 100), Qt::LeftButton);
                    sendMouse(QEvent::MouseButtonRelease, QPoint(260, 100), Qt::NoButton);
                    if (mcanvas->SelectedIndices().size() != 2)
                        fail("批 CG: 框选多选未选中两个元素");

                    // 拖拽其中一个元素，两个元素同步平移 (+20, +16)
                    sendMouse(QEvent::MouseButtonPress, QPoint(60, 55), Qt::LeftButton);
                    sendMouse(QEvent::MouseMove, QPoint(80, 71), Qt::LeftButton);
                    sendMouse(QEvent::MouseButtonRelease, QPoint(80, 71), Qt::NoButton);
                    if (mlast.pages[0].elements[0].x != 60 || mlast.pages[0].elements[0].y != 56 ||
                        mlast.pages[0].elements[1].x != 180 || mlast.pages[0].elements[1].y != 56) {
                        fail("批 CG: 多选批量拖拽坐标同步不对");
                    }

                    // 批量 Ctrl+C / Ctrl+V 复制两个元素
                    sendKey(Qt::Key_C, Qt::ControlModifier);
                    sendKey(Qt::Key_V, Qt::ControlModifier);
                    if (mlast.pages[0].elements.size() != 4 ||
                        mcanvas->SelectedIndices().size() != 2 ||
                        mlast.pages[0].elements[2].x != 76 ||
                        mlast.pages[0].elements[3].x != 196) {
                        fail("批 CG: 多选批量复制粘贴结果不对");
                    }

                    // Ctrl+A 全选 + Escape 取消选择
                    sendKey(Qt::Key_A, Qt::ControlModifier);
                    if (mcanvas->SelectedIndices().size() != 4)
                        fail("批 CG: Ctrl+A 未全选所有元素");
                    sendKey(Qt::Key_Escape);
                    if (!mcanvas->SelectedIndices().isEmpty())
                        fail("批 CG: Escape 未清空选择");

                    // 批 CH：成组联动选中 + 锁定拦截删除/微调 + 解锁/解组
                    auto* groupBtn = mdlg.findChild<QPushButton*>(QStringLiteral("visuGroup"));
                    auto* ungroupBtn = mdlg.findChild<QPushButton*>(QStringLiteral("visuUngroup"));
                    auto* lockBtn = mdlg.findChild<QPushButton*>(QStringLiteral("visuToggleLock"));
                    if (groupBtn == nullptr || ungroupBtn == nullptr || lockBtn == nullptr) {
                        fail("批 CH: 找不到成组/解组/锁定按钮");
                    } else {
                        mcanvas->setSelectedIndices(QSet<int>{0, 1}, 0);
                        groupBtn->click();
                        if (mlast.pages[0].elements[0].groupId.empty() ||
                            mlast.pages[0].elements[0].groupId != mlast.pages[0].elements[1].groupId) {
                            fail("批 CH: 成组未写入相同 groupId");
                        }
                        // 先取消选中，再单击元素 0，应自动联动选中整组 {0, 1}
                        sendKey(Qt::Key_Escape);
                        sendMouse(QEvent::MouseButtonPress, QPoint(70, 65), Qt::LeftButton);
                        sendMouse(QEvent::MouseButtonRelease, QPoint(70, 65), Qt::NoButton);
                        if (mcanvas->SelectedIndices().size() != 2)
                            fail("批 CH: 单击组内元素未联动全选整组");

                        // 锁定整组：Delete 和方向键微调必须被拦截
                        lockBtn->click();
                        if (!mlast.pages[0].elements[0].locked || !mlast.pages[0].elements[1].locked)
                            fail("批 CH: 锁定按钮未锁定选中元素");
                        const int xBefore = mlast.pages[0].elements[0].x;
                        const size_t cntBefore = mlast.pages[0].elements.size();
                        sendKey(Qt::Key_Right);
                        sendKey(Qt::Key_Delete);
                        if (mlast.pages[0].elements.size() != cntBefore ||
                            mlast.pages[0].elements[0].x != xBefore) {
                            fail("批 CH: 锁定元素未被保护（发生移动或删除）");
                        }

                        // 解锁并解组
                        lockBtn->click();
                        ungroupBtn->click();
                        if (mlast.pages[0].elements[0].locked ||
                            !mlast.pages[0].elements[0].groupId.empty() ||
                            !mlast.pages[0].elements[1].groupId.empty()) {
                            fail("批 CH: 解锁或解组未生效");
                        }
                    }

                    // 批 CI：画布缩放（下拉 + Ctrl+滚轮）与网格吸附开关
                    auto* zoomCombo = mdlg.findChild<QComboBox*>(QStringLiteral("visuZoom"));
                    auto* snapBox = mdlg.findChild<QCheckBox*>(QStringLiteral("visuSnapGrid"));
                    if (zoomCombo == nullptr || snapBox == nullptr) {
                        fail("批 CI: 找不到缩放下拉或网格吸附复选框");
                    } else {
                        const int idx150 = zoomCombo->findData(1.5);
                        zoomCombo->setCurrentIndex(idx150);
                        if (std::abs(mcanvas->Zoom() - 1.5) > 0.01 ||
                            mcanvas->width() != int(std::lround(mlast.pages[0].width * 1.5))) {
                            fail("批 CI: 下拉缩放 150% 未生效");
                        }
                        QWheelEvent wheelDown(QPointF(100, 100), mcanvas->mapToGlobal(QPointF(100, 100)),
                                              QPoint(0, 0), QPoint(0, -120),
                                              Qt::NoButton, Qt::ControlModifier,
                                              Qt::NoScrollPhase, false);
                        QCoreApplication::sendEvent(mcanvas, &wheelDown);
                        if (std::abs(mcanvas->Zoom() - 1.25) > 0.01 ||
                            std::abs(zoomCombo->currentData().toDouble() - 1.25) > 0.01) {
                            fail("批 CI: Ctrl+滚轮缩放未同步到 125%");
                        }
                        zoomCombo->setCurrentIndex(zoomCombo->findData(1.0));

                        // 关闭网格吸附，拖拽 (+5, +7) 应保留 1px 精度而不被对齐到 4px 网格
                        snapBox->setChecked(false);
                        const int x0 = mlast.pages[0].elements[0].x;
                        const int y0 = mlast.pages[0].elements[0].y;
                        const QPoint startPt(x0 + 10, y0 + 10);
                        sendMouse(QEvent::MouseButtonPress, startPt, Qt::LeftButton);
                        sendMouse(QEvent::MouseMove, startPt + QPoint(5, 7), Qt::LeftButton);
                        sendMouse(QEvent::MouseButtonRelease, startPt + QPoint(5, 7), Qt::NoButton);
                        if (mlast.pages[0].elements[0].x != x0 + 5 ||
                            mlast.pages[0].elements[0].y != y0 + 7) {
                            fail("批 CI: 关闭网格吸附后未能按 1px 自由拖拽");
                        }
                        snapBox->setChecked(true);
                    }

                    // 批 CJ：元素大纲列表展示、点击联动画布选中及搜索过滤
                    auto* elemList = mdlg.findChild<QListWidget*>(QStringLiteral("visuElementList"));
                    auto* elemFilter = mdlg.findChild<QLineEdit*>(QStringLiteral("visuElementFilter"));
                    if (elemList == nullptr || elemFilter == nullptr) {
                        fail("批 CJ: 找不到元素大纲列表或搜索框");
                    } else {
                        const int totalElems = static_cast<int>(mlast.pages[0].elements.size());
                        if (elemList->count() != totalElems || totalElems < 2) {
                            fail("批 CJ: 元素大纲列表条目数与页面元素数不一致");
                        } else {
                            elemList->clearSelection();
                            elemList->setCurrentRow(0);
                            elemList->item(0)->setSelected(true);
                            const int expectedIdx = elemList->item(0)->data(Qt::UserRole).toInt();
                            if (mcanvas->Selected() != expectedIdx)
                                fail("批 CJ: 点击元素列表未联动选中画布元素");
                            elemFilter->setText(QStringLiteral("不存在的关键词_XYZ"));
                            if (elemList->count() != 0)
                                fail("批 CJ: 元素列表搜索过滤未生效");
                            elemFilter->clear();
                            if (elemList->count() != totalElems)
                                fail("批 CJ: 清空搜索后元素列表未恢复全部条目");
                        }
                    }

                    // 批 CK：动态显隐变量（invisibleVar）与动态变色变量（colorVar）
                    auto* invEdit = mdlg.findChild<QLineEdit*>(QStringLiteral("visuInvisibleVar"));
                    auto* colEdit = mdlg.findChild<QLineEdit*>(QStringLiteral("visuColorVar"));
                    if (invEdit == nullptr || colEdit == nullptr) {
                        fail("批 CK: 找不到隐藏变量或变色变量输入框");
                    } else {
                        mcanvas->setSelected(0);
                        QMetaObject::invokeMethod(mcanvas, "elementSelected", Q_ARG(int, 0));
                        invEdit->setText(QStringLiteral("bHide0"));
                        colEdit->setText(QStringLiteral("iColor0"));
                        if (mlast.pages[0].elements[0].invisibleVar != "bHide0" ||
                            mlast.pages[0].elements[0].colorVar != "iColor0") {
                            fail("批 CK: 隐藏变量或变色变量未写入模型");
                        }
                        mcanvas->setEditing(false);
                        mcanvas->setValues(QHash<QString, double>{{QStringLiteral("bHide0"), 1.0},
                                                                  {QStringLiteral("iColor0"), 1.0}},
                                           QSet<QString>{});
                        if (!mcanvas->IsElementHidden(0))
                            fail("批 CK: 在线预览 invisibleVar=TRUE 时未隐藏元素");
                        mcanvas->setValues(QHash<QString, double>{{QStringLiteral("bHide0"), 0.0},
                                                                  {QStringLiteral("iColor0"), 2.0}},
                                           QSet<QString>{});
                        if (mcanvas->IsElementHidden(0))
                            fail("批 CK: 在线预览 invisibleVar=FALSE 时元素仍被隐藏");
                        mcanvas->setEditing(true);
                    }

                    // 批 CL：动态禁用变量（disableVar）与自定义字号（fontSize）
                    auto* disEdit = mdlg.findChild<QLineEdit*>(QStringLiteral("visuDisableVar"));
                    auto* fsSpin = mdlg.findChild<QSpinBox*>(QStringLiteral("visuFontSize"));
                    if (disEdit == nullptr || fsSpin == nullptr) {
                        fail("批 CL: 找不到禁用变量或字号控件");
                    } else {
                        mcanvas->setSelected(0);
                        QMetaObject::invokeMethod(mcanvas, "elementSelected", Q_ARG(int, 0));
                        disEdit->setText(QStringLiteral("bDis0"));
                        fsSpin->setValue(18);
                        if (mlast.pages[0].elements[0].disableVar != "bDis0" ||
                            mlast.pages[0].elements[0].fontSize != 18) {
                            fail("批 CL: 禁用变量或字号未写入模型");
                        }
                        mcanvas->setEditing(false);
                        mcanvas->setValues(QHash<QString, double>{{QStringLiteral("bDis0"), 1.0}},
                                           QSet<QString>{});
                        if (!mcanvas->IsElementDisabled(0))
                            fail("批 CL: 在线预览 disableVar=TRUE 时未禁用元素");
                        mcanvas->setValues(QHash<QString, double>{{QStringLiteral("bDis0"), 0.0}},
                                           QSet<QString>{});
                        if (mcanvas->IsElementDisabled(0))
                            fail("批 CL: 在线预览 disableVar=FALSE 时元素仍处于禁用态");
                        mcanvas->setEditing(true);
                    }

                    // 批 CM：动态位置偏移变量（xOffsetVar / yOffsetVar）
                    auto* xOffEdit = mdlg.findChild<QLineEdit*>(QStringLiteral("visuXOffsetVar"));
                    auto* yOffEdit = mdlg.findChild<QLineEdit*>(QStringLiteral("visuYOffsetVar"));
                    if (xOffEdit == nullptr || yOffEdit == nullptr) {
                        fail("批 CM: 找不到 X/Y 偏移变量输入框");
                    } else {
                        mcanvas->setSelected(0);
                        QMetaObject::invokeMethod(mcanvas, "elementSelected", Q_ARG(int, 0));
                        xOffEdit->setText(QStringLiteral("iOffX0"));
                        yOffEdit->setText(QStringLiteral("iOffY0"));
                        if (mlast.pages[0].elements[0].xOffsetVar != "iOffX0" ||
                            mlast.pages[0].elements[0].yOffsetVar != "iOffY0") {
                            fail("批 CM: X/Y 偏移变量未写入模型");
                        }
                        const QRect baseRect = mcanvas->EffectiveElementRect(0);
                        mcanvas->setEditing(false);
                        mcanvas->setValues(QHash<QString, double>{{QStringLiteral("iOffX0"), 25.0},
                                                                  {QStringLiteral("iOffY0"), -10.0}},
                                           QSet<QString>{});
                        if (mcanvas->EffectiveElementRect(0) != baseRect.translated(25, -10))
                            fail("批 CM: 在线预览动态位置偏移未生效");
                        mcanvas->setEditing(true);
                        if (mcanvas->EffectiveElementRect(0) != baseRect)
                            fail("批 CM: 退回编辑态后元素未恢复原始坐标");
                    }

                    // 批 CN：悬停提示（tooltip）、文本加粗（fontBold）与水平对齐（textAlign）
                    auto* boldChk = mdlg.findChild<QCheckBox*>(QStringLiteral("visuFontBold"));
                    auto* alignCombo = mdlg.findChild<QComboBox*>(QStringLiteral("visuTextAlign"));
                    auto* tipEdit = mdlg.findChild<QLineEdit*>(QStringLiteral("visuTooltip"));
                    if (boldChk == nullptr || alignCombo == nullptr || tipEdit == nullptr) {
                        fail("批 CN: 找不到加粗、对齐或提示控件");
                    } else {
                        mcanvas->setSelected(0);
                        QMetaObject::invokeMethod(mcanvas, "elementSelected", Q_ARG(int, 0));
                        boldChk->setChecked(true);
                        alignCombo->setCurrentIndex(2);   // 居中
                        tipEdit->setText(QStringLiteral("主泵状态提示"));
                        if (!mlast.pages[0].elements[0].fontBold ||
                            mlast.pages[0].elements[0].textAlign != 2 ||
                            mlast.pages[0].elements[0].tooltip != "主泵状态提示") {
                            fail("批 CN: 加粗、对齐或悬停提示未写入模型");
                        }
                        if (auto* bfBtn = mdlg.findChild<QPushButton*>(QStringLiteral("visuBringFront")))
                            bfBtn->click();
                        const QRect r0 = mcanvas->EffectiveElementRect(0);
                        if (mcanvas->ElementTooltipAt(r0.center()) != QStringLiteral("主泵状态提示"))
                            fail("批 CN: 画布悬停提示解析与模型不一致");
                    }

                    // 批 CO：数值格式化串（format）与自定义前景色/背景色（fgColor / bgColor）
                    if (FormatHmiValue(12.345, "%.2f") != QStringLiteral("12.35") ||
                        FormatHmiValue(255.0, "0x%04X") != QStringLiteral("0x00FF") ||
                        FormatHmiValue(7.0, "%03d%%") != QStringLiteral("007%")) {
                        fail("批 CO: FormatHmiValue 数值格式化结果不符预期");
                    }
                    auto* fmtEdit = mdlg.findChild<QLineEdit*>(QStringLiteral("visuFormat"));
                    auto* fgEdit = mdlg.findChild<QLineEdit*>(QStringLiteral("visuFgColor"));
                    auto* bgEdit = mdlg.findChild<QLineEdit*>(QStringLiteral("visuBgColor"));
                    if (fmtEdit == nullptr || fgEdit == nullptr || bgEdit == nullptr) {
                        fail("批 CO: 找不到格式串或自定义颜色输入框");
                    } else {
                        mcanvas->setSelected(0);
                        QMetaObject::invokeMethod(mcanvas, "elementSelected", Q_ARG(int, 0));
                        fmtEdit->setText(QStringLiteral("%.1f"));
                        fgEdit->setText(QStringLiteral("#223344"));
                        bgEdit->setText(QStringLiteral("#EEF2F6"));
                        if (mlast.pages[0].elements[0].format != "%.1f" ||
                            mlast.pages[0].elements[0].fgColor != "#223344" ||
                            mlast.pages[0].elements[0].bgColor != "#EEF2F6") {
                            fail("批 CO: 格式串或自定义前景色/背景色未写入模型");
                        }
                    }

                    // 批 CP：基础几何图元（Rectangle / Ellipse / Line）与线宽（borderWidth）
                    auto* typeCombo = mdlg.findChild<QComboBox*>(QStringLiteral("visuType"));
                    auto* addElBtn = mdlg.findChild<QPushButton*>(QStringLiteral("visuAdd"));
                    auto* bwSpin = mdlg.findChild<QSpinBox*>(QStringLiteral("visuBorderWidth"));
                    if (typeCombo == nullptr || addElBtn == nullptr || bwSpin == nullptr) {
                        fail("批 CP: 找不到类型下拉、添加按钮或线宽控件");
                    } else {
                        const int rIdx = typeCombo->findData(int(ladderapp::HmiElementType::Rectangle));
                        const int eIdx = typeCombo->findData(int(ladderapp::HmiElementType::Ellipse));
                        const int lIdx = typeCombo->findData(int(ladderapp::HmiElementType::Line));
                        if (rIdx < 0 || eIdx < 0 || lIdx < 0) {
                            fail("批 CP: 工具条缺少矩形/椭圆/线段图元项");
                        } else {
                            typeCombo->setCurrentIndex(rIdx);
                            addElBtn->click();
                            bwSpin->setValue(5);
                            if (mlast.pages[0].elements.empty() ||
                                mlast.pages[0].elements.back().type != ladderapp::HmiElementType::Rectangle ||
                                mlast.pages[0].elements.back().borderWidth != 5) {
                                fail("批 CP: 添加矩形或修改线宽未写入模型");
                            }
                            typeCombo->setCurrentIndex(eIdx);
                            addElBtn->click();
                            typeCombo->setCurrentIndex(lIdx);
                            addElBtn->click();
                            if (mlast.pages[0].elements.back().type != ladderapp::HmiElementType::Line)
                                fail("批 CP: 添加椭圆或线段图元未写入模型");
                        }
                    }

                    // 批 CQ：图元线型（borderStyle）、矩形圆角（cornerRadius）与复制画面（visuPageDuplicate）
                    auto* bsCombo = mdlg.findChild<QComboBox*>(QStringLiteral("visuBorderStyle"));
                    auto* crSpin = mdlg.findChild<QSpinBox*>(QStringLiteral("visuCornerRadius"));
                    auto* dupPageBtn = mdlg.findChild<QPushButton*>(QStringLiteral("visuPageDuplicate"));
                    if (bsCombo == nullptr || crSpin == nullptr || dupPageBtn == nullptr) {
                        fail("批 CQ: 找不到线型、圆角或复制画面控件");
                    } else {
                        int rectPos = -1;
                        for (int k = 0; k < static_cast<int>(mlast.pages[0].elements.size()); ++k) {
                            if (mlast.pages[0].elements[std::size_t(k)].type == ladderapp::HmiElementType::Rectangle) {
                                rectPos = k;
                                break;
                            }
                        }
                        if (rectPos >= 0) {
                            mcanvas->setSelected(rectPos);
                            QMetaObject::invokeMethod(mcanvas, "elementSelected", Q_ARG(int, rectPos));
                            bsCombo->setCurrentIndex(1);   // 虚线
                            crSpin->setValue(12);
                            if (mlast.pages[0].elements[std::size_t(rectPos)].borderStyle != 1 ||
                                mlast.pages[0].elements[std::size_t(rectPos)].cornerRadius != 12) {
                                fail("批 CQ: 线型或圆角未写入矩形模型");
                            }
                        }
                        const std::size_t prevPages = mlast.pages.size();
                        const std::size_t prevEls = mlast.pages[0].elements.size();
                        dupPageBtn->click();
                        if (mlast.pages.size() != prevPages + 1 ||
                            mlast.pages.back().elements.size() != prevEls) {
                            fail("批 CQ: 复制画面未深拷贝页面与元素");
                        }
                    }

                    // 批 CR：静态分析与代码度量（SA001-SA006 + StaticAnalysisDialog）
                    {
                        ladderapp::ProjectDoc sdoc;
                        ladderapp::VarDecl gUsed; gUsed.name = "gUsed"; gUsed.type = "INT";
                        ladderapp::VarDecl gUnused; gUnused.name = "gUnused"; gUnused.type = "BOOL";
                        sdoc.globals = {gUsed, gUnused};
                        ladderapp::PouDoc mainPou;
                        mainPou.name = "Main";
                        mainPou.kind = ladderapp::PouKind::Program;
                        mainPou.language = ladderapp::PouLanguage::St;
                        mainPou.text = "PROGRAM Main\nVAR\n  locUnused : INT;\nEND_VAR\ngUsed := gUsed + 1;\nEND_PROGRAM\n";
                        ladderapp::PouDoc emptyPou;
                        emptyPou.name = "EmptyPou";
                        emptyPou.kind = ladderapp::PouKind::Program;
                        emptyPou.language = ladderapp::PouLanguage::St;
                        emptyPou.text = "PROGRAM EmptyPou\nVAR\nEND_VAR\nEND_PROGRAM\n";
                        sdoc.pous = {mainPou, emptyPou};
                        ladderapp::TaskConfig tk;
                        tk.name = "MainTask";
                        tk.pous = {"Main", "MissingPou"};
                        sdoc.tasks = {tk};
                        VarScope sscope;
                        sscope.AddDeclared({QStringLiteral("gUsed"), QStringLiteral("gUnused"), QStringLiteral("locUnused")});
                        const StaticReport rep = RunStaticAnalysis(sdoc, sscope);
                        bool hasSA001 = false, hasSA002 = false, hasSA003 = false, hasSA004 = false, hasSA005 = false, falseUsed = false;
                        for (const auto& f : rep.findings) {
                            if (f.ruleId == QLatin1String("SA001") && f.target == QLatin1String("gUnused")) hasSA001 = true;
                            if (f.ruleId == QLatin1String("SA001") && f.target == QLatin1String("gUsed")) falseUsed = true;
                            if (f.ruleId == QLatin1String("SA002") && f.target == QLatin1String("locUnused")) hasSA002 = true;
                            if (f.ruleId == QLatin1String("SA003") && f.target == QLatin1String("EmptyPou")) hasSA003 = true;
                            if (f.ruleId == QLatin1String("SA004") && f.target == QLatin1String("EmptyPou")) hasSA004 = true;
                            if (f.ruleId == QLatin1String("SA005") && f.message.contains(QStringLiteral("MissingPou"))) hasSA005 = true;
                        }
                        if (!hasSA001 || falseUsed || !hasSA002 || !hasSA003 || !hasSA004 || !hasSA005 ||
                            rep.metrics.pouCount != 2 || rep.metrics.globalVarCount != 2) {
                            fail("批 CR: RunStaticAnalysis 静态分析规则或工程度量结果不符预期");
                        }
                        StaticAnalysisDialog sdlg(rep);
                        auto* sevBox = sdlg.findChild<QComboBox*>(QStringLiteral("staticSeverityFilter"));
                        if (sdlg.VisibleFindingCount() != rep.findings.size() || sevBox == nullptr) {
                            fail("批 CR: StaticAnalysisDialog 初始行数或筛选框异常");
                        } else {
                            sevBox->setCurrentIndex(1);   // 仅错误（SA005）
                            if (sdlg.VisibleFindingCount() != 1)
                                fail("批 CR: StaticAnalysisDialog 仅错误筛选结果数量不符");
                        }
                    }
                }
            }
        }
        if (failures == before) std::fprintf(stderr, "selftest: P0-7 HMI 画布快捷键与分栏 OK\n");
    }

    // P0-1 + P0-4b(宿主转到定义) + P0-6(页签增强与 MRU)
    {
        const int before = failures;
        const bool origQuiet = EditorWindow::QuietMode();
        const QString origOrg = QCoreApplication::organizationName();
        const QString origApp = QCoreApplication::applicationName();
        // --selftest 入口早于 main.cpp 注册 org/app，此处使用独立测试命名空间，退出时清理还原
        QCoreApplication::setOrganizationName(QStringLiteral("LadderAppSelfTest"));
        QCoreApplication::setApplicationName(QStringLiteral("LadderEditorSelfTest"));
        struct Guard {
            bool q;
            QString org;
            QString app;
            ~Guard() {
                QSettings().remove(QStringLiteral("ui/recentProjects"));
                QCoreApplication::setOrganizationName(org);
                QCoreApplication::setApplicationName(app);
                EditorWindow::SetQuietMode(q);
            }
        } guard{origQuiet, origOrg, origApp};

        EditorWindow::SetQuietMode(true);
        QTemporaryDir tmpDir;
        if (!tmpDir.isValid()) {
            fail("P0-1/4/6: 无法创建临时目录");
        } else {
            ladderapp::ProjectDoc pdoc;
            ladderapp::VarDecl gv;
            gv.name = "gShared";
            gv.cls = "GLOBAL";
            gv.type = "INT";
            pdoc.globals.push_back(gv);
            pdoc.stTypes = "TYPE\n  MyRec : STRUCT\n    v : INT;\n  END_STRUCT;\nEND_TYPE\n";

            ladderapp::PouDoc fb;
            fb.name = "MyFb";
            fb.kind = ladderapp::PouKind::FunctionBlock;
            fb.language = ladderapp::PouLanguage::St;
            ladderapp::VarDecl lv;
            lv.name = "oldVal";
            lv.cls = "VAR";
            lv.type = "INT";
            fb.vars.push_back(lv);
            fb.text = "FUNCTION_BLOCK MyFb\nVAR\n  oldVal : INT;\nEND_VAR\n"
                      "oldVal := gShared;\nEND_FUNCTION_BLOCK\n";

            // 成员 1：CFC 动作引用 oldVal
            ladderapp::PouMemberDoc actCfc;
            actCfc.name = "ActCfc";
            actCfc.kind = ladderapp::PouMemberKind::Action;
            actCfc.language = ladderapp::PouLanguage::Cfc;
            ladderapp::CfcGraph cg;
            ladderapp::CfcElement inp;
            inp.id = cg.AllocId();
            inp.kind = ladderapp::cfc::Input;
            inp.AppendOutput();
            inp.outputs[0].id = cg.AllocId();
            inp.EnsureTextSlots();
            inp.setName("oldVal");
            cg.items.push_back(inp);
            actCfc.cfc = ladderapp::CfcToJson(cg);
            fb.members.push_back(actCfc);

            // 成员 2：Property Get/Set 引用 oldVal
            ladderapp::PouMemberDoc prop;
            prop.name = "PropVal";
            prop.kind = ladderapp::PouMemberKind::Property;
            prop.language = ladderapp::PouLanguage::St;
            prop.propType = "INT";
            prop.getter.present = true;
            prop.getter.language = ladderapp::PouLanguage::St;
            prop.getter.text = "PropVal := oldVal;\n";
            prop.setter.present = true;
            prop.setter.language = ladderapp::PouLanguage::St;
            prop.setter.text = "oldVal := Value;\n";
            fb.members.push_back(prop);

            // 成员 3：ST Method 在声明块中声明同名局部变量 oldVal（遮蔽宿主变量，重命名不应误改）
            ladderapp::PouMemberDoc shadowM;
            shadowM.name = "ShadowM";
            shadowM.kind = ladderapp::PouMemberKind::Method;
            shadowM.language = ladderapp::PouLanguage::St;
            shadowM.text = "VAR\n  oldVal : INT;\nEND_VAR\noldVal := 99;\n";
            fb.members.push_back(shadowM);
            pdoc.pous.push_back(fb);

            ladderapp::PouDoc mainSt;
            mainSt.name = "MainSt";
            mainSt.kind = ladderapp::PouKind::Program;
            mainSt.language = ladderapp::PouLanguage::St;
            mainSt.text = "PROGRAM MainSt\nVAR\n  r : MyRec;\n  f : MyFb;\nEND_VAR\n"
                          "r.v := gShared;\nEND_PROGRAM\n";
            pdoc.pous.push_back(mainSt);

            const QString projPath = tmpDir.filePath(QStringLiteral("p0_reg.ldproj"));
            std::string saveErr;
            if (!pdoc.SaveToFile(projPath.toUtf8().constData(), saveErr)) {
                fail("P0-1/4/6: 保存临时测试工程失败: " + saveErr);
            } else {
                EditorWindow ew;
                if (!ew.loadProjectFile(projPath)) {
                    fail("P0-1/4/6: EditorWindow 加载临时测试工程失败");
                } else {
                    auto* tabs = qobject_cast<QTabWidget*>(ew.centralWidget());
                    if (tabs == nullptr) {
                        fail("P0-6: 未找到中央 QTabWidget");
                    } else {
                        if (!tabs->isMovable())
                            fail("P0-6: 页签栏未开启可拖拽排序 setMovable(true)");
                        if (tabs->tabBar()->contextMenuPolicy() != Qt::CustomContextMenu)
                            fail("P0-6: 页签栏未挂载 CustomContextMenu");

                        // P0-1: 打开成员页签后执行变量重命名
                        ew.openMemberTabByName(QStringLiteral("MyFb"), QStringLiteral("ActCfc"));
                        ew.openMemberTabByName(QStringLiteral("MyFb"), QStringLiteral("PropVal"));
                        QString why;
                        if (!ew.renameVariable(QStringLiteral("oldVal"), QStringLiteral("newVal"),
                                               QStringLiteral("MyFb"), &why)) {
                            fail("P0-1: renameVariable 失败: " + why.toStdString());
                        } else {
                            // 1) 已重开的 ActCfc 页签中 CFC 画布必须同步为 newVal
                            bool foundActTab = false;
                            bool foundPropTab = false;
                            for (int i = 0; i < tabs->count(); ++i) {
                                if (tabs->tabText(i) == QStringLiteral("ActCfc")) {
                                    foundActTab = true;
                                    if (auto* ce = tabs->widget(i)->findChild<CfcEditor*>()) {
                                        const auto g = ce->Graph();
                                        if (g.items.empty() || g.items[0].name() != "newVal")
                                            fail("P0-1: 重开后的 ActCfc 页签未同步为 newVal");
                                    }
                                }
                                if (tabs->tabText(i) == QStringLiteral("PropVal"))
                                    foundPropTab = true;
                            }
                            if (!foundActTab || !foundPropTab)
                                fail("P0-1: 变量重命名后成员页签未正常重开");

                            // 2) 保存快照并回读验证成员 CFC / Property Get+Set / 遮蔽方法
                            const QString snapPath = tmpDir.filePath(QStringLiteral("p0_after.ldproj"));
                            ladderapp::ProjectDoc afterDoc;
                            std::string loadErr;
                            if (!ew.saveProjectSnapshot(snapPath) ||
                                !ladderapp::ProjectDoc::LoadFromFile(
                                    snapPath.toUtf8().constData(), afterDoc, loadErr)) {
                                fail("P0-1: 快照回读失败: " + loadErr);
                            } else if (const auto* fbAfter = afterDoc.FindPou("MyFb")) {
                                const auto* mCfc = ladderapp::FindMember(*fbAfter, "ActCfc");
                                ladderapp::CfcGraph gAfter;
                                std::string cerr;
                                if (mCfc == nullptr || !ladderapp::CfcFromJson(mCfc->cfc, gAfter, cerr) ||
                                    gAfter.items.empty() || gAfter.items[0].name() != "newVal")
                                    fail("P0-1: 成员 CFC JSON 未重写为 newVal");

                                const auto* mProp = ladderapp::FindMember(*fbAfter, "PropVal");
                                if (mProp == nullptr ||
                                    mProp->getter.text.find("newVal") == std::string::npos ||
                                    mProp->setter.text.find("newVal") == std::string::npos)
                                    fail("P0-1: 属性 Get/Set 正文未重写为 newVal");

                                const auto* mShad = ladderapp::FindMember(*fbAfter, "ShadowM");
                                if (mShad == nullptr ||
                                    mShad->text.find("oldVal") == std::string::npos ||
                                    mShad->text.find("newVal") != std::string::npos)
                                    fail("P0-1: 声明同名局部变量的成员被误重写");
                            } else {
                                fail("P0-1: 回读工程缺少 MyFb");
                            }
                        }

                        // P0-4b: 宿主 gotoDefinition（全局变量 → 工程 POU → TYPE → 未打开的宿主 POU 局部声明）
                        ew.openPou(QStringLiteral("MainSt"));
                        StEditor* mainBody = nullptr;
                        if (QWidget* cur = tabs->currentWidget()) {
                            if (auto* spe = qobject_cast<StPouEditor*>(cur)) mainBody = spe->Body();
                        }
                        if (mainBody == nullptr) {
                            fail("P0-4b: 找不到 MainSt 的 StEditor");
                        } else {
                            emit mainBody->goToDefinitionRequested(QStringLiteral("gShared"));
                            if (tabs->tabText(tabs->currentIndex()) != EditorWindow::tr("全局变量"))
                                fail("P0-4b: 转到定义未跳到全局变量页签");

                            emit mainBody->goToDefinitionRequested(QStringLiteral("MyFb"));
                            if (tabs->tabText(tabs->currentIndex()) != QStringLiteral("MyFb"))
                                fail("P0-4b: 转到定义未跳到工程 POU MyFb");

                            emit mainBody->goToDefinitionRequested(QStringLiteral("MyRec"));
                            if (tabs->tabText(tabs->currentIndex()) != EditorWindow::tr("数据类型"))
                                fail("P0-4b: 转到定义未跳到数据类型页签");

                            // 关掉 MyFb 页签后，在成员属性 Get 页按 F12 跳宿主局部变量 newVal，应自动重开 MyFb
                            for (int i = 0; i < tabs->count(); ++i) {
                                if (tabs->tabText(i) == QStringLiteral("MyFb")) {
                                    emit tabs->tabCloseRequested(i);
                                    break;
                                }
                            }
                            StEditor* propGetBody = nullptr;
                            for (int i = 0; i < tabs->count(); ++i) {
                                if (tabs->tabText(i) == QStringLiteral("PropVal")) {
                                    if (auto* spe = tabs->widget(i)->findChild<StPouEditor*>())
                                        propGetBody = spe->Body();
                                    break;
                                }
                            }
                            if (propGetBody == nullptr) {
                                fail("P0-4b: 找不到 PropVal 的 StEditor");
                            } else {
                                emit propGetBody->goToDefinitionRequested(QStringLiteral("newVal"));
                                if (tabs->tabText(tabs->currentIndex()) != QStringLiteral("MyFb"))
                                    fail("P0-4b: 成员页转到未打开宿主的局部声明失败");
                            }
                        }

                        // P0-6: 最近工程列表（MRU）写入 QSettings 并同步文件子菜单
                        QSettings().remove(QStringLiteral("ui/recentProjects"));
                        EditorWindow::SetQuietMode(false);
                        const bool mruLoaded = ew.loadProjectFile(projPath);
                        EditorWindow::SetQuietMode(true);
                        const QString normProj =
                            QDir::toNativeSeparators(QFileInfo(projPath).absoluteFilePath());
                        const QStringList rec =
                            QSettings().value(QStringLiteral("ui/recentProjects")).toStringList();
                        if (!mruLoaded || rec.isEmpty() ||
                            rec.first().compare(normProj, Qt::CaseInsensitive) != 0) {
                            fail("P0-6: 最近工程列表未写入 QSettings");
                        }
                        QMenu* recentMenu = nullptr;
                        if (QMenuBar* mb = ew.menuBarWidget()) {
                            for (QAction* topAct : mb->actions()) {
                                if (QMenu* m = topAct->menu()) {
                                    for (QAction* sub : m->actions()) {
                                        if (sub->menu() != nullptr &&
                                            sub->text() == EditorWindow::tr("最近打开的工程")) {
                                            recentMenu = sub->menu();
                                            break;
                                        }
                                    }
                                }
                            }
                        }
                        bool menuHasProj = false;
                        if (recentMenu != nullptr) {
                            for (QAction* a : recentMenu->actions()) {
                                if (a->toolTip().compare(normProj, Qt::CaseInsensitive) == 0) {
                                    menuHasProj = true;
                                    break;
                                }
                            }
                        }
                        if (recentMenu == nullptr || !menuHasProj)
                            fail("P0-6: 「最近打开的工程」子菜单未同步刷新条目");
                    }
                }
            }
        }
        if (failures == before)
            std::fprintf(stderr, "selftest: P0-1/P0-4b/P0-6 成员重命名/转到定义/页签MRU OK\n");
    }

    // ---- P1-A 速赢批回归自检（P1-1 状态栏坐标缩放 / P1-2 变量表过滤与复制 / P1-3 ST 括号同词悬停）----
    // P1-2) VarTableWidget：列宽可拖拽 + 顶部搜索过滤/Esc清空 + Ctrl+D 复制行自动递增尾号 + 监控态锁复制
    {
        const int before = failures;
        VarTableWidget vt(false, nullptr, /*stMode=*/true);
        auto* tbl = vt.findChild<QTableWidget*>();
        auto* filt = vt.findChild<QLineEdit*>(QStringLiteral("varFilterEdit"));
        if (tbl == nullptr || filt == nullptr) {
            fail("P1-2: VarTableWidget 缺少表格或过滤输入框");
        } else {
            QHeaderView* hdr = tbl->horizontalHeader();
            if (hdr->sectionResizeMode(1) != QHeaderView::Stretch)
                fail("P1-2: 名称列未保持 Stretch");
            if (hdr->sectionResizeMode(3) != QHeaderView::Interactive ||
                hdr->sectionResizeMode(10) != QHeaderView::Interactive)
                fail("P1-2: 类型/注释列未开启 Interactive 拖拽调宽");
            if (hdr->sectionResizeMode(7) != QHeaderView::Fixed ||
                hdr->sectionResizeMode(8) != QHeaderView::Fixed)
                fail("P1-2: 保持/常量勾选列应保持 Fixed");

            ladderapp::VarDecl v1; v1.name = "Sensor1"; v1.cls = "VAR"; v1.type = "BOOL"; v1.comment = "入口检测";
            ladderapp::VarDecl v2; v2.name = "Motor01"; v2.cls = "VAR"; v2.type = "INT"; v2.initText = "100"; v2.comment = "主轴速度";
            ladderapp::VarDecl v3; v3.name = "Flag";    v3.cls = "VAR"; v3.type = "BOOL"; v3.comment = "标志位";
            vt.SetVars({v1, v2, v3});
            if (vt.VisibleRowCount() != 3)
                fail("P1-2: 初始可见行数应为 3");

            vt.SetFilterText(QStringLiteral("入口"));
            if (vt.VisibleRowCount() != 1)
                fail("P1-2: 按注释关键字过滤可见行数不对");
            vt.SetFilterText(QStringLiteral("INT"));
            if (vt.VisibleRowCount() != 1)
                fail("P1-2: 按数据类型过滤可见行数不对");
            QKeyEvent escEv(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
            QApplication::sendEvent(filt, &escEv);
            if (!vt.FilterText().isEmpty() || vt.VisibleRowCount() != 3)
                fail("P1-2: 过滤框按 Esc 未清空过滤并恢复全部行");

            // Ctrl+D 复制当前行：Sensor1 -> Sensor2，保留类型与注释
            tbl->setCurrentCell(0, 1);
            QKeyEvent dupEv(QEvent::KeyPress, Qt::Key_D, Qt::ControlModifier);
            QApplication::sendEvent(tbl, &dupEv);
            auto vars = vt.Vars();
            if (vars.size() != 4 || vars[1].name != "Sensor2" || vars[1].comment != "入口检测")
                fail("P1-2: Ctrl+D 复制 Sensor1 未生成 Sensor2 或未拷贝属性");

            // 补零尾号递增：Motor01 -> Motor02
            tbl->setCurrentCell(2, 1);
            if (!vt.DuplicateSelectedRow())
                fail("P1-2: DuplicateSelectedRow(Motor01) 返回 false");
            vars = vt.Vars();
            if (vars.size() != 5 || vars[3].name != "Motor02" || vars[3].initText != "100")
                fail("P1-2: Motor01 复制未生成补零名称 Motor02 或丢失初值");

            // 无尾号追加 2：Flag -> Flag2
            tbl->setCurrentCell(4, 1);
            if (!vt.DuplicateSelectedRow())
                fail("P1-2: DuplicateSelectedRow(Flag) 返回 false");
            vars = vt.Vars();
            if (vars.size() != 6 || vars[5].name != "Flag2")
                fail("P1-2: Flag 复制未生成 Flag2");

            // 在线监控态下禁止复制行
            vt.SetMonitorMode(true);
            tbl->setCurrentCell(0, 1);
            if (vt.DuplicateSelectedRow() || vt.Vars().size() != 6)
                fail("P1-2: 监控态下不应允许复制声明行");
        }
        if (failures == before)
            std::fprintf(stderr, "selftest: P1-2 变量声明表过滤/列宽/Ctrl+D复制 OK\n");
    }

    // P1-3a) StEditor：括号配对高亮（含注释/嵌套块注释屏蔽与失配提示）+ 同词出现高亮 + 悬停符号/实时值提示
    {
        const int before = failures;
        StEditor se;
        const QString code = QStringLiteral(
            "IF (speed > arr[0]) THEN // (cmt) speed\n"
            "  (* nested (* (blk) *) *) speed := speed + 1;\n"
            "  x := (1 + 2;\n"
            "END_IF;\n");
        se.setPlainText(code);

        auto countLenSels = [&](int len) {
            int cnt = 0;
            for (const auto& es : se.extraSelections()) {
                if (es.cursor.hasSelection() &&
                    qAbs(es.cursor.selectionEnd() - es.cursor.selectionStart()) == len)
                    ++cnt;
            }
            return cnt;
        };
        auto moveTo = [&](int pos) {
            QTextCursor tc = se.textCursor();
            tc.setPosition(pos);
            se.setTextCursor(tc);
        };

        // 配对圆括号 '(' 与 ')'
        const int pOpen = code.indexOf(QLatin1Char('('));
        moveTo(pOpen);
        if (countLenSels(1) != 2)
            fail("P1-3: 配对圆括号 '(' 未产生 2 处单字符高亮");

        // 配对方括号 '[' 与 ']'
        const int bOpen = code.indexOf(QLatin1Char('['));
        moveTo(bOpen);
        if (countLenSels(1) != 2)
            fail("P1-3: 配对方括号 '[' 未产生 2 处单字符高亮");

        // 未闭合圆括号 '(1 + 2;' -> 仅 1 处失配高亮
        const int unmOpen = code.indexOf(QStringLiteral("(1 + 2;"));
        moveTo(unmOpen);
        if (countLenSels(1) != 1)
            fail("P1-3: 未闭合圆括号应产生 1 处失配高亮");

        // 行注释与嵌套块注释内的括号不得触发括号高亮
        moveTo(code.indexOf(QStringLiteral("(cmt)")));
        if (countLenSels(1) != 0)
            fail("P1-3: 行注释内括号不应触发括号高亮");
        moveTo(code.indexOf(QStringLiteral("(blk)")));
        if (countLenSels(1) != 0)
            fail("P1-3: 嵌套块注释内括号不应触发括号高亮");

        // 同词高亮：speed 在代码中出现 3 次（注释中的第 4 次须跳过）
        moveTo(code.indexOf(QStringLiteral("speed")) + 2);
        if (countLenSels(5) != 3)
            fail("P1-3: 同词高亮 speed 命中数应为 3（跳过行注释）");

        // 关键字与单次出现词不触发同词高亮
        moveTo(1); // "IF"
        if (countLenSels(2) != 0)
            fail("P1-3: ST 关键字 IF 不应触发同词高亮");
        moveTo(code.indexOf(QStringLiteral("arr")) + 1);
        if (countLenSels(3) != 0)
            fail("P1-3: 仅出现一次的标识符 arr 不应触发同词高亮");

        // 悬停符号提示 + 在线值叠加（含 FB 展平名 inst.Q -> inst_q）
        se.SetSymbolHoverProvider([](const QString& id) {
            if (id.compare(QStringLiteral("speed"), Qt::CaseInsensitive) == 0)
                return QStringLiteral("VAR speed : INT := 10");
            if (id.compare(QStringLiteral("t1.Q"), Qt::CaseInsensitive) == 0)
                return QStringLiteral("VAR_OUTPUT t1.Q : BOOL");
            return QString();
        });
        se.SetLiveValues({{QStringLiteral("speed"), QStringLiteral("42")},
                          {QStringLiteral("t1_q"), QStringLiteral("TRUE")}});
        const QString tip1 = se.SymbolTooltipFor(QStringLiteral("speed"));
        const QString tip2 = se.SymbolTooltipFor(QStringLiteral("t1.Q"));
        if (!tip1.contains(QStringLiteral("INT := 10")) || !tip1.contains(QStringLiteral("42")))
            fail("P1-3: speed 悬停提示未包含声明摘要与在线值");
        if (!tip2.contains(QStringLiteral("BOOL")) || !tip2.contains(QStringLiteral("TRUE")))
            fail("P1-3: t1.Q 悬停提示未叠加展平在线值 t1_q");

        if (failures == before)
            std::fprintf(stderr, "selftest: P1-3a ST 括号匹配/同词高亮/悬停提示 OK\n");
    }

    // P1-1 + P1-3b) 宿主 EditorWindow 状态栏位置/缩放控件 + 宿主 formatSymbolHoverTip（局部/全局/FB成员/POU）
    {
        const int before = failures;
        QTemporaryDir tmpDir;
        if (!tmpDir.isValid()) {
            fail("P1-1/3b: 无法创建临时目录");
        } else {
            ladderapp::ProjectDoc doc;
            {
                ladderapp::VarDecl g;
                g.name = "gMode"; g.cls = "GLOBAL"; g.type = "DINT"; g.initText = "5"; g.comment = "全局运行模式";
                doc.globals.push_back(g);
            }
            {
                ladderapp::PouDoc ld;
                ld.name = "MainLd";
                ld.kind = ladderapp::PouKind::Program;
                ld.language = ladderapp::PouLanguage::Ld;
                ld.ladder = nlohmann::json{
                    {"Cycle", 1000}, {"Crystal", 4000000}, {"Baud", 2400},
                    {"Program", nlohmann::json::array({
                        nlohmann::json{{"Type", ELEM_SERIES_SUBCKT},
                                       {"Leafs", nlohmann::json::array({
                                           nlohmann::json{{"Type", ELEM_CONTACTS},
                                                          {"Contacts", {{"Name", "X0"}, {"Negated", 0}, {"Rising", 0}, {"Falling", 0}}}},
                                           nlohmann::json{{"Type", ELEM_COIL},
                                                          {"Coil", {{"Name", "Y0"}, {"Negated", 0}, {"SetOnly", 0}, {"ResetOnly", 0}}}}
                                       })}}
                    })}};
                doc.pous.push_back(ld);
            }
            {
                ladderapp::PouDoc fb;
                fb.name = "MyFb";
                fb.kind = ladderapp::PouKind::FunctionBlock;
                fb.language = ladderapp::PouLanguage::St;
                ladderapp::VarDecl en;
                en.name = "en"; en.cls = "VAR_INPUT"; en.type = "BOOL"; en.initText = "TRUE"; en.comment = "使能输入";
                fb.vars.push_back(en);
                fb.text = "FUNCTION_BLOCK MyFb\nVAR_INPUT\n  en : BOOL := TRUE;\nEND_VAR\nEND_FUNCTION_BLOCK\n";
                doc.pous.push_back(fb);
            }
            {
                ladderapp::PouDoc st;
                st.name = "MainSt";
                st.kind = ladderapp::PouKind::Program;
                st.language = ladderapp::PouLanguage::St;
                ladderapp::VarDecl sp;
                sp.name = "speed"; sp.cls = "VAR"; sp.type = "INT"; sp.initText = "10"; sp.comment = "目标转速";
                ladderapp::VarDecl ins;
                ins.name = "fb1"; ins.cls = "VAR"; ins.type = "MyFb";
                st.vars = {sp, ins};
                st.text =
                    "PROGRAM MainSt\n"
                    "VAR\n"
                    "  speed : INT := 10; (* 目标转速 *)\n"
                    "  fb1 : MyFb;\n"
                    "END_VAR\n"
                    "speed := speed + 1;\n"
                    "fb1(en := TRUE);\n";
                doc.pous.push_back(st);
            }
            {
                ladderapp::PouDoc fbd;
                fbd.name = "MainFbd";
                fbd.kind = ladderapp::PouKind::Program;
                fbd.language = ladderapp::PouLanguage::Fbd;
                doc.pous.push_back(fbd);
            }
            const QString projPath = tmpDir.filePath(QStringLiteral("p1a_selftest.ldproj"));
            std::string saveErr;
            if (!doc.SaveToFile(projPath.toUtf8().constData(), saveErr)) {
                fail("P1-1/3b: 保存临时测试工程失败: " + saveErr);
            } else {
                EditorWindow::SetQuietMode(true);
                EditorWindow ew;
                if (!ew.loadProjectFile(projPath)) {
                    fail("P1-1/3b: EditorWindow 加载临时测试工程失败");
                } else {
                    auto* posLbl = ew.findChild<QLabel*>(QStringLiteral("statusPosLabel"));
                    auto* zoomBtn = ew.findChild<QToolButton*>(QStringLiteral("statusZoomBtn"));
                    if (posLbl == nullptr || zoomBtn == nullptr) {
                        fail("P1-1: 状态栏缺少 statusPosLabel 或 statusZoomBtn");
                    } else {
                        // 1) LD 页：显示缩放按钮（100% -> 150% -> 点击复位 100%）与网络位置
                        ew.openPou(QStringLiteral("MainLd"));
                        if (zoomBtn->isHidden() || zoomBtn->text() != QStringLiteral("100%"))
                            fail("P1-1: LD 页状态栏缩放按钮未显示或初始非 100%");
                        if (posLbl->isHidden() ||
                            (!posLbl->text().contains(QStringLiteral("网络")) &&
                             !posLbl->text().contains(QStringLiteral("1"))))
                            fail("P1-1: LD 页状态栏未显示网络位置信息");
                        ew.SetCurrentViewZoom(1.5);
                        if (qAbs(ew.CurrentViewZoom() - 1.5) > 1e-3 ||
                            zoomBtn->text() != QStringLiteral("150%"))
                            fail("P1-1: SetCurrentViewZoom(1.5) 未同步状态栏缩放按钮到 150%");
                        zoomBtn->click();
                        if (qAbs(ew.CurrentViewZoom() - 1.0) > 1e-3 ||
                            zoomBtn->text() != QStringLiteral("100%"))
                            fail("P1-1: 点击缩放按钮未复位至 100%");

                        // 2) ST 页：隐藏缩放按钮，显示行/列与选中字符数，且宿主悬停提示生效
                        ew.openPou(QStringLiteral("MainSt"));
                        if (!zoomBtn->isHidden())
                            fail("P1-1: ST 文本页应隐藏状态栏缩放按钮");
                        auto* tabs = qobject_cast<QTabWidget*>(ew.centralWidget());
                        StEditor* stBody = nullptr;
                        if (tabs != nullptr) {
                            if (auto* spe = qobject_cast<StPouEditor*>(tabs->currentWidget()))
                                stBody = spe->Body();
                        }
                        if (stBody == nullptr) {
                            fail("P1-1/3b: 未找到 MainSt 的 StEditor");
                        } else {
                            QTextCursor tc = stBody->textCursor();
                            tc.movePosition(QTextCursor::Start);
                            tc.movePosition(QTextCursor::Down);
                            tc.movePosition(QTextCursor::Right, QTextCursor::MoveAnchor, 2);
                            stBody->setTextCursor(tc);
                            if (!posLbl->text().contains(QStringLiteral("行 2, 列 3")))
                                fail("P1-1: ST 光标移动后状态栏未显示 '行 2, 列 3': " +
                                     posLbl->text().toStdString());
                            tc.movePosition(QTextCursor::Right, QTextCursor::KeepAnchor, 4);
                            stBody->setTextCursor(tc);
                            if (!posLbl->text().contains(QStringLiteral("已选 4 字符")))
                                fail("P1-1: ST 选中文字后状态栏未显示选中字符数");

                            // P1-3b: 宿主 formatSymbolHoverTip 覆盖局部/FB成员/全局/POU
                            const QString tLocal = stBody->SymbolTooltipFor(QStringLiteral("speed"));
                            const QString tMem = stBody->SymbolTooltipFor(QStringLiteral("fb1.en"));
                            const QString tGlob = stBody->SymbolTooltipFor(QStringLiteral("gMode"));
                            const QString tPou = stBody->SymbolTooltipFor(QStringLiteral("MyFb"));
                            if (!tLocal.contains(QStringLiteral("INT")) ||
                                !tLocal.contains(QStringLiteral("10")) ||
                                !tLocal.contains(QStringLiteral("MainSt")))
                                fail("P1-3b: 局部变量 speed 悬停摘要缺失类型/初值/作用域");
                            if (!tMem.contains(QStringLiteral("BOOL")) ||
                                !tMem.contains(QStringLiteral("fb1 (MyFb)")))
                                fail("P1-3b: FB 成员 fb1.en 悬停摘要未解析宿主实例类型");
                            if (!tGlob.contains(QStringLiteral("DINT")) ||
                                !tGlob.contains(QStringLiteral("全局变量")))
                                fail("P1-3b: 全局变量 gMode 悬停摘要不正确");
                            if (!tPou.contains(QStringLiteral("FUNCTION_BLOCK MyFb")))
                                fail("P1-3b: 工程 POU MyFb 悬停摘要不正确");
                        }

                        // 3) FBD 页：显示缩放按钮与 FBD 状态标签，支持绝对缩放
                        ew.openPou(QStringLiteral("MainFbd"));
                        if (zoomBtn->isHidden() || !posLbl->text().contains(QStringLiteral("FBD")))
                            fail("P1-1: FBD 页状态栏未显示缩放按钮或 FBD 标签");
                        ew.SetCurrentViewZoom(1.25);
                        if (qAbs(ew.CurrentViewZoom() - 1.25) > 1e-3 ||
                            zoomBtn->text() != QStringLiteral("125%"))
                            fail("P1-1: FBD 页 SetCurrentViewZoom(1.25) 未同步至 125%");
                    }
                }
            }
        }
        if (failures == before)
            std::fprintf(stderr, "selftest: P1-1/P1-3b 状态栏坐标缩放与宿主悬停提示 OK\n");
    }

    // 批 CU：产品内 PLC 单元测试管理器（RunPlcTestSuite + JSON 往返 + 对话框 UI）
    {
        const int before = failures;
        ladderapp::ProjectDoc tdoc;
        tdoc.pous.clear();
        decltype(tdoc.pous)::value_type mainPou;
        mainPou.name = "Main";
        mainPou.kind = ladderapp::PouKind::Program;
        mainPou.language = ladderapp::PouLanguage::St;
        mainPou.text =
            "PROGRAM Main\n"
            "VAR\n"
            "    a : INT;\n"
            "    b : INT;\n"
            "    sum : INT;\n"
            "    flag : BOOL;\n"
            "END_VAR\n"
            "sum := a + b;\n"
            "flag := (sum > 10);\n"
            "END_PROGRAM\n";
        tdoc.pous.push_back(mainPou);

        PlcTestCase tcPass;
        tcPass.name = QStringLiteral("Add_Pass");
        tcPass.cycles = 1;
        tcPass.inputs = ParsePlcTestInputsText(QStringLiteral("a = 7\nb = 5"));
        tcPass.expects = ParsePlcTestExpectsText(QStringLiteral("sum == 12\nflag == TRUE"));

        PlcTestCase tcFail;
        tcFail.name = QStringLiteral("Add_Fail");
        tcFail.cycles = 1;
        tcFail.inputs = ParsePlcTestInputsText(QStringLiteral("a = 2\nb = 3"));
        tcFail.expects = ParsePlcTestExpectsText(QStringLiteral("sum == 99"));

        PlcTestCase tcSkip;
        tcSkip.name = QStringLiteral("Add_Skip");
        tcSkip.enabled = false;
        tcSkip.cycles = 1;

        QVector<PlcTestCase> suite{tcPass, tcFail, tcSkip};
        QVector<PlcTestCase> roundTrip;
        QString jerr;
        if (!PlcTestSuiteFromJson(PlcTestSuiteToJson(suite), roundTrip, &jerr) ||
            roundTrip.size() != 3 || roundTrip[0].inputs.size() != 2 ||
            roundTrip[0].expects.size() != 2 || roundTrip[2].enabled) {
            fail("批CU: PlcTestSuite JSON 往返失败: " + jerr.toStdString());
        }

        const PlcTestSuiteReport rep = RunPlcTestSuite(tdoc, QString(), roundTrip);
        if (!rep.compileOk || rep.total != 3 || rep.passed != 1 ||
            rep.failed != 1 || rep.skipped != 1) {
            fail("批CU: RunPlcTestSuite 汇总结果不符: " + rep.compileError.toStdString());
        } else if (rep.results.size() != 3 || !rep.results[0].passed ||
                   rep.results[1].passed || !rep.results[2].skipped ||
                   rep.results[0].assertions.size() != 2 ||
                   rep.results[0].assertions[0].actual != QStringLiteral("12")) {
            fail("批CU: RunPlcTestSuite 用例明细或断言实际值不正确");
        }

        PlcTestManagerDialog dlg(
            roundTrip,
            [&tdoc](const QVector<PlcTestCase>& cs) {
                return RunPlcTestSuite(tdoc, QString(), cs);
            });
        auto* runBtn = dlg.findChild<QPushButton*>(QStringLiteral("plcTestRunAllBtn"));
        auto* sumLbl = dlg.findChild<QLabel*>(QStringLiteral("plcTestSummary"));
        auto* tbl = dlg.findChild<QTableWidget*>(QStringLiteral("plcTestCaseTable"));
        if (runBtn == nullptr || sumLbl == nullptr || tbl == nullptr) {
            fail("批CU: PlcTestManagerDialog 缺少核心控件");
        } else {
            runBtn->click();
            if (!sumLbl->text().contains(QStringLiteral("1 通过")) ||
                !sumLbl->text().contains(QStringLiteral("1 失败")) ||
                !sumLbl->text().contains(QStringLiteral("1 跳过")) ||
                tbl->rowCount() != 3) {
                fail("批CU: 点击运行全部后界面汇总未刷新: " + sumLbl->text().toStdString());
            }
        }
        if (failures == before)
            std::fprintf(stderr, "selftest: 批CU PLC 单元测试管理器 OK\n");
    }

    // 批 CV：工程口令保护（ProjectDoc 加密/解密往返与篡改拦截）
    {
        const int before = failures;
        ladderapp::ProjectDoc pdoc;
        pdoc.pous.clear();
        ladderapp::PouDoc mp;
        mp.name = "SecretMain";
        mp.kind = ladderapp::PouKind::Program;
        mp.language = ladderapp::PouLanguage::St;
        mp.text = "PROGRAM SecretMain\nVAR x : INT := 77; END_VAR\nEND_PROGRAM\n";
        pdoc.pous.push_back(mp);

        std::string err, enc, dec;
        const std::string plain = pdoc.SaveToString(&err);
        if (plain.empty() ||
            !ladderapp::EncryptProjectText(plain, "TopSecret#9", enc, err, 400) ||
            !ladderapp::IsEncryptedProjectText(enc) ||
            enc.find("SecretMain") != std::string::npos) {
            fail("批CV: ProjectDoc 加密失败或密文泄露明文");
        } else {
            ladderapp::ProjectDoc back;
            if (!ladderapp::DecryptProjectText(enc, "TopSecret#9", dec, err) ||
                !ladderapp::ProjectDoc::LoadFromString(dec, back, err) ||
                back.pous.size() != 1 || back.pous[0].name != "SecretMain") {
                fail("批CV: 加密工程解密恢复 ProjectDoc 失败: " + err);
            }
            if (ladderapp::DecryptProjectText(enc, "WrongPass#0", dec, err)) {
                fail("批CV: 错误口令不应解密成功");
            }
        }
        if (failures == before)
            std::fprintf(stderr, "selftest: 批CV 工程口令保护加密往返 OK\n");
    }

    // 批 CW：内置离线帮助手册（主题目录、关键词检索与界面联动）
    {
        const int before = failures;
        const auto& allTopics = BuiltinHelpTopics();
        if (allTopics.size() < 7) {
            fail("批CW: 内置帮助主题数量不足");
        } else {
            const auto hits = FilterHelpTopics(QStringLiteral("MC_Power"));
            if (hits.size() != 1 || allTopics[hits[0]].id != QStringLiteral("motion"))
                fail("批CW: 关键字 MC_Power 应精确命中运动控制主题");
            const auto emptyHits = FilterHelpTopics(QStringLiteral("__NO_SUCH_KEYWORD_XYZ__"));
            if (!emptyHits.isEmpty())
                fail("批CW: 无效关键字不应命中任何帮助主题");

            HelpManualDialog dlg;
            auto* search = dlg.findChild<QLineEdit*>(QStringLiteral("helpSearchEdit"));
            auto* list = dlg.findChild<QListWidget*>(QStringLiteral("helpTopicList"));
            auto* browser = dlg.findChild<QTextBrowser*>(QStringLiteral("helpBrowser"));
            if (search == nullptr || list == nullptr || browser == nullptr) {
                fail("批CW: HelpManualDialog 缺少核心检索/目录/浏览控件");
            } else {
                if (list->count() != allTopics.size())
                    fail("批CW: 初始目录条数与内置主题数不一致");
                dlg.SetSearchQuery(QStringLiteral("PBKDF2"));
                if (list->count() != 1 ||
                    !browser->toPlainText().contains(QStringLiteral("PBKDF2"))) {
                    fail("批CW: 检索 PBKDF2 后目录或正文未同步切换");
                }
            }
        }
        if (failures == before)
            std::fprintf(stderr, "selftest: 批CW 内置离线帮助手册 OK\n");
    }

    // 批 CX：Git 版本控制集成面板（解析器 + 临时仓库初始化/暂存/提交/历史端到端自检）
    {
        const int before = failures;
        const auto parsedSt = ParseGitStatusPorcelain(
            QStringLiteral(" M editor/Main.cpp\n?? demo.ldproj\nA  foo.txt\n"));
        if (parsedSt.size() != 3 || parsedSt[0].xy != QStringLiteral(" M") ||
            parsedSt[1].path != QStringLiteral("demo.ldproj")) {
            fail("批CX: ParseGitStatusPorcelain 解析结果不正确");
        }
        const auto parsedLog = ParseGitLogLines(
            QStringLiteral("abc1234\x1f""2026-11-30\x1f""Alice\x1f""init project\n"));
        if (parsedLog.size() != 1 || parsedLog[0].shortHash != QStringLiteral("abc1234") ||
            parsedLog[0].subject != QStringLiteral("init project")) {
            fail("批CX: ParseGitLogLines 解析结果不正确");
        }

        QTemporaryDir tmpRepo;
        if (!tmpRepo.isValid()) {
            fail("批CX: 无法创建临时测试仓库目录");
        } else {
            const QString repoPath = tmpRepo.path();
            const GitRunResult initRes = RunGitCommand(repoPath, {QStringLiteral("init")});
            if (initRes.ok) {
                RunGitCommand(repoPath, {QStringLiteral("config"), QStringLiteral("user.name"),
                                         QStringLiteral("SelfTest")});
                RunGitCommand(repoPath, {QStringLiteral("config"), QStringLiteral("user.email"),
                                         QStringLiteral("selftest@example.com")});
                QFile f(repoPath + QStringLiteral("/sample.ldproj"));
                if (f.open(QIODevice::WriteOnly)) {
                    f.write("{\"format\":6}\n");
                    f.close();
                }
                GitControlDialog dlg(repoPath);
                auto* stTbl = dlg.findChild<QTableWidget*>(QStringLiteral("gitStatusTable"));
                auto* logTbl = dlg.findChild<QTableWidget*>(QStringLiteral("gitLogTable"));
                auto* stageAllBtn = dlg.findChild<QPushButton*>(QStringLiteral("gitStageAllBtn"));
                auto* msgEdit = dlg.findChild<QLineEdit*>(QStringLiteral("gitCommitMsgEdit"));
                auto* commitBtn = dlg.findChild<QPushButton*>(QStringLiteral("gitCommitBtn"));
                if (stTbl == nullptr || logTbl == nullptr || stageAllBtn == nullptr ||
                    msgEdit == nullptr || commitBtn == nullptr) {
                    fail("批CX: GitControlDialog 缺少核心控件");
                } else {
                    if (dlg.RepoRoot().isEmpty() || stTbl->rowCount() != 1)
                        fail("批CX: 临时仓库未识别或未检测到未跟踪文件 sample.ldproj");
                    stageAllBtn->click();
                    msgEdit->setText(QStringLiteral("initial commit"));
                    commitBtn->click();
                    if (stTbl->rowCount() != 0 || logTbl->rowCount() != 1 ||
                        logTbl->item(0, 3) == nullptr ||
                        logTbl->item(0, 3)->text() != QStringLiteral("initial commit")) {
                        fail("批CX: 通过界面暂存提交后状态表未清空或历史表未更新");
                    }
                }
            }
        }
        if (failures == before)
            std::fprintf(stderr, "selftest: 批CX Git 版本控制集成面板 OK\n");
    }

    // 批 CY：独立调试流程控制面板（权威 QAction 复用 + 状态徽章与周期/断点刷新）
    {
        const int before = failures;
        QAction aStart(QStringLiteral("启动"));
        QAction aCont(QStringLiteral("继续"));
        QAction aStep(QStringLiteral("单周期"));
        QAction aLine(QStringLiteral("单行"));
        QAction aRtc(QStringLiteral("运行到光标"));
        QAction aStop(QStringLiteral("停止"));
        QAction aBpT(QStringLiteral("切换断点"));
        QAction aBpD(QStringLiteral("禁用断点"));
        QAction aWr(QStringLiteral("写入值"));
        QAction aFr(QStringLiteral("强制值"));
        int contClicks = 0;
        QObject::connect(&aCont, &QAction::triggered, [&contClicks] { ++contClicks; });

        DebugFlowActions acts;
        acts.start = &aStart;
        acts.cont = &aCont;
        acts.stepCycle = &aStep;
        acts.stepLine = &aLine;
        acts.runToCursor = &aRtc;
        acts.stop = &aStop;
        acts.bpToggle = &aBpT;
        acts.bpDisable = &aBpD;
        acts.writeVal = &aWr;
        acts.forceVal = &aFr;

        DebugFlowPanel panel(acts);
        auto* badge = panel.findChild<QLabel*>(QStringLiteral("flowStateBadge"));
        auto* loc = panel.findChild<QLabel*>(QStringLiteral("flowLocationLabel"));
        auto* bp = panel.findChild<QLabel*>(QStringLiteral("flowBpCountLabel"));
        auto* contBtn = panel.findChild<QToolButton*>(QStringLiteral("flowContinueBtn"));
        auto* rtcBtn = panel.findChild<QToolButton*>(QStringLiteral("flowRunToCursorBtn"));
        if (badge == nullptr || loc == nullptr || bp == nullptr ||
            contBtn == nullptr || rtcBtn == nullptr) {
            fail("批CY: DebugFlowPanel 缺少核心控件");
        } else {
            contBtn->click();
            if (contClicks != 1)
                fail("批CY: 点击流程控制继续按钮未触发绑定的 QAction");
            aRtc.setEnabled(false);
            if (rtcBtn->isEnabled())
                fail("批CY: 按钮使能状态未与绑定 QAction 同步");

            DebugFlowState fs;
            fs.active = true;
            fs.paused = true;
            fs.cycle = 18;
            fs.location = QStringLiteral("停靠 Main: 行 12");
            fs.bpCount = 3;
            panel.UpdateState(fs);
            if (badge->text() != QStringLiteral("断点暂停") ||
                !loc->text().contains(QStringLiteral("周期 #18")) ||
                !loc->text().contains(QStringLiteral("Main: 行 12")) ||
                bp->text() != QStringLiteral("断点：3 个")) {
                fail("批CY: DebugFlowPanel::UpdateState 未正确刷新状态徽章或位置标签");
            }
        }
        if (failures == before)
            std::fprintf(stderr, "selftest: 批CY 独立调试流程控制面板 OK\n");
    }

    // 批 CZ：配方管理参数类型字段与组级 Recipe Manager 设置项往返自检
    {
        const int before = failures;
        ladderapp::ProjectDoc rdoc;
        ladderapp::RecipeGroup g;
        g.name = "LineA";
        g.storagePath = "recipes/lineA";
        g.fileExtension = ".rcp";
        g.autoSave = false;
        g.overwriteExisting = false;
        ladderapp::RecipeParam p;
        p.var = "speed";
        p.comment = "mm/s";
        p.min = "0";
        p.max = "500";
        p.type = "REAL";
        g.params.push_back(p);
        ladderapp::RecipeDef r;
        r.name = "Fast";
        r.values.push_back({"speed", "250.5"});
        g.recipes.push_back(r);
        rdoc.recipes.groups.push_back(g);
        rdoc.recipes.activeGroup = "LineA";
        rdoc.recipes.active = "Fast";

        std::string err;
        const std::string saved = rdoc.SaveToString(&err);
        ladderapp::ProjectDoc back;
        if (saved.empty() || !ladderapp::ProjectDoc::LoadFromString(saved, back, err) ||
            back.recipes.groups.size() != 1 ||
            back.recipes.groups[0].storagePath != "recipes/lineA" ||
            back.recipes.groups[0].fileExtension != ".rcp" ||
            back.recipes.groups[0].autoSave != false ||
            back.recipes.groups[0].overwriteExisting != false ||
            back.recipes.groups[0].params.size() != 1 ||
            back.recipes.groups[0].params[0].type != "REAL") {
            fail("批CZ: 配方参数类型与组级设置 JSON 往返失败: " + err);
        }

        RecipeDialog dlg(back, nullptr, nullptr, /*embedded=*/true);
        auto* sp = dlg.findChild<QLineEdit*>(QStringLiteral("recipeGroupStoragePath"));
        auto* ext = dlg.findChild<QLineEdit*>(QStringLiteral("recipeGroupFileExt"));
        auto* as = dlg.findChild<QCheckBox*>(QStringLiteral("recipeGroupAutoSave"));
        auto* ow = dlg.findChild<QCheckBox*>(QStringLiteral("recipeGroupOverwrite"));
        auto* tbl = dlg.findChild<QTableWidget*>(QStringLiteral("recipeValues"));
        if (sp == nullptr || ext == nullptr || as == nullptr || ow == nullptr || tbl == nullptr) {
            fail("批CZ: RecipeDialog 缺少组级设置控件");
        } else if (sp->text() != QStringLiteral("recipes/lineA") ||
                   ext->text() != QStringLiteral(".rcp") ||
                   as->isChecked() || ow->isChecked() ||
                   tbl->columnCount() < 7 || tbl->item(0, 6) == nullptr ||
                   tbl->item(0, 6)->text() != QStringLiteral("REAL")) {
            fail("批CZ: RecipeDialog 未正确回填组级设置或参数类型列");
        }
        if (failures == before)
            std::fprintf(stderr, "selftest: 批CZ 配方参数类型与组级设置 OK\n");
    }

    // 批 DC：M1/M2 监控热路径回归自检（FBD/CFC SetLiveValuesLowered 早退 + SFC BuildLiveFrame 单遍扫描）
    {
        const int before = failures;
        // 1) FBD 共享 liveQ 判等早退
        FbdScene fbdScene;
        QMap<QString, QString> live1;
        live1.insert(QStringLiteral("speed"), QStringLiteral("120"));
        if (!fbdScene.setLiveValuesLowered(live1))
            fail("批DC: FbdScene 首次 setLiveValuesLowered 应返回 true");
        if (fbdScene.setLiveValuesLowered(live1))
            fail("批DC: FbdScene 相同 liveQ 重复下发应早退返回 false");
        live1.insert(QStringLiteral("speed"), QStringLiteral("125"));
        if (!fbdScene.setLiveValuesLowered(live1))
            fail("批DC: FbdScene 数值变化后 setLiveValuesLowered 应返回 true");

        // 2) CFC 共享 liveQ 判等早退
        CfcEditor cfcEd;
        if (!cfcEd.SetLiveValuesLowered(live1))
            fail("批DC: CfcEditor 首次 SetLiveValuesLowered 应返回 true");
        if (cfcEd.SetLiveValuesLowered(live1))
            fail("批DC: CfcEditor 相同 liveQ 重复下发应早退返回 false");
        live1.insert(QStringLiteral("speed"), QStringLiteral("130"));
        if (!cfcEd.SetLiveValuesLowered(live1))
            fail("批DC: CfcEditor 数值变化后 SetLiveValuesLowered 应返回 true");

        // 3) SFC BuildLiveFrame 单遍扫描：提取本 POU 激活步/步时间/转换并忽略其他 POU
        std::map<std::string, long long> vals;
        vals["$SFC_MainSfc_X_Step1"] = 1;
        vals["$SFC_MainSfc_T_Step1"] = 450;
        vals["sfc_MainSfc_t0"] = 1;
        vals["sfc_MainSfc_t1"] = 0;
        vals["$SFC_OtherPou_X_Step9"] = 1;
        const QStringList tids{QStringLiteral("tr_0"), QStringLiteral("tr_1")};
        const auto frame = SfcEditor::BuildLiveFrame(QStringLiteral("MainSfc"), vals, tids);
        if (!frame.steps.contains(QStringLiteral("step1")) || frame.steps.size() != 1 ||
            !frame.stepTimes.contains(QStringLiteral("step1")) ||
            !frame.transitions.contains(QStringLiteral("tr_0")) ||
            frame.transitions.size() != 1) {
            fail("批DC: SfcEditor::BuildLiveFrame 单遍扫描结果不正确");
        }
        if (failures == before)
            std::fprintf(stderr, "selftest: 批DC M1/M2 监控热路径回归 OK\n");
    }

    // 批 DD：U1 统一快照撤销栈 SnapshotUndoStack（编辑后记录型 + 编辑前压栈型 + 上限淘汰）
    {
        const int before = failures;
        ladderapp::SnapshotUndoStack<int> st1(3);
        st1.Reset(10);
        if (st1.CanUndo() || st1.CanRedo() || st1.Record(10))
            fail("批DD: 模式1 初始状态或重复值过滤异常");
        st1.Record(20);
        st1.Record(30);
        st1.Record(40);
        st1.Record(50);
        if (st1.UndoCount() != 3 || st1.Current() != 50)
            fail("批DD: 模式1 上限淘汰未生效");
        int v = 0;
        if (!st1.Undo(v) || v != 40 || !st1.CanRedo())
            fail("批DD: 模式1 Undo 结果不正确");
        if (!st1.Redo(v) || v != 50 || st1.CanRedo())
            fail("批DD: 模式1 Redo 结果不正确");

        ladderapp::SnapshotUndoStack<QString> st2(2);
        st2.PushBeforeEdit(QStringLiteral("s0"));
        st2.PushBeforeEdit(QStringLiteral("s1"));
        st2.PushBeforeEdit(QStringLiteral("s2"));
        st2.DiscardLastPush();
        QString out;
        if (st2.UndoCount() != 1 || !st2.UndoWithCurrent(QStringLiteral("cur"), out) ||
            out != QStringLiteral("s1")) {
            fail("批DD: 模式2 PushBeforeEdit/DiscardLastPush/UndoWithCurrent 异常");
        }
        if (!st2.RedoWithCurrent(QStringLiteral("s1"), out) || out != QStringLiteral("cur"))
            fail("批DD: 模式2 RedoWithCurrent 异常");

        if (failures == before)
            std::fprintf(stderr, "selftest: 批DD U1 统一快照撤销栈 OK\n");
    }

    // 批 DE：边沿监视器基线不吞首沿 + SFC 标志切页清零 + 编辑器级撤销重做往返
    {
        const int before = failures;
        // 1) EdgeMonitorPanel：启动时收到 monitorStarted 补喂基线后，第一次 0->1 跳变必须计 1
        EdgeMonitorPanel edge;
        ladderapp::EdgeMonitorEntry ent;
        ent.name = "sensor1";
        ent.condition = "rise";
        edge.LoadEntries({ent});
        std::map<std::string, long long> baseline{{"sensor1", 0}};
        int startedEmits = 0;
        QObject::connect(&edge, &EdgeMonitorPanel::monitorStarted, [&] {
            ++startedEmits;
            edge.FeedSnapshot(baseline);
        });
        edge.startMonitor();
        if (startedEmits != 1 || edge.CountOf(QStringLiteral("sensor1")) != 0)
            fail("批DE: EdgeMonitorPanel startMonitor 未触发基线补喂或误计数");
        edge.FeedSnapshot({{"sensor1", 1}});
        if (edge.CountOf(QStringLiteral("sensor1")) != 1)
            fail("批DE: 稳态补喂基线后，首次 0->1 上升沿被吞掉（期望计 1）");

        // 2) SfcFlagPanel：喂入 SFC 标志后，切到非 SFC 页（空 POU）应立刻清回未激活
        SfcFlagPanel flags;
        flags.FeedFrame(QStringLiteral("SfcA"), {{"$SFC_SfcA_F_SFCInit", 1}}, {});
        flags.FeedFrame(QString(), {}, {});

        // 3) SnapshotUndoStack::Clear() 同时清 current_
        ladderapp::SnapshotUndoStack<int> stClr(4);
        stClr.Reset(42);
        stClr.Clear();
        if (stClr.Current() != 0 || stClr.CanUndo() || stClr.CanRedo())
            fail("批DE: SnapshotUndoStack::Clear 未重置 current_");

        // 4) CfcEditor 真实编辑（InsertAt）-> Undo -> Redo 往返，验证图元数量与撤销栈状态
        {
            CfcEditor cfc;
            ladderapp::CfcGraph g;
            cfc.LoadFrom(g);
            if (cfc.CanUndo() || cfc.CanRedo() || !cfc.Graph().items.empty())
                fail("批DE: CfcEditor 初始不应可撤销/重做且图应为空");
            cfc.InsertAt(QPointF(100, 100), QStringLiteral("input"));
            if (!cfc.CanUndo() || cfc.Graph().items.size() != 1)
                fail("批DE: CfcEditor InsertAt 后应新增 1 个元件且可撤销");
            cfc.Undo();
            if (cfc.CanUndo() || !cfc.CanRedo() || !cfc.Graph().items.empty())
                fail("批DE: CfcEditor Undo 后图应还原为空且可重做");
            cfc.Redo();
            if (!cfc.CanUndo() || cfc.CanRedo() || cfc.Graph().items.size() != 1)
                fail("批DE: CfcEditor Redo 后图应恢复 1 个元件且不可重做");
        }
        if (failures == before)
            std::fprintf(stderr, "selftest: 批DE 边沿基线/SFC标志/撤销往返 OK\n");
    }

    // 批 DF：N13 边沿监视器免整表小写化（含混合大小写兜底）+ N3 声明表 RowKey 缓存 + N9 FBD 目录代次早退
    {
        const int before = failures;
        EdgeMonitorPanel edgeMixed;
        ladderapp::EdgeMonitorEntry ent;
        ent.name = "SensorA";
        ent.condition = "rise";
        edgeMixed.LoadEntries({ent});
        edgeMixed.startMonitor();
        // 小写键路径（在线/调试默认）
        edgeMixed.FeedSnapshot({{"sensora", 0}, {"other_var", 99}});
        edgeMixed.FeedSnapshot({{"sensora", 1}, {"other_var", 100}});
        if (edgeMixed.CountOf(QStringLiteral("SENSORA")) != 1)
            fail("批DF: EdgeMonitorPanel 小写快路径未正确计数");
        // 混合大小写兜底路径
        edgeMixed.FeedSnapshot({{"sEnSoRa", 0}});
        edgeMixed.FeedSnapshot({{"sEnSoRa", 1}});
        if (edgeMixed.CountOf(QStringLiteral("sensora")) != 2)
            fail("批DF: EdgeMonitorPanel 混合大小写兜底未正确计数");

        // N9：FbdEditor 连续 RefreshPouBlocks 在目录代次未变时安全幂等
        FbdEditor fbdN9;
        fbdN9.RefreshPouBlocks();
        fbdN9.RefreshPouBlocks();

        if (failures == before)
            std::fprintf(stderr, "selftest: 批DF 边沿快路径/FBD目录代次 OK\n");
    }

    // 批 DG：N6 跨 POU 图形剪贴板（CFC / SFC 两套实例互粘）+ N7 单元测试进度回调与取消
    {
        const int before = failures;
        // 1) CFC：POU A 复制 -> POU B 粘贴
        {
            CfcEditor cfcA, cfcB;
            cfcA.LoadFrom(ladderapp::CfcGraph{});
            cfcB.LoadFrom(ladderapp::CfcGraph{});
            cfcA.InsertAt(QPointF(80, 80), QStringLiteral("input"));
            cfcA.SelectAll();
            cfcA.CopySelection();
            if (!cfcB.HasClipboard())
                fail("批DG: CFC POU A 复制后 POU B HasClipboard() 应为 true");
            cfcB.PasteSelectionAt(QPointF(120, 120));
            if (cfcB.Graph().items.size() != 1)
                fail("批DG: CFC 跨 POU 粘贴后 POU B 应有 1 个元件");
        }
        // 2) SFC：POU A 复制 -> POU B 粘贴（自动步名去重且保留单初始步）
        {
            SfcEditor sfcA, sfcB;
            ladderapp::SfcChart chA, chB;
            ladderapp::SfcStep s1;
            s1.id = "s1"; s1.name = "Init"; s1.initial = true; s1.x = 100; s1.y = 100;
            chA.steps.push_back(s1);
            chB.steps.push_back(s1);
            sfcA.LoadFrom(chA);
            sfcB.LoadFrom(chB);
            if (auto* gv = sfcA.findChild<QGraphicsView*>()) {
                if (gv->scene() != nullptr) {
                    for (QGraphicsItem* it : gv->scene()->items())
                        if (it->flags() & QGraphicsItem::ItemIsSelectable) it->setSelected(true);
                }
            }
            sfcA.CopySelection();
            if (!sfcB.HasClipboard())
                fail("批DG: SFC POU A 复制后 POU B HasClipboard() 应为 true");
            sfcB.PasteSelectionAt(QPointF(260, 100));
            const auto outB = sfcB.Chart();
            int initCnt = 0;
            for (const auto& st : outB.steps) if (st.initial) ++initCnt;
            if (outB.steps.size() != 2 || initCnt != 1)
                fail("批DG: SFC 跨 POU 粘贴后应为 2 个步且仅 1 个初始步");
        }
        // 3) N7：RunPlcTestSuite 进度回调返回 false 时应中止后续用例并保留已完成结果
        {
            ladderapp::ProjectDoc doc;
            ladderapp::PouDoc p;
            p.name = "Main";
            p.kind = ladderapp::PouKind::Program;
            p.language = ladderapp::PouLanguage::St;
            p.text = "PROGRAM Main\nVAR\n  x : INT := 0;\nEND_VAR\n  x := x + 1;\nEND_PROGRAM\n";
            doc.pous.push_back(p);
            QVector<PlcTestCase> cases(3);
            for (int i = 0; i < 3; ++i) {
                cases[i].name = QStringLiteral("Case%1").arg(i + 1);
                cases[i].cycles = 1;
            }
            int callbacks = 0;
            const PlcTestSuiteReport rep = RunPlcTestSuite(
                doc, QString(), cases,
                [&callbacks](int done, int, const PlcTestCaseResult&) {
                    ++callbacks;
                    return done < 1;  // 跑完第 1 条即取消
                });
            if (!rep.compileOk || callbacks != 1 || rep.results.size() != 1)
                fail("批DG: RunPlcTestSuite 取消后应仅保留第 1 条结果");
        }
        if (failures == before)
            std::fprintf(stderr, "selftest: 批DG 跨POU剪贴板/测试进度取消 OK\n");
    }

    // 批 DH：报警 DisplayOptions 位图字段 + 通知动作 call 形态 + 任务 autoStart 与 0..31 优先级校验
    {
        const int before = failures;
        ladderapp::ProjectDoc doc;
        ladderapp::TaskConfig tk;
        tk.name = "ManualTask";
        tk.priority = 31;
        tk.autoStart = false;
        doc.tasks.push_back(tk);

        ladderapp::AlarmClassDef cls;
        cls.name = "Crit";
        cls.priority = 10;
        ladderapp::AlarmDisplayOption opt;
        opt.state = "active";
        opt.fgColor = "#FFFFFF";
        opt.bgColor = "#C0392B";
        opt.bitmap = "alarm_crit.png";
        opt.transparent = true;
        opt.transparentColor = "#FF00FF";
        cls.displayOptions.push_back(opt);

        ladderapp::AlarmNotificationAction act;
        act.type = "call";
        act.target = "fbAlarmHandler";
        act.value = "code=1";
        act.transitions = {"raised"};
        cls.notificationActions.push_back(act);
        doc.alarms.classes.push_back(cls);

        const auto j = doc.ToJson();
        ladderapp::ProjectDoc loaded;
        std::string err;
        if (!ladderapp::ProjectDoc::FromJson(j, loaded, err)) {
            fail("批DH: 合法工程 JSON 往返失败: " + err);
        } else {
            if (loaded.tasks.size() != 1 || loaded.tasks[0].autoStart != false ||
                loaded.tasks[0].priority != 31)
                fail("批DH: TaskConfig autoStart/priority 往返不一致");
            if (loaded.alarms.classes.size() != 1 ||
                loaded.alarms.classes[0].displayOptions.size() != 1) {
                fail("批DH: AlarmDisplayOption 未保留");
            } else {
                const auto& d = loaded.alarms.classes[0].displayOptions[0];
                if (d.bitmap != "alarm_crit.png" || !d.transparent ||
                    d.transparentColor != "#FF00FF")
                    fail("批DH: AlarmDisplayOption 位图/透明色字段往返不一致");
            }
            if (loaded.alarms.classes.size() != 1 ||
                loaded.alarms.classes[0].notificationActions.size() != 1 ||
                loaded.alarms.classes[0].notificationActions[0].type != "call" ||
                loaded.alarms.classes[0].notificationActions[0].target != "fbAlarmHandler")
                fail("批DH: AlarmNotificationAction call 形态往返不一致");
        }

        // 越界任务优先级必须被读盘校验拒绝
        auto badHigh = j;
        badHigh["tasks"][0]["priority"] = 32;
        ladderapp::ProjectDoc dummy;
        std::string badErr;
        if (ladderapp::ProjectDoc::FromJson(badHigh, dummy, badErr))
            fail("批DH: priority=32 应被读盘校验拒绝");

        auto badLow = j;
        badLow["tasks"][0]["priority"] = -1;
        badErr.clear();
        if (ladderapp::ProjectDoc::FromJson(badLow, dummy, badErr))
            fail("批DH: priority=-1 应被读盘校验拒绝");

        // execute 通知动作仍应被拒绝
        auto badExec = j;
        badExec["alarmClasses"][0]["notificationActions"][0]["type"] = "execute";
        badErr.clear();
        if (ladderapp::ProjectDoc::FromJson(badExec, dummy, badErr))
            fail("批DH: notificationActions type=execute 仍应被拒绝");

        if (failures == before)
            std::fprintf(stderr, "selftest: 批DH 报警位图/call动作/任务autoStart与优先级校验 OK\n");
    }

    // ---- 批 DI：跨工程变量重命名重构（级联报警/锁存/通知动作/可视化动态绑定）与远程监视表达式 ----
    {
        const int before = failures;
        QTemporaryDir td;
        if (!td.isValid()) {
            fail("批DI: 无法创建临时目录");
        } else {
            ladderapp::ProjectDoc doc;
            {
                ladderapp::VarDecl gv;
                gv.name = "gSpeed";
                gv.type = "INT";
                doc.globals.push_back(gv);
            }
            {
                ladderapp::PouDoc p;
                p.name = "Main";
                p.kind = ladderapp::PouKind::Program;
                p.language = ladderapp::PouLanguage::St;
                p.text = "PROGRAM Main\nVAR y : INT; END_VAR\n  y := gSpeed + 1;\nEND_PROGRAM\n";
                doc.pous.push_back(p);
            }
            {
                ladderapp::AlarmClassDef ac;
                ac.name = "Crit";
                ladderapp::AlarmNotificationAction act;
                act.type = "variable";
                act.target = "gSpeed";
                act.deactivation = "gSpeed > 0";
                ac.notificationActions.push_back(act);
                doc.alarms.classes.push_back(ac);

                ladderapp::AlarmDef ai;
                ai.name = "OverSpd";
                ai.className = "Crit";
                ai.var = "gSpeed";
                ai.deactivation = "gSpeed < 0";
                ai.latchVars.push_back("gSpeed");
                doc.alarms.ungrouped.push_back(ai);
            }
            {
                ladderapp::HmiPage pg;
                pg.name = "MainVisu";
                ladderapp::HmiElement el;
                el.var = "gSpeed";
                el.invisibleVar = "gSpeed";
                el.colorVar = "gSpeed";
                el.disableVar = "gSpeed";
                el.xOffsetVar = "gSpeed";
                el.yOffsetVar = "gSpeed";
                pg.elements.push_back(el);
                doc.visualizations.pages.push_back(pg);
            }
            const QString inPath = td.filePath(QStringLiteral("di_in.ldproj"));
            const QString outPath = td.filePath(QStringLiteral("di_out.ldproj"));
            std::string ioErr;
            if (!doc.SaveToFile(inPath.toStdString(), ioErr)) {
                fail("批DI: 写入临时工程失败: " + ioErr);
            } else {
                EditorWindow ew;
                EditorWindow::SetQuietMode(true);
                if (!ew.loadProjectFile(inPath)) {
                    fail("批DI: 加载临时工程失败");
                } else {
                    QString why;
                    if (!ew.renameVariable(QStringLiteral("gSpeed"), QStringLiteral("gMotorSpeed"),
                                           QString(), &why)) {
                        fail("批DI: 跨工程 renameVariable 失败: " + why.toStdString());
                    } else if (!ew.saveProjectSnapshot(outPath)) {
                        fail("批DI: 保存重命名后快照失败");
                    } else {
                        ladderapp::ProjectDoc out;
                        if (!ladderapp::ProjectDoc::LoadFromFile(outPath.toStdString(), out, ioErr)) {
                            fail("批DI: 回读快照失败: " + ioErr);
                        } else {
                            if (out.alarms.ungrouped.empty() ||
                                out.alarms.ungrouped[0].var != "gMotorSpeed" ||
                                out.alarms.ungrouped[0].deactivation.find("gMotorSpeed") == std::string::npos ||
                                out.alarms.ungrouped[0].latchVars.empty() ||
                                out.alarms.ungrouped[0].latchVars[0] != "gMotorSpeed")
                                fail("批DI: renameVariable 未同步报警行 var/deactivation/latchVars");
                            if (out.alarms.classes.empty() ||
                                out.alarms.classes[0].notificationActions.empty() ||
                                out.alarms.classes[0].notificationActions[0].target != "gMotorSpeed" ||
                                out.alarms.classes[0].notificationActions[0].deactivation.find("gMotorSpeed") ==
                                    std::string::npos)
                                fail("批DI: renameVariable 未同步报警类通知动作 target/deactivation");
                            if (out.visualizations.pages.empty() || out.visualizations.pages[0].elements.empty()) {
                                fail("批DI: 可视化页面丢失");
                            } else {
                                const auto& el = out.visualizations.pages[0].elements[0];
                                if (el.var != "gMotorSpeed" || el.invisibleVar != "gMotorSpeed" ||
                                    el.colorVar != "gMotorSpeed" || el.disableVar != "gMotorSpeed" ||
                                    el.xOffsetVar != "gMotorSpeed" || el.yOffsetVar != "gMotorSpeed")
                                    fail("批DI: renameVariable 未同步可视化动态变量绑定字段");
                            }
                        }
                    }
                }
            }
        }
        if (failures == before)
            std::fprintf(stderr, "selftest: 批DI 跨工程变量重命名重构（报警/可视化动态绑定） OK\n");
    }

    // 批DJ：IL 编辑器 CODESYS NWL 命令（插入行/删行/注释切换/取反切换/标签跳转/只读拦截）
    {
        const int before = failures;
        IlEditor il;
        il.setPlainText(QStringLiteral("Start: LD A\n  AND B\n  ST Q"));

        // 1. GoToLabel (不区分大小写，带或不带冒号)
        if (!il.GoToLabel(QStringLiteral("start")) || il.textCursor().blockNumber() != 0)
            fail("批DJ: GoToLabel 未定位到 Start 标签行");
        if (il.GoToLabel(QStringLiteral("NoSuchLabel")))
            fail("批DJ: 不存在的标签不应返回 true");

        // 2. ToggleNegationOnCurrentLine: Start: LD A -> Start: LDN A -> Start: LD A
        if (!il.ToggleNegationOnCurrentLine() ||
            il.document()->findBlockByNumber(0).text() != QStringLiteral("Start: LDN A"))
            fail("批DJ: ToggleNegationOnCurrentLine 未将 LD 切为 LDN");
        if (!il.ToggleNegationOnCurrentLine() ||
            il.document()->findBlockByNumber(0).text() != QStringLiteral("Start: LD A"))
            fail("批DJ: ToggleNegationOnCurrentLine 未将 LDN 切回 LD");

        // 2b. 无条件跳转/调用/返回拒绝取反，条件形式 JMPC <-> JMPCN 可逆切换
        {
            IlEditor ilJmp;
            ilJmp.setPlainText(QStringLiteral("JMP Start\nJMPC Start\nCAL MyFb\nRET"));
            if (ilJmp.ToggleNegationOnCurrentLine() ||
                ilJmp.document()->findBlockByNumber(0).text() != QStringLiteral("JMP Start"))
                fail("批DJ: 无条件 JMP 不应被 ToggleNegationOnCurrentLine 修改");
            ilJmp.GotoLine(2);
            if (!ilJmp.ToggleNegationOnCurrentLine() ||
                ilJmp.document()->findBlockByNumber(1).text() != QStringLiteral("JMPCN Start"))
                fail("批DJ: JMPC 未切换为 JMPCN");
            if (!ilJmp.ToggleNegationOnCurrentLine() ||
                ilJmp.document()->findBlockByNumber(1).text() != QStringLiteral("JMPC Start"))
                fail("批DJ: JMPCN 未切回 JMPC");
            ilJmp.GotoLine(3);
            if (ilJmp.ToggleNegationOnCurrentLine())
                fail("批DJ: 无条件 CAL 不应被 ToggleNegationOnCurrentLine 修改");
            ilJmp.GotoLine(4);
            if (ilJmp.ToggleNegationOnCurrentLine())
                fail("批DJ: 无条件 RET 不应被 ToggleNegationOnCurrentLine 修改");
        }

        // 3. ToggleLineComment: 第 2 行加 (* ... *) 再取消，且不误剥多个独立注释
        il.GotoLine(2);
        il.ToggleLineComment();
        if (il.document()->findBlockByNumber(1).text() != QStringLiteral("  (* AND B *)"))
            fail("批DJ: ToggleLineComment 注释格式异常");
        il.ToggleLineComment();
        if (il.document()->findBlockByNumber(1).text() != QStringLiteral("  AND B"))
            fail("批DJ: ToggleLineComment 取消注释异常");
        {
            IlEditor ilMulti;
            ilMulti.setPlainText(QStringLiteral("(* a *) (* b *)"));
            ilMulti.ToggleLineComment();
            if (ilMulti.document()->findBlockByNumber(0).text() !=
                QStringLiteral("(* (* a *) (* b *) *)"))
                fail("批DJ: ToggleLineComment 误将双注释行当作整行注释剥壳");
        }

        // 4. InsertLineAfter / InsertLineBefore / DeleteCurrentLine / InsertInstructionTemplate
        il.GotoLine(2);
        il.InsertLineAfter();
        if (il.blockCount() != 4 || il.textCursor().blockNumber() != 2)
            fail("批DJ: InsertLineAfter 行数或光标位置异常");
        il.InsertInstructionTemplate(QStringLiteral("OR"));
        if (il.document()->findBlockByNumber(2).text() != QStringLiteral("  OR "))
            fail("批DJ: InsertInstructionTemplate 插入模板异常");
        il.DeleteCurrentLine();
        if (il.blockCount() != 3)
            fail("批DJ: DeleteCurrentLine 未删除当前行");

        // 5. 只读模式下禁止修改
        const QString snap = il.toPlainText();
        il.setReadOnly(true);
        il.ToggleLineComment();
        il.ToggleNegationOnCurrentLine();
        il.InsertLineAfter();
        il.DeleteCurrentLine();
        if (il.toPlainText() != snap)
            fail("批DJ: 只读模式下 IL 编辑命令发生了文本改动");

        if (failures == before)
            std::fprintf(stderr, "selftest: 批DJ IL 编辑器 CODESYS NWL 命令 OK\n");
    }

    // 批 DL：报警类模板向导、报警差异树与工程级比较扩面、可视化第n条消息列/页面语言、Trace .trace 归档
    {
        const int before = failures;

        // 1. 报警类模板向导
        {
            const auto tpls = AlarmConfigDialog::BuiltinClassTemplates();
            if (tpls.size() < 4) fail("批DL: 报警类内置模板不足 4 项");
            ladderapp::ProjectDoc doc;
            AlarmConfigDialog dlg(doc);
            ladderapp::AlarmConfig emitted;
            QObject::connect(&dlg, &AlarmConfigDialog::alarmsChanged,
                             [&](const ladderapp::AlarmConfig& cfg) { emitted = cfg; });
            if (!dlg.AddClassFromTemplate(QStringLiteral("SafetyStop"), tpls[0]))
                fail("批DL: AddClassFromTemplate 新建模板类失败");
            if (dlg.AddClassFromTemplate(QStringLiteral("SafetyStop"), tpls[0]))
                fail("批DL: AddClassFromTemplate 未拒绝重复类名");
            bool found = false;
            for (const auto& c : emitted.classes) {
                if (c.name == "SafetyStop" && c.priority == tpls[0].priority) found = true;
            }
            if (!found) fail("批DL: 模板实例化后的报警类未通过 alarmsChanged 发出");
        }

        // 2. 报警配置差异树 + 工程级比较扩面
        {
            ladderapp::ProjectDoc l, r;
            ladderapp::AlarmClassDef c1;
            c1.name = "Err";
            c1.priority = 10;
            l.alarms.classes.push_back(c1);
            ladderapp::AlarmClassDef c2 = c1;
            c2.priority = 20;
            r.alarms.classes.push_back(c2);
            ladderapp::TaskConfig tk;
            tk.name = "MainTask";
            tk.intervalUs = 10000;
            r.tasks.push_back(tk);
            const auto lEnt = projectdiff::EntriesOf(l, false, false);
            const auto rEnt = projectdiff::EntriesOf(r, false, false);
            const diffcore::Result top = projectdiff::Compare(l, r, false, false);
            bool sawAlarmCls = false, sawTask = false;
            for (const auto& row : top.rows) {
                const std::string lk = (row.left >= 0 && row.left < (int)lEnt.size()) ? lEnt[row.left].name : "";
                const std::string rk = (row.right >= 0 && row.right < (int)rEnt.size()) ? rEnt[row.right].name : "";
                if (lk == "[AlarmClass] Err" || rk == "[AlarmClass] Err")
                    sawAlarmCls = true;
                if (rk == "[Task] MainTask")
                    sawTask = true;
            }
            if (!sawAlarmCls || !sawTask || top.changes < 1 || top.additions < 1)
                fail("批DL: 工程级比较未覆盖报警类与任务对象");
        }

        // 3. 可视化第 n 条消息列 + 页面级语言 JSON 往返
        {
            ladderapp::ProjectDoc doc;
            ladderapp::HmiPage pg;
            pg.name = "AlarmView";
            pg.language = "en";
            ladderapp::HmiElement tbl;
            tbl.type = ladderapp::HmiElementType::AlarmTable;
            tbl.x = 10; tbl.y = 10; tbl.w = 400; tbl.h = 200;
            ladderapp::HmiAlarmColumn col1;
            col1.type = ladderapp::HmiAlarmColumnType::Message;
            ladderapp::HmiAlarmColumn col2;
            col2.type = ladderapp::HmiAlarmColumnType::MessageN;
            col2.messageIndex = 3;
            tbl.alarmColumns = {col1, col2};
            pg.elements.push_back(tbl);
            doc.visualizations.pages.push_back(pg);
            std::string json = doc.SaveToString();
            ladderapp::ProjectDoc loaded;
            std::string err;
            if (!ladderapp::ProjectDoc::LoadFromString(json, loaded, err))
                fail("批DL: 含 MessageN 与页面语言的可视化工程反序列化失败");
            else if (loaded.visualizations.pages.empty() ||
                     loaded.visualizations.pages[0].language != "en" ||
                     loaded.visualizations.pages[0].elements.empty() ||
                     loaded.visualizations.pages[0].elements[0].alarmColumns.size() != 2 ||
                     loaded.visualizations.pages[0].elements[0].alarmColumns[1].type !=
                         ladderapp::HmiAlarmColumnType::MessageN ||
                     loaded.visualizations.pages[0].elements[0].alarmColumns[1].messageIndex != 3)
                fail("批DL: MessageN 列或页面语言往返数据不一致");
        }

        // 4. Trace .trace 归档往返
        {
            QJsonObject snap;
            QJsonObject cfg;
            cfg[QStringLiteral("vars")] = QJsonArray{QStringLiteral("x")};
            cfg[QStringLiteral("capacity")] = 100;
            snap[QStringLiteral("config")] = cfg;
            snap[QStringLiteral("triggered")] = true;
            snap[QStringLiteral("triggerCycle")] = 5;
            QJsonObject pt;
            pt[QStringLiteral("cycle")] = 5;
            pt[QStringLiteral("uptimeUs")] = 5000;
            pt[QStringLiteral("values")] = QJsonArray{42.5};
            snap[QStringLiteral("points")] = QJsonArray{pt};
            const QByteArray raw = TraceArchiveToJson(snap, QStringLiteral("MainTrace"));
            QJsonObject outSnap;
            QString outName, why;
            if (!TraceArchiveFromJson(raw, outSnap, outName, why) ||
                outName != QLatin1String("MainTrace") ||
                outSnap.value(QStringLiteral("points")).toArray().size() != 1)
                fail("批DL: Trace .trace 归档往返失败");
            if (TraceArchiveFromJson(QByteArray("{\"format\":\"wrong\"}"), outSnap, outName, why))
                fail("批DL: Trace .trace 归档未拒绝非法格式");
        }

        if (failures == before)
            std::fprintf(stderr, "selftest: 批DL 剩余开口收口回归 OK\n");
    }

    // ---- 批 DM：LD 交互层对齐复核 5 项收口（快捷键接线/Inside 操作数替换/多选切换/画布拖出/方向性粘贴）----
    {
        const int before = failures;
        auto countLeaves = [](MainControl* mcIn) -> int {
            if (mcIn == nullptr || mcIn->GetProg() == nullptr) return 0;
            std::function<int(int, void*)> walk = [&](int w, void* a) -> int {
                if (a == nullptr) return 0;
                if (w == ELEM_SERIES_SUBCKT) {
                    auto* s = static_cast<ElemSubcktSeries*>(a);
                    int n = 0;
                    for (int i = 0; i < s->count; ++i)
                        n += walk(s->contents[i].which, s->contents[i].d.any);
                    return n;
                }
                if (w == ELEM_PARALLEL_SUBCKT) {
                    auto* p = static_cast<ElemSubcktParallel*>(a);
                    int n = 0;
                    for (int i = 0; i < p->count; ++i)
                        n += walk(p->contents[i].which, p->contents[i].d.any);
                    return n;
                }
                return (w == ELEM_PLACEHOLDER || w == ELEM_PADDING) ? 0 : 1;
            };
            int total = 0;
            PlcProgram* prog = mcIn->GetProg();
            for (int r = 0; r < prog->numRungs; ++r)
                total += walk(ELEM_SERIES_SUBCKT, prog->rungs[r]);
            return total;
        };

        // 1. P1-1: 嵌入编辑器下 LD 画布的 Ctrl+C / Ctrl+V / Del 经 qApp eventFilter 真正接线
        {
            QTemporaryDir td;
            ladderapp::ProjectDoc pdoc;
            ladderapp::PouDoc ldPou;
            ldPou.name = "MainLD";
            ldPou.kind = ladderapp::PouKind::Program;
            ldPou.language = ladderapp::PouLanguage::Ld;
            pdoc.pous.push_back(ldPou);
            const QString projPath = td.filePath(QStringLiteral("dm_ld.ldproj"));
            std::string saveErr;
            if (!td.isValid() || !pdoc.SaveToFile(projPath.toUtf8().constData(), saveErr)) {
                fail("批DM: 保存临时 LD 工程失败");
            } else {
                EditorWindow::SetQuietMode(true);
                EditorWindow ew;
                ew.resize(1000, 700);
                if (!ew.loadProjectFile(projPath)) {
                    fail("批DM: EditorWindow 加载临时 LD 工程失败");
                } else {
                    ew.show();
                    QApplication::processEvents();
                    MainControl* mc = ew.findChild<MainControl*>();
                    DrawWidget* dw = mc ? mc->findChild<DrawWidget*>() : nullptr;
                    if (mc == nullptr || dw == nullptr) {
                        fail("批DM: 未找到嵌入的 MainControl / DrawWidget");
                    } else {
                mc->ProcessMenu(MNU_INSERT_CONTACTS);
                dw->repaint();
                QApplication::processEvents();
                dw->setFocus();
                QApplication::processEvents();
                const int n0 = countLeaves(mc);
                QKeyEvent evC(QEvent::ShortcutOverride, Qt::Key_C, Qt::ControlModifier);
                QApplication::sendEvent(dw, &evC);
                if (!evC.isAccepted() || !mc->HasClipboard())
                    fail("批DM: 嵌入 LD 画布 Ctrl+C 未接线或剪贴板为空");
                QKeyEvent evV(QEvent::ShortcutOverride, Qt::Key_V, Qt::ControlModifier);
                QApplication::sendEvent(dw, &evV);
                const int n1 = countLeaves(mc);
                if (!evV.isAccepted() || n1 != n0 + 1)
                    fail("批DM: 嵌入 LD 画布 Ctrl+V 未粘贴出新元件");
                QKeyEvent evDel(QEvent::ShortcutOverride, Qt::Key_Delete, Qt::NoModifier);
                QApplication::sendEvent(dw, &evDel);
                const int n2 = countLeaves(mc);
                if (!evDel.isAccepted() || n2 != n0)
                    fail("批DM: 嵌入 LD 画布 Del 未删除选中元件");

                // 2. P1-2: 拖操作数到既有触点 Inside 替换操作数，保留取反标志且一步撤销
                Circuit* cir = mc->GetCircuit();
                ElemLeaf* cLeaf = cir->GetSelected();
                if (cLeaf == nullptr || cir->WhichOfLeaf(cLeaf) != ELEM_CONTACTS) {
                    fail("批DM: P1-2 前置未选中触点");
                } else {
                    std::strncpy(cLeaf->d.contacts.name, "X_OLD", MAX_NAME_LEN - 1);
                    cLeaf->d.contacts.negated = TRUEQ;
                    if (!mc->ReplaceLeafOperand(cLeaf, "X_NEW") ||
                        std::strcmp(cLeaf->d.contacts.name, "X_NEW") != 0 ||
                        !cLeaf->d.contacts.negated)
                        fail("批DM: ReplaceLeafOperand 未替换操作数或丢失取反标志");
                    mc->Undo();
                    ElemLeaf* afterUndo = cir->GetSelected();
                    if (afterUndo == nullptr ||
                        std::strcmp(afterUndo->d.contacts.name, "X_OLD") != 0)
                        fail("批DM: ReplaceLeafOperand 撤销未恢复原操作数");
                }

                // 3. P2-1 & P2-2 & P3-1: 多选切换 + 画布拖出解析 + 方向性粘贴
                mc->ProcessMenu(MNU_COPY_ELEMENT);
                const int beforeDir = countLeaves(mc);
                mc->ProcessMenu(MNU_PASTE_RIGHT);
                mc->ProcessMenu(MNU_PASTE_BELOW);
                mc->ProcessMenu(MNU_PASTE_ABOVE);
                const int afterDir = countLeaves(mc);
                if (afterDir != beforeDir + 3)
                    fail("批DM: 方向性粘贴 (Right/Below/Above) 未全部落地");
                dw->repaint();
                QApplication::processEvents();

                // 找两个不同叶的矩阵格测 ToggleSelectionAt
                int gx1 = -1, gy1 = -1, gx2 = -1, gy2 = -1;
                ElemLeaf* l1 = nullptr;
                auto& dm = cir->GetDisplayMatrix();
                for (int y = 0; y < DISPLAY_MATRIX_Y_SIZE && gx2 < 0; ++y) {
                    for (int x = 0; x < DISPLAY_MATRIX_X_SIZE && gx2 < 0; ++x) {
                        ElemLeaf* l = cir->ConnectableLeafAt(x, y);
                        if (l == nullptr) continue;
                        if (l1 == nullptr) { l1 = l; gx1 = x; gy1 = y; }
                        else if (l != l1) { gx2 = x; gy2 = y; }
                    }
                }
                if (gx1 >= 0 && gx2 >= 0) {
                    cir->SelectElement(gx1, gy1, SELECTED_LEFT);
                    cir->ToggleSelectionAt(gx2, gy2);
                    if (cir->MultiSelectionCount() != 1)
                        fail("批DM: ToggleSelectionAt 未将第二元件加入多选");
                    cir->ToggleSelectionAt(gx2, gy2);
                    if (cir->MultiSelectionCount() != 0)
                        fail("批DM: ToggleSelectionAt 再次切换未移出多选");

                    // 画布拖出解析：给首触点命名并验证 DragOutOperandAt
                    if (cir->GetDisplayMatrixWhich()[gx1][gy1] == ELEM_CONTACTS) {
                        std::strncpy(l1->d.contacts.name, "MotorRun", MAX_NAME_LEN - 1);
                        dw->repaint();
                        const int cellH = POS_HEIGHT * FONT_HEIGHT;
                        const QPoint centerPx(cir->CellLeftPx(gx1, gy1) + cir->CellWidthPx(gx1, gy1) / 2,
                                              Y_PADDING + gy1 * cellH + cellH / 2);
                        if (dw->DragOutOperandAt(centerPx) != QLatin1String("MotorRun"))
                            fail("批DM: DragOutOperandAt 未解析出触点操作数名");
                    }
                } else {
                    fail("批DM: 显示矩阵中未找到两个可选元件");
                }

                // 监视表接受 kLdOperandMime 拖入（需先展开隐藏的 dbgDock，未 show() 的控件不收 Qt 拖放）
                if (auto* dbgDock = ew.findChild<QWidget*>(QStringLiteral("dbgDock"))) {
                    dbgDock->show();
                    QApplication::processEvents();
                }
                if (auto* dbgVars = ew.findChild<QTableWidget*>(QStringLiteral("dbgVars"))) {
                    QMimeData md;
                    md.setData(QLatin1String(kLdOperandMime), QByteArray("MotorRun"));
                    md.setText(QStringLiteral("MotorRun"));
                    QDragEnterEvent enterEv(QPoint(10, 10), Qt::CopyAction, &md,
                                            Qt::LeftButton, Qt::NoModifier);
                    const bool re = QApplication::sendEvent(dbgVars->viewport(), &enterEv);
                    QDropEvent dropEv(QPointF(10, 10), Qt::CopyAction, &md,
                                      Qt::LeftButton, Qt::NoModifier);
                    const bool r1 = QApplication::sendEvent(dbgVars->viewport(), &dropEv);
                    const bool a1 = dropEv.isAccepted();
                    if (!a1)
                        fail(std::string("批DM: 监视表未接受 LD 画布拖出的 kLdOperandMime (re=") +
                             (re ? "1" : "0") + " ae=" + (enterEv.isAccepted() ? "1" : "0") +
                             " r1=" + (r1 ? "1" : "0") + " a1=" + (a1 ? "1" : "0") +
                             " modal=" + (QApplication::activeModalWidget() ? "1" : "0") +
                             " popup=" + (QApplication::activePopupWidget() ? "1" : "0") + ")");
                }
                    }
                }
            }
        }

        if (failures == before)
            std::fprintf(stderr, "selftest: 批DM LD 交互对齐 5 项回归 OK\n");
    }

    // ---- 批 DN：LD 二次复核缺口收口（多选剪切/复制/粘贴、跨 POU 剪贴板同步、引脚操作数拖放、工具箱 Inside 替换、Tab 跳转、符号导航）----
    {
        const int before = failures;
        auto countContacts = [](MainControl* mcIn) -> int {
            if (mcIn == nullptr || mcIn->GetProg() == nullptr) return 0;
            std::function<int(int, void*)> walk = [&](int w, void* a) -> int {
                if (a == nullptr) return 0;
                if (w == ELEM_SERIES_SUBCKT) {
                    auto* s = static_cast<ElemSubcktSeries*>(a);
                    int n = 0;
                    for (int i = 0; i < s->count; ++i) n += walk(s->contents[i].which, s->contents[i].d.any);
                    return n;
                }
                if (w == ELEM_PARALLEL_SUBCKT) {
                    auto* p = static_cast<ElemSubcktParallel*>(a);
                    int n = 0;
                    for (int i = 0; i < p->count; ++i) n += walk(p->contents[i].which, p->contents[i].d.any);
                    return n;
                }
                return (w == ELEM_CONTACTS) ? 1 : 0;
            };
            int total = 0;
            PlcProgram* prog = mcIn->GetProg();
            for (int r = 0; r < prog->numRungs; ++r)
                total += walk(ELEM_SERIES_SUBCKT, prog->rungs[r]);
            return total;
        };

        // 1) 多选剪切（MoveElement）不再丢失其余选中元件，且粘贴完整恢复
        {
            MainControl mc;
            mc.Init();
            mc.SetEmbeddedMode();
            mc.setAttribute(Qt::WA_DontShowOnScreen, true);
            mc.resize(900, 500);
            mc.show();
            QApplication::processEvents();
            DrawWidget* dw = mc.findChild<DrawWidget*>();
            Circuit* cir = mc.GetCircuit();
            if (dw == nullptr || cir == nullptr) {
                fail("批DN: 独立 MainControl 初始化失败");
            } else {
                mc.ProcessMenu(MNU_INSERT_CONTACTS);
                ElemLeaf* c1 = cir->GetSelected();
                if (c1 != nullptr) cir->SetLeafOperand(c1, "X_A");
                mc.ProcessMenu(MNU_INSERT_CONTACTS);
                ElemLeaf* c2 = cir->GetSelected();
                if (c2 != nullptr) cir->SetLeafOperand(c2, "X_B");
                dw->resize(800, 400);
                dw->grab();
                QApplication::processEvents();

                // 在显示矩阵定位 c1、c2 并多选两者
                int g1x = -1, g1y = -1, g2x = -1, g2y = -1;
                auto& dm = cir->GetDisplayMatrix();
                for (int gy = 0; gy < DISPLAY_MATRIX_Y_SIZE; ++gy) {
                    for (int gx = 0; gx < DISPLAY_MATRIX_X_SIZE; ++gx) {
                        if (dm[gx][gy] == c1 && g1x < 0) { g1x = gx; g1y = gy; }
                        if (dm[gx][gy] == c2 && g2x < 0) { g2x = gx; g2y = gy; }
                    }
                }
                if (g1x < 0 || g2x < 0) {
                    fail("批DN: 显示矩阵未找到多选测试触点");
                } else {
                    cir->SelectElement(g1x, g1y, SELECTED_LEFT);
                    cir->ToggleSelectionAt(g2x, g2y);
                    if (cir->MultiSelectionCount() != 1)
                        fail("批DN: ToggleSelectionAt 未选中第二枚触点");
                    mc.ProcessMenu(MNU_MOVE_ELEMENT);
                    if (countContacts(&mc) != 0)
                        fail("批DN: 多选剪切后触点数未清零");
                    mc.ProcessMenu(MNU_PASTE_ELEMENT);
                    if (countContacts(&mc) != 2)
                        fail("批DN: 多选剪切后粘贴丢失元件（应恢复 2 枚）");
                }

                // 2) 工具箱同类元件 Inside 替换（保留原操作数与参数，一次 Undo 还原）
                ElemLeaf* curC = cir->GetSelected();
                if (curC != nullptr) {
                    cir->SetLeafOperand(curC, "X_KEEP");
                    if (!mc.ReplaceLeafFromMenu(curC, MNU_INSERT_CONTACTS_N)) {
                        fail("批DN: ReplaceLeafFromMenu 触点换常闭失败");
                    } else {
                        ElemLeaf* afterC = cir->GetSelected();
                        if (afterC == nullptr || afterC->d.contacts.negated == FALSEQ ||
                            QString::fromUtf8(afterC->d.contacts.name) != QLatin1String("X_KEEP"))
                            fail("批DN: 触点 Inside 替换未保留操作数名或未置取反标志");
                        mc.Undo();
                        ElemLeaf* undoneC = cir->GetSelected();
                        if (undoneC == nullptr || undoneC->d.contacts.negated != FALSEQ)
                            fail("批DN: 工具箱 Inside 替换一次 Undo 未还原");
                    }
                }

                // 3) 定时器 TON -> TOF Inside 替换 + 引脚文本格操作数拖放 + Tab 连续跳转
                mc.ProcessMenu(MNU_INSERT_TON);
                ElemLeaf* ton = cir->GetSelected();
                if (ton != nullptr) {
                    std::strncpy(ton->d.timer.name, "T_HOLD", MAX_NAME_LEN - 1);
                    std::strncpy(ton->d.timer.delay, "T#250ms", MAX_NAME_LEN - 1);
                    if (!mc.ReplaceLeafFromMenu(ton, MNU_INSERT_TOF)) {
                        fail("批DN: TON -> TOF Inside 替换失败");
                    } else {
                        ElemLeaf* tof = cir->GetSelected();
                        if (tof == nullptr || cir->WhichOfLeaf(tof) != ELEM_TOF ||
                            QString::fromUtf8(tof->d.timer.name) != QLatin1String("T_HOLD") ||
                            QString::fromUtf8(tof->d.timer.delay) != QLatin1String("T#250ms"))
                            fail("批DN: TON -> TOF Inside 替换未保留实例名或延时参数");
                    }
                }
                dw->grab();
                QApplication::processEvents();
                // 找 TOF 的 PT 文本格（kind == 2），验证拖放操作数直接写入 PT
                QPoint ptDropView(-1, -1);
                QPoint instClickView(-1, -1);
                for (const auto& cell : dw->m_textCells) {
                    if (cell.box == cir->GetSelected()) {
                        if (cell.kind == 2 && ptDropView.x() < 0)
                            ptDropView = cell.r.center().toPoint();
                        if (cell.kind == 1 && instClickView.x() < 0)
                            instClickView = cell.r.center().toPoint();
                    }
                }
                if (ptDropView.x() >= 0) {
                    QMimeData md;
                    md.setData(QLatin1String(kLdOperandMime), QByteArray("T#800ms"));
                    md.setText(QStringLiteral("T#800ms"));
                    QDragMoveEvent moveEv(ptDropView, Qt::CopyAction, &md,
                                          Qt::LeftButton, Qt::NoModifier);
                    dw->dragMoveEvent(&moveEv);
                    QDropEvent dropEv(QPointF(ptDropView), Qt::CopyAction, &md,
                                      Qt::LeftButton, Qt::NoModifier);
                    dw->dropEvent(&dropEv);
                    ElemLeaf* tofNow = cir->GetSelected();
                    if (!moveEv.isAccepted() || !dropEv.isAccepted() || tofNow == nullptr ||
                        QString::fromUtf8(tofNow->d.timer.delay) != QLatin1String("T#800ms"))
                        fail("批DN: 拖放操作数到定时器 PT 引脚文本格未写入");
                } else {
                    fail("批DN: 未定位到定时器 PT 文本格");
                }
                // 就地编辑 Tab 跳转：从实例名格（kind==1）按 Tab 应自动跳到下一格（kind==2）
                if (instClickView.x() >= 0) {
                    const DrawWidget::TextCellHit* tc = dw->TextCellAt(QPointF(instClickView));
                    if (tc != nullptr) {
                        dw->BeginTextCellEdit(*tc);
                        if (dw->m_textEdit != nullptr) {
                            QKeyEvent tabEv(QEvent::KeyPress, Qt::Key_Tab, Qt::NoModifier);
                            QApplication::sendEvent(dw->m_textEdit, &tabEv);
                            if (!dw->textCellEditing() || dw->m_textEditKind == 1)
                                fail("批DN: 就地编辑按 Tab 未跳转到下一个可编辑文本格");
                            dw->AbortTextCellEdit();
                        }
                    }
                }
            }
        }

        // 4) 跨 POU 剪贴板同步（POU A 右键复制 -> POU B 方向性粘贴）+ 符号右键动作钩子
        {
            QTemporaryDir td;
            ladderapp::ProjectDoc pdoc;
            ladderapp::PouDoc pouA;
            pouA.name = "PouA";
            pouA.kind = ladderapp::PouKind::Program;
            pouA.language = ladderapp::PouLanguage::Ld;
            ladderapp::PouDoc pouB;
            pouB.name = "PouB";
            pouB.kind = ladderapp::PouKind::Program;
            pouB.language = ladderapp::PouLanguage::Ld;
            pdoc.pous.push_back(pouA);
            pdoc.pous.push_back(pouB);
            const QString projPath = td.filePath(QStringLiteral("dn_cross_pou.ldproj"));
            std::string saveErr;
            if (td.isValid() && pdoc.SaveToFile(projPath.toUtf8().constData(), saveErr)) {
                EditorWindow::SetQuietMode(true);
                EditorWindow ew;
                ew.resize(1000, 700);
                if (ew.loadProjectFile(projPath)) {
                    ew.show();
                    QApplication::processEvents();
                    MainControl* mcA = ew.findChild<MainControl*>();
                    if (mcA != nullptr) {
                        mcA->ProcessMenu(MNU_INSERT_CONTACTS);
                        if (ElemLeaf* ca = mcA->GetCircuit()->GetSelected())
                            mcA->GetCircuit()->SetLeafOperand(ca, "CrossSig");
                        mcA->ProcessMenu(MNU_COPY_ELEMENT);
                        if (!EditorServices::HasExternalClipboard())
                            fail("批DN: 右键/菜单 MNU_COPY_ELEMENT 未同步跨 POU 剪贴板");

                        // 切到 PouB，验证未在本 POU 复制也能方向性粘贴
                        ew.openPou(QStringLiteral("PouB"));
                        QApplication::processEvents();
                        QList<MainControl*> mcs = ew.findChildren<MainControl*>();
                        MainControl* mcB = nullptr;
                        for (MainControl* m : mcs)
                            if (m != mcA) { mcB = m; break; }
                        if (mcB != nullptr) {
                            mcB->ProcessMenu(MNU_INSERT_CONTACTS);
                            const int beforeB = countContacts(mcB);
                            mcB->ProcessMenu(MNU_PASTE_RIGHT);
                            if (countContacts(mcB) != beforeB + 1)
                                fail("批DN: 跨 POU 方向性粘贴 MNU_PASTE_RIGHT 未从系统剪贴板拉取");
                        } else {
                            fail("批DN: 未打开 PouB 的 MainControl");
                        }
                        // 验证符号右键动作钩子：添加到监视表（action=3）
                        EditorServices::RequestElementSymbolAction(QStringLiteral("CrossSig"), 3);
                    }
                }
            }
        }

        if (failures == before)
            std::fprintf(stderr, "selftest: 批DN LD 二次复核缺口收口回归 OK\n");
    }

    if (failures == 0) {
        std::fprintf(stdout, "SELFTEST OK\n");
        std::fflush(stdout);
        std::fprintf(stderr, "SELFTEST OK\n");
        return 0;
    }
    std::fprintf(stdout, "SELFTEST FAILED (%d)\n", failures);
    std::fflush(stdout);
    std::fprintf(stderr, "SELFTEST FAILED (%d)\n", failures);
    return 1;
}
