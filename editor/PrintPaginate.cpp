// Pure-computation implementation of the print/export pagination. Modes and
// design notes live in PrintPaginate.h; this file does three things: the
// Shrink vertical continuation, the Poster tiling grid (with the optional
// avoidCut nudge), and the "did this cut cross content" pixel probe that feeds
// markConnections.
//
// The probe runs on the exported bitmap itself (callers pass pm.toImage()).
// The constants are pinned by SelfTest with synthetic canvases:
//   - ink = a pixel whose summed RGB distance from the background pixel (0,0)
//     exceeds kInkDiff. The threshold sits above the faint grid / anti-aliased
//     fringes (tens) and below wire and text cores (hundreds).
//   - "crossed" = the two 1px lines adjacent to the cut share ink at the same
//     coordinate (the real signature of a wire/element crossing the page
//     boundary; an element that merely ends right on the cut does not qualify).
//   - the avoidCut shift window delta = 5% of the page edge (in source pixels);
//     the nearest ink-free cut wins. No gap in the window -> keep the original
//     cut and report cutContent honestly (draw the mark instead of silently
//     shifting; a wrong shift is worse than a visible mark).
#include "PrintPaginate.h"

#include <QtGlobal>

#include <cmath>

namespace ladderapp {
namespace {

// Ink threshold: summed RGB distance from the background colour.
constexpr int kInkDiff = 120;

// avoidCut shift window: 5% of the page edge (in source pixels); floor 2.
constexpr qreal kAvoidCutFraction = 0.05;

// 一刀落在 x（或 y）上时"切到内容没"与"这一列（行）是不是空地"的判据。
// 两条来源，优先级固定：给了内容矩形表就按**坐标**判（CODESYS 的
// PrintAvoidElementsCut 是按元素排的），没给才退回像素探针。
struct Probe {
    const QImage* img = nullptr;
    QRgb base = 0;
    bool ok = false;
    const QVector<QRect>* keep = nullptr;   // 内容矩形（源图像素坐标）
    bool useKeep = false;

    bool ink(int x, int y) const
    {
        if(!ok || x < 0 || y < 0 || x >= img->width() || y >= img->height()) return false;
        const QRgb p = img->pixel(x, y);
        if(qAlpha(p) < 8) return false;
        return qAbs(qRed(p) - qRed(base)) + qAbs(qGreen(p) - qGreen(base)) +
                   qAbs(qBlue(p) - qBlue(base)) >
               kInkDiff;
    }

    // 坐标判据：切线 x 把某个矩形劈成左右两半（左边在线左、右边在线右）才算切到。
    // 正好收在切线上的矩形不算被切（与像素判据" merely ends right on the cut"同口径）。
    bool spansVertical(int x) const
    {
        for(const QRect& r : *keep)
            if(r.left() < x && x <= r.right()) return true;
        return false;
    }

    bool spansHorizontal(int y) const
    {
        for(const QRect& r : *keep)
            if(r.top() < y && y <= r.bottom()) return true;
        return false;
    }

    // Vertical cut at x (column x opens the right page): ink on both sides of
    // the line at the same row means the content is crossed.
    bool cutsVertical(int x) const
    {
        if(useKeep) return spansVertical(x);
        if(!ok || x <= 0 || x >= img->width()) return false;
        for(int y = 0; y < img->height(); ++y)
            if(ink(x - 1, y) && ink(x, y)) return true;
        return false;
    }

    bool cutsHorizontal(int y) const
    {
        if(useKeep) return spansHorizontal(y);
        if(!ok || y <= 0 || y >= img->height()) return false;
        for(int x = 0; x < img->width(); ++x)
            if(ink(x, y - 1) && ink(x, y)) return true;
        return false;
    }

    // Column x is ink-free over the full height (an avoidCut candidate).
    bool columnClean(int x) const
    {
        if(useKeep) return !spansVertical(x);
        if(!ok || x < 0 || x >= img->width()) return false;
        for(int y = 0; y < img->height(); ++y)
            if(ink(x, y)) return false;
        return true;
    }

    bool rowClean(int y) const
    {
        if(useKeep) return !spansHorizontal(y);
        if(!ok || y < 0 || y >= img->height()) return false;
        for(int x = 0; x < img->width(); ++x)
            if(ink(x, y)) return false;
        return true;
    }

