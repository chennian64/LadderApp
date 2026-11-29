Qt wrapper library for ZXing.

# 核心

解码/编码核心为 vendored 的 [zxing-cpp 2.3.0](https://github.com/zxing-cpp/zxing-cpp)
（Apache-2.0，C++20，无 Qt / 无第三方依赖），源码位于 `zxing-cpp/core/src`。
`QZXing` 类是稳定的 Qt 封装层，API 与原 QZXing 保持一致：

- `decodeImage()` → `ZXing::ReadBarcodes`（LocalAverage 二值化、tryHarder/tryRotate/tryInvert 全内建）
- `encodeData()` → `ZXing::MultiFormatWriter`（QR；非 Latin-1 内容自动按 UTF-8 + ECI 26 编码）
- `DecoderFormat` 位掩码 ↔ `ZXing::BarcodeFormats` 双向映射

# How to use

## To compile as dynamic library
qmake QZXing.pro
make

## Include the complete code to your project
In the .pro file of your project add the following line (update the path to point to the correct location of QZXing src):
  include(../../src/QZXing.pri)
