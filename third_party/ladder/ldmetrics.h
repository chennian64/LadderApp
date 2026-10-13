#ifndef LDMETRICS_H
#define LDMETRICS_H
// ---- LdMetrics：画布度量族，唯一出处（P1，2026-10-08 绘制管线改造）----
// 见 docs/LadderApp绘制管线改造规划-2026-10-08.md：现状的格子/宽高/边距数字散在
// ldmicro.h 与 draw.cpp，绘制、量宽、量高、列宽表各自引用同一批常量；这里先把
// "族"收成一个结构，供后续布局层（P2+）统一取用，将来改字体/DPI 也只动一处。
//
// 与既有常量逐字段等价：下面的 static_assert 把镜像钉死在编译期，数值一个不差，
// 既有调用点继续用常量、一步不挪 —— 所以本步对像素零影响。字体实测通道
// （LdMetricsMeasure）目前只报诊断、不改生效值，等 P7"字体驱动行高"再接管。
#include "ldmicro.h"

// ---- 两个版面策略常量：定义从 draw.cpp 上移到度量族（P1，数值不变）----

// 喂养支路起笔的逻辑列。完整版面契约（为什么所有喂养块都贴同一列、方块怎么让开、
// "三处版面必须同源"）留在 draw.cpp 顶部原注释处，那里才是改版面的人天天要看的。
constexpr int FEED_LEG_COL = 0;

// 指令盒引脚行距（字符行）。来历说明见 draw.cpp 指令盒绘制段；
// 车道行分配（CountHeightOfElement 的喂养分支）也消费它。
constexpr int INSN_PIN_PITCH = 2;

struct LdMetrics {
    int fontWidth;      // 画布等宽字体的字符步进（px）
    int fontHeight;     // 画布字体行高（px）
    int posWidth;       // 元件格步进：字符数
    int posHeight;      // 元件格步进：字符行数
    int xPadding;       // 画布原点边距（px）
    int yPadding;
    int insnPinPitch;   // 指令盒引脚行距（字符行）
    int feedLegCol;     // 喂养支路起笔逻辑列

    int cellWidth()  const { return posWidth * fontWidth; }    // 默认值下 = 136
    int cellHeight() const { return posHeight * fontHeight; }  // 默认值下 = 48
};

// 编译期默认值 = 现值（逐字段相等由 static_assert 锁定；漂移了先改这里再谈别的）
constexpr LdMetrics kLdMetricsDefault{
    FONT_WIDTH, FONT_HEIGHT, POS_WIDTH, POS_HEIGHT,
    X_PADDING, Y_PADDING, INSN_PIN_PITCH, FEED_LEG_COL
};

static_assert(kLdMetricsDefault.fontWidth  == FONT_WIDTH,  "LdMetrics.fontWidth 与 FONT_WIDTH 漂移");
static_assert(kLdMetricsDefault.fontHeight == FONT_HEIGHT, "LdMetrics.fontHeight 与 FONT_HEIGHT 漂移");
static_assert(kLdMetricsDefault.posWidth   == POS_WIDTH,   "LdMetrics.posWidth 与 POS_WIDTH 漂移");
static_assert(kLdMetricsDefault.posHeight  == POS_HEIGHT,  "LdMetrics.posHeight 与 POS_HEIGHT 漂移");
static_assert(kLdMetricsDefault.xPadding   == X_PADDING,   "LdMetrics.xPadding 与 X_PADDING 漂移");
static_assert(kLdMetricsDefault.yPadding   == Y_PADDING,   "LdMetrics.yPadding 与 Y_PADDING 漂移");

class QFont;

// 当前生效的度量（默认恒等于 kLdMetricsDefault；posWidth/posHeight 可被
// "操作数尺寸"对话框经 LdSetOperandSizes 覆盖，QSettings 组 ld）。
// P7 字体实测接管后改这里，调用点不再动 —— 这正是"收成一个访问入口"的意义。
const LdMetrics& LdMetricsActive();
// 字体实测候选值（只做诊断，不生效）：horizontalAdvance("0") 与 height()。
LdMetrics LdMetricsMeasure(const QFont& f);
// 每个进程报一次"绘制字体实测 vs 生效值"到 stderr（不一致时点名，但不改布局）。
// 取样点必须走绘制同款的字体变换路径（见 draw.cpp InitForDrawing）。
void LdMetricsReportFontOnce(const QFont& f);

// ---- Inline field accessors (reconstructed 2026-10-09 after the encoding-
// corruption rewind dropped them; usage sites in draw.cpp / circuit.cpp /
// ldcell.cpp read the active metrics through these instead of the struct). ----
inline int LdmFontWidth()  { return LdMetricsActive().fontWidth; }
inline int LdmFontHeight() { return LdMetricsActive().fontHeight; }
inline int LdmPosWidth()   { return LdMetricsActive().posWidth; }
inline int LdmPosHeight()  { return LdMetricsActive().posHeight; }
inline int LdmXPadding()   { return LdMetricsActive().xPadding; }
inline int LdmYPadding()   { return LdMetricsActive().yPadding; }

#endif // LDMETRICS_H
