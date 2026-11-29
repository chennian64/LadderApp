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
include(../Build.pri)
TARGET = QZXing
TEMPLATE = lib
include(QZXing-components.pri)

DEFINES -= DISABLE_LIBRARY_FEATURES
DEFINES += QT_DEPRECATED_WARNINGS
contains(DEFINES,CUSTOM_USER){
}else{
    QMAKE_TARGET_PRODUCT = "MVisionFlow"
    QMAKE_TARGET_COMPANY = "Suzhou YunJue"
    QMAKE_TARGET_DESCRIPTION = "MVisionFlow MachineVision datacode library"
}
QMAKE_TARGET_COPYRIGHT = "Copyright(C) 2026"
CONFIG += unversioned_libname
CONFIG += skip_target_version_ext
