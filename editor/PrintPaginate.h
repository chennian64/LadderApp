#pragma once
// Print/export pagination (the lightweight landing of CODESYS' PrintFitMethod /
// PrintAvoidElementsCut / PrintMarkConnections; reference evidence: the decompiled
// NWLEditor's OptionControl.cs:141-147 and Options.cs:1100-1148).
//
// Three modes (the DEFAULT stays our own shipped behaviour - we do not change
// published semantics just to match the decompiled code):
//   Shrink(1, default): scale to the page width, continue on further pages -
//     the historic LD print/PDF recipe (decided 10-09: scale to width, never
//     squeeze the whole drawing onto a single unreadable page).
//   Poster(0): 1:1 physical size (96dpi base; the painter scales by
//     resolution/96), tiled in both directions whenever the content is bigger
//     than one page (CODESYS' poster mode).
//   avoidCut (Poster only, same enablement as CODESYS' UI): nudge an interior
//     cut within a small window onto an ink-free row/column so that elements
//     are not sliced in half; if the window has no gap the cut stays put and
//     is flagged cutContent (that cut really crossed something).
//   markConnections: when a cut crosses content, the painter draws page-edge
//     connection marks (red triangles: "this edge continues on the neighbour
//     page"). The data comes from this module (cutContent*); the drawing lives
//     in EditorWindow's PaintGraphPages.
//
// Pure computation (only QImage for the pixel probe); SelfTest pins the maths
// with synthetic canvases. No QPainter/device here, and no page-footers here.
#include <QImage>
#include <QSize>
#include <QVector>

namespace ladderapp {

enum class PrintFit { Poster = 0, Shrink = 1 };

struct GraphPrintOptions {
    PrintFit fit = PrintFit::Shrink;   // our default = the shipped behaviour (see header note)
    bool avoidCut = false;             // CODESYS default false
    bool markConnections = false;      // CODESYS default false
};

// One slice (page) of the source image. The painter scales it by `scale` onto
// the page's printable rect.
struct GraphPrintSlice {
    int x = 0, y = 0, w = 0, h = 0;   // source-pixel rect
    int col = 0, row = 0;             // grid coords (0-based; page marks use them)
    int cols = 1, rows = 1;           // grid size of this pagination run
    bool rightNeighbor = false;       // another page to the right (edge alignment)
    bool bottomNeighbor = false;      // another page below
    bool cutContentRight = false;     // the right cut still crosses content (markConnections data)
    bool cutContentBottom = false;    // the bottom cut still crosses content
};

// src = source pixel size; page = printable rect in pixels (paintRectPixels(resolution));
// probe = source bitmap (pixel tests for avoidCut / cut-content; skipped when null);
// resolution = target device dpi (Poster's 96dpi base; Shrink ignores it).
// scaleOut receives the scale actually used (dest size = slice size * scale).
//
// keepOut = 内容矩形表（**源图像素坐标**：元件框、文字行、连线的外接矩形…，由调用方
// 从各自画布的真实版面拿来）。给得出来时，"这一刀切没切到东西"与"哪个位置是空地"
// 都按矩形算，不再靠像素找空行 —— 像素判据会把两个字之间的空隙当成空地，把切线正好
// 切进一行文字里（CODESYS 的 PrintAvoidElementsCut 是按元素排的，不是按像素）。
// 没给（nullptr / 空表）时退回像素探针，行为与既有输出口径逐字节一致。
QVector<GraphPrintSlice> PaginateGraph(const QSize& src, const QSize& page,
                                       const GraphPrintOptions& opt,
                                       int resolution, const QImage& probe,
                                       qreal* scaleOut,
                                       const QVector<QRect>* keepOut = nullptr);

} // namespace ladderapp
