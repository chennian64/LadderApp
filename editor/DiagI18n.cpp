// 诊断短语词表（方案 B 显示端英文化，2026-10-12）：
// key（中文短语）取自 stengine/ieccore/irvm/runtime/common 诊断字面量的
// 频次挖掘（工具产物 build/diag_frags.tsv；约 150 短语覆盖约 89 percent distinct 片段）。
// en 译文在 editor/i18n/app_en.ts 的 "Diag" context——与 kPhrases 由同一份
// 生成脚本驱动（build/gen_diag_i18n.py），手工改动必须同步两处。
// 运行期按 key 长度降序逐短语替换（长短语先命中）；zh 模式查不到译文
// → 空表直通，原文返回（恒等零影响）。
#include "DiagI18n.h"

#include <QCoreApplication>
#include <QPair>
#include <QVector>

#include <algorithm>

namespace {

const char* const kPhrases[] = {
    "未在变量表声明",
    "未声明变量",
    "，不是 FB 实例，不能调用方法",
    "重复的类型定义",
    "参数号 parameterNumber",
    "轴号 axisId",
    "VAR_IN_OUT 形参",
    "需要 1 个实参",
    "没有形参",
    "中没有成员",
    "没有成员",
    "未绑过程数据",
    "不填按 ST",
    "WSAStartup 失败",
    "绑定端口",
    "常量表达式",
    "不受支持",
    "不支持",
    "不是 FB 实例",
    "内部错误",
    "内建函数",
    "无返回值",
    "实数字面量",
    "枚举值名",
    "未标注类型",
    "超出范围",
    "扫描周期",
    "错误码",
    "变量表",
    "成员名",
    "的子图",
    "的个数",
    "必须是",
    "不一致",
    "DREF 的参数",
    "FB 实例",
    "泛型类型",
    "结构体",
    "基类",
    "类型定义",
    "初始步",
    "宏步",
    "伺服",
    "驱动器",
    "操作数",
    "已存在",
    " 的类型 ",
    " 与 ",
    " 是 ",
    " 个",
    "读取",
    "变量",
    "不能",
    "类型",
    "实参",
    "必须",
    "没有",
    "工程",
    "失败",
    "声明",
    "字节",
    "形参",
    "支持",
    "缺少",
    "输入",
    "成员",
    "设备",
    "字符",
    "需要",
    "目标",
    "任务",
    "数据",
    "范围",
    "数组",
    "方法",
    "不是",
    "枚举",
    "执行",
    "重复",
    "运行",
    "错误",
    "动作",
    "转换",
    "从站",
    "实例",
    "可用",
    "无法",
    "输出",
    "收到",
    "存在",
    "非法",
    "应为",
    "常量",
    "实现",
    "超出",
    "端口",
    "应答",
    "字面",
    "引用",
    "标签",
    "启动",
    "文件",
    "未知",
    "不在",
    "轴号",
    "元素",
    "结构",
    "只有",
    "参数",
    "属性",
    "只能",
    "函数",
    "越界",
    "容量",
    "无效",
    "连接",
    "命令",
    "配置",
    "强制",
    "状态",
    "返回",
    "条件",
    "访问",
    "停止",
    "名字",
    "保持",
    "期望",
    "结果",
    "驱动",
    "装载",
    "编译",
    "一个",
    "地址",
    "周期",
    "断点",
    "末尾",
    "复位",
    "通道",
    "解释",
    "协议",
    "语言",
    "轴组",
    "宽度",
    "不填",
    "服务",
    "程序",
    "节点",
    "命名",
    "指令",
    "拒绝",
    "写入",
    "超过",
    "汇编",
    "位宽",
    "给了",
    "绑定",
    "时间",
    "用于",
    "显式",
    "请写",
    "警告",
    "接受",
    "展开",
    "网络",
    "同一",
    "不符",
    "一致",
    "映射",
    "闭合",
    "上限",
    "要求",
    "超时",
    "限定",
    "完成",
    "这里",
    "继承",
    "包含",
    "修改",
    "过短",
    "位号",
    "诊断",
    "监听",
    "实际",
    "确认",
    "链路",
    "调用",
    "赋值",
    "位置",
    "使用",
    "初始",
    "大小",
    "长度",
    "句柄",
    "路径",
    "名称",
    "编号",
    "索引",
    "模式",
    "线程",
    "优先级",
    "内存",
    "版本",
    "值",
    "步",
    "读",
    "写",
};

QVector<QPair<QString, QString>> BuildTable()
{
    QVector<QPair<QString, QString>> table;
    for (const char* zh : kPhrases) {
        const QString key = QString::fromUtf8(zh);
        const QString en = QCoreApplication::translate("Diag", zh);
        if (en == key) continue;   // 未命中（zh 模式/未装 qm）→ 该短语不替换
        table.append({key, en});
    }
    // 长短语优先：先替换"未声明变量"再轮到"声明"
    std::sort(table.begin(), table.end(),
              [](const QPair<QString, QString>& a, const QPair<QString, QString>& b) {
                  return a.first.size() > b.first.size();
              });
    return table;
}

}  // namespace

QString DiagI18n::Translate(const QString& msg)
{
    static const QVector<QPair<QString, QString>> table = BuildTable();
    if (table.isEmpty() || msg.isEmpty()) return msg;
    // 快速通道：不含 CJK 的文本（en 侧 tr() 串）无需逐短语扫描
    bool hasCjk = false;
    for (const QChar& c : msg) {
        const ushort u = c.unicode();
        if (u >= 0x4E00 && u <= 0x9FFF) { hasCjk = true; break; }
    }
    if (!hasCjk) return msg;

    QString out = msg;
    for (const auto& p : table) out.replace(p.first, p.second);
    // 全角标点 → ASCII（zh 模式走不到这里：table 为空已提前返回）
    out.replace(QChar(0xFF1A), QLatin1String(": "));    // ：
    out.replace(QChar(0xFF1B), QLatin1String("; "));    // ；
    out.replace(QChar(0xFF0C), QLatin1String(", "));    // ，
    out.replace(QChar(0xFF08), QLatin1String(" ("));    // （
    out.replace(QChar(0xFF09), QLatin1String(")"));     // ）
    out.replace(QChar(0x3001), QLatin1String(", "));    // 、
    while (out.contains(QLatin1String("  ")))
        out.replace(QLatin1String("  "), QLatin1String(" "));
    return out;
}