    int width() const { return ok ? img->width() : 0; }
    int height() const { return ok ? img->height() : 0; }
    // 能不能给出"空地"判据（既没矩形表也没位图 = 不能避让）
    bool usable() const { return useKeep || ok; }
};

// Search [cut-delta, cut+delta] near-to-far for an ink-free cut. No upper
// clamping here: the caller already clamped the lower bound, and the next
// nominal cut re-clamps its own position anyway.
int ShiftCutToCleanColumn(const Probe& pb, int cut, int delta, int lo)
{
    for(int d = 0; d <= delta; ++d) {
        const int a = cut - d;
        if(a >= lo && (pb.useKeep || a < pb.width()) && pb.columnClean(a)) return a;
        const int b = cut + d;
        if(b >= lo && (pb.useKeep || b < pb.width()) && pb.columnClean(b)) return b;
    }
    return cut;
}

int ShiftCutToCleanRow(const Probe& pb, int cut, int delta, int lo, int hi)
{
    for(int d = 0; d <= delta; ++d) {
        const int a = cut - d;
        if(a >= lo && (pb.useKeep || a < pb.height()) && pb.rowClean(a)) return a;
        const int b = cut + d;
        if(b >= lo && b <= hi && (pb.useKeep || b < pb.height()) && pb.rowClean(b)) return b;
    }
    return cut;
}

} // namespace

QVector<GraphPrintSlice> PaginateGraph(const QSize& src, const QSize& page,
                                       const GraphPrintOptions& opt, int resolution,
                                       const QImage& probe, qreal* scaleOut,
                                       const QVector<QRect>* keepOut)
{
    QVector<GraphPrintSlice> out;
    const int W = qMax(1, src.width());
    const int H = qMax(1, src.height());
    const int pageW = qMax(1, page.width());
    const int pageH = qMax(1, page.height());

    Probe pb;
    if(!probe.isNull() && probe.width() >= W && probe.height() >= H) {
        pb.img = &probe;
        pb.base = probe.pixel(0, 0);
        pb.ok = true;
    }
    pb.keep = keepOut;
    pb.useKeep = (keepOut != nullptr && !keepOut->isEmpty());

    if(opt.fit == PrintFit::Shrink) {
        // Pixel-for-pixel replica of the historic recipe (scale to the page
        // width, continue vertically): the scale is NOT capped (a narrow
        // drawing scales up to the page width), rows per page =
        // qRound(pageH / scale), the last page takes the remainder.
        // avoidCut 这一档此前**完全没有避让**（只有 Poster 生效）。现在按同一个窗口
        // ±5% 把页间切线推到空地上：优先按内容矩形判，没有矩形表才退回像素空行。
        // 默认（avoidCut=false）逐字节保持既有发布输出。
        const qreal scale = qreal(pageW) / W;
        if(scaleOut != nullptr) *scaleOut = scale;
        const int perPage = qMax(1, qRound(qreal(pageH) / scale));
        const int delta = qMax(2, qRound(qreal(perPage) * kAvoidCutFraction));
        QVector<int> yc;
        yc.append(0);
        int y = 0;
        while(y < H) {
            int next = qMin(y + perPage, H);
            if(next < H) {   // 末刀之后就是尾页，不必避让（也不许把尾页压成 0 高）
                if(opt.avoidCut && pb.usable())
                    next = ShiftCutToCleanRow(pb, next, delta, yc.last() + 1, H - 1);
                yc.append(next);
            }
            y = next;
        }
        yc.append(H);
        for(int i = 0; i + 1 < yc.size(); ++i) {
            GraphPrintSlice s;
            s.x = 0;
            s.y = yc[i];
            s.w = W;
            s.h = yc[i + 1] - yc[i];
            s.col = 0;
            s.row = i;
            out.push_back(s);
        }
        const int rows = out.size();
        for(int i = 0; i < rows; ++i) {
            out[i].cols = 1;
            out[i].rows = rows;
            out[i].rightNeighbor = false;
            out[i].bottomNeighbor = (i + 1 < rows);
            if(i + 1 < rows)
                out[i].cutContentBottom = pb.cutsHorizontal(out[i].y + out[i].h);
        }
        return out;
    }

    // ---- Poster: 1:1 at a 96dpi base, tiled whenever bigger than a page ----
    const qreal scale = qMax<qreal>(0.05, qreal(resolution) / 96.0);
    if(scaleOut != nullptr) *scaleOut = scale;
    const qreal perPageW = qMax<qreal>(1, pageW / scale);
    const qreal perPageH = qMax<qreal>(1, pageH / scale);
    const int cols = qMax(1, int(std::ceil(W / perPageW)));
    const int rows = qMax(1, int(std::ceil(H / perPageH)));
    const int delta = qMax(2, qRound(qMin(perPageW, perPageH) * kAvoidCutFraction));

    // Cut tables (source pixels): each interior cut is first clamped to leave
    // every page > 0 wide, then optionally nudged by avoidCut.
    QVector<int> xc;
    xc.append(0);
    for(int k = 1; k < cols; ++k) {
        int cut = qBound(xc.last() + 1, qRound(k * perPageW), W - 1);
        if(opt.avoidCut && pb.usable())
            cut = ShiftCutToCleanColumn(pb, cut, delta, xc.last() + 1);
        xc.append(cut);
    }
    xc.append(W);
    QVector<int> yc;
    yc.append(0);
    for(int k = 1; k < rows; ++k) {
        int cut = qBound(yc.last() + 1, qRound(k * perPageH), H - 1);
        if(opt.avoidCut && pb.usable())
            cut = ShiftCutToCleanRow(pb, cut, delta, yc.last() + 1, H - 1);
        yc.append(cut);
    }
    yc.append(H);

    // The "crossed content" verdict of each cut is computed once and reused
    // across the grid (all pages of a column share one vertical cut).
    QVector<bool> vcut;
    for(int k = 1; k < cols; ++k) vcut.append(pb.cutsVertical(xc[k]));
    QVector<bool> hcut;
    for(int k = 1; k < rows; ++k) hcut.append(pb.cutsHorizontal(yc[k]));

    for(int r = 0; r < rows; ++r) {
        for(int c = 0; c < cols; ++c) {
            GraphPrintSlice s;
            s.x = xc[c];
            s.y = yc[r];
            s.w = xc[c + 1] - xc[c];
            s.h = yc[r + 1] - yc[r];
            s.col = c;
            s.row = r;
            s.cols = cols;
            s.rows = rows;
            s.rightNeighbor = (c + 1 < cols);
            s.bottomNeighbor = (r + 1 < rows);
            if(s.rightNeighbor) s.cutContentRight = vcut[c];
            if(s.bottomNeighbor) s.cutContentBottom = hcut[r];
            out.push_back(s);
        }
    }
    return out;
}

} // namespace ladderapp
