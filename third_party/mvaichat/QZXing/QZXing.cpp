#include "QZXing.h"

/* zxing-cpp 2.3.0（Apache-2.0）核心，替代原先 vendored 的 zxing 2.x Java 移植。
   解码统一走 ReadBarcodes（自适应二值化 + 透视网格采样 + tryHarder/tryRotate/tryInvert），
   编码走 MultiFormatWriter。文本输出为 Plain 模式（按 ECI / 猜测字符集转 UTF-8）。 */
#include <Barcode.h>
#include <BarcodeFormat.h>
#include <BitMatrix.h>
#include <CharacterSet.h>
#include <ImageView.h>
#include <MultiFormatWriter.h>
#include <ReadBarcode.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <iostream>
#include <vector>

#include "ImageHandler.h"
#include <QTime>
#include <QUrl>
#include <QFileInfo>
#include <QColor>
#include <QPainter>
#include <QDebug>

#ifdef QZXING_MULTIMEDIA
#if QT_VERSION >= 0x060200
    #include "QZXingFilterVideoSink.h"
#else
    #include "QZXingFilter.h"
#endif //QT_VERSION
#endif //QZXING_MULTIMEDIA

#ifdef QZXING_QML
#if QT_VERSION >= 0x040700 && QT_VERSION < 0x050000
#include <QtDeclarative>
#elif QT_VERSION >= 0x050000
#include <QtQml/qqml.h>
#endif

#include <QQmlEngine>
#include <QQmlContext>
#include <QQuickImageProvider>
#include "QZXingImageProvider.h"
#endif //QZXING_QML


namespace {

/* QZXing 的 DecoderFormat 位掩码 -> zxing-cpp 的 BarcodeFormats 集合 */
ZXing::BarcodeFormats formatsFromBits(uint bits)
{
    using ZXing::BarcodeFormat;
    /* zxing-cpp 3.x 的 BarcodeFormats 不再提供 operator|=，改用 vector 构造。 */
    std::vector<BarcodeFormat> formats;
    const auto add = [&formats, bits](uint bit, BarcodeFormat format) {
        if (bits & bit)
            formats.push_back(format);
    };
    add(QZXing::DecoderFormat_Aztec, BarcodeFormat::Aztec);
    add(QZXing::DecoderFormat_CODABAR, BarcodeFormat::Codabar);
    add(QZXing::DecoderFormat_CODE_39, BarcodeFormat::Code39);
    add(QZXing::DecoderFormat_CODE_93, BarcodeFormat::Code93);
    add(QZXing::DecoderFormat_CODE_128, BarcodeFormat::Code128);
    add(QZXing::DecoderFormat_CODE_128_GS1, BarcodeFormat::Code128);
    add(QZXing::DecoderFormat_DATA_MATRIX, BarcodeFormat::DataMatrix);
    add(QZXing::DecoderFormat_EAN_8, BarcodeFormat::EAN8);
    add(QZXing::DecoderFormat_EAN_13, BarcodeFormat::EAN13);
    add(QZXing::DecoderFormat_ITF, BarcodeFormat::ITF);
    add(QZXing::DecoderFormat_MAXICODE, BarcodeFormat::MaxiCode);
    add(QZXing::DecoderFormat_PDF_417, BarcodeFormat::PDF417);
    add(QZXing::DecoderFormat_QR_CODE, BarcodeFormat::QRCode);
    add(QZXing::DecoderFormat_RSS_14, BarcodeFormat::DataBar);
    add(QZXing::DecoderFormat_RSS_EXPANDED, BarcodeFormat::DataBarExpanded);
    add(QZXing::DecoderFormat_UPC_A, BarcodeFormat::UPCA);
    add(QZXing::DecoderFormat_UPC_E, BarcodeFormat::UPCE);
    /* UPC_EAN_EXTENSION 在 zxing-cpp 里不是码制而是 ReaderOptions::setEanAddOnSymbol，
       由 decodeImage 单独处理。 */
    return ZXing::BarcodeFormats(std::move(formats));
}

/* zxing-cpp 的 BarcodeFormat -> QZXing 的 DecoderFormat 位 */
uint bitFromFormat(ZXing::BarcodeFormat format)
{
    using ZXing::BarcodeFormat;
    switch (format) {
    case BarcodeFormat::Aztec: return QZXing::DecoderFormat_Aztec;
    case BarcodeFormat::Codabar: return QZXing::DecoderFormat_CODABAR;
    case BarcodeFormat::Code39: return QZXing::DecoderFormat_CODE_39;
    case BarcodeFormat::Code93: return QZXing::DecoderFormat_CODE_93;
    case BarcodeFormat::Code128: return QZXing::DecoderFormat_CODE_128;
    case BarcodeFormat::DataBar: return QZXing::DecoderFormat_RSS_14;
    case BarcodeFormat::DataBarExpanded: return QZXing::DecoderFormat_RSS_EXPANDED;
    case BarcodeFormat::DataMatrix: return QZXing::DecoderFormat_DATA_MATRIX;
    case BarcodeFormat::EAN8: return QZXing::DecoderFormat_EAN_8;
    case BarcodeFormat::EAN13: return QZXing::DecoderFormat_EAN_13;
    case BarcodeFormat::ITF: return QZXing::DecoderFormat_ITF;
    case BarcodeFormat::MaxiCode: return QZXing::DecoderFormat_MAXICODE;
    case BarcodeFormat::PDF417: return QZXing::DecoderFormat_PDF_417;
    case BarcodeFormat::QRCode:
    case BarcodeFormat::MicroQRCode:
    case BarcodeFormat::RMQRCode: return QZXing::DecoderFormat_QR_CODE;
    case BarcodeFormat::UPCA: return QZXing::DecoderFormat_UPC_A;
    case BarcodeFormat::UPCE: return QZXing::DecoderFormat_UPC_E;
    default: return QZXing::DecoderFormat_None;
    }
}

QVariantMap metadataFromBarcode(const ZXing::Barcode& barcode)
{
    QVariantMap metadata;
    metadata.insert(QStringLiteral("ORIENTATION"), barcode.orientation());
    metadata.insert(QStringLiteral("SYMBOLOGY_IDENTIFIER"),
                    QString::fromStdString(barcode.symbologyIdentifier()));
    if (!barcode.ecLevel().empty())
        metadata.insert(QStringLiteral("ERROR_CORRECTION_LEVEL"),
                        QString::fromStdString(barcode.ecLevel()));
    if (!barcode.version().empty())
        metadata.insert(QStringLiteral("VERSION"), QString::fromStdString(barcode.version()));
    if (barcode.isMirrored())
        metadata.insert(QStringLiteral("MIRRORED"), true);
    if (barcode.isInverted())
        metadata.insert(QStringLiteral("INVERTED"), true);
    return metadata;
}

/* 码的四角点，像素坐标，顺序 TL/TR/BR/BL；由 frame 尺寸按比例换算回 base 坐标系
   （重试阶段可能拿放大后的图去解码，位置必须换回调用方那张图的尺寸）。 */
QList<QPointF> barcodeQuad(const ZXing::Position &position, const QSize &frame, const QSize &base)
{
    QList<QPointF> quad;
    if (frame.isEmpty() || base.isEmpty())
        return quad;
    const double sx = double(base.width()) / frame.width();
    const double sy = double(base.height()) / frame.height();
    const ZXing::PointI tl = position.topLeft();
    const ZXing::PointI tr = position.topRight();
    const ZXing::PointI br = position.bottomRight();
    const ZXing::PointI bl = position.bottomLeft();
    quad << QPointF(tl.x * sx, tl.y * sy) << QPointF(tr.x * sx, tr.y * sy)
         << QPointF(br.x * sx, br.y * sy) << QPointF(bl.x * sx, bl.y * sy);
    return quad;
}

/* 归一化到 [0,1] 的码包围盒（图像坐标 y 向下） */
QRectF barcodeRect(const ZXing::Position& position, const QSize& imageSize)
{
    if (imageSize.isEmpty())
        return QRectF();
    const ZXing::PointI& tl = position.topLeft();
    const ZXing::PointI& tr = position.topRight();
    const ZXing::PointI& br = position.bottomRight();
    const ZXing::PointI& bl = position.bottomLeft();
    const int xMin = std::min({tl.x, tr.x, br.x, bl.x});
    const int xMax = std::max({tl.x, tr.x, br.x, bl.x});
    const int yMin = std::min({tl.y, tr.y, br.y, bl.y});
    const int yMax = std::max({tl.y, tr.y, br.y, bl.y});
    return QRectF(QPointF(double(xMin) / imageSize.width(), double(yMin) / imageSize.height()),
                  QPointF(double(xMax) / imageSize.width(), double(yMax) / imageSize.height()));
}

} // namespace

QZXing::QZXing(QObject *parent) : QObject(parent), tryHarder_(false), lastDecodeOperationSucceded_(false)
{
    setDecoder(DecoderFormat_QR_CODE |
               DecoderFormat_DATA_MATRIX |
               DecoderFormat_UPC_E |
               DecoderFormat_UPC_A |
               DecoderFormat_UPC_EAN_EXTENSION |
               DecoderFormat_RSS_14 |
               DecoderFormat_RSS_EXPANDED |
               DecoderFormat_PDF_417 |
               DecoderFormat_MAXICODE |
               DecoderFormat_EAN_8 |
               DecoderFormat_EAN_13 |
               DecoderFormat_CODE_128 |
               DecoderFormat_CODE_93 |
               DecoderFormat_CODE_39 |
               DecoderFormat_CODABAR |
               DecoderFormat_ITF |
               DecoderFormat_Aztec);

    setTryHarderBehaviour(TryHarderBehaviour_Rotate |
                          TryHarderBehaviour_ThoroughScanning);

    setSourceFilterType(SourceFilter_ImageNormal);

    imageHandler = new ImageHandler();
}

QZXing::~QZXing()
{
    if (imageHandler)
        delete imageHandler;
}

QZXing::QZXing(QZXing::DecoderFormat decodeHints, QObject *parent) : QObject(parent), tryHarder_(false), lastDecodeOperationSucceded_(false)
{
    imageHandler = new ImageHandler();

    setDecoder(decodeHints);
    setSourceFilterType(SourceFilter_ImageNormal);
}

#ifdef QZXING_QML

#if QT_VERSION >= 0x040700
void QZXing::registerQMLTypes()
{
    qmlRegisterType<QZXing>("QZXing", 3, 3, "QZXing");

#ifdef QZXING_MULTIMEDIA
    qmlRegisterType<QZXingFilter>("QZXing", 3, 3, "QZXingFilter");
#endif //QZXING_MULTIMEDIA

}
#endif //QT_VERSION >= Qt 4.7

#if  QT_VERSION >= 0x050000
void QZXing::registerQMLImageProvider(QQmlEngine& engine)
{
    engine.addImageProvider(QLatin1String("QZXing"), new QZXingImageProvider());
}
#endif //QT_VERSION >= Qt 5.0

#endif //QZXING_QML

void QZXing::setTryHarder(bool tryHarder)
{
    tryHarder_ = tryHarder;
}

bool QZXing::getTryHarder()
{
    return tryHarder_;
}

void QZXing::setTryHarderBehaviour(QZXing::TryHarderBehaviourType tryHarderBehaviour)
{
    tryHarderType = tryHarderBehaviour;

    /* 修正：原来这里只赋 tryHarderType，不碰 tryHarder_，而两个构造函数都把 tryHarder_ 初始化成
       false，于是 setTryHarderBehaviour(ThoroughScanning) 完全不起作用（"形同虚设"）。
       语义上"要求更彻底的扫描"本身就蕴含 tryHarder，因此只要设置了任一行为位就一并打开 tryHarder_。
       显式调用 setTryHarder(false) 仍可覆盖。 */
    if (tryHarderBehaviour & (TryHarderBehaviour_ThoroughScanning | TryHarderBehaviour_Rotate))
        tryHarder_ = true;
}

QZXing::TryHarderBehaviourType QZXing::getTryHarderBehaviour()
{
    return tryHarderType;
}

void QZXing::setSourceFilterType(QZXing::SourceFilterType sourceFilter)
{
    imageSourceFilter = sourceFilter;
}

QZXing::SourceFilterType QZXing::getSourceFilterType()
{
    return imageSourceFilter;
}
void QZXing::setAllowedExtensions(const QVariantList& extensions)
{
    std::set<int> allowedExtensions;
    for (const QVariant& extension: extensions) {
        allowedExtensions.insert(extension.toInt());
    }

    allowedExtensions_ = allowedExtensions;
}

QVariantList QZXing::getAllowedExtensions()
{
    QVariantList allowedExtensions;
    for (const int& extension: allowedExtensions_) {
        allowedExtensions << extension;
    }

    return allowedExtensions;
}

QString QZXing::decoderFormatToString(int fmt)
{
    switch (fmt) {
    case DecoderFormat_Aztec:
        return "AZTEC";

    case DecoderFormat_CODABAR:
        return "CODABAR";

    case DecoderFormat_CODE_39:
        return "CODE_39";

    case DecoderFormat_CODE_93:
        return "CODE_93";

    case DecoderFormat_CODE_128:
        return "CODE_128";

    case DecoderFormat_CODE_128_GS1:
        return "CODE_128_GS1";

    case DecoderFormat_DATA_MATRIX:
        return "DATA_MATRIX";

    case DecoderFormat_EAN_8:
        return "EAN_8";

    case DecoderFormat_EAN_13:
        return "EAN_13";

    case DecoderFormat_ITF:
        return "ITF";

    case DecoderFormat_MAXICODE:
        return "MAXICODE";

    case DecoderFormat_PDF_417:
        return "PDF_417";

    case DecoderFormat_QR_CODE:
        return "QR_CODE";

    case DecoderFormat_RSS_14:
        return "RSS_14";

    case DecoderFormat_RSS_EXPANDED:
        return "RSS_EXPANDED";

    case DecoderFormat_UPC_A:
        return "UPC_A";

    case DecoderFormat_UPC_E:
        return "UPC_E";

    case DecoderFormat_UPC_EAN_EXTENSION:
        return "UPC_EAN_EXTENSION";
    } // switch
    return QString();
}

QString QZXing::foundedFormat() const
{
    return decodedFormat;
}

QString QZXing::charSet() const
{
    return charSet_;
}

bool QZXing::getLastDecodeOperationSucceded()
{
    return lastDecodeOperationSucceded_;
}

void QZXing::setDecoder(const uint &hint)
{
    /* 位掩码与 zxing-cpp 的 BarcodeFormats 一一对应，直接在解码时翻译；
       这里只需保存原值，保持 Q_PROPERTY enabledDecoders 的语义不变。 */
    enabledDecoders = hint;

    emit enabledFormatsChanged();
}

/* 1px 级锐化：out = in + k*(in - blur)，blur 为 [1 2 1;2 4 2;1 2 1]/16，k=2。
   等价于 UnsharpMask(radius=1, percent~200)，实测能救回"1px 模块 + sigma<=0.7 模糊"，
   而 2x/3x/4x/6x 最近邻或双线性放大在这类图上 32 种组合全部失败——放大不恢复已丢失的高频，
   锐化才恢复。对 sigma>=0.9 无效（信息已丢），属应当失败。
   只在原图解码失败后调用，正常图不受影响。 */
static QImage sharpenGray(const QImage &src)
{
    const int w = src.width();
    const int h = src.height();
    QImage dst(src.size(), QImage::Format_Grayscale8);
    for (int y = 0; y < h; ++y) {
        const uchar *p = src.constScanLine(y);
        const uchar *up = src.constScanLine(y > 0 ? y - 1 : 0);
        const uchar *dn = src.constScanLine(y < h - 1 ? y + 1 : h - 1);
        uchar *q = dst.scanLine(y);
        for (int x = 0; x < w; ++x) {
            const int xl = x > 0 ? x - 1 : 0;
            const int xr = x < w - 1 ? x + 1 : w - 1;
            const int blur = (up[xl] + 2 * up[x] + up[xr]
                              + 2 * p[xl] + 4 * p[x] + 2 * p[xr]
                              + dn[xl] + 2 * dn[x] + dn[xr]) / 16;
            const int v = p[x] + 2 * (p[x] - blur);
            q[x] = uchar(qBound(0, v, 255));
        }
    }
    return dst;
}

/* 排障开关：QZ_SCALE_COMPAT=1 时改回原来的 Qt 缩放/绘制实现，用于 A/B 验证
   手写缩放与原实现的识别结果完全一致（默认走手写实现，快两个数量级）。 */
static bool qzScaleCompat()
{
    static const bool on = !qgetenv("QZ_SCALE_COMPAT").isEmpty()
                           && qgetenv("QZ_SCALE_COMPAT") != "0";
    return on;
}

