#include "SelfTest.h"

#include <QApplication>   // 拖放自检：事件直接投递（无需 show）
#include <QDropEvent>
#include <QFile>
#include <QGraphicsView>
#include <QJsonDocument>
#include <QKeyEvent>
#include <QJsonObject>
#include <QMimeData>
#include <QPainter>
#include <QTemporaryDir>
#include <cstdio>
#include <cstdlib>
#include <functional>   // 拖放自检：递归数元件
#include <string>
#include <nlohmann/json.hpp>

#include "EsiImportDialog.h"
#include "FbdEditor.h"
#include "CfcEditor.h"   // 写值格判据（CfcEditor::WritableOperandName 是静态纯函数）
#include "PouDeclPane.h"   // 接口 ST 编辑器自检（case 5t）：Decl()->isHidden()
#include "PrintPaginate.h"   // print/export pagination (pure maths; case 5l)
#include "SfcEditor.h"
#include "EditorSettings.h"   // SFC 画布几何那六个数（case 5a2c 的选项判据）
#include "StPouEditor.h"   // 接口/普通 POU 的 ST 分栏编辑器往返（case 5t）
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
#include "ladderapp/iec/SfcModel.hpp"
#include "ladderapp/iec/SfcCompiler.hpp"   // SfcStepActivationVarName (置步槽名契约)
#include "ladderapp/iec/FbdModel.hpp"
#include "ladderapp/iec/FbdCompiler.hpp"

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
            if (sim3 == nullptr || q1 == nullptr || q2 == nullptr) {
                fail("监视着色自检：专用两梯级未搭起来（找不到 Simulate/线圈叶）");
            } else {
                sim3->PushMonitorValues({{"ldIn1", 0}}, {});
                if (!q2->poweredAfter)
                    fail("监视着色自检：ldIn1=0 时常闭触点应导通（ldQ2 通电），poweredAfter=0");
                else if (q1->poweredAfter)
                    fail("监视着色自检：ldIn1=0 时常开触点应断开（ldQ1 失电），poweredAfter=1");
                else
                    std::fprintf(stderr, "selftest: 在线监视常闭/常开着色（输入 0）OK\n");
                sim3->PushMonitorValues({{"ldIn1", 1}}, {});
                if (!q1->poweredAfter)
                    fail("监视着色自检：ldIn1=1 时常开触点应导通（ldQ1 通电），poweredAfter=0");
                else if (q2->poweredAfter)
                    fail("监视着色自检：ldIn1=1 时常闭触点应断开（ldQ2 失电），poweredAfter=1");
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
            // 页不进键表：左 3 个 item 只出 2 条 E: 键，再加 2 条 C: 键
            if (le.size() != 4) fail("回写：CFC 键表条数不对（页不该进表）");
            bool pageIn = false;
            for (const auto& e : le) if (e.kind == 'E' && e.index == 0) pageIn = true;
            if (pageIn) fail("回写：CFC 的页被算进了键表");
            if (re.size() != 4 || le[3].kind != 'C')
                fail("回写：CFC 连线键表走法不对");

            diffcore::Result cr = diffcore::Compare(
                std::vector<std::string>{ le[0].key, le[1].key, le[2].key, le[3].key },
                std::vector<std::string>{ re[0].key, re[1].key, re[2].key, re[3].key });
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
