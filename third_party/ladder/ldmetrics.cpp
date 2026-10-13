#include "ldmetrics.h"
#include "export.h"     // LdMetricsGetActive / LdSetOperandSizes 的导出声明（C ABI）
#include <QFont>
#include <QFontMetrics>
#include <QSettings>
#include <QString>
#include <cstdio>

namespace {

// Operand cell size (CODESYS Options.Singleton.OperandWidth / OperandHeight):
// the user tunes it in Tools > Options > Editor > "Operand sizes..." and it
// lands in QSettings (group "ld"); the library keeps a process-level copy.
// Default (key absent) == compile-time constants -- the --shot probe
// metrics_match_consts pins exactly this "default state is identity".
constexpr int kPosWidthMin  = 8;
constexpr int kPosWidthMax  = 40;
constexpr int kPosHeightMin = 2;
constexpr int kPosHeightMax = 8;

int ClampPosWidth(int v)
{
    return v < kPosWidthMin ? kPosWidthMin : (v > kPosWidthMax ? kPosWidthMax : v);
}

int ClampPosHeight(int v)
{
    return v < kPosHeightMin ? kPosHeightMin
                             : (v > kPosHeightMax ? kPosHeightMax : v);
}

// The same org/app the editor host writes with (QApplication defaults): the
// dialog and the canvas live on opposite sides of the DLL boundary, so the
// settings repository must be named explicitly on the library side.
QSettings LdSettings()
{
    return QSettings(QStringLiteral("LadderApp"),
                     QStringLiteral("LadderEditor"));
}

LdMetrics& ActiveMut()
{
    static LdMetrics s_active = [] {
        LdMetrics m = kLdMetricsDefault;
        const QSettings s = LdSettings();
        const int w = s.value(QStringLiteral("ld/operandWidth"), 0).toInt();
        const int h = s.value(QStringLiteral("ld/operandHeight"), 0).toInt();
        if(w > 0) m.posWidth  = ClampPosWidth(w);
        if(h > 0) m.posHeight = ClampPosHeight(h);
        return m;
    }();
    return s_active;
}

} // namespace

const LdMetrics& LdMetricsActive()
{
    // Defaults today; the operand-size dialog takes posWidth/posHeight over
    // (function-local static, first call is thread safe), all consumers stay
    // on the Ldm* accessors and change nothing.
    return ActiveMut();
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

// Operand cell size (CODESYS OperandSizesDialog): the host dialog calls this
// on OK. Memory state and QSettings are written in one place here -- the host
// only calls this plus a canvas invalidation, never a second writer for the
// same keys (two writers would drift apart). Ranges are clamped, so a hand-
// edited registry cannot produce a degenerate grid.
extern "C" void LdSetOperandSizes(int w, int h)
{
    LdMetrics& m = ActiveMut();
    m.posWidth  = ClampPosWidth(w);
    m.posHeight = ClampPosHeight(h);
    QSettings settings = LdSettings();
    settings.setValue(QStringLiteral("ld/operandWidth"), m.posWidth);
    settings.setValue(QStringLiteral("ld/operandHeight"), m.posHeight);
}

extern "C" void LdGetOperandSizes(int* w, int* h)
{
    const LdMetrics& m = LdMetricsActive();
    if(w != nullptr) *w = m.posWidth;
    if(h != nullptr) *h = m.posHeight;
}
