#include "ldmetrics.h"
#include "export.h"     // LdMetricsGetActive 的导出声明（C ABI）
#include <QFont>
#include <QFontMetrics>
#include <QString>
#include <cstdio>

const LdMetrics& LdMetricsActive()
{
    // 今天恒等于编译期默认值；P7 字体实测接管后改这个实例（函数局部静态，
    // 首调线程安全），全部消费点不用再动。
    static const LdMetrics active = kLdMetricsDefault;
    return active;
}

LdMetrics LdMetricsMeasure(const QFont& f)
{
    const QFontMetrics fm(f);
    LdMetrics m = kLdMetricsDefault;
    m.fontWidth  = fm.horizontalAdvance(QChar('0'));
    m.fontHeight = fm.height();
    return m;
}

void LdMetricsReportFontOnce(const QFont& f)
{
    static bool reported = false;
    if(reported) return;
    reported = true;
    const LdMetrics m = LdMetricsMeasure(f);
    const bool match = (m.fontWidth  == kLdMetricsDefault.fontWidth)
                    && (m.fontHeight == kLdMetricsDefault.fontHeight);
    std::fprintf(stderr,
        "[ldmetrics] canvas font '%s' px=%d: measured W=%d H=%d, active W=%d H=%d%s\n",
        f.family().toUtf8().constData(), f.pixelSize(),
        m.fontWidth, m.fontHeight,
        kLdMetricsDefault.fontWidth, kLdMetricsDefault.fontHeight,
        match ? " (match)"
              : "  ** mismatch: layout keeps the constants until P7 **");
}

// --shot 探针用：把"库内当前生效值"摊平成 int 序列（字段序见 export.h）。
// 返回写入个数；cap 不够或 out 为空返回 -1（宁可探针 FAIL，也不越界写宿主栈）。
extern "C" int LdMetricsGetActive(int* out, int cap)
{
    if(out == nullptr || cap < 8) return -1;
    const LdMetrics& m = LdMetricsActive();
    out[0] = m.fontWidth;    out[1] = m.fontHeight;
    out[2] = m.posWidth;     out[3] = m.posHeight;
    out[4] = m.xPadding;     out[5] = m.yPadding;
    out[6] = m.insnPinPitch; out[7] = m.feedLegCol;
    return 8;
}
