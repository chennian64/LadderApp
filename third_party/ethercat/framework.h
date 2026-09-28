#pragma once

#define WIN32_LEAN_AND_MEAN             // 从 Windows 头文件中排除极少使用的内容
// Windows 头文件
#define __STDC_LIMIT_MACROS
#include <windows.h>
#include <stdio.h>
#include <inttypes.h>
#include <mmiscapi2.h>
#define ECT_EXPORT __declspec(dllexport)
