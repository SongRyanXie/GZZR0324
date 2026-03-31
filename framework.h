#pragma once

#ifndef WIN32_LEAN_AND_MEAN             // 从 Windows 头文件中排除极少使用的内容
#define WIN32_LEAN_AND_MEAN             // 从 Windows 头文件中排除极少使用的内容
#endif // !1

// Windows 头文件
#if defined(_WIN32) || defined(_WIN64)
#include <windows.h>
#elif defined(__linux__)
#endif
