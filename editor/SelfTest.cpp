#include "SelfTest.h"

#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <nlohmann/json.hpp>

#include "EsiImportDialog.h"
#include "SfcEditor.h"
#include "export.h"
#include "maincontrols.h"
#include "ladderapp/common/ProjectDoc.hpp"
#include "ladderapp/common/IrModel.hpp"
#include "ladderapp/iec/SfcModel.hpp"

namespace {

using nlohmann::json;

QJsonObject JsonToQJsonObject(const json& j)
{
    return QJsonDocument::fromJson(
               QString::fromStdString(j.dump()).toUtf8()).object();
}

// 最小可编译梯形图工程（形状与 test/ladder_ir_test.cpp 的 Circuit JSON 一致）：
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
    //    转换优先级 (PRIORITY := n) 是编辑器可写字段，图元层与 JSON 层都得活下来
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
        SfcScene scene;
        scene.LoadChart(src);
        const ladderapp::SfcChart got = scene.Chart();
        if (got.transitions.size() != 2 || got.transitions[0].priority != 2 ||
            got.transitions[1].priority != 0)
            fail("SfcScene 往返丢失转换优先级");
        if (got.transitions.empty() ||
            got.transitions[0].from != std::vector<std::string>{"s0"} ||
            got.transitions[0].to != std::vector<std::string>{"s1"})
            fail("SfcScene 往返丢失转换端点");
        std::string serr;
        ladderapp::SfcChart viaJson;
        if (!ladderapp::SfcFromJson(ladderapp::SfcToJson(got), viaJson, serr) ||
            viaJson.transitions[0].priority != 2)
            fail("SFC JSON 往返丢失转换优先级: " + serr);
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
