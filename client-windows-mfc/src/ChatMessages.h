#pragma once

#include <windows.h>

// 自定义窗口消息（从网络线程 -> UI 线程）
// WPARAM/LPARAM 承载指针，UI 处理后负责 delete。
constexpr UINT WM_DNET_TEXT = WM_APP + 101;   // LPARAM = std::wstring*
constexpr UINT WM_DNET_IMAGE = WM_APP + 102;  // LPARAM = dnet::ImageEvent*