/* 32 位彩色 → 灰度（手写）：decodeImage 的入口只有一次全画幅转换，但 2048x2048 的
   RGB32 用 QImage::convertToFormat(Format_Grayscale8) 实测要 13.5 ms，是整次解码
   （检测本身 1~3 ms）的好几倍。这里用 Qt 自己的 qGray 权重 (11R+16G+5B)/32 逐像素算，
   权重与原实现一致；只有 32 位格式直接算，其它格式（RGB888/调色板）仍然交回 Qt。 */
static QImage toGray8Manual(const QImage &src)
{
    const QImage s = (src.format() == QImage::Format_RGB32 || src.format() == QImage::Format_ARGB32
                      || src.format() == QImage::Format_ARGB32_Premultiplied)
                         ? src
                         : src.convertToFormat(QImage::Format_ARGB32);
    if (s.isNull())
        return {};
    const int w = s.width();
    const int h = s.height();
    QImage dst(w, h, QImage::Format_Grayscale8);
    if (dst.isNull())
        return {};
    for (int y = 0; y < h; ++y) {
        const QRgb *p = reinterpret_cast<const QRgb *>(s.constScanLine(y));
        uchar *q = dst.scanLine(y);
        for (int x = 0; x < w; ++x) {
            const QRgb c = p[x];
            q[x] = uchar(((qRed(c) * 11 + qGreen(c) * 16 + qBlue(c) * 5)) >> 5);
        }
    }
    return dst;
}

/* DataMatrix 路径与 OpenCV cvtColor(BGR2GRAY) 对齐：产品级 DataCode 先做
   cv::cvtColor 再把 CV_8UC1 交给 QZXing；裸 QZXing 从彩色图进来时若继续用
   Qt 的 11/16/5 权重，低对比样本会与产品级灰度图差 1~2 个灰阶，足以让
   已经能解的旋转候选失手。只在启用 DM 时走这套权重，QR/1D 保持原行为。 */
static QImage toGray8ManualOpenCv(const QImage &src)
{
    const QImage s = (src.format() == QImage::Format_RGB32 || src.format() == QImage::Format_ARGB32
                      || src.format() == QImage::Format_ARGB32_Premultiplied)
                         ? src
                         : src.convertToFormat(QImage::Format_ARGB32);
    if (s.isNull())
        return {};
    const int w = s.width();
    const int h = s.height();
    QImage dst(w, h, QImage::Format_Grayscale8);
    if (dst.isNull())
        return {};
    for (int y = 0; y < h; ++y) {
        const QRgb *p = reinterpret_cast<const QRgb *>(s.constScanLine(y));
        uchar *q = dst.scanLine(y);
        for (int x = 0; x < w; ++x) {
            const QRgb c = p[x];
            q[x] = uchar((qRed(c) * 77 + qGreen(c) * 150 + qBlue(c) * 29 + 128) >> 8);
        }
    }
    return dst;
}

/* 最近邻缩放（手写，任意比例）：QImage::scaled(Qt::FastTransformation) 在 Qt6 里对
   Format_Grayscale8 没有快速路径，会退化成通用平滑缩放——280x280 → 560x560 实测 45.9 ms、
   280x280 → 140x140 实测 41 ms，是整条兜底链最贵的一步。FastTransformation 的定义就是
   最近邻（dst(x,y) = src(x*sw/dw, y*sh/dh)），手写一遍语义完全一致。 */
static QImage scaleNearestGray(const QImage &src, int w, int h)
{
    const int sw = src.width();
    const int sh = src.height();
    if (w <= 0 || h <= 0 || sw <= 0 || sh <= 0)
        return {};
    if (w == sw && h == sh)
        return src;
    QImage dst(w, h, QImage::Format_Grayscale8);
    if (dst.isNull())
        return {};
    for (int y = 0; y < h; ++y) {
        const uchar *s = src.constScanLine((int)((qint64)y * sh / h));
        uchar *d = dst.scanLine(y);
        if (w == sw) {
            memcpy(d, s, (size_t)w);
            continue;
        }
        for (int x = 0; x < w; ++x)
            d[x] = s[(int)((qint64)x * sw / w)];
    }
    return dst;
}

/* 双线性缩放（手写，上/下采样都支持）：flattenGray 把 1/8 分辨率的纸面亮度图放大回原图，
   原来用 QImage::scaled(SmoothTransformation)，在 Format_Grayscale8 上会落到 Qt 的通用
   平滑路径——280x280 实测 41 ms，而这只是背景亮度图。放大用双线性即与 Qt 的
   SmoothTransformation 等效（上采样时它就是双线性）；下采样时它同样是"按目标像素中心
   双线性取样"，与 Qt 平滑下采样口径一致（都不是块均值，块均值另见 flattenGray 的
   降采样注释：那里必须块均值，是特意没用 Qt）。整数实现约 0.2 ms。 */
static QImage scaleBilinearGray(const QImage &src, int w, int h)
{
    const int sw = src.width();
    const int sh = src.height();
    if (sw <= 0 || sh <= 0 || w <= 0 || h <= 0)
        return {};
    if (sw == w && sh == h)
        return src;
    QImage dst(w, h, QImage::Format_Grayscale8);
    if (dst.isNull())
        return {};
    std::vector<int> x0s(w), x1s(w), fxi(w);
    const double sx = double(sw) / double(w);
    for (int x = 0; x < w; ++x) {
        double fx = (x + 0.5) * sx - 0.5;
        if (fx < 0.0)
            fx = 0.0;
        int ix = int(fx);
        if (ix > sw - 1)
            ix = sw - 1;
        x0s[x] = ix;
        x1s[x] = std::min(ix + 1, sw - 1);
        fxi[x] = int((fx - ix) * 256.0 + 0.5);
    }
    const double sy = double(sh) / double(h);
    for (int y = 0; y < h; ++y) {
        double fy = (y + 0.5) * sy - 0.5;
        if (fy < 0.0)
            fy = 0.0;
        int iy = int(fy);
        if (iy > sh - 1)
            iy = sh - 1;
        const int iy1 = std::min(iy + 1, sh - 1);
        const int fyi = int((fy - iy) * 256.0 + 0.5);
        const uchar *r0 = src.constScanLine(iy);
        const uchar *r1 = src.constScanLine(iy1);
        uchar *d = dst.scanLine(y);
        for (int x = 0; x < w; ++x) {
            const int fxv = fxi[x];
            const int v00 = r0[x0s[x]], v01 = r0[x1s[x]];
            const int v10 = r1[x0s[x]], v11 = r1[x1s[x]];
            const int top = v00 + (((v01 - v00) * fxv) >> 8);
            const int bot = v10 + (((v11 - v10) * fxv) >> 8);
            d[x] = uchar(top + (((bot - top) * fyi) >> 8));
        }
    }
    return dst;
}

/* 2x 最近邻放大（手写）：QImage::scaled(FastTransformation) 对 Format_Grayscale8 走的是
   Qt 的通用平滑缩放路径（Qt6 对 8 位灰度没有快速路径），280x280 → 560x560 实测要 45.9 ms，
   比它救回来的解码本身贵两个数量级。这里手写一遍，语义就是最近邻（每像素复制 2x2），
   输出与 Qt 的 FastTransformation 一致，耗时降到 0.2 ms 量级。 */
static QImage upscale2xNearest(const QImage &src)
{
    const int w = src.width();
    const int h = src.height();
    QImage dst(w * 2, h * 2, QImage::Format_Grayscale8);
    if (dst.isNull())
        return {};
    for (int y = 0; y < h * 2; ++y) {
        const uchar *s = src.constScanLine(y >> 1);
        uchar *d = dst.scanLine(y);
        for (int x = 0; x < w; ++x) {
            const uchar v = s[x];
            d[2 * x] = v;
            d[2 * x + 1] = v;
        }
    }
    return dst;
}

/* 3x3 灰度形态学：darkGrow=true 取邻域最小（暗区扩张 → 条变粗），
   false 取邻域最大（亮区扩张 → 条变细）。
   一维码的"印刷扩墨/收墨"在二值图上表现为条宽每边偏移约 1px，比例随之改变；
   用相反方向的形态学操作把这 1px 补回来，比换二值化阈值有效——阈值只能移动边界，
   而畸变本身就是边界位移。只在解码失败后按两个方向各试一次。 */
static QImage morph3x3Gray(const QImage &src, bool darkGrow)
{
    const int w = src.width();
    const int h = src.height();
    if (w < 3 || h < 3)
        return src;
    QImage dst(src.size(), QImage::Format_Grayscale8);
    for (int y = 0; y < h; ++y) {
        const uchar *p = src.constScanLine(y);
        const uchar *up = src.constScanLine(y > 0 ? y - 1 : 0);
        const uchar *dn = src.constScanLine(y < h - 1 ? y + 1 : h - 1);
        uchar *q = dst.scanLine(y);
        for (int x = 0; x < w; ++x) {
            const int xl = x > 0 ? x - 1 : 0;
            const int xr = x < w - 1 ? x + 1 : w - 1;
            uchar v = p[x];
            const uchar nb[8] = {up[xl], up[x], up[xr], p[xl], p[xr], dn[xl], dn[x], dn[xr]};
            for (int i = 0; i < 8; ++i)
                v = darkGrow ? std::min(v, nb[i]) : std::max(v, nb[i]);
            q[x] = v;
        }
    }
    return dst;
}

/* 在灰度图上按 deg 旋转，画布尺寸不变、空白填白。
   注意：不能用 QImage::transformed —— 灰度图没有 alpha，旋转后画布外填 0（黑），
   整张图会变成黑底，解码必然失败。
   也不再用 QPainter：QPainter 画到 Format_Grayscale8 上会先转 ARGB32 再转回来，
   140x140 转一次要 2 ms，deskewGray 的 21 个角度就是 41 ms（实测），比整条兜底链
   其余部分加起来还贵。这里按最近邻逆映射手写（SmoothPixmapTransform=false 的语义
   就是最近邻），19.6k 像素只要 0.05 ms。 */
static QImage rotateGrayWhite(const QImage &src, int deg)
{
    if (qzScaleCompat()) {
        QImage dst(src.size(), QImage::Format_Grayscale8);
        dst.fill(255);
        QPainter p(&dst);
        p.setRenderHint(QPainter::SmoothPixmapTransform, false);
        p.translate(src.width() / 2.0, src.height() / 2.0);
        p.rotate(deg);
        p.translate(-src.width() / 2.0, -src.height() / 2.0);
        p.drawImage(0, 0, src);
        p.end();
        return dst;
    }
    const int W = src.width();
    const int H = src.height();
    QImage dst(W, H, QImage::Format_Grayscale8);
    if (dst.isNull())
        return {};
    const double a = M_PI * deg / 180.0;
    const double c = std::cos(a);
    const double s = std::sin(a);
    const double cx = (W - 1) / 2.0;
    const double cy = (H - 1) / 2.0;
    for (int y = 0; y < H; ++y) {
        uchar *d = dst.scanLine(y);
        const double dy = y - cy;
        for (int x = 0; x < W; ++x) {
            const double dx = x - cx;
            const int ix = int(std::lround(c * dx + s * dy + cx));
            const int iy = int(std::lround(-s * dx + c * dy + cy));
            d[x] = (ix >= 0 && ix < W && iy >= 0 && iy < H) ? src.constScanLine(iy)[ix] : 255;
        }
    }
    return dst;
}

/* DM 的任意角度重试用双线性 + 边界复制（对应 cv::warpAffine 的 INTER_LINEAR+
   BORDER_REPLICATE）。最近邻在 5 px 模块、低对比边缘上会产生阶梯，检测器更难。 */
static QImage rotateGrayBilinear(const QImage &src, int deg)
{
    const int W = src.width();
    const int H = src.height();
    if (W < 8 || H < 8)
        return src;
    QImage dst(W, H, QImage::Format_Grayscale8);
    if (dst.isNull())
        return src;
    const double a = M_PI * deg / 180.0;
    const double c = std::cos(a);
    const double s = std::sin(a);
    /* 与 cv::getRotationMatrix2D(cv::Point2f(cols/2, rows/2), ...) 对齐：
       中心用 W/2、H/2，而不是像素索引中心 (W-1)/2。 */
    const double cx = W / 2.0;
    const double cy = H / 2.0;
    for (int y = 0; y < H; ++y) {
        uchar *d = dst.scanLine(y);
        const double dy = y - cy;
        for (int x = 0; x < W; ++x) {
            const double dx = x - cx;
            double ix = c * dx + s * dy + cx;
            double iy = -s * dx + c * dy + cy;
            ix = std::max(0.0, std::min(double(W - 1), ix));
            iy = std::max(0.0, std::min(double(H - 1), iy));
            const int x0 = int(std::floor(ix));
            const int y0 = int(std::floor(iy));
            const int x1 = std::min(x0 + 1, W - 1);
            const int y1 = std::min(y0 + 1, H - 1);
            const int fx = int((ix - x0) * 32.0 + 0.5);
            const int fy = int((iy - y0) * 32.0 + 0.5);
            const uchar *r0 = src.constScanLine(y0);
            const uchar *r1 = src.constScanLine(y1);
            const int wx0 = 32 - fx;
            const int wx1 = fx;
            const int wy0 = 32 - fy;
            const int wy1 = fy;
            const int val = int(r0[x0]) * wx0 * wy0 + int(r0[x1]) * wx1 * wy0
                            + int(r1[x0]) * wx0 * wy1 + int(r1[x1]) * wx1 * wy1;
            d[x] = uchar(qBound(0, (val + 512) >> 10, 255));
        }
    }
    return dst;
}

/* 列向投影方差：一维码条形与列方向对齐时最大，倾斜时下降。deskewGray 的判据。 */
static double columnVariance(const QImage &img, int stepX, int stepY)
{
    const int w = img.width();
    const int h = img.height();
    std::vector<double> col(w, 0.0);
    for (int y = 0; y < h; y += stepY) {
        const uchar *p = img.constScanLine(y);
        for (int x = 0; x < w; x += stepX)
            col[x] += double(255 - p[x]);
    }
    double sum = 0.0, sum2 = 0.0;
    int n = 0;
    for (int x = 0; x < w; x += stepX) {
        sum += col[x];
        sum2 += col[x] * col[x];
        ++n;
    }
    if (n == 0)
        return 0.0;
    const double mean = sum / n;
    return sum2 / n - mean * mean;
}

/* 倾斜校正。一维码对齐时，列向投影（每列暗像素数）是明显的高低两态，方差大；
   倾斜后条形被摊到多列上，方差显著下降。所以在 ±20°、2° 步长里取方差最大的角度。
   判据带 15% 的增益门限：纯正图不会因为噪声被误转。expand=false 保持画布尺寸不变。 */
static QImage deskewGray(const QImage &src, int *bestAngle, double *bestGain)
{
    const int W = src.width();
    const int H = src.height();
    *bestAngle = 0;
    *bestGain = 1.0;

    /* 性能：21 个角度如果都在原分辨率上旋转，代价约占整条兜底链的三分之一
       （实测 77 集 -deskew 每次省 1.5ms）。旋转只是为"打分"服务，判据本身是抽样统计，
       半分辨率足够，于是先在 1/2 图上扫角度，只对最优角做一次全分辨率旋转。
       打分口径两个尺度下都是列投影方差，增益门限沿用同一阈值。 */
    const int sw = std::max(24, W / 2);
    const int sh = std::max(16, H / 2);
    QImage small = qzScaleCompat()
                       ? src.scaled(sw, sh, Qt::IgnoreAspectRatio, Qt::FastTransformation)
                             .convertToFormat(QImage::Format_Grayscale8)
                       : scaleNearestGray(src, sw, sh);
    if (small.isNull())
        return src;
    const int stepXs = std::max(1, sw / 800);
    const int stepYs = std::max(1, sh / 120);

    const double base = columnVariance(small, stepXs, stepYs);
    double bestVar = base;
    int bestDeg = 0;
    for (int deg = -20; deg <= 20; deg += 2) {
        if (deg == 0)
            continue;
        QImage rot = rotateGrayWhite(small, deg);
        const double v = columnVariance(rot, stepXs, stepYs);
        if (v > bestVar) {
            bestVar = v;
            bestDeg = deg;
        }
    }
    if (bestDeg == 0 || base <= 0.0)
        return src;
    const double gain = bestVar / base;
    *bestAngle = bestDeg;
    *bestGain = gain;
    if (gain < 1.15)
        return src;
    return rotateGrayWhite(src, bestDeg); // 只在判据胜出时做一次全分辨率旋转
}

/* 2%/98% 分位动态范围（抽样）。用于判断"是否值得做对比度拉伸"：
   干净的横幅图范围接近 255，拉伸只会白费一次解码；低对比打印才需要。 */
