#
# Copyright 2011 QZXing authors
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
#      http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.
#
# MVisionFlow fork: 解码/编码核心已从 vendored 的 zxing 2.x Java 移植
# 换成 zxing-cpp 3.1.1（Apache-2.0，C++20，无 Qt 依赖），源码在 zxing-cpp/core/src。
# 2.3.0 备份在 zxing-cpp-2.3.0-backup/，便于回退。
# 公开接口（QZXing 类）保持不变。

CONFIG += c++20

DEFINES += QZXING_LIBRARY \
        DISABLE_LIBRARY_FEATURES \
        ENABLE_ENCODER_GENERIC \
        ENABLE_ENCODER_QR_CODE \
        ZXING_INTERNAL \
        _CRT_SECURE_NO_WARNINGS \
        _CRT_NONSTDC_NO_WARNINGS \
        _SCL_SECURE_NO_WARNINGS \
        NOMINMAX

INCLUDEPATH += $$PWD \
               $$PWD/zxing-cpp/core/src

HEADERS += $$PWD/QZXing_global.h \
    $$PWD/ImageHandler.h \
    $$PWD/QZXing.h

SOURCES += $$PWD/QZXing.cpp \
    $$PWD/ImageHandler.cpp

# zxing-cpp 核心（reader + MultiFormatWriter + libzueci 字符集解码）
# 已剔除：libzint（实验性写码后端）、ZXingC.cpp（C API）、WriteBarcode.cpp（实验 API）
ZXINGCPP_DIR = $$PWD/zxing-cpp/core/src
ZXINGCPP_SOURCES = $$files($$ZXINGCPP_DIR/*.cpp, true) $$files($$ZXINGCPP_DIR/*.c, true)
ZXINGCPP_SOURCES -= $$files($$ZXINGCPP_DIR/libzint/*, true)
ZXINGCPP_SOURCES -= $$ZXINGCPP_DIR/ZXingC.cpp $$ZXINGCPP_DIR/ZXingCpp.cpp $$ZXINGCPP_DIR/WriteBarcode.cpp
HEADERS += $$files($$ZXINGCPP_DIR/*.h, true)
SOURCES += $$ZXINGCPP_SOURCES

msvc {
    QMAKE_CXXFLAGS += /Zc:__cplusplus
    QMAKE_CXXFLAGS += -wd4244 -wd4267 -wd4800 -wd4996 -wd4101
}
