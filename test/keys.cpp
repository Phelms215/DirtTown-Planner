// Which keys the game gets to see while one builds in 3D. It goes by which are down, so each it was told of has to come up again as well
#include "keys/windows.h"
#include "../src/escape.cpp"
#include "check.h"
#include <set>
using Kept = std::vector<std::pair<int, bool>>;
static Kept Take() { Kept v; int k; bool d; while (escape::Next(&k, &d)) v.push_back({ k, d }); return v; }
static void Key(UINT m, WPARAM w, bool again = false) { proc((HWND)1, m, w, again ? 1 << 30 : 0); }
static std::set<WPARAM> Down() { std::set<WPARAM> s; for (auto [m, w] : told) { if (m == WM_KEYDOWN || m == WM_SYSKEYDOWN) s.insert(w); if (m == WM_KEYUP || m == WM_SYSKEYUP) s.erase(w); } return s; }
int main() {
    // building: the body does not hear of any of it, ImGui does
    escape::Hold(true, true); for (int k : { (int)'W', (int)'A', (int)'S', (int)'D', (int)'Q', (int)'E', (int)VK_SPACE, (int)VK_BACK, (int)VK_TAB, (int)VK_DELETE }) { Key(WM_KEYDOWN, k); Key(WM_KEYDOWN, k, true); Key(WM_KEYUP, k); }
    CHECK(told.empty()); const Kept a = Take(); CHECK(a.size() == 20 && a[0] == std::make_pair((int)'W', true) && a[1] == std::make_pair((int)'W', false));
    Key(WM_SYSKEYDOWN, 'W'); Key(WM_SYSKEYUP, 'W'); CHECK(told.empty() && Take().size() == 2);      // with Alt held
    Key(WM_KEYDOWN, '5'); Key(WM_KEYUP, '5'); CHECK(told.empty() && escape::Number() == 5 && escape::Number() == -1 && Take().empty());
    Key(WM_KEYDOWN, VK_ESCAPE); Key(WM_KEYUP, VK_ESCAPE); CHECK(told.empty() && escape::Pressed() && !escape::Pressed());
    Key(WM_KEYDOWN, VK_CONTROL); Key(WM_KEYUP, VK_CONTROL); Key(WM_SYSKEYDOWN, VK_F4); Key(WM_SYSKEYUP, VK_F4); CHECK(told.size() == 4); told.clear();
    // walking as it is opened: the game is told that W came up, though it is still held
    escape::Hold(false); Key(WM_KEYDOWN, 'W'); CHECK(Down().count('W')); escape::Hold(true, true); Key(WM_KEYDOWN, 'W', true); CHECK(Down().empty()); Key(WM_KEYUP, 'W'); CHECK(Down().empty() && Take().size() == 2);
    Key(WM_KEYDOWN, 'S'); Take(); told.clear();
    // flying as it is shut: the body does not start to walk, and ImGui still hears that the key came up
    escape::Hold(false); Key(WM_KEYDOWN, 'S', true); CHECK(told.empty()); Key(WM_KEYUP, 'S'); CHECK(told.empty()); const Kept b = Take(); CHECK(b.size() == 1 && !b[0].second); Key(WM_KEYDOWN, 'S'); Key(WM_KEYUP, 'S'); CHECK(told.size() == 2 && Take().empty()); told.clear();
    // into another window with W held
    escape::Hold(true, true); Key(WM_KEYDOWN, 'W'); proc((HWND)1, WM_KILLFOCUS, 0, 0); const Kept c = Take(); CHECK(c.size() == 2 && !c[1].second); told.clear();
    // the board and the pages: only Escape
    escape::Hold(true); Key(WM_KEYDOWN, 'W'); Key(WM_KEYUP, 'W'); Key(WM_KEYDOWN, '3'); Key(WM_KEYUP, '3'); CHECK(told.size() == 4 && escape::Number() == -1); told.clear(); Key(WM_KEYDOWN, VK_ESCAPE); Key(WM_KEYUP, VK_ESCAPE); CHECK(told.empty() && escape::Pressed());
    return Done();
}