static int grayP2P98Range(const QImage &src)
{
    const int w = src.width();
    const int h = src.height();
    if (w < 8 || h < 8)
        return 255;
    int hist[256] = {0};
    const int stepX = std::max(1, w / 160);
    const int stepY = std::max(1, h / 160);
    long long total = 0;
    for (int y = 0; y < h; y += stepY) {
        const uchar *p = src.constScanLine(y);
        for (int x = 0; x < w; x += stepX) {
            ++hist[p[x]];
            ++total;
        }
    }
    if (total <= 0)
        return 255;
    const long long need = total / 50;
    int lo = 0, hi = 255;
    long long acc = 0;
    for (int i = 0; i < 256; ++i) {
        acc += hist[i];
        if (acc >= need) { lo = i; break; }
    }
    acc = 0;
    for (int i = 255; i >= 0; --i) {
        acc += hist[i];
        if (acc >= need) { hi = i; break; }
    }
    return hi - lo;
}

/* 对比度拉伸：按 2%/98% 分位把动态范围铺满 0..255。
   针对低对比打印（条/空只差十几灰阶）——此时 zxing 的局部阈值已经把差值当噪声切。
   `hi-lo < 4` 时不动（近乎全平，没有可放大的信息）。 */
static QImage stretchGray(const QImage &src)
{
    const int w = src.width();
    const int h = src.height();
    if (w < 8 || h < 8)
        return src;
    int hist[256] = {0};
    for (int y = 0; y < h; ++y) {
        const uchar *p = src.constScanLine(y);
        for (int x = 0; x < w; ++x)
            ++hist[p[x]];
    }
    const long long total = 1LL * w * h;
    const long long need = total / 50; // 2%
    int lo = 0, hi = 255;
    long long acc = 0;
    for (int i = 0; i < 256; ++i) {
        acc += hist[i];
        if (acc >= need) { lo = i; break; }
    }
    acc = 0;
    for (int i = 255; i >= 0; --i) {
        acc += hist[i];
        if (acc >= need) { hi = i; break; }
    }
    if (hi - lo < 4)
        return src;
    uchar lut[256];
    for (int i = 0; i < 256; ++i) {
        const int v = (i - lo) * 255 / (hi - lo);
        lut[i] = uchar(qBound(0, v, 255));
    }
    QImage dst(src.size(), QImage::Format_Grayscale8);
    for (int y = 0; y < h; ++y) {
        const uchar *p = src.constScanLine(y);
        uchar *q = dst.scanLine(y);
        for (int x = 0; x < w; ++x)
            q[x] = lut[p[x]];
    }
    return dst;
}

/* 1%/99% autocontrast + 3×3 高斯 unsharp（radius=1, 150%, threshold=3）。
   这是 TT3 这类低对比 crop 的关键组合：zxing-cpp 3.1.1 的 DM 检测器在
   “先拉满动态范围、再做一次轻锐化”的图上才能稳定跟踪 L 边框；
   只拉伸或只高通都不够。 */
static QImage autocontrastUnsharpGray(const QImage &src)
{
    const int w = src.width();
    const int h = src.height();
    if (w < 8 || h < 8)
        return src;
    int hist[256] = {0};
    for (int y = 0; y < h; ++y) {
        const uchar *p = src.constScanLine(y);
        for (int x = 0; x < w; ++x)
            ++hist[p[x]];
    }
    const long long total = 1LL * w * h;
    const long long cut = total / 100; // 1%，与 PIL autocontrast(cutoff=1) 一致
    int hlow[256];
    std::copy(hist, hist + 256, hlow);
    long long c = cut;
    for (int i = 0; i < 256; ++i) {
        if (c > hlow[i]) { c -= hlow[i]; hlow[i] = 0; }
        else { hlow[i] -= int(c); break; }
    }
    c = cut;
    for (int i = 255; i >= 0; --i) {
        if (c > hlow[i]) { c -= hlow[i]; hlow[i] = 0; }
        else { hlow[i] -= int(c); break; }
    }
    int lo = 0, hi = 255;
    while (lo < 255 && hlow[lo] == 0) ++lo;
    while (hi > 0 && hlow[hi] == 0) --hi;
    if (hi - lo < 4)
        return src;

    QImage flat(w, h, QImage::Format_Grayscale8);
    if (flat.isNull())
        return src;
    uchar lut[256];
    const double scale = 255.0 / double(hi - lo);
    const double offset = -double(lo) * scale;
    for (int i = 0; i < 256; ++i)
        lut[i] = uchar(qBound(0, int(i * scale + offset), 255));
    for (int y = 0; y < h; ++y) {
        const uchar *p = src.constScanLine(y);
        uchar *q = flat.scanLine(y);
        for (int x = 0; x < w; ++x)
            q[x] = lut[p[x]];
    }
    {
        const QString dump = qEnvironmentVariable("QZ_DM_DUMP");
        if (!dump.isEmpty())
            flat.save(dump + "/front_flat_cpp.bmp");
    }

    /* Pillow 13 的 GaussianBlur(radius=1, passes=3) 实际是 3 次
       fractional box blur（radius≈0.25），不是一次 3×3 高斯。
       这里按它的 3-pass 水平/垂直 box 核实现，权重 1/6、2/3、1/6。 */
    constexpr unsigned kShift = 24;
    constexpr unsigned kOne = 1u << kShift;
    constexpr unsigned kFw = 2796203u;  // round(kOne / 6)
    constexpr unsigned kWw = 11184810u; // round(2 * kOne / 3)
    QImage tmp(w, h, QImage::Format_Grayscale8);
    QImage blur(w, h, QImage::Format_Grayscale8);
    if (tmp.isNull() || blur.isNull())
        return flat;

    auto boxH = [&](const QImage &in, QImage &out) {
        for (int y = 0; y < h; ++y) {
            const uchar *p = in.constScanLine(y);
            uchar *q = out.scanLine(y);
            for (int x = 0; x < w; ++x) {
                const int xm = std::max(0, x - 1);
                const int xp = std::min(w - 1, x + 1);
                const unsigned sum = kWw * unsigned(p[x])
                                   + kFw * (unsigned(p[xm]) + unsigned(p[xp]));
                q[x] = uchar((sum + (1u << (kShift - 1))) >> kShift);
            }
        }
    };
    auto boxV = [&](const QImage &in, QImage &out) {
        for (int y = 0; y < h; ++y) {
            const int ym = std::max(0, y - 1);
            const int yp = std::min(h - 1, y + 1);
            const uchar *pm = in.constScanLine(ym);
            const uchar *pc = in.constScanLine(y);
            const uchar *pp = in.constScanLine(yp);
            uchar *q = out.scanLine(y);
            for (int x = 0; x < w; ++x) {
                const unsigned sum = kWw * unsigned(pc[x])
                                   + kFw * (unsigned(pm[x]) + unsigned(pp[x]));
                q[x] = uchar((sum + (1u << (kShift - 1))) >> kShift);
            }
        }
    };

    QImage blurSrc = flat;
    for (int i = 0; i < 3; ++i) {
        boxH(blurSrc, tmp);
        blurSrc = tmp;
        tmp = QImage(w, h, QImage::Format_Grayscale8);
        if (tmp.isNull())
            return flat;
    }
    for (int i = 0; i < 3; ++i) {
        boxV(blurSrc, tmp);
        blurSrc = tmp;
        tmp = QImage(w, h, QImage::Format_Grayscale8);
        if (tmp.isNull())
            return flat;
    }
    blur = blurSrc;

    QImage dst(w, h, QImage::Format_Grayscale8);
    if (dst.isNull())
        return flat;
    for (int y = 0; y < h; ++y) {
        const uchar *p = flat.constScanLine(y);
        const uchar *b = blur.constScanLine(y);
        uchar *q = dst.scanLine(y);
        for (int x = 0; x < w; ++x) {
            const int d = int(p[x]) - int(b[x]);
            const int v = std::abs(d) > 2 ? int(p[x]) + (d * 150) / 100 : int(p[x]);
            q[x] = uchar(qBound(0, v, 255));
        }
    }
    return dst;
}

/* 局部归一化：减掉半径 radius 的局部均值，再按 2%/98% 分位拉回 0..255。
   DataMatrix 的低对比模块（尤其暗底、亮划痕、局部反光）用全局拉伸时会被背景
   占多数的直方图吃掉；这一档只看邻域，等效于 DmPreprocess 的 case 9（σ=8），
   但用积分图做盒式均值，QZXing 不引入 OpenCV 依赖。 */
static QImage highpassNormalizeGray(const QImage &src, int radius)
{
    const int w = src.width();
    const int h = src.height();
    if (w < 16 || h < 16 || radius < 1)
        return src;
    /* 积分图是 qint64：4K 图也不溢出；超过 3MP 时不做，避免一次重试吃掉几十 MB。 */
    if (1LL * w * h > 3000000)
        return src;
    const int stride = w + 1;
    std::vector<qint64> integral(size_t(stride) * size_t(h + 1), 0);
    for (int y = 0; y < h; ++y) {
        const uchar *p = src.constScanLine(y);
        qint64 rowSum = 0;
        const size_t rowOff = size_t(y) * size_t(stride);
        const size_t nextOff = rowOff + size_t(stride);
        for (int x = 0; x < w; ++x) {
            rowSum += p[x];
            integral[nextOff + size_t(x + 1)] = integral[rowOff + size_t(x + 1)] + rowSum;
        }
    }

    QImage hp(w, h, QImage::Format_Grayscale8);
    if (hp.isNull())
        return src;
    for (int y = 0; y < h; ++y) {
        const uchar *p = src.constScanLine(y);
        uchar *q = hp.scanLine(y);
        const int y0 = std::max(0, y - radius);
        const int y1 = std::min(h - 1, y + radius);
        const size_t top = size_t(y0) * size_t(stride);
        const size_t bottom = size_t(y1 + 1) * size_t(stride);
        for (int x = 0; x < w; ++x) {
            const int x0 = std::max(0, x - radius);
            const int x1 = std::min(w - 1, x + radius);
            const qint64 sum = integral[bottom + size_t(x1 + 1)]
                               - integral[top + size_t(x1 + 1)]
                               - integral[bottom + size_t(x0)]
                               + integral[top + size_t(x0)];
            const int area = (x1 - x0 + 1) * (y1 - y0 + 1);
            const int mean = int(sum / area);
            q[x] = uchar(qBound(0, int(p[x]) - mean + 128, 255));
        }
    }
    return stretchGray(hp);
}

/* 轻量 CLAHE（8×8 网格、clipLimit≈2）：OpenCV 的 createCLAHE(2.0, Size(8,8)) 在
   DataCode 级联里是低对比 DM 的有效档；QZXing 不链接 OpenCV，这里按同样的分块
   直方图 + 双线性插值实现，避免为了一个预处理把 OpenCV 拖进 QZXing.dll。 */
static QImage claheGray(const QImage &src, int gridX = 8, int gridY = 8, double clipLimit = 2.0)
{
    const int w = src.width();
    const int h = src.height();
    if (w < 32 || h < 32 || gridX < 1 || gridY < 1)
        return src;
    const int tw = (w + gridX - 1) / gridX;
    const int th = (h + gridY - 1) / gridY;
    std::vector<int> hist(size_t(gridX) * size_t(gridY) * 256, 0);
    for (int y = 0; y < h; ++y) {
        const int ty = std::min(y / th, gridY - 1);
        const uchar *p = src.constScanLine(y);
        for (int x = 0; x < w; ++x) {
            const int tx = std::min(x / tw, gridX - 1);
            ++hist[(size_t(ty) * size_t(gridX) + size_t(tx)) * 256 + p[x]];
        }
    }

    std::vector<uchar> maps(size_t(gridX) * size_t(gridY) * 256, 0);
    for (int ty = 0; ty < gridY; ++ty) {
        for (int tx = 0; tx < gridX; ++tx) {
            int *hh = &hist[(size_t(ty) * size_t(gridX) + size_t(tx)) * 256];
            int area = 0;
            for (int i = 0; i < 256; ++i)
                area += hh[i];
            if (area <= 0)
                continue;
            const int limit = std::max(1, int(clipLimit * double(area) / 256.0));
            int excess = 0;
            for (int i = 0; i < 256; ++i) {
                if (hh[i] > limit) {
                    excess += hh[i] - limit;
                    hh[i] = limit;
                }
            }
            if (excess > 0) {
                const int step = excess / 256;
                const int residual = excess % 256;
                for (int i = 0; i < 256; ++i)
                    hh[i] += step + (i < residual ? 1 : 0);
            }
            int cdfMin = 0;
            int sum = 0;
            for (int i = 0; i < 256; ++i) {
                sum += hh[i];
                if (cdfMin == 0 && sum > 0)
                    cdfMin = sum;
                if (sum > cdfMin)
                    maps[(size_t(ty) * size_t(gridX) + size_t(tx)) * 256 + i]
                        = uchar(qBound(0, (sum - cdfMin) * 255 / std::max(1, area - cdfMin), 255));
            }
        }
    }

    QImage dst(w, h, QImage::Format_Grayscale8);
    if (dst.isNull())
        return src;
    for (int y = 0; y < h; ++y) {
        const uchar *p = src.constScanLine(y);
        uchar *q = dst.scanLine(y);
        const double gy = (double(y) + 0.5) / double(h) * double(gridY) - 0.5;
        int y0 = int(std::floor(gy));
        const int y1 = std::min(std::max(y0 + 1, 0), gridY - 1);
        y0 = std::min(std::max(y0, 0), gridY - 1);
        const int fy = int((gy - std::floor(gy)) * 256.0 + 0.5);
        for (int x = 0; x < w; ++x) {
            const double gx = (double(x) + 0.5) / double(w) * double(gridX) - 0.5;
            int x0 = int(std::floor(gx));
            const int x1 = std::min(std::max(x0 + 1, 0), gridX - 1);
            x0 = std::min(std::max(x0, 0), gridX - 1);
            const int fx = int((gx - std::floor(gx)) * 256.0 + 0.5);
            const size_t i00 = (size_t(y0) * size_t(gridX) + size_t(x0)) * 256 + p[x];
            const size_t i01 = (size_t(y0) * size_t(gridX) + size_t(x1)) * 256 + p[x];
            const size_t i10 = (size_t(y1) * size_t(gridX) + size_t(x0)) * 256 + p[x];
            const size_t i11 = (size_t(y1) * size_t(gridX) + size_t(x1)) * 256 + p[x];
            const int top = int(maps[i00]) + ((int(maps[i01]) - int(maps[i00])) * fx >> 8);
            const int bot = int(maps[i10]) + ((int(maps[i11]) - int(maps[i10])) * fx >> 8);
            q[x] = uchar(qBound(0, top + (((bot - top) * fy) >> 8), 255));
        }
    }
    return dst;
}

