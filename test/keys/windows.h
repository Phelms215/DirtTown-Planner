// Just enough of Windows for src/escape.cpp: a game whose window writes down which keys it was told of
#pragma once
#include <cstdint>
#include <vector>
#include <utility>
#define CALLBACK
using DWORD = unsigned; using UINT = unsigned; using WPARAM = uint64_t; using LPARAM = int64_t; using LRESULT = int64_t; using LONG_PTR = int64_t; using HWND = void*; using BOOL = int; using WNDPROC = LRESULT (*)(HWND, UINT, WPARAM, LPARAM);
enum { FALSE, TRUE, GW_OWNER = 4, GWLP_WNDPROC = -4, WM_KILLFOCUS = 8, WM_KEYDOWN = 0x100, WM_KEYUP, WM_SYSKEYDOWN = 0x104, WM_SYSKEYUP };
enum { VK_BACK = 8, VK_TAB, VK_SHIFT = 16, VK_CONTROL, VK_MENU, VK_CAPITAL = 20, VK_ESCAPE = 27, VK_SPACE = 32, VK_SNAPSHOT = 44, VK_DELETE = 46, VK_LWIN = 91, VK_RWIN, VK_F1 = 112, VK_F4 = 115, VK_F24 = 135, VK_BROWSER_BACK = 166, VK_LAUNCH_APP2 = 183 };
inline std::vector<std::pair<UINT, WPARAM>> told; inline WNDPROC proc = [](HWND, UINT m, WPARAM w, LPARAM) -> LRESULT { told.push_back({ m, w }); return 1; };
inline DWORD GetWindowThreadProcessId(HWND, DWORD* id) { *id = 7; return 1; }
inline DWORD GetCurrentProcessId() { return 7; }
inline BOOL IsWindowVisible(HWND) { return TRUE; }
inline HWND GetWindow(HWND, int) { return nullptr; }
inline void EnumWindows(BOOL (*f)(HWND, LPARAM), LPARAM p) { f((HWND)1, p); }
inline LONG_PTR SetWindowLongPtrW(HWND, int, LONG_PTR to) { const LONG_PTR was = (LONG_PTR)proc; proc = (WNDPROC)to; return was; }
inline LRESULT CallWindowProcW(WNDPROC f, HWND h, UINT m, WPARAM w, LPARAM l) { return f(h, m, w, l); }
