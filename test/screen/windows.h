// Just enough of Windows for the build mode to run in test/screen/screen.cpp, without the game
#pragma once
#include <cstdint>
#include <cstdlib>
#include <cstring>
#define __declspec(x)
using DWORD = unsigned; using LONG = long; using HWND = void*; using BOOL = int;
struct RECT { LONG left, top, right, bottom; }; struct POINT { LONG x, y; };
enum { VK_TAB = 9, VK_SPACE = 32, VK_PRIOR, VK_NEXT, VK_DELETE = 46 };
constexpr int WIDE = 1920, HIGH = 1080;
inline POINT cursor{ WIDE / 2, HIGH / 2 };
inline HWND GetForegroundWindow() { return (HWND)1; }
inline DWORD GetWindowThreadProcessId(HWND, DWORD* id) { *id = 7; return 1; }
inline DWORD GetCurrentProcessId() { return 7; }
inline BOOL GetClientRect(HWND, RECT* r) { *r = { 0, 0, WIDE, HIGH }; return 1; }
inline BOOL ClientToScreen(HWND, POINT*) { return 1; }
inline BOOL GetCursorPos(POINT* p) { *p = cursor; return 1; }
inline BOOL SetCursorPos(int x, int y) { cursor = { x, y }; return 1; }
#include <cstdio>
inline int _wfopen_s(FILE** f, const char* path, const wchar_t*) { *f = fopen(path, "rb"); return !*f; }
