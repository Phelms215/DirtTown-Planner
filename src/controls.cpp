#include "controls.h"
#include "host.h"
#include "paper.h"
#include <string>

namespace controls {
static bool& Of(Where w) { return w == BOARD ? host::controls_board : w == BUILD ? host::controls_build : host::controls_world; }
bool On(Where w) { return Of(w); }
static std::string Name(const char* key) { char s[32] = ""; host::ml->KeyName(host::MOD, key, s, sizeof s); return *s ? s : "not set"; }
void Toggle(Where w) {
    bool& on = Of(w); on = !on; host::ViewChanged();
    if (!on && w != BOARD) host::ml->Toast(("Controls hidden. " + Name("controls") + " shows them again").c_str());
}
static float text = 15, column = 96;                               // how big the words are, and where the second column starts
static void Row(const std::string& key, const char* does) {
    const float k = paper::S(), x = ImGui::GetCursorPosX(), y = ImGui::GetCursorPosY();
    { paper::Font f(paper::fBold, text); ImGui::PushStyleColor(ImGuiCol_Text, paper::kInk); ImGui::TextUnformatted(key.c_str()); ImGui::PopStyleColor(); }
    ImGui::SetCursorPos(ImVec2(x + column * k, y));
    { paper::Font f(paper::fLabel, text); ImGui::PushStyleColor(ImGuiCol_Text, paper::kInk); ImGui::PushTextWrapPos(0); ImGui::TextUnformatted(does); ImGui::PopTextWrapPos(); ImGui::PopStyleColor(); }
}
void Draw(Where w, float x, float y) {
    const bool board = w == BOARD, build = w == BUILD, wide = w != WORLD;
    const float k = paper::S(); ImGui::SetNextWindowPos(ImVec2(x, y), ImGuiCond_Always, ImVec2(0, board ? 0 : .5f)); ImGui::SetNextWindowSize(ImVec2((wide ? WIDE : 300) * k, 0), ImGuiCond_Always); text = wide ? 15.f : 19.f; column = wide ? 96.f : 104.f;
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(13 * k, 11 * k)); ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(4 * k, (wide ? 3 : 5) * k));
    // it only shows: a click on it goes to what is behind it
    if (ImGui::Begin(board ? "##planner_controls" : build ? "##planner_controls3d" : "##planner_card", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoBackground)) {
        ImDrawList* dl = ImGui::GetWindowDrawList(); const ImVec2 a = ImGui::GetWindowPos(), s = ImGui::GetWindowSize(); dl->PushClipRectFullScreen(); paper::Paper(dl, a, ImVec2(a.x + s.x, a.y + s.y)); dl->PopClipRect();
        { paper::Font f(paper::fBlack, wide ? 19.f : 22.f); ImGui::PushStyleColor(ImGuiCol_Text, paper::kInk); ImGui::TextUnformatted(wide ? "CONTROLS" : "PLANNER"); ImGui::PopStyleColor(); }
        { const ImVec2 p = ImGui::GetCursorScreenPos(); dl->AddRectFilled(p, ImVec2(p.x + ImGui::GetContentRegionAvail().x, p.y + paper::Px(2)), paper::kInk); ImGui::Dummy(ImVec2(1, 5 * k)); }
        if (board) {
            { paper::Font f(paper::fLabel, text); ImGui::PushStyleColor(ImGuiCol_Text, paper::kRed); ImGui::PushTextWrapPos(0); ImGui::TextUnformatted("Pick something in the list, then click on the map to put it there."); ImGui::PopTextWrapPos(); ImGui::PopStyleColor(); }
            paper::Sub("The map"); Row("Right drag", "Move the map"); Row("Wheel", "Zoom");
            paper::Sub("Placing"); Row("Left click", "Put one down"); Row("Left drag", "A row, or a bigger area"); Row("R", "Turn it"); Row("Right click", "Finish a road or line. Again: put the tool away"); Row("Backspace", "Take back the last point");
            paper::Sub("Selecting"); Row("Left click", "Select one"); Row("Shift + click", "Add one more"); Row("Double click", "The whole road or line"); Row("Left drag", "Select an area, or move what is selected");
            paper::Sub("What is selected"); Row("R", "Turn it. With Shift: back"); Row("Ctrl + wheel", "Raise or lower it"); Row("Ctrl + C", "Copy it and place it again"); Row("Delete", "Delete it");
            paper::Sub("Always"); Row("Ctrl + A", "Select everything"); Row("Ctrl + Z / Y", "Undo, redo"); Row("Escape", "Put the tool away. Again: close Planner");
        }
        if (build) {
            paper::Sub("Flying"); Row("W A S D", "Fly"); Row("Space / Shift", "Up, down"); Row("Ctrl", "Faster");
            paper::Sub("The menu"); Row("Q", "The next tab, upper row"); Row("Tab", "The next tab, lower row"); Row("1 to 9, wheel", "Take one in hand"); Row("0", "Empty hand"); Row("E", "Mouse on the menu, or crosshair"); Row("Right button held", "Look around with the mouse free"); Row("Middle click", "Take the same as what you look at");
            paper::Sub("Building"); Row("Left click", "Put it there"); Row("Left drag", "From corner to corner, or a row"); Row("G", "Line, rectangle, circle or arc"); Row("Right click", "Stop. Again: empty hand"); Row("R", "Turn it"); Row("T", "Pick what to change"); Row("Ctrl + wheel", "Change it"); Row("Alt", "Do not straighten");
            paper::Sub("With an empty hand"); Row("Left click", "Move it"); Row("X", "Remove it");
            paper::Sub("Always"); Row("Ctrl + Z / Y", "Undo, redo"); Row("F", "Move what really stands on the map"); Row("L", "Layers"); Row("M", "Materials"); Row("PgUp / PgDn", "Stories"); Row("V", host::no_trees ? "Show the trees" : "Hide the trees"); Row("Escape", "Stop building");
            Row(Name("open"), "The board"); Row(Name("controls"), "Hide this list");
        } else {
        Row(Name("open"), board ? "Close Planner" : "Open Planner"); Row(Name("holograms"), host::holograms ? "Hide holograms" : "Show holograms"); if (!board) Row(Name("build"), "Build in 3D"); Row(Name("controls"), "Hide this list"); }
    }
    ImGui::End(); ImGui::PopStyleVar(2);
}
}
