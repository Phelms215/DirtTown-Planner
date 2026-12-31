#include "escape.h"
#include <atomic>
#include <deque>
#include <mutex>
#include <utility>
#include <windows.h>

namespace escape {
static std::atomic<bool> hold{ false }, whole{ false }, pressed{ false }; static std::atomic<int> number{ -1 }; static WNDPROC game = nullptr;
static std::mutex lock; static std::deque<std::pair<int, bool>> kept; static bool ours[256] = {};      // ours: the game has not seen it go down, so it does not see it come up either
static void Keep(int key, bool down) { std::lock_guard<std::mutex> l(lock); if (kept.size() < 256) kept.push_back({ key, down }); }
static bool Passes(WPARAM w) { return w == VK_SHIFT || w == VK_CONTROL || w == VK_MENU || (w >= VK_F1 && w <= VK_F24) || w == VK_LWIN || w == VK_RWIN || w == VK_SNAPSHOT || w == VK_CAPITAL || (w >= VK_BROWSER_BACK && w <= VK_LAUNCH_APP2) || w >= 0xE5; }
static LRESULT CALLBACK Proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    static bool down = false;                                      // its release is ours as well, though the screen may be shut by then
    if (w == VK_ESCAPE && m == WM_KEYDOWN && hold) { if (!down) pressed = true; down = true; return 0; }
    if (w == VK_ESCAPE && m == WM_KEYUP && down) { down = false; return 0; }
    if (m == WM_KILLFOCUS) for (int i = 0; i < 256; i++) if (ours[i]) { ours[i] = false; Keep(i, false); }      // it comes up in another window, and we are not told
    if ((m == WM_KEYDOWN || m == WM_SYSKEYDOWN) && w < 256 && w != VK_ESCAPE && !Passes(w)) {
        if (hold && whole) { if (!ours[w]) {
            if (l & (1 << 30)) CallWindowProcW(game, h, WM_KEYUP, w, l | 0xC0000000);      // it was down before the screen was opened, and the game would take it for held until the screen is shut
            ours[w] = true; if (w >= '0' && w <= '9') number = (int)(w - '0'); else Keep((int)w, true); }
            return 0; }
        if (ours[w]) return 0;                                     // still held from before the screen was shut
    }
    if ((m == WM_KEYUP || m == WM_SYSKEYUP) && w < 256 && ours[w]) { ours[w] = false; if (w < '0' || w > '9') Keep((int)w, false); return 0; }
    return CallWindowProcW(game, h, m, w, l);
}
static void Watch() {
    if (game) return; HWND h = nullptr;
    EnumWindows([](HWND w, LPARAM out) -> BOOL { DWORD id = 0; GetWindowThreadProcessId(w, &id); if (id != GetCurrentProcessId() || !IsWindowVisible(w) || GetWindow(w, GW_OWNER)) return TRUE; *(HWND*)out = w; return FALSE; }, (LPARAM)&h);
    if (h) game = (WNDPROC)SetWindowLongPtrW(h, GWLP_WNDPROC, (LONG_PTR)Proc);
}
void Hold(bool on, bool all) { Watch(); pressed = false; number = -1; whole = on && all; hold = on; }
int Number() { return number.exchange(-1); }
bool Pressed() { return pressed.exchange(false); }
bool Next(int* key, bool* down) { std::lock_guard<std::mutex> l(lock); if (kept.empty()) return false; *key = kept.front().first; *down = kept.front().second; kept.pop_front(); return true; }
}