static QImage flattenGray(const QImage &src, bool *applied = nullptr)
{
    if (applied)
        *applied = false;
    const int w = src.width();
    const int h = src.height();
    if (w < 32 || h < 16)
        return src;
    const int sw = std::max(8, w / 8);
    const int sh = std::max(6, h / 8);
    /* 降采样必须"块均值"，不能用 QImage::scaled(SmoothTransformation)：
       后者在 8 倍缩小下只是双线性取样，会漏掉大量源像素、产生混叠，
       纸面亮度估计因此出现噪点，归一化后的图反而解不出（实测 shadow70 卡在这）。 */
    QImage small(sw, sh, QImage::Format_Grayscale8);
    for (int y = 0; y < sh; ++y) {
        const int y0 = y * h / sh;
        const int y1 = std::max(y0 + 1, (y + 1) * h / sh);
        uchar *q = small.scanLine(y);
        for (int x = 0; x < sw; ++x) {
            const int x0 = x * w / sw;
            const int x1 = std::max(x0 + 1, (x + 1) * w / sw);
            int s = 0, n = 0;
            for (int yy = y0; yy < y1; ++yy) {
                const uchar *row = src.constScanLine(yy);
                for (int xx = x0; xx < x1; ++xx) {
                    s += row[xx];
                    ++n;
                }
            }
            q[x] = uchar(s / n);
        }
    }
    /* 再补一遍 [1 2 1] 可分离平滑。块均值单独用会在纸面估计里留下量化台阶，
       shadow70（七成宽度落进阴影）会卡在台阶上解不出；加这步后与 PIL 的支撑缩放核等效。 */
    {
        QImage tmp(sw, sh, QImage::Format_Grayscale8);
        for (int y = 0; y < sh; ++y) {
            const uchar *p = small.constScanLine(y);
            uchar *q = tmp.scanLine(y);
            for (int x = 0; x < sw; ++x) {
                const int a = p[std::max(0, x - 1)];
                const int b = p[x];
                const int c = p[std::min(sw - 1, x + 1)];
                q[x] = uchar((a + 2 * b + c) / 4);
            }
        }
        for (int y = 0; y < sh; ++y) {
            uchar *q = small.scanLine(y);
            const uchar *u = tmp.constScanLine(std::max(0, y - 1));
            const uchar *m = tmp.constScanLine(y);
            const uchar *d = tmp.constScanLine(std::min(sh - 1, y + 1));
            for (int x = 0; x < sw; ++x)
                q[x] = uchar((u[x] + 2 * m[x] + d[x]) / 4);
        }
    }
    /* 窗口必须"窄"：只要覆盖几个模块宽即可。窗口一大就会横跨明暗交界，
       把亮侧 255 当成阴影区的纸面亮度，归一化等于没做（实测 shadow30 整组失守）。
       纵横各 ±2（1/8 图上，约合原图 ±16px），且不做平滑——平滑会把交界抹宽。 */
    const int rx = 2;
    const int ry = 2;

    std::vector<uchar> buf(size_t(sw) * sh);
    for (int y = 0; y < sh; ++y) { // 水平 max
        const uchar *p = small.constScanLine(y);
        uchar *q = &buf[size_t(y) * sw];
        for (int x = 0; x < sw; ++x) {
            uchar v = 0;
            const int a = std::max(0, x - rx);
            const int b = std::min(sw - 1, x + rx);
            for (int i = a; i <= b; ++i)
                v = std::max(v, p[i]);
            q[x] = v;
        }
    }
    QImage bg(sw, sh, QImage::Format_Grayscale8);
    for (int y = 0; y < sh; ++y) { // 垂直 max
        uchar *q = bg.scanLine(y);
        for (int x = 0; x < sw; ++x) {
            uchar v = 0;
            const int a = std::max(0, y - ry);
            const int b = std::min(sh - 1, y + ry);
            for (int i = a; i <= b; ++i)
                v = std::max(v, buf[size_t(i) * sw + x]);
            q[x] = v;
        }
    }

    /* 闸门与归一化共用同一次纸面亮度估计：p90/p10 差得不多就说明打光本来就均匀，
       直接返回原图（调用方据此跳过那一次解码）。均匀打光下 (p90-p10)/p90 接近 0，
       侧光/阴影显著抬高；阈值 0.15 见报告 21.9 的实测口径。 */
    {
        std::vector<uchar> sorted(size_t(sw) * sh);
        for (int y = 0; y < sh; ++y) {
            const uchar *p = bg.constScanLine(y);
            for (int x = 0; x < sw; ++x)
                sorted[size_t(y) * sw + x] = p[x];
        }
        std::sort(sorted.begin(), sorted.end());
        const size_t n = sorted.size();
        const uchar p10 = sorted[size_t(n * 0.10)];
        const uchar p90 = sorted[std::min(n - 1, size_t(n * 0.90))];
        if (p90 < 16 || double(p90 - p10) / double(p90) <= 0.15)
            return src;
    }
    if (applied)
        *applied = true;

    QImage bgFull = qzScaleCompat()
                        ? bg.scaled(w, h, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
                              .convertToFormat(QImage::Format_Grayscale8)
                        : scaleBilinearGray(bg, w, h);
    QImage dst(src.size(), QImage::Format_Grayscale8);
    for (int y = 0; y < h; ++y) {
        const uchar *p = src.constScanLine(y);
        const uchar *b = bgFull.constScanLine(y);
        uchar *q = dst.scanLine(y);
        for (int x = 0; x < w; ++x) {
            const int den = std::max(int(b[x]), 12);
            const int v = int(p[x]) * 255 / den;
            q[x] = uchar(qBound(0, v, 255));
        }
    }
    return dst;
}

/* 强化锐化：5x5 高斯模糊核（[1 4 6 4 1] 可分离）后做 unsharp，k=2.5。
   针对"3px 模块 + sigma≈2"这类中重度模糊：radius=1 的 3x3 锐化在高斯半径大时
   只能抬升近邻对比，抬不动 5px 尺度上的梯度，需要更大半径的核。 */
static QImage sharpenGrayStrong(const QImage &src)
{
    const int w = src.width();
    const int h = src.height();
    if (w < 5 || h < 5)
        return src;
    const int k5[5] = {1, 4, 6, 4, 1};
    QImage tmp(src.size(), QImage::Format_Grayscale8);
    QImage dst(src.size(), QImage::Format_Grayscale8);
    // 水平 1 遍
    for (int y = 0; y < h; ++y) {
        const uchar *p = src.constScanLine(y);
        uchar *q = tmp.scanLine(y);
        for (int x = 0; x < w; ++x) {
            int s = 0;
            for (int k = -2; k <= 2; ++k) {
                const int xi = qBound(0, x + k, w - 1);
                s += k5[k + 2] * p[xi];
            }
            q[x] = uchar(s / 16);
        }
    }
    // 垂直 1 遍 + unsharp
    for (int y = 0; y < h; ++y) {
        const uchar *p = src.constScanLine(y);
        uchar *q = dst.scanLine(y);
        for (int x = 0; x < w; ++x) {
            int s = 0;
            for (int k = -2; k <= 2; ++k) {
                const int yi = qBound(0, y + k, h - 1);
                s += k5[k + 2] * tmp.constScanLine(yi)[x];
            }
            const int blur = s / 16;
            const int v = p[x] + 5 * (p[x] - blur) / 2;
            q[x] = uchar(qBound(0, v, 255));
        }
    }
    return dst;
}

/* ===================== DM 前端 v1：FP/频域候选 + PQI =====================
   这是 CnVisX DM 前端的轻量近似，不替代 zxing 的 DMDetector：
   - FP 近似：用 ROI 内强梯度像素的 L 边方向一致性做“L 边框支持度”评分；
   - 频域近似：对 ROI 做方向投影，用 DFT 找模块节距的主峰（频域峰值）；
   - 候选评分：频域峰 + L 边方向 + 对比度 = PQI，只把最高分候选送进解码；
   - 目的：把“全图 8 预处理 × 3 二值化 × 14 角度”的盲试，变成 1~2 个候选。
   纯 Qt/QImage 实现，不引入 OpenCV 依赖；坐标仍按整图旋转，复用 dmRetryRotation
   的逆变换，避免候选裁剪带来的坐标映射问题。 */
struct DmFrontEndCandidate {
    double angle = 0.0;       // 码的边方向（度）；解码时旋转 -angle
    double pitch = 0.0;       // 投影 DFT 估出的模块节距（分析图 px）
    double freqScore = 0.0;   // 频域峰值显著性
    double edgeScore = 0.0;   // L 边方向一致度
    double contrast = 0.0;    // ROI 的 2%/98% 对比度
    double pqi = 0.0;         // 综合质量分
    double gridCoverage = 0.0;// CnVisX candidate_score_grid 的网格线覆盖率
    int gridRows = 0;         // 命中的 ECC200 行数
    int gridCols = 0;         // 命中的 ECC200 列数
    QRect roiFull;            // 原图坐标的候选 ROI
};

static QImage dmAnalysisImage(const QImage &src, int maxDim)
{
    const int w = src.width();
    const int h = src.height();
    const int m = std::max(w, h);
    if (m <= maxDim || w < 16 || h < 16)
        return src;
    const double s = double(maxDim) / double(m);
    const int nw = std::max(16, int(std::lround(w * s)));
    const int nh = std::max(16, int(std::lround(h * s)));
    QImage out = scaleBilinearGray(src, nw, nh);
    return out.isNull() ? src : out;
}

/* 用强梯度像素的行/列投影找码的大致 ROI。不是精确定位，只用于把频域分析
   限制在码附近，避免背景纹理把投影峰淹没。 */
static QRect dmGradientRoi(const QImage &img, double *densityOut)
{
    const int w = img.width();
    const int h = img.height();
    if (w < 16 || h < 16)
        return QRect(0, 0, w, h);
    std::vector<int> rowSum(h, 0), colSum(w, 0);
    std::vector<int> gvals;
    gvals.reserve(size_t((w / 2) * (h / 2)));
    const int step = 2;
    for (int y = 1; y < h - 1; y += step) {
        const uchar *p0 = img.constScanLine(y - 1);
        const uchar *p1 = img.constScanLine(y);
        const uchar *p2 = img.constScanLine(y + 1);
        for (int x = 1; x < w - 1; x += step) {
            const int gx = -int(p0[x - 1]) - 2 * int(p1[x - 1]) - int(p2[x - 1])
                           + int(p0[x + 1]) + 2 * int(p1[x + 1]) + int(p2[x + 1]);
            const int gy = -int(p0[x - 1]) - 2 * int(p0[x]) - int(p0[x + 1])
                           + int(p2[x - 1]) + 2 * int(p2[x]) + int(p2[x + 1]);
            const int g = std::abs(gx) + std::abs(gy);
            if (g <= 4)
                continue;
            gvals.push_back(g);
            rowSum[y] += g;
            colSum[x] += g;
        }
    }
    if (gvals.size() < 64)
        return QRect(0, 0, w, h);

    std::vector<int> tmp = gvals;
    const size_t k = std::min(tmp.size() - 1, size_t(tmp.size() * 0.80));
    std::nth_element(tmp.begin(), tmp.begin() + k, tmp.end());

    int maxRow = 0, maxCol = 0;
    for (int v : rowSum) maxRow = std::max(maxRow, v);
    for (int v : colSum) maxCol = std::max(maxCol, v);
    const int rowThr = std::max(1, int(maxRow * 0.22));
    const int colThr = std::max(1, int(maxCol * 0.22));

    int x0 = w, x1 = -1, y0 = h, y1 = -1;
    for (int x = 0; x < w; ++x)
        if (colSum[x] >= colThr) { x0 = std::min(x0, x); x1 = std::max(x1, x); }
    for (int y = 0; y < h; ++y)
        if (rowSum[y] >= rowThr) { y0 = std::min(y0, y); y1 = std::max(y1, y); }
    if (x1 < x0 || y1 < y0)
        return QRect(0, 0, w, h);

    int rx0 = std::max(0, x0 - (x1 - x0) / 8);
    int rx1 = std::min(w - 1, x1 + (x1 - x0) / 8);
    int ry0 = std::max(0, y0 - (y1 - y0) / 8);
    int ry1 = std::min(h - 1, y1 + (y1 - y0) / 8);
    QRect roi(rx0, ry0, rx1 - rx0 + 1, ry1 - ry0 + 1);
    if (roi.width() * roi.height() < 64 || roi.width() < 12 || roi.height() < 12)
        return QRect(0, 0, w, h);
    if (roi.width() > w * 9 / 10 && roi.height() > h * 9 / 10)
        return QRect(0, 0, w, h);

    if (densityOut) {
        long long sum = 0;
        int n = 0;
        for (int y = roi.top(); y <= roi.bottom(); y += 2) {
            const uchar *p0 = img.constScanLine(std::max(0, y - 1));
            const uchar *p1 = img.constScanLine(y);
            const uchar *p2 = img.constScanLine(std::min(h - 1, y + 1));
            for (int x = roi.left(); x <= roi.right(); x += 2) {
                const int gx = -int(p0[std::max(0, x - 1)]) - 2 * int(p1[std::max(0, x - 1)]) - int(p2[std::max(0, x - 1)])
                               + int(p0[std::min(w - 1, x + 1)]) + 2 * int(p1[std::min(w - 1, x + 1)]) + int(p2[std::min(w - 1, x + 1)]);
                const int gy = -int(p0[std::max(0, x - 1)]) - 2 * int(p0[x]) - int(p0[std::min(w - 1, x + 1)])
                               + int(p2[std::max(0, x - 1)]) + 2 * int(p2[x]) + int(p2[std::min(w - 1, x + 1)]);
                sum += std::abs(gx) + std::abs(gy);
                ++n;
            }
        }
        *densityOut = n ? double(sum) / double(n) / 255.0 : 0.0;
    }
    return roi;
}

/* 亮标签 ROI：TT3 这类“暗背景上的亮标签/小码”，梯度会被背景纹理主导；
   用亮度阈值先框住亮区，再在这个 ROI 内做方向/节距分析。找不到合理亮区
   时返回空 QRect，由梯度 ROI 兜底。 */
static QRect dmBrightRoi(const QImage &img)
{
    const int w = img.width();
    const int h = img.height();
    if (w < 16 || h < 16)
        return {};
    int hist[256] = {0};
    int total = 0;
    for (int y = 0; y < h; y += 2) {
        const uchar *p = img.constScanLine(y);
        for (int x = 0; x < w; x += 2) { ++hist[p[x]]; ++total; }
    }
    if (total < 64)
        return {};
    int acc = 0, thr = 128;
    const int p75 = total * 3 / 4;
    for (int i = 0; i < 256; ++i) {
        acc += hist[i];
        if (acc >= p75) { thr = std::max(96, i); break; }
    }
    /* 亮度阈值 + 最大连通域：TT3 的亮标签只占中间一块，行/列投影会被
       四角高光连成整幅图，必须用连通域把标签孤立出来。 */
    std::vector<unsigned char> bin(size_t(w) * h, 0);
    for (int y = 0; y < h; y += 2) {
        const uchar *p = img.constScanLine(y);
        for (int x = 0; x < w; x += 2)
            if (int(p[x]) > thr)
                bin[size_t(y) * w + x] = 1;
    }
    std::vector<int> stack;
    std::vector<unsigned char> seen(size_t(w) * h, 0);
    QRect best;
    long long bestArea = 0;
    for (int sy = 0; sy < h; sy += 2) {
        for (int sx = 0; sx < w; sx += 2) {
            const size_t idx = size_t(sy) * w + sx;
            if (!bin[idx] || seen[idx])
                continue;
            stack.clear();
            stack.push_back(int(idx));
            seen[idx] = 1;
            long long area = 0;
            int bx0 = w, bx1 = -1, by0 = h, by1 = -1;
            while (!stack.empty()) {
                const int cur = stack.back();
                stack.pop_back();
                const int x = cur % w;
                const int y = cur / w;
                ++area;
                bx0 = std::min(bx0, x); bx1 = std::max(bx1, x);
                by0 = std::min(by0, y); by1 = std::max(by1, y);
                const int nx[4] = {x - 2, x + 2, x, x};
                const int ny[4] = {y, y, y - 2, y + 2};
                for (int k = 0; k < 4; ++k) {
                    if (nx[k] < 0 || nx[k] >= w || ny[k] < 0 || ny[k] >= h)
                        continue;
                    const size_t ni = size_t(ny[k]) * w + nx[k];
                    if (bin[ni] && !seen[ni]) {
                        seen[ni] = 1;
                        stack.push_back(int(ni));
                    }
                }
            }
            const int bw = bx1 - bx0 + 1;
            const int bh = by1 - by0 + 1;
            if (bw < 24 || bh < 16 || bw > w * 4 / 5 || bh > h * 4 / 5)
                continue;
            const double ar = double(bw) / double(bh);
            if (ar < 0.25 || ar > 4.5)
                continue;
            if (area > bestArea) {
                bestArea = area;
                best = QRect(bx0, by0, bw, bh);
            }
        }
    }
    if (best.isEmpty() || bestArea < (long long)w * h / 240)
        return {};
    int rx0 = std::max(0, best.left() - best.width() / 12);
    int rx1 = std::min(w - 1, best.right() + best.width() / 12);
    int ry0 = std::max(0, best.top() - best.height() / 12);
    int ry1 = std::min(h - 1, best.bottom() + best.height() / 12);
    QRect roi(rx0, ry0, rx1 - rx0 + 1, ry1 - ry0 + 1);
    if (roi.width() < 24 || roi.height() < 16 || roi.width() * roi.height() > w * h * 9 / 10)
        return {};
    return roi;
}

static QRect dmPickRoi(const QImage &img, double *densityOut)
{
    QRect bright = dmBrightRoi(img);
    QRect grad = dmGradientRoi(img, densityOut);
    if (!bright.isEmpty()) {
        /* 亮区明显小于梯度区时，亮区更可能是码所在的标签；否则用梯度区。 */
        if (bright.width() * bright.height() < grad.width() * grad.height() * 4 / 5)
            return bright;
    }
    return grad;
}

/* 方向投影 + DFT：把 ROI 内暗像素投到与角度垂直的方向，找模块节距的主频峰。
   返回峰值显著性（max magnitude / 平均 magnitude），pitchOut 为 N / peakBin。 */
static double dmProjectionPeak(const QImage &img, const QRect &roi,
                               double angleDeg, double *pitchOut)
{
    const int w = img.width();
    const int h = img.height();
    const double a = M_PI * angleDeg / 180.0;
    const double c = std::cos(a);
    const double s = std::sin(a);
    const int x0 = std::max(0, roi.left());
    const int x1 = std::min(w - 1, roi.right());
    const int y0 = std::max(0, roi.top());
    const int y1 = std::min(h - 1, roi.bottom());

    double uMin = 1e30, uMax = -1e30;
    for (int y : {y0, y1}) {
        for (int x : {x0, x1}) {
            const double u = x * c + y * s;
            uMin = std::min(uMin, u);
            uMax = std::max(uMax, u);
        }
    }
    if (!(uMax > uMin))
        return 0.0;
    const int bins = std::min(512, std::max(8, int(std::ceil(uMax - uMin)) + 2));
    std::vector<double> prof(bins, 0.0);
    for (int y = y0; y <= y1; ++y) {
        const uchar *p = img.constScanLine(y);
        for (int x = x0; x <= x1; ++x) {
            const int b = int((x * c + y * s) - uMin);
            if (b >= 0 && b < bins)
                prof[b] += 255.0 - double(p[x]);
        }
    }
    double mean = 0.0;
    for (double v : prof) mean += v;
    mean /= double(bins);
    for (double &v : prof) v -= mean;

    const int n = bins;
    const int kMin = std::max(4, int(std::ceil(double(n) / 40.0))); // 节距 ≤40px
    const int kMax = std::min(n / 2, std::max(kMin + 1, int(std::floor(double(n) / 3.0)))); // 节距 ≥3px
    double maxMag = 0.0, sumMag = 0.0;
    int bestK = 0;
    for (int k = kMin; k <= kMax; ++k) {
        double re = 0.0, im = 0.0;
        const double wk = 2.0 * M_PI * double(k) / double(n);
        for (int i = 0; i < n; ++i) {
            re += prof[i] * std::cos(wk * i);
            im -= prof[i] * std::sin(wk * i);
        }
        const double mag = std::sqrt(re * re + im * im);
        sumMag += mag;
        if (mag > maxMag) { maxMag = mag; bestK = k; }
    }
    if (pitchOut)
        *pitchOut = bestK > 0 ? double(n) / double(bestK) : 0.0;
    const int count = std::max(1, kMax - kMin + 1);
    return maxMag / (sumMag / double(count) + 1e-9);
}

/* FP 近似：ROI 内强梯度方向与候选边方向（以及其垂直方向）的一致度。
   DataMatrix 的 L 实边 + 交替边都以这两个方向为主，方向一致度可作为
   “L 边框支持度”的快速代理，避免在 QZXing 内实现完整 finder pattern 巡线。 */
static double dmEdgeAlignment(const QImage &img, const QRect &roi, double angleDeg)
{
    const int w = img.width();
    const int h = img.height();
    const double target = M_PI * angleDeg / 180.0;
    double wsum = 0.0, score = 0.0;
    const int x0 = std::max(1, roi.left());
    const int x1 = std::min(w - 2, roi.right());
    const int y0 = std::max(1, roi.top());
    const int y1 = std::min(h - 2, roi.bottom());
    for (int y = y0; y <= y1; y += 2) {
        const uchar *p0 = img.constScanLine(y - 1);
        const uchar *p1 = img.constScanLine(y);
        const uchar *p2 = img.constScanLine(y + 1);
        for (int x = x0; x <= x1; x += 2) {
            const int gx = -int(p0[x - 1]) - 2 * int(p1[x - 1]) - int(p2[x - 1])
                           + int(p0[x + 1]) + 2 * int(p1[x + 1]) + int(p2[x + 1]);
            const int gy = -int(p0[x - 1]) - 2 * int(p0[x]) - int(p0[x + 1])
                           + int(p2[x - 1]) + 2 * int(p2[x]) + int(p2[x + 1]);
            const double g = std::abs(gx) + std::abs(gy);
            if (g < 8.0)
                continue;
            const double theta = std::atan2(double(gy), double(gx));
            const double d0 = std::abs(std::cos(theta - target));
            const double d1 = std::abs(std::cos(theta - target - M_PI / 2.0));
            score += g * std::max(d0, d1);
            wsum += g;
        }
    }
    return wsum > 0.0 ? score / wsum : 0.0;
}

static double dmRoiContrast(const QImage &img, const QRect &roi)
{
    int hist[256] = {0};
    int total = 0;
    const int x0 = std::max(0, roi.left());
    const int x1 = std::min(img.width() - 1, roi.right());
    const int y0 = std::max(0, roi.top());
    const int y1 = std::min(img.height() - 1, roi.bottom());
    for (int y = y0; y <= y1; y += 2) {
        const uchar *p = img.constScanLine(y);
        for (int x = x0; x <= x1; x += 2) {
            ++hist[p[x]];
            ++total;
        }
    }
    if (total < 16)
        return 0.0;
    int lo = 0, hi = 255, acc = 0;
    const int p2 = std::max(1, total * 2 / 100);
    for (int i = 0; i < 256; ++i) {
        acc += hist[i];
        if (acc >= p2) { lo = i; break; }
    }
    acc = 0;
    const int p98 = std::max(1, total * 98 / 100);
    for (int i = 0; i < 256; ++i) {
        acc += hist[i];
        if (acc >= p98) { hi = i; break; }
    }
    return double(hi - lo) / 255.0;
}

static std::vector<double> dmOrientationCandidates(const QImage &img, const QRect &roi, int maxN)
{    std::vector<double> hist(180, 0.0);
    const int w = img.width();
    const int h = img.height();
    const int x0 = std::max(1, roi.left());
    const int x1 = std::min(w - 2, roi.right());
    const int y0 = std::max(1, roi.top());
    const int y1 = std::min(h - 2, roi.bottom());
    for (int y = y0; y <= y1; y += 2) {
        const uchar *p0 = img.constScanLine(y - 1);
        const uchar *p1 = img.constScanLine(y);
        const uchar *p2 = img.constScanLine(y + 1);
        for (int x = x0; x <= x1; x += 2) {
            const int gx = -int(p0[x - 1]) - 2 * int(p1[x - 1]) - int(p2[x - 1])
                           + int(p0[x + 1]) + 2 * int(p1[x + 1]) + int(p2[x + 1]);
            const int gy = -int(p0[x - 1]) - 2 * int(p0[x]) - int(p0[x + 1])
                           + int(p2[x - 1]) + 2 * int(p2[x]) + int(p2[x + 1]);
            const double g = std::abs(gx) + std::abs(gy);
            if (g < 10.0)
                continue;
            double edge = std::atan2(double(gy), double(gx)) * 180.0 / M_PI + 90.0;
            while (edge < 0.0) edge += 180.0;
            while (edge >= 180.0) edge -= 180.0;
            hist[int(edge) % 180] += g;
        }
    }
    std::vector<double> smooth(180, 0.0);
    double maxV = 0.0;
    for (int i = 0; i < 180; ++i) {
        smooth[i] = (hist[(i + 179) % 180] + 2.0 * hist[i] + hist[(i + 1) % 180]) / 4.0;
        maxV = std::max(maxV, smooth[i]);
    }
    struct Peak { double score; double angle; };
    std::vector<Peak> peaks;
    for (int i = 0; i < 180; ++i) {
        if (smooth[i] < maxV * 0.18)
            continue;
        if (smooth[i] < smooth[(i + 179) % 180] || smooth[i] < smooth[(i + 1) % 180])
            continue;
        peaks.push_back({smooth[i], double(i)});
    }
    std::sort(peaks.begin(), peaks.end(),
              [](const Peak &l, const Peak &r) { return l.score > r.score; });

    std::vector<double> out;
    for (const Peak &p : peaks) {
        double a = std::fmod(p.angle, 90.0);
        if (a < 0.0) a += 90.0;
        bool dup = false;
        for (double x : out)
            if (std::abs(x - a) < 8.0 || std::abs(x - a + 90.0) < 8.0)
                { dup = true; break; }
        if (!dup) {
            out.push_back(a);
            if (int(out.size()) >= maxN)
                break;
        }
    }
    return out;
}

/* CnVisX `candidate_score_grid`（0x181DCF160）的可移植近似。
   原函数把候选的行列网格线投影到图像，对灰度剖面做阈值扫描，统计边缘段
   覆盖长度，覆盖率 >= 90% 才接受。这里不复刻 HALCON 的 tuple/XLD 生命周期，
   只保留“网格线覆盖率”这一判决量：在旋转后的候选 ROI 上，沿每条模块边界
   采样法向梯度，统计超过阈值的采样点比例。 */
struct DmGridSize {
    int rows;
    int cols;
};

static const DmGridSize kDmRectSizes[] = {
    {8, 18}, {8, 32}, {12, 26}, {12, 36}, {16, 36}, {16, 48}
};

static bool dmDmSizeValid(int rows, int cols)
{
    if (rows <= 0 || cols <= 0)
        return false;
    static const int sq[] = {10, 12, 14, 16, 18, 20, 22, 24, 26, 32,
                             36, 40, 44, 48, 52, 64, 72, 80, 88, 96,
                             104, 120, 132, 144};
    for (int v : sq)
        if (rows == v && cols == v)
            return true;
    for (const DmGridSize &s : kDmRectSizes)
        if ((rows == s.rows && cols == s.cols) || (rows == s.cols && cols == s.rows))
            return true;
    return false;
}

/* 从候选 ROI 的尺寸和 DFT 节距推 ECC200 行列数；推不出来时按 ROI 宽高比
   在标准尺寸表里挑最接近的一组。推不出来返回 false，调用方不要把 0 分
   当成“候选被否”，否则会误伤 TT4/TT5 的旧路径。 */
static bool dmPickGridSize(const QImage &rot, double pitch, int *rowsOut, int *colsOut)
{
    const int w = rot.width();
    const int h = rot.height();
    if (w < 16 || h < 16)
        return false;

    if (pitch >= 2.0 && pitch <= 40.0) {
        const int cols = std::max(1, int(std::lround(double(w) / pitch)));
        const int rows = std::max(1, int(std::lround(double(h) / pitch)));
        if (dmDmSizeValid(rows, cols)) {
            *rowsOut = rows;
            *colsOut = cols;
            return true;
        }
    }

    const double targetAr = double(w) / double(h);
    double best = 1e30;
    int bestR = 0, bestC = 0;
    auto consider = [&](int r, int c) {
        const double px = double(w) / double(c);
        const double py = double(h) / double(r);
        if (px < 2.0 || py < 2.0 || px > 40.0 || py > 40.0)
            return;
        const double ar = double(c) / double(r);
        const double arPenalty = std::abs(std::log(ar / targetAr));
        const double squarePenalty = std::abs(std::log(px / py));
        if (arPenalty > 0.22 || squarePenalty > 0.35)
            return;
        const double cost = arPenalty + 0.5 * squarePenalty;
        if (cost < best) {
            best = cost;
            bestR = r;
            bestC = c;
        }
    };
    for (int v : {10, 12, 14, 16, 18, 20, 22, 24, 26, 32,
                  36, 40, 44, 48, 52, 64, 72, 80, 88, 96,
                  104, 120, 132, 144})
        consider(v, v);
    for (const DmGridSize &s : kDmRectSizes) {
        consider(s.rows, s.cols);
        consider(s.cols, s.rows);
    }
    if (bestR == 0)
        return false;
    *rowsOut = bestR;
    *colsOut = bestC;
    return true;
}

/* 网格单元的黑白双峰分离度：真正的 DM 模块中心应呈黑白两簇；标签/反光
   的单元均值更接近单峰或连续渐变。返回 0..1，同时给出相邻模块跳变率。 */
static double dmGridBimodality(const QImage &rot, int rows, int cols,
                               double ox, double oy, double *transitionOut)
{
    const int w = rot.width();
    const int h = rot.height();
    if (transitionOut)
        *transitionOut = 0.0;
    if (rows < 4 || cols < 4 || w < 8 || h < 8)
        return 0.0;

    std::vector<double> means;
    means.reserve(size_t(rows) * cols);
    for (int r = 0; r < rows; ++r) {
        const int cy = std::min(h - 1, std::max(0, int((r + 0.5 + oy) * h / rows)));
        for (int c = 0; c < cols; ++c) {
            const int cx = std::min(w - 1, std::max(0, int((c + 0.5 + ox) * w / cols)));
            double sum = 0.0;
            int n = 0;
            for (int dy = -1; dy <= 1; ++dy) {
                const int y = std::min(h - 1, std::max(0, cy + dy));
                const uchar *p = rot.constScanLine(y);
                for (int dx = -1; dx <= 1; ++dx) {
                    const int x = std::min(w - 1, std::max(0, cx + dx));
                    sum += p[x];
                    ++n;
                }
            }
            means.push_back(sum / double(n));
        }
    }
    if (means.size() < 16)
        return 0.0;

    double mn = 255.0, mx = 0.0;
    for (double v : means) {
        mn = std::min(mn, v);
        mx = std::max(mx, v);
    }
    if (mx - mn < 8.0)
        return 0.0;

    int hist[256] = {0};
    for (double v : means) {
        int b = std::min(255, std::max(0, int(std::lround(v))));
        ++hist[b];
    }
    double total = double(means.size());
    double sumAll = 0.0;
    for (int i = 0; i < 256; ++i)
        sumAll += double(i) * hist[i];

    double bestBetween = 0.0;
    long long w0 = 0;
    double sum0 = 0.0;
    for (int t = 0; t < 255; ++t) {
        w0 += hist[t];
        sum0 += double(t) * hist[t];
        const long long w1 = means.size() - w0;
        if (w0 == 0 || w1 == 0)
            continue;
        const double mu0 = sum0 / double(w0);
        const double mu1 = (sumAll - sum0) / double(w1);
        const double between = double(w0) * double(w1) * (mu0 - mu1) * (mu0 - mu1);
        bestBetween = std::max(bestBetween, between);
    }

    double mean = 0.0;
    for (double v : means) mean += v;
    mean /= total;
    double var = 0.0;
    for (double v : means) var += (v - mean) * (v - mean);
    var /= total;
    const double bimodal = var > 1e-6 ? std::min(1.0, bestBetween / (total * total * var)) : 0.0;

    int links = 0, trans = 0;
    for (int r = 0; r < rows; ++r) {
        for (int c = 0; c + 1 < cols; ++c) {
            ++links;
            if (std::abs(means[size_t(r) * cols + c] - means[size_t(r) * cols + c + 1]) > 0.15 * (mx - mn))
                ++trans;
        }
    }
    for (int c = 0; c < cols; ++c) {
        for (int r = 0; r + 1 < rows; ++r) {
            ++links;
            if (std::abs(means[size_t(r) * cols + c] - means[size_t(r + 1) * cols + c]) > 0.15 * (mx - mn))
                ++trans;
        }
    }
    const double frac = links > 0 ? double(trans) / double(links) : 0.0;
    const double transScore = 1.0 - std::min(1.0, std::abs(frac - 0.5) * 2.0);
    if (transitionOut)
        *transitionOut = frac;
    return 0.65 * bimodal + 0.35 * transScore;
}

/* 返回网格线覆盖率；threshold 固定用 30，和 CnVisX 的扫描起点一致。
   只有在旋转后的候选 ROI 内、行列边界上的法向梯度才算“覆盖”。 */
static double dmGridLineCoverage(const QImage &rot, int rows, int cols)
{
    const int w = rot.width();
    const int h = rot.height();
    if (rows < 4 || cols < 4 || w < 16 || h < 16)
        return 0.0;

    const int inset = std::max(1, std::min(w, h) / 25);
    long long total = 0, hit = 0;
    const int thr = 30;

    for (int r = 1; r < rows; ++r) {
        const int y = int(std::lround(double(r) * double(h) / double(rows)));
        if (y <= 0 || y >= h - 1)
            continue;
        const uchar *p0 = rot.constScanLine(y - 1);
        const uchar *p2 = rot.constScanLine(y + 1);
        for (int x = inset; x < w - inset; ++x) {
            ++total;
            if (std::abs(int(p2[x]) - int(p0[x])) >= thr)
                ++hit;
        }
    }
    for (int c = 1; c < cols; ++c) {
        const int x = int(std::lround(double(c) * double(w) / double(cols)));
        if (x <= 0 || x >= w - 1)
            continue;
        for (int y = inset; y < h - inset; ++y) {
            const uchar *p = rot.constScanLine(y);
            ++total;
            if (std::abs(int(p[x + 1]) - int(p[x - 1])) >= thr)
                ++hit;
        }
    }
    return total > 0 ? double(hit) / double(total) : 0.0;
}

static void dmScoreGrid(const QImage &an, double angle, double pitch,
                        double *coverageOut, int *rowsOut, int *colsOut)
{
    (void)pitch;
    *coverageOut = 0.0;
    *rowsOut = 0;
    *colsOut = 0;
    if (an.isNull() || an.width() < 24 || an.height() < 16)
        return;

    QImage rot = rotateGrayBilinear(an, -int(std::lround(angle)));
    if (rot.isNull())
        return;

    const int w = rot.width();
    const int h = rot.height();
    double bestCov = -1.0;
    int bestR = 0, bestC = 0;

    auto trySize = [&](int rows, int cols, double prior) {
        if (rows < 4 || cols < 4 || !dmDmSizeValid(rows, cols))
            return;
        const double px = double(w) / double(cols);
        const double py = double(h) / double(rows);
        if (px < 2.0 || py < 2.0 || px > 40.0 || py > 40.0)
            return;
        if (std::abs(std::log(px / py)) > 0.45)
            return;
        const double lineCov = dmGridLineCoverage(rot, rows, cols);
        double cellScore = 0.0;
        for (double ox : {-0.25, 0.0, 0.25}) {
            for (double oy : {-0.25, 0.0, 0.25}) {
                double trans = 0.0;
                cellScore = std::max(cellScore, dmGridBimodality(rot, rows, cols, ox, oy, &trans));
            }
        }
        /* 粗网格的边界少，覆盖率容易虚高；用 prior 轻微压低极小尺寸。 */
        const double adjusted = (0.70 * cellScore + 0.30 * lineCov) * prior;
        if (adjusted > bestCov) {
            bestCov = adjusted;
            bestR = rows;
            bestC = cols;
        }
    };

    for (int v : {10, 12, 14, 16, 18, 20, 22, 24, 26, 32,
                  36, 40, 44, 48, 52, 64, 72, 80, 88, 96,
                  104, 120, 132, 144}) {
        const double prior = 0.75 + 0.25 * std::min(1.0, double(v) / 20.0);
        trySize(v, v, prior);
    }
    for (const DmGridSize &s : kDmRectSizes) {
        trySize(s.rows, s.cols, 1.0);
        trySize(s.cols, s.rows, 1.0);
    }

    if (bestCov < 0.0)
        return;
    *coverageOut = bestCov;
    *rowsOut = bestR;
    *colsOut = bestC;
}

/* ---------- 自研 L 网格采样器（TT3 小码验证路径） ----------
   CnVisX 的 P1-P4 是质量测量点，不能直接当采样角点。TT3 离线验证表明：
   在转正后的 ROI 里，以暗码区左下角为原点、固定 5.8/5.69 节距、12x36
   逐模块采样，QZXing 可以解出。这里不依赖 CnVisX 的 P 点，只在暗区
   bbox 的四角做 origin/phase 盲搜，命中即停；仅在前端候选失败后调用。 */
static QRect dmDarkCodeBox(const QImage &img)
{
    const int w = img.width();
    const int h = img.height();
    if (w < 16 || h < 16)
        return {};
    int hist[256] = {0};
    for (int y = 0; y < h; ++y) {
        const uchar *p = img.constScanLine(y);
        for (int x = 0; x < w; ++x)
            ++hist[p[x]];
    }
    int total = w * h;
    int acc = 0, thr = 80;
    for (int v = 0; v < 256; ++v) {
        acc += hist[v];
        if (acc >= total / 5) { thr = std::max(40, v); break; }
    }
    /* 背景也是暗的，不能直接对整张 crop 取暗像素 bbox；先用亮像素的
       行/列投影把亮标签范围收住，再在标签内部取暗模块 bbox。 */
    int accBright = 0, highThr = 128;
    for (int v = 0; v < 256; ++v) {
        accBright += hist[v];
        if (accBright >= total * 3 / 4) { highThr = std::max(100, v); break; }
    }
    std::vector<int> colBright(w, 0), rowBright(h, 0);
    for (int y = 0; y < h; ++y) {
        const uchar *p = img.constScanLine(y);
        for (int x = 0; x < w; ++x) {
            if (p[x] >= highThr) { ++colBright[x]; ++rowBright[y]; }
        }
    }
    int maxCB = 0, maxRB = 0;
    for (int v : colBright) maxCB = std::max(maxCB, v);
    for (int v : rowBright) maxRB = std::max(maxRB, v);
    int bx0 = w, by0 = h, bx1 = -1, by1 = -1;
    for (int x = 0; x < w; ++x) {
        if (colBright[x] >= std::max(1, maxCB / 2)) { bx0 = std::min(bx0, x); bx1 = std::max(bx1, x); }
    }
    for (int y = 0; y < h; ++y) {
        if (rowBright[y] >= std::max(1, maxRB / 2)) { by0 = std::min(by0, y); by1 = std::max(by1, y); }
    }
    QRect region(0, 0, w, h);
    if (bx1 >= bx0 && by1 >= by0
        && (bx1 - bx0 + 1) < w * 19 / 20 && (by1 - by0 + 1) < h * 19 / 20) {
        region = QRect(bx0, by0, bx1 - bx0 + 1, by1 - by0 + 1);
        /* 小码一般居中贴在亮标签上：标签内缩 7% 宽、20% 高，正好落到
           12x36 码区，避免把标签外框算进暗区 bbox。 */
        const int mx = region.width() * 7 / 100;
        const int my = region.height() * 20 / 100;
        QRect code = region.adjusted(mx, my, -mx, -my);
        if (code.width() >= 40 && code.height() >= 20
            && code.width() <= w && code.height() <= h)
            return code;
        /* 标签外框本身也是暗的，内缩 5 px 把边框排除后再统计暗模块。 */
        if (region.width() > 20 && region.height() > 20)
            region = region.adjusted(5, 5, -5, -5);
    }
    int x0 = w, y0 = h, x1 = -1, y1 = -1;
    std::vector<int> colDark(w, 0), rowDark(h, 0);
    const int darkThr = std::max(70, thr);
    for (int y = region.top(); y <= region.bottom(); ++y) {
        const uchar *p = img.constScanLine(y);
        for (int x = region.left(); x <= region.right(); ++x) {
            if (p[x] < darkThr) {
                ++colDark[x]; ++rowDark[y];
            }
        }
    }
    int maxCol = 0, maxRow = 0;
    for (int x = region.left(); x <= region.right(); ++x)
        maxCol = std::max(maxCol, colDark[x]);
    for (int y = region.top(); y <= region.bottom(); ++y)
        maxRow = std::max(maxRow, rowDark[y]);
    std::vector<int> colSorted, rowSorted;
    for (int x = region.left(); x <= region.right(); ++x)
        if (colDark[x]) colSorted.push_back(colDark[x]);
    for (int y = region.top(); y <= region.bottom(); ++y)
        if (rowDark[y]) rowSorted.push_back(rowDark[y]);
    const int colMed = colSorted.empty() ? 1 : colSorted[colSorted.size() / 2];
    const int rowMed = rowSorted.empty() ? 1 : rowSorted[rowSorted.size() / 2];
    const int colKeep = std::max(1, std::max(maxCol * 3 / 10, colMed * 14 / 10));
    const int rowKeep = std::max(1, std::max(maxRow * 3 / 10, rowMed * 14 / 10));
    for (int x = region.left(); x <= region.right(); ++x) {
        if (colDark[x] >= colKeep) { x0 = std::min(x0, x); x1 = std::max(x1, x); }
    }
    for (int y = region.top(); y <= region.bottom(); ++y) {
        if (rowDark[y] >= rowKeep) { y0 = std::min(y0, y); y1 = std::max(y1, y); }
    }
    if (x1 < x0 || y1 < y0 || (x1 - x0 + 1) < 16 || (y1 - y0 + 1) < 16)
        return {};
    return QRect(x0, y0, x1 - x0 + 1, y1 - y0 + 1).intersected(QRect(0, 0, w, h));
}

/* 按 rows/cols 从 origin 生成二值模块图；direction=0 表示 rows 沿 x、
   cols 沿 y 向上（TT3 竖向码）；direction=1 表示 rows 沿 y、cols 沿 x。 */
static QImage dmLGridSampleImage(const QImage &src, int rows, int cols,
                                 double ox, double oy, double pw, double ph,
                                 int thr, int direction)
{
    if (rows < 6 || cols < 6 || pw < 2.0 || ph < 2.0 || pw > 40.0 || ph > 40.0)
        return {};
    const int w = src.width();
    const int h = src.height();
    QImage out(cols + 4, rows + 4, QImage::Format_Grayscale8);
    if (out.isNull())
        return {};
    out.fill(255);
    for (int r = 0; r < rows; ++r) {
        for (int c = 0; c < cols; ++c) {
            double x, y;
            if (direction == 0) {
                x = ox + (r + 0.5) * pw;
                y = oy - (c + 0.5) * ph;
            } else {
                x = ox + (c + 0.5) * pw;
                y = oy - (r + 0.5) * ph;
            }
            int ix = int(std::lround(x)), iy = int(std::lround(y));
            if (ix < 1 || iy < 1 || ix >= w - 1 || iy >= h - 1)
                return {};
            int sum = 0, n = 0;
            for (int dy = -1; dy <= 1; ++dy) {
                const uchar *p = src.constScanLine(iy + dy);
                for (int dx = -1; dx <= 1; ++dx) { sum += p[ix + dx]; ++n; }
            }
            const int v = sum / n;
            out.setPixel(c + 2, r + 2, v < thr ? 0 : 255);
        }
    }
    QImage big = out.scaled(out.width() * 8, out.height() * 8,
                            Qt::IgnoreAspectRatio, Qt::FastTransformation);
    return big;
}

static std::vector<QImage> dmLGridCandidates(const QImage &rot, bool debug)
{
    std::vector<QImage> out;
    QRect box = dmDarkCodeBox(rot);
    if (box.isEmpty())
        return out;
    const double bw = box.width(), bh = box.height();
    if (debug)
        std::fprintf(stderr, "[QZLG] rot=%dx%d box=%d,%d %dx%d\n",
                     rot.width(), rot.height(), box.x(), box.y(), box.width(), box.height());
    /* L 网格只针对 12x36 / 8x32 这一类长条小码；方形码（TT4/TT5）
       不进入，避免正常路径被盲搜拖慢。 */
    const double aspect = std::max(bw / bh, bh / bw);
    if (bw * bh < 3000.0 || aspect < 1.8 || aspect > 4.5)
        return out;
    static const DmGridSize sizes[] = {
        {12, 36}, {36, 12}, {12, 26}, {26, 12}, {8, 18}, {18, 8},
        {10, 10}, {12, 12}, {14, 14}, {16, 16}
    };
    QElapsedTimer t;
    t.start();
    for (const DmGridSize &s : sizes) {
        for (int dir = 0; dir < 2; ++dir) {
            const int rows = s.rows, cols = s.cols;
            const double basePW = dir == 0 ? bw / rows : bw / cols;
            const double basePH = dir == 0 ? bh / cols : bh / rows;
            if (basePW < 2.5 || basePH < 2.5 || basePW > 30.0 || basePH > 30.0)
                continue;
            const double xs[] = {dir == 0 ? box.left() - 0.5 * basePW : box.left() - 0.5 * basePW,
                                 box.right() - (dir == 0 ? rows * basePW : cols * basePW),
                                 box.left()};
            const double ys[] = {box.bottom() + 0.7 * basePH,
                                 box.top() + (dir == 0 ? cols * basePH : rows * basePH),
                                 box.bottom()};
            for (double ox : xs) {
                for (double oy : ys) {
                    static const double kPW[] = {0.95, 1.00, 1.05};
                    static const double kPH[] = {0.95, 1.00, 1.05};
                    for (double sw : kPW) {
                        const double pw = basePW * sw;
                        for (double sh : kPH) {
                        const double ph = basePH * sh;
                        for (int phase = -1; phase <= 1; ++phase) {
                            const double sx = ox + phase * 0.5 * pw;
                            const double sy = oy + phase * 0.5 * ph;
                            for (int thr : {80, 100}) {
                                QImage m = dmLGridSampleImage(rot, rows, cols, sx, sy, pw, ph, thr, dir);
                                if (!m.isNull()) {
                                    if (debug && out.size() < 8) {
                                        std::fprintf(stderr,
                                                     "[QZLG] s=%d r=%d c=%d pw=%.2f ph=%.2f o=%.1f,%.1f d=%d t=%d\n",
                                                     int(out.size()), rows, cols, pw, ph, sx, sy, dir, thr);
                                        const QString dump = qEnvironmentVariable("QZ_DM_DUMP");
                                        if (!dump.isEmpty())
                                            m.save(dump + QString("/lg_%1.bmp").arg(out.size()));
                                    }
                                    out.push_back(m);
                                }
                                if (out.size() >= 200 || t.elapsed() > 150)
                                    return out;
                            }
                        }
                        }
                    }
                }
            }
        }
    }
    if (debug)
        std::fprintf(stderr, "[QZLG] cands=%zu elapsed=%.1f ms\n",
                     out.size(), t.nsecsElapsed() / 1e6);
    return out;
}

static std::vector<DmFrontEndCandidate> dmFrontEndCandidates(const QImage &gray, bool debug){
    std::vector<DmFrontEndCandidate> out;
    QImage a = dmAnalysisImage(gray, 224);
    double density = 0.0;
    QRect roi = dmPickRoi(a, &density);

    const double sx = double(gray.width()) / double(a.width());
    const double sy = double(gray.height()) / double(a.height());
    QRect roiFull(int(std::floor(roi.x() * sx)), int(std::floor(roi.y() * sy)),
                  std::max(1, int(std::ceil(roi.width() * sx))),
                  std::max(1, int(std::ceil(roi.height() * sy))));
    /* 给候选裁剪留 8% 边距，避免旋转/归一化把 L 边切掉。 */
    roiFull.adjust(-roiFull.width() / 12, -roiFull.height() / 12,
                   roiFull.width() / 12, roiFull.height() / 12);
    roiFull = roiFull.intersected(QRect(0, 0, gray.width(), gray.height()));

    /* 关键：方向/节距分析必须用原分辨率 ROI。TT3 的模块只有约 5px，
       降到 224 宽后再做 DFT 只能看到标签轮廓，节距会落到 20~30px。 */
    QImage ar = gray.copy(roiFull);
    QImage an = stretchGray(ar);
    if (an.isNull())
        an = ar;
    const QRect localRoi(0, 0, an.width(), an.height());

    std::vector<double> angles = dmOrientationCandidates(an, localRoi, 4);
    if (angles.empty())
        angles.push_back(0.0);

    for (double base : angles) {
        double bestA = base, bestS = -1.0, bestP = 0.0;
        for (int dd = -1; dd <= 1; ++dd) {
            const double aa = std::fmod(base + dd + 90.0, 90.0);
            double pp = 0.0;
            const double ss = dmProjectionPeak(an, localRoi, aa, &pp);
            if (ss > bestS) { bestS = ss; bestA = aa; bestP = pp; }
        }
        DmFrontEndCandidate c;
        c.angle = bestA;
        c.pitch = bestP;
        c.freqScore = bestS;
        c.edgeScore = dmEdgeAlignment(an, localRoi, bestA);
        c.contrast = dmRoiContrast(an, localRoi);
        /* 这一版先把 candidate_score_grid 作为诊断量；没有 FP 候选的
           rows/cols/quad 时，它不能可靠当解码门，避免拖慢/误伤 TT4/TT5。 */
        if (debug)
            dmScoreGrid(an, bestA, bestP, &c.gridCoverage, &c.gridRows, &c.gridCols);
        c.roiFull = roiFull;
        const double freqNorm = std::min(1.0, bestS / 3.0);
        c.pqi = 0.40 * freqNorm + 0.35 * c.edgeScore + 0.25 * c.contrast;
        out.push_back(c);
    }

    if (out.empty()) {
        DmFrontEndCandidate c;
        c.angle = 0.0;
        c.edgeScore = dmEdgeAlignment(an, localRoi, 0.0);
        c.contrast = dmRoiContrast(an, localRoi);
        c.roiFull = roiFull;
        c.pqi = 0.35 * c.edgeScore + 0.25 * c.contrast;
        out.push_back(c);
    }

    std::sort(out.begin(), out.end(),
              [](const DmFrontEndCandidate &l, const DmFrontEndCandidate &r) { return l.pqi > r.pqi; });
    if (debug) {
        std::fprintf(stderr, "[QZFE] roi=%d,%d %dx%d density=%.3f cands=%zu\n",
                     roi.x(), roi.y(), roi.width(), roi.height(), density, out.size());
        for (size_t i = 0; i < out.size(); ++i) {
            const auto &c = out[i];
            std::fprintf(stderr, "[QZFE] #%zu angle=%.1f pitch=%.1f freq=%.2f edge=%.2f contrast=%.3f pqi=%.3f grid=%.3f %dx%d\n",
                         i, c.angle, c.pitch, c.freqScore, c.edgeScore, c.contrast, c.pqi,
                         c.gridCoverage, c.gridRows, c.gridCols);
        }
    }
    return out;
}

QString QZXing::decodeImage(const QImage &image, int maxWidth, int maxHeight, bool smoothTransformation)
{
    QElapsedTimer timer;
    timer.start();
    processingTime = -1;
    lastDecodeOperationSucceded_ = false;
    lastQuad_.clear();
    emit decodingStarted();

    if (image.isNull()) {
        processingTime = timer.elapsed();
        emit decodingFinished(false);
        return {};
    }

    QImage gray = image;
    if (maxWidth > 0 || maxHeight > 0) {
        const int w = maxWidth > 0 ? maxWidth : gray.width();
        const int h = maxHeight > 0 ? maxHeight : gray.height();
        if (gray.width() > w || gray.height() > h) {
            /* 灰度输入走手写缩放：这是 QML/文件两条入口的公共缩放点，格式一律是
               Format_Grayscale8 时才命中 Qt 的慢路径（RGB/ARGB 有快速通道，保持原样）。
               目标尺寸仍用 QSize::scale 算，与 Qt::KeepAspectRatio 逐像素一致。 */
            if (gray.format() == QImage::Format_Grayscale8 && !qzScaleCompat()) {
                QSize target = gray.size();
                target.scale(w, h, Qt::KeepAspectRatio);
                QImage resized = smoothTransformation
                                     ? scaleBilinearGray(gray, target.width(), target.height())
                                     : scaleNearestGray(gray, target.width(), target.height());
                if (!resized.isNull())
                    gray = resized;
            }
            else {
                gray = gray.scaled(w, h, Qt::KeepAspectRatio,
                                   smoothTransformation ? Qt::SmoothTransformation
                                                        : Qt::FastTransformation);
            }
        }
    }
    if (gray.format() != QImage::Format_Grayscale8) {
        /* QZ_GRAY_COMPAT=1 时走 Qt 的转换，用于 A/B 验证手写 luma 与它逐像素一致 */
        static const bool grayCompat = !qgetenv("QZ_GRAY_COMPAT").isEmpty()
                                       && qgetenv("QZ_GRAY_COMPAT") != "0";
        const bool dmDecode = (enabledDecoders & DecoderFormat_DATA_MATRIX) != 0;
        QImage conv = grayCompat ? QImage()
                                 : (dmDecode ? toGray8ManualOpenCv(gray) : toGray8Manual(gray));
        gray = conv.isNull() ? gray.convertToFormat(QImage::Format_Grayscale8) : conv;
    }
    /* 位置信息的基准尺寸：后续锐化/放大/去斜都只是中间图，角点要按这个尺寸换算回去 */
    const QSize baseSize = gray.size();

    /* 原来的四阶段手写流程（全局直方图 -> Hybrid -> tryHarder -> 旋转）
       由 zxing-cpp 的 ReadBarcodes 内部统一处理：LocalAverage(含 Hybrid) 二值化、
       tryHarder 全图扫描、tryRotate 90/180/270、tryInvert 反色、tryDownscale 多尺度。 */
    ZXing::ReaderOptions options;
    /* 分两段解码，而不是把所有码制和所有开关一次性堆上去：
       rotate 的语义是"把整幅图转 90/180/270 再跑一遍"。QR 的 finder pattern 是旋转对称的，
       检测与角度无关（实测 90/180/270 旋转的码在 rotate 关闭时全部命中），所以对这个只解 QR 的
       第一段开 rotate 既不提升识别率，又会让纯噪声/无码大图的假阳性概率乘以 4
       ——4000x3000 纯噪声图上确实因此解出过一个根本不存在的码（"12370339275406"）。
       第二段只在"还启用了别的码制、且第一段没解出来"时才跑，那一步才真正需要 rotate。 */
    const uint qrFormat = uint(DecoderFormat_QR_CODE);
    const uint dmFormat = uint(DecoderFormat_DATA_MATRIX);
    const bool hasDM = (enabledDecoders & dmFormat) != 0;
    int dmRetryRotation = 0;
    QList<QPointF> frontEndQuad;
    QRectF frontEndRect;
    const uint nonQRFormats = enabledDecoders & ~qrFormat;
    const bool rotateWanted = tryHarder_ && (tryHarderType & TryHarderBehaviour_Rotate);



    options.setTryHarder(tryHarder_)
           /* 修正：原表达式把 imageSourceFilter 当成"源图本来就是反的"来用，默认值 ImageNormal
              使 tryInvert 恒为 false —— 即默认从不尝试反色码。但 SourceFilter 的真实语义是
              "源图极性声明"，默认 ImageNormal 不代表"只可能是正色图"。
              反色尝试只在正色路径全部失败后才会发生（ReadBarcodes 里 invert 是内层循环的第二次迭代，
              且 maxNumberOfSymbols=1 时一旦命中就提前返回），代价很小、收益明确，故恒开。 */
           .setTryInvert(true)
           .setTryDownscale(true)
           /* zxing-cpp 3.x 已移除 tryMultiSample：多尺度由 tryDownscale 负责 */
           .setTextMode(ZXing::TextMode::Plain)
           .setMaxNumberOfSymbols(1);
    if (enabledDecoders & DecoderFormat_UPC_EAN_EXTENSION)
        options.setEanAddOnSymbol(ZXing::EanAddOnSymbol::Read);

    QString errorMessage = QStringLiteral("Unknown");


    /* 对任意一张灰度图执行"两段式"解码：
       第一段只解 QR 且 rotate 关；第二段只在还存在其它码制、且第一段无结果时
       解那些码制并开 rotate。重试图（锐化/放大）也走同一套逻辑，避免格式被人为改坏。 */
    const auto decodeGray = [&](const QImage &img,
                                ZXing::Binarizer binarizer = ZXing::Binarizer::LocalAverage,
                                bool forceRotate = false) -> ZXing::Barcodes {
        ZXing::ReaderOptions opt = options;
        opt.setBinarizer(binarizer);
        if (forceRotate)
            opt.setTryHarder(true);
        ZXing::Barcodes out;
        const ZXing::ImageView view(img.constBits(), img.width(), img.height(),
                                    ZXing::ImageFormat::Lum, int(img.bytesPerLine()));
        if (enabledDecoders & qrFormat) {
            opt.setFormats(ZXing::BarcodeFormats(ZXing::BarcodeFormat::QRCode)).setTryRotate(false);
            try {
                out = ZXing::ReadBarcodes(view, opt);
            } catch (const std::exception &e) {
                errorMessage = QString::fromUtf8(e.what());
            }
        }
        if (out.empty() && nonQRFormats != 0) {
            opt.setFormats(formatsFromBits(nonQRFormats)).setTryRotate(rotateWanted || forceRotate);
            try {
                out = ZXing::ReadBarcodes(view, opt);
            } catch (const std::exception &e) {
                errorMessage = QString::fromUtf8(e.what());
            }
        }
        return out;
    };

    /* ZX_PROF=1 时打印 decodeImage 各重试阶段的耗时：zxing-cpp 的 ReadBarcodes 内部
       实测只有 0.2~0.5 ms/层，真正的开销在这里的重试链上，不量清楚无法对齐。 */
    static const bool zxProf = !qgetenv("ZX_PROF").isEmpty();
    QElapsedTimer stageT;
    const auto mark = [&](const char *name) {
        if (zxProf)
            std::fprintf(stderr, "[QZ] %-12s %7.2f ms\n", name, stageT.nsecsElapsed() / 1e6);
        stageT.restart();
    };
    stageT.start();

    ZXing::Barcodes barcodes = decodeGray(gray);
    mark("decode");

    /* 失败后的两级重试（只在小图上做；大图代价不可接受，且实测无用）：
       1) 锐化：救"1px 模块 + 中等模糊"。这是实测唯一有效的方向——2x/3x/4x/6x 放大在
          最近邻与双线性共 32 种组合上全部失败（放大不恢复已丢失的高频），而
          radius=1 / percent~200 的锐化能救回 sigma 0.5~0.7 的图。
       2) 2x 最近邻放大：仍有少量"模块 1px 但边界只被轻度软化"的场景放大更稳，保留为第二档。
          用最近邻而非双线性，避免把 1~2 像素的模块插值成灰阶后又被二值化抹掉边缘。
       对应 CnVisX 的 small_modules_robustness。 */
    if (barcodes.empty() && std::min(gray.width(), gray.height()) <= 400) {
            QImage sharp = sharpenGray(gray);
        mark("sharpen.pre");
        barcodes = decodeGray(sharp);
        if (!barcodes.empty())
            gray = sharp; // 尺寸未变，位置信息坐标系不变
    }
    mark("sharpen");

    /* DataMatrix 专属低对比回退：不复用 1D 的 deskew/morph，也不按 640×480 截断。
       顺序固定：全局拉伸 -> 光照归一 -> 归一后再拉伸 -> 局部高通 -> 锐化；每步最多
       解一次，命中即停。全部输出与 gray 同尺寸，lastQuad_ 的坐标系不变。
       预算 400 ms，避免大图重试失控。 */
    if (barcodes.empty() && hasDM) {
        QElapsedTimer dmTimer;
        dmTimer.start();
        const auto dmBudgetOk = [&dmTimer]() { return dmTimer.elapsed() < 400; };
        const auto tryDmImage = [&](const QImage &candidate,
                                    ZXing::Binarizer binarizer) -> bool {
            if (!barcodes.empty())
                return true; // 前端已命中，旧回退链不再覆盖结果
            if (candidate.isNull() || !dmBudgetOk())
                return false;
            barcodes = decodeGray(candidate, binarizer);
            if (!barcodes.empty()) {
                gray = candidate;
                return true;
            }
            return false;
        };
        const auto tryDmDefault = [&](const QImage &candidate) -> bool {
            return tryDmImage(candidate, ZXing::Binarizer::LocalAverage);
        };
        const auto tryDmVariants = [&](const QImage &candidate) -> bool {
            if (tryDmDefault(candidate))
                return true;
            if (!dmBudgetOk())
                return false;
            if (tryDmImage(candidate, ZXing::Binarizer::GlobalHistogram))
                return true;
            if (!dmBudgetOk())
                return false;
            return tryDmImage(candidate, ZXing::Binarizer::FixedThreshold);
        };
        const bool dmDebug = !qgetenv("QZ_DM_DEBUG").isEmpty();
        if (dmDebug)
            std::fprintf(stderr, "[QZDM] %dx%d rawRange=%d\n",
                         gray.width(), gray.height(), grayP2P98Range(gray));

        /* DM 前端 v1：先用频域/FP 候选选出 1~2 个角度和预处理，命中即停；
           失败才进入下面的旧回退链。这样成功路径不再为 8 种预处理 × 14 角度买单。 */
        if (barcodes.empty() && dmBudgetOk()) {
            QElapsedTimer feT;
            feT.start();
            const auto cands = dmFrontEndCandidates(gray, dmDebug);
            for (size_t ci = 0; ci < cands.size() && ci < 3 && dmBudgetOk(); ++ci) {
                const DmFrontEndCandidate &c = cands[ci];
                if (c.pqi < 0.18)
                    continue;
                int rotDeg = 0;
                QRect cropRect = c.roiFull.intersected(QRect(0, 0, gray.width(), gray.height()));
                if (cropRect.width() < 16 || cropRect.height() < 16)
                    cropRect = QRect(0, 0, gray.width(), gray.height());
                QImage crop = gray.copy(cropRect);
                if (crop.isNull())
                    continue;
                QImage rot = crop;
                if (std::abs(c.angle) > 0.6) {
                    rotDeg = -int(std::lround(c.angle));
                    rot = rotateGrayBilinear(crop, rotDeg);
                }
                if (rot.isNull())
                    continue;
                if (dmDebug && ci == 0) {
                    const QString dump = qEnvironmentVariable("QZ_DM_DUMP");
                    if (!dump.isEmpty())
                        rot.save(dump + "/front_rot0.bmp");
                }

                /* 候选裁剪后先按原样解一次；低对比时只做一次拉伸/高通，
                   不再枚举所有滤波。 */
                barcodes = decodeGray(rot);
                if (barcodes.empty() && (c.contrast < 0.25 || grayP2P98Range(rot) < 160)) {
                    QImage stretched = stretchGray(rot);
                    if (!stretched.isNull())
                        barcodes = decodeGray(stretched);
                }
                if (barcodes.empty() && c.contrast < 0.18) {
                    QImage hp = highpassNormalizeGray(rot, 12);
                    if (!hp.isNull())
                        barcodes = decodeGray(hp);
                }
                /* TT3 验证过的组合：1%/99% autocontrast + 3×3 unsharp，
                   并强制打开 tryRotate（zxing-cpp 3.1.1 的 DM 检测器需要
                   180° 方向搜索才能跟踪这张低对比 L 边框 crop）。 */
                if (barcodes.empty()) {
                    QImage ac = autocontrastUnsharpGray(rot);
                    if (!ac.isNull()) {
                        if (dmDebug && ci == 0) {
                            const QString dump = qEnvironmentVariable("QZ_DM_DUMP");
                            if (!dump.isEmpty())
                                ac.save(dump + "/front_ac_cpp.bmp");
                        }
                        barcodes = decodeGray(ac, ZXing::Binarizer::LocalAverage, true);
                    }
                }
                if (barcodes.empty() && dmDebug) {
                    /* TT3 这类 12x36 小码：常规检测器跟不住 L 边，改用固定
                       节距的 L 网格盲搜。当前仍是实验路径，只在 QZ_DM_DEBUG
                       下运行；未校准好采样方向前不进入生产默认路径。 */
                    const auto lgs = dmLGridCandidates(rot, dmDebug);
                    for (const QImage &lg : lgs) {
                        barcodes = decodeGray(lg);
                        if (!barcodes.empty())
                            break;
                    }
                }
                if (!barcodes.empty()) {
                    /* 解码坐标在 crop/rot 坐标系：先按 rotDeg 逆旋转回 crop，
                       再加 cropRect 偏移回原图。 */
                    const ZXing::Barcode &bc = barcodes.front();
                    const ZXing::Position &pos = bc.position();
                    const double cx = crop.width() / 2.0;
                    const double cy = crop.height() / 2.0;
                    const double rad = M_PI * double(rotDeg) / 180.0;
                    const double cc = std::cos(rad);
                    const double ss = std::sin(rad);
                    auto mapPt = [&](int x, int y) {
                        double dx = double(x) - cx;
                        double dy = double(y) - cy;
                        if (rotDeg != 0) {
                            const double nx = cc * dx + ss * dy + cx;
                            const double ny = -ss * dx + cc * dy + cy;
                            dx = nx; dy = ny;
                        }
                        return QPointF(dx + cropRect.x(), dy + cropRect.y());
                    };
                    frontEndQuad.clear();
                    frontEndQuad << mapPt(pos.topLeft().x, pos.topLeft().y)
                                 << mapPt(pos.topRight().x, pos.topRight().y)
                                 << mapPt(pos.bottomRight().x, pos.bottomRight().y)
                                 << mapPt(pos.bottomLeft().x, pos.bottomLeft().y);
                    double minX = frontEndQuad[0].x(), maxX = minX;
                    double minY = frontEndQuad[0].y(), maxY = minY;
                    for (const QPointF &pt : frontEndQuad) {
                        minX = std::min(minX, pt.x()); maxX = std::max(maxX, pt.x());
                        minY = std::min(minY, pt.y()); maxY = std::max(maxY, pt.y());
                    }
                    frontEndRect = QRectF(QPointF(minX / gray.width(), minY / gray.height()),
                                          QPointF(maxX / gray.width(), maxY / gray.height()));
                    dmRetryRotation = 0;
                    if (dmDebug)
                        std::fprintf(stderr, "[QZFE] hit candidate #%zu angle=%.1f pqi=%.3f crop=%d,%d %dx%d\n",
                                     ci, c.angle, c.pqi, cropRect.x(), cropRect.y(),
                                     cropRect.width(), cropRect.height());
                    break;
                }
            }
            mark("dm.frontend");
            if (dmDebug)
                std::fprintf(stderr, "[QZFE] frontend %.2f ms hit=%d\n",
                             feT.nsecsElapsed() / 1e6, !barcodes.empty());
        }

        const int rawRange = grayP2P98Range(gray);
        QImage dmStretch;
        if (rawRange < 200) {
            dmStretch = stretchGray(gray);
            mark("dm.stretch.pre");
            tryDmVariants(dmStretch);
            mark("dm.stretch");
        }

        bool flatApplied = false;
        QImage flat = flattenGray(gray, &flatApplied);
        mark("dm.flat.pre");
        if (dmDebug)
            std::fprintf(stderr, "[QZDM] flatApplied=%d flatRange=%d\n",
                         flatApplied ? 1 : 0, grayP2P98Range(flat));
        if (flatApplied)
            tryDmDefault(flat);
        mark("dm.flat");

        QImage flatStretched;
        if (barcodes.empty() && flatApplied && dmBudgetOk()) {
            flatStretched = stretchGray(flat);
            mark("dm.flatStretch.pre");
            tryDmVariants(flatStretched);
            mark("dm.flatStretch");
        }

        if (barcodes.empty() && dmBudgetOk() && !dmStretch.isNull()) {
            QImage stretchSharp = sharpenGray(dmStretch);
            mark("dm.stretchSharp.pre");
            tryDmVariants(stretchSharp);
            mark("dm.stretchSharp");
        }

        if (barcodes.empty() && dmBudgetOk() && !flatStretched.isNull()) {
            QImage flatStretchSharp = sharpenGray(flatStretched);
            mark("dm.flatStretchSharp.pre");
            tryDmVariants(flatStretchSharp);
            mark("dm.flatStretchSharp");
        }

        if (barcodes.empty() && dmBudgetOk() && flatApplied) {
            QImage flatSharp = sharpenGray(flat);
            mark("dm.flatSharp.pre");
            tryDmVariants(flatSharp);
            mark("dm.flatSharp");
        }

        if (barcodes.empty() && dmBudgetOk()) {
            QImage highpass = highpassNormalizeGray(gray, 12);
            mark("dm.highpass.pre");
            if (dmDebug)
                std::fprintf(stderr, "[QZDM] highpassRange=%d\n", grayP2P98Range(highpass));
            tryDmVariants(highpass);
            mark("dm.highpass");
        }

        if (barcodes.empty() && dmBudgetOk()) {
            QImage clahe = claheGray(gray, 8, 8, 2.0);
            mark("dm.clahe.pre");
            tryDmVariants(clahe);
            if (barcodes.empty() && dmBudgetOk() && flatApplied) {
                QImage flatClahe = claheGray(flat, 8, 8, 2.0);
                tryDmVariants(flatClahe);
            }
            mark("dm.clahe");
        }

        if (barcodes.empty() && dmBudgetOk()) {
            QImage sharp = sharpenGray(gray);
            mark("dm.sharpen.pre");
            tryDmVariants(sharp);
            mark("dm.sharpen");
        }

        /* 任意小角度倾斜：DataCode 级联的 ±3..30° 重试对 2 号图是有效档，
           这里用双线性 + 边界复制（与 cv::warpAffine/INTER_LINEAR 同口径），
           命中后记录角度用于把四角点逆旋转回原图坐标。 */
        if (barcodes.empty() && dmBudgetOk()) {
            static const int dmAngles[] = {3, -3, 6, -6, 10, -10, 15, -15,
                                           20, -20, 25, -25, 30, -30};
            for (int deg : dmAngles) {
                if (!dmBudgetOk())
                    break;
                QImage rotated = rotateGrayBilinear(gray, -deg);
                const QString dmDumpDir = QString::fromLocal8Bit(qgetenv("QZ_DM_DUMP"));
                if (!dmDumpDir.isEmpty())
                    rotated.save(dmDumpDir + QStringLiteral("/qz_rot_%1.bmp").arg(-deg));
                mark("dm.rotate.pre");
                if (tryDmVariants(rotated)) {
                    dmRetryRotation = -deg;
                    break;
                }
                mark("dm.rotate");
            }
        }

        /* 小模块/低对比时，检测器真正需要的是更多像素，而不是更狠的阈值：
           2x 双线性放大后 DM 的 EdgeTracer 能拿到更稳定的亚像素角点。只在源图
           <=1.5MP 时做，目标 2.6MP 以内；命中后 gray 为放大图，lastQuad_ 会按
           baseSize 自动缩回原图坐标。 */
        if (barcodes.empty() && dmBudgetOk()
            && 1LL * gray.width() * gray.height() <= 1500000) {
            QImage up2 = scaleBilinearGray(gray, gray.width() * 2, gray.height() * 2);
            mark("dm.upscale2.pre");
            tryDmVariants(up2);
            if (barcodes.empty() && dmBudgetOk() && grayP2P98Range(up2) < 200) {
                QImage up2Stretched = stretchGray(up2);
                tryDmVariants(up2Stretched);
                if (barcodes.empty() && dmBudgetOk()) {
                    QImage up2Sharp = sharpenGray(up2Stretched);
                    tryDmVariants(up2Sharp);
                }
            }
            mark("dm.upscale2");
        }
    }

    /* 一维码专用兜底（只在启用了非 QR 码制时才会走到），按"代价从低到高"排：
       去斜（±20° 里挑角度）→ 对比度拉伸（低对比）→ 光照归一（侧光/局部阴影）
       → 强锐化（中重度模糊）→ 变粗/变细（印刷扩墨/收墨）。
       面积上限 640x480：大图上逐段解码的代价不可接受，且实测无用。 */
    const bool has1D = (nonQRFormats & ~dmFormat) != 0;
    if (barcodes.empty() && has1D
        && gray.width() * gray.height() <= 640 * 480
        && std::min(gray.width(), gray.height()) >= 16) {
        int angle = 0;
        double gain = 1.0;
        QImage deskewed = deskewGray(gray, &angle, &gain);
        mark("deskew.pre");
        if (angle != 0 && gain >= 1.15) {
            barcodes = decodeGray(deskewed);
            if (!barcodes.empty())
                gray = deskewed; // 画布尺寸未变，位置仍可用
        }
        /* 对比度拉伸只在"动态范围确实窄"时才付钱：干净图范围接近 255，拉伸等于白跑一次解码。 */
        if (barcodes.empty() && grayP2P98Range(gray) < 64) {
            QImage stretched = stretchGray(gray);
            barcodes = decodeGray(stretched);
            if (!barcodes.empty())
                gray = stretched;
        }
        mark("stretch");
        /* 光照归一化：闸门与归一化共用同一次纸面亮度估计（p90/p10 差 ≤15% 视为打光均匀）。 */
        if (barcodes.empty()) {
            bool flatApplied = false;
            QImage flat = flattenGray(gray, &flatApplied);
            mark("flatten.pre");
            if (flatApplied) {
                barcodes = decodeGray(flat);
                if (!barcodes.empty())
                    gray = flat;
            }
        }
        mark("flatten");
        if (barcodes.empty()) {
            /* 中重度模糊：大半径 unsharp。只在 1D 兜底段用，避免影响 QR 的耗时。 */
            QImage strong = sharpenGrayStrong(gray);
            mark("sharpenStrong.pre");
            barcodes = decodeGray(strong);
            if (!barcodes.empty())
                gray = strong;
        }
        mark("sharpenStrong");
        if (barcodes.empty()) {
            /* 扩墨（条偏细）→ 暗区扩张补回；收墨（条偏粗）→ 亮区扩张补回。 */
            QImage fat = morph3x3Gray(gray, true);
            barcodes = decodeGray(fat);
            if (!barcodes.empty())
                gray = fat;
        }
        if (barcodes.empty()) {
            QImage thin = morph3x3Gray(gray, false);
            barcodes = decodeGray(thin);
            if (!barcodes.empty())
                gray = thin;
        }
        mark("morphThin");
    }

    /* 2x 最近邻放大 = 最后一道兜底：仍有"模块 1px 但边界只被轻度软化"的场景靠放大更稳。
       放在链末的意义是"只有别的路径全失败才付这笔 4 倍像素的解码"——实测这是既能保住
       ITF_blur20 / Code93_persp、又不用让绝大多数干净图替它买单的位置。 */
    if (barcodes.empty() && std::min(gray.width(), gray.height()) <= 400) {
        const int w2 = gray.width() * 2;
        const int h2 = gray.height() * 2;
        if (w2 <= 0xffff && h2 <= 0xffff) {
            QImage upscaled = qzScaleCompat()
                                  ? gray.scaled(w2, h2, Qt::IgnoreAspectRatio, Qt::FastTransformation)
                                        .convertToFormat(QImage::Format_Grayscale8)
                                  : upscale2xNearest(gray);
            if (!upscaled.isNull()) {
                barcodes = decodeGray(upscaled);
                if (!barcodes.empty())
                    gray = upscaled; // 位置信息按放大后的坐标系归一化
            }
        }
    }

    mark("upsample2");

    QString text;
    for (const ZXing::Barcode &barcode : barcodes) {
        if (!barcode.isValid())
            continue;
        text = QString::fromStdString(barcode.text());
        if (text.isEmpty())
            continue;

        lastDecodeOperationSucceded_ = true;
        QList<QPointF> quad = frontEndQuad.isEmpty()
                                  ? barcodeQuad(barcode.position(), gray.size(), baseSize)
                                  : frontEndQuad;
        if (frontEndQuad.isEmpty() && dmRetryRotation != 0 && !quad.isEmpty()) {
            /* 去斜重试的图是 rotateGrayWhite(gray, deg) 的结果：输出点 (x,y)
               对应输入点 (c*dx+s*dy+cx, -s*dx+c*dy+cy)，这里逆变换回 baseSize。 */
            const double rad = M_PI * double(dmRetryRotation) / 180.0;
            const double c = std::cos(rad);
            const double s = std::sin(rad);
            const double cx = baseSize.width() / 2.0;
            const double cy = baseSize.height() / 2.0;
            for (QPointF &pt : quad) {
                const double dx = pt.x() - cx;
                const double dy = pt.y() - cy;
                pt = QPointF(c * dx + s * dy + cx, -s * dx + c * dy + cy);
            }
        }
        lastQuad_ = quad;
        decodedFormat = decoderFormatToString(bitFromFormat(barcode.format()));
        /* text() 已是按 ECI/猜测字符集转换后的 UTF-8，不再需要外部 codec */
        charSet_.clear();

        emit tagFound(text);
        emit tagFoundAdvanced(text, decodedFormat, charSet_);
        emit tagFoundAdvanced(text, decodedFormat, charSet_, metadataFromBarcode(barcode));
        emit tagFoundAdvanced(text, decodedFormat, charSet_,
                              frontEndRect.isValid() ? frontEndRect
                                                     : barcodeRect(barcode.position(), gray.size()));
        break;
    }

    mark("emit");
    processingTime = timer.elapsed();
    if (zxProf)
        std::fprintf(stderr, "[QZ] total %7.2f ms (timer %lld ms)\n",
                     stageT.nsecsElapsed() / 1e6, (long long)processingTime);
    if (lastDecodeOperationSucceded_) {
        emit decodingFinished(true);
        return text;
    }

    emit error(errorMessage);
    emit decodingFinished(false);
    return {};
}

QString QZXing::decodeImageFromFile(const QString& imageFilePath, int maxWidth, int maxHeight, bool smoothTransformation)
{
    // used to have a check if this image exists
    // but was removed because if the image file path doesn't point to a valid image
    // then the QImage::isNull will return true and the decoding will fail eitherway.
    const QString header = "file://";

    QString filePath = imageFilePath;
    if(imageFilePath.startsWith(header))
        filePath = imageFilePath.right(imageFilePath.size() - header.size());

    QUrl imageUrl = QUrl::fromLocalFile(filePath);
    QImage tmpImage = QImage(imageUrl.toLocalFile());
    return decodeImage(tmpImage, maxWidth, maxHeight, smoothTransformation);
}

QString QZXing::decodeImageQML(QObject *item)
{
    return decodeSubImageQML(item);
}

QString QZXing::decodeSubImageQML(QObject *item,
                                  const int offsetX, const int offsetY,
                                  const int width, const int height)
{
    if(item  == nullptr)
    {
        processingTime = 0;
        lastDecodeOperationSucceded_ = false;
        emit decodingFinished(false);
        return "";
    }

    QImage img = imageHandler->extractQImage(item, offsetX, offsetY, width, height);

    return decodeImage(img);
}

QString QZXing::decodeImageQML(const QUrl &imageUrl)
{
    return decodeSubImageQML(imageUrl);
}

QString QZXing::decodeSubImageQML(const QUrl &imageUrl,
                                  const int offsetX, const int offsetY,
                                  const int width, const int height)
{
#ifdef QZXING_QML

    QString imagePath = imageUrl.path();
    imagePath = imagePath.trimmed();
    QImage img;
    if (imageUrl.scheme() == "image") {
        if (imagePath.startsWith("/"))
            imagePath = imagePath.right(imagePath.length() - 1);
        QQmlEngine *engine = QQmlEngine::contextForObject(this)->engine();
        QQuickImageProvider *imageProvider = dynamic_cast<QQuickImageProvider *>(engine->imageProvider(imageUrl.host()));
        QSize imgSize;
        img = imageProvider->requestImage(imagePath, &imgSize, QSize());
    } else {
        QFileInfo fileInfo(imagePath);
        if (!fileInfo.exists()) {
            qDebug() << "[decodeSubImageQML()] The file" << imagePath << "does not exist.";
            lastDecodeOperationSucceded_ = false;
            emit decodingFinished(false);
            return "";
        }
        img = QImage(imagePath);
    }

    if (offsetX || offsetY || width || height)
        img = img.copy(offsetX, offsetY, width, height);
    return decodeImage(img);
#else
    Q_UNUSED(imageUrl);
    Q_UNUSED(offsetX);
    Q_UNUSED(offsetY);
    Q_UNUSED(width);
    Q_UNUSED(height);
    return decodeImage(QImage());
#endif //QZXING_QML
}

#ifdef ENABLE_ENCODER_GENERIC
QImage QZXing::encodeData(const QString& data,
                          const EncoderFormat encoderFormat,
                          const QSize encoderImageSize,
                          const EncodeErrorCorrectionLevel errorCorrectionLevel,
                          const bool border,
                          const bool transparent)
{
    return encodeData(data,
                      QZXingEncoderConfig(encoderFormat,
                                          encoderImageSize,
                                          errorCorrectionLevel,
                                          border,
                                          transparent));
}

QImage QZXing::encodeData(const QString &data, const QZXingEncoderConfig &encoderConfig)
{
    QImage image;

    try {
        switch (encoderConfig.format) {
#ifdef ENABLE_ENCODER_QR_CODE
        case EncoderFormat_QR_CODE:
        {
            ZXing::MultiFormatWriter writer(ZXing::BarcodeFormat::QRCode);
            /* zxing-cpp 的 setEccLevel 取值 0..8，QR 侧按 (level-1)/2 映射到 L/M/Q/H：
               1->L(0), 3->M(1), 5->Q(2), 7->H(3) */
            const int eccLevel = encoderConfig.errorCorrectionLevel == EncodeErrorCorrectionLevel_H ? 8 :
                                 (encoderConfig.errorCorrectionLevel == EncodeErrorCorrectionLevel_Q ? 6 :
                                  (encoderConfig.errorCorrectionLevel == EncodeErrorCorrectionLevel_M ? 4 : 2));
            writer.setEccLevel(eccLevel);
            writer.setMargin(encoderConfig.border ? 1 : 0);
            /* 非 Latin-1 内容（中文等）必须显式声明 UTF-8，否则 TextEncoder 抛
               "Unexpected charcode"；纯 ASCII/Latin-1 保持原行为（不写 ECI）。 */
            for (const QChar ch : data) {
                if (ch.unicode() > 0xFF) {
                    writer.setEncoding(ZXing::CharacterSet::UTF8);
                    break;
                }
            }

            const QSize target = encoderConfig.imageSize.isValid()
                    ? encoderConfig.imageSize : QSize(0, 0);
            const ZXing::BitMatrix matrix = writer.encode(data.toStdWString(),
                                                          target.width(), target.height());

            const QRgb black = qRgba(0, 0, 0, encoderConfig.transparent ? 0 : 255);
            const QRgb white = qRgba(255, 255, 255, 255);
            image = QImage(matrix.width(), matrix.height(), QImage::Format_ARGB32);
            image.fill(white);
            for (int y = 0; y < matrix.height(); ++y) {
                for (int x = 0; x < matrix.width(); ++x) {
                    if (matrix.get(x, y))
                        image.setPixel(x, y, black);
                }
            }

            if (target.isValid() && !target.isEmpty()
                    && image.size() != target)
                image = image.scaled(target, Qt::IgnoreAspectRatio, Qt::FastTransformation);
            break;
        }
#endif // ENABLE_ENCODER_QR_CODE
        case EncoderFormat_INVALID:
            break;
        }
    } catch (std::exception& e) {
        std::cout << "Error: " << e.what() << std::endl;
    }

    return image;
}
#endif // ENABLE_ENCODER_GENERIC

QList<QPointF> QZXing::lastBarcodeQuad() const
{
    return lastQuad_;
}

int QZXing::getProcessTimeOfLastDecoding()
{
    return processingTime;
}

uint QZXing::getEnabledFormats() const
{
    return enabledDecoders;
}
