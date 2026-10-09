#include "SelfTest.h"

#include <QApplication>   // 拖放自检：事件直接投递（无需 show）
#include <QDropEvent>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMimeData>
#include <QTemporaryDir>
#include <cstdio>
#include <cstdlib>
#include <functional>   // 拖放自检：递归数元件
#include <string>
#include <nlohmann/json.hpp>

#include "EsiImportDialog.h"
#include "SfcEditor.h"
#include "circuit.h"      // 拖放自检：Circuit（选中态判定）
#include "drawwindow.h"   // 拖放/带电视图自检：DrawWidget
#include "export.h"
#include "maincontrols.h"
#include "simulate.h"     // 监视快照自检：Simulate
#include "ladderapp/common/ProjectDoc.hpp"
#include "ladderapp/common/IrModel.hpp"
#include "ladderapp/iec/SfcModel.hpp"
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
