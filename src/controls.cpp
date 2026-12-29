#include "controls.h"
#include "host.h"
#include "paper.h"
#include <string>

namespace controls {
bool On(bool board) { return board ? host::controls_board : host::controls_world; }
static std::string Name(const char* key) { char s[32] = ""; host::ml->KeyName(host::MOD, key, s, sizeof s); return *s ? s : "not set"; }
void Toggle(bool board) {
    bool& on = board ? host::controls_board : host::controls_world; on = !on; host::ViewChanged();
    if (!on && !board) host::ml->Toast(("Controls hidden. " + Name("controls") + " shows them again").c_str());
}
static float text = 15, column = 96;                               // how big the words are, and where the second column starts
static void Row(const std::string& key, const char* does) {
    const float k = paper::S(), x = ImGui::GetCursorPosX(), y = ImGui::GetCursorPosY();
    { paper::Font f(paper::fBold, text); ImGui::PushStyleColor(ImGuiCol_Text, paper::kInk); ImGui::TextUnformatted(key.c_str()); ImGui::PopStyleColor(); }
    ImGui::SetCursorPos(ImVec2(x + column * k, y));
    { paper::Font f(paper::fLabel, text); ImGui::PushStyleColor(ImGuiCol_Text, paper::kInk); ImGui::PushTextWrapPos(0); ImGui::TextUnformatted(does); ImGui::PopTextWrapPos(); ImGui::PopStyleColor(); }
}
void Draw(bool board, float x, float y) {
    const float k = paper::S(); ImGui::SetNextWindowPos(ImVec2(x, y), ImGuiCond_Always, ImVec2(0, board ? 0 : .5f)); ImGui::SetNextWindowSize(ImVec2((board ? WIDE : 300) * k, 0), ImGuiCond_Always); text = board ? 15.f : 19.f; column = board ? 96.f : 104.f;
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(13 * k, 11 * k)); ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(4 * k, (board ? 3 : 5) * k));
    // it only shows: a click on it goes to what is behind it
    if (ImGui::Begin(board ? "##planner_controls" : "##planner_card", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoBackground)) {
        ImDrawList* dl = ImGui::GetWindowDrawList(); const ImVec2 a = ImGui::GetWindowPos(), s = ImGui::GetWindowSize(); dl->PushClipRectFullScreen(); paper::Paper(dl, a, ImVec2(a.x + s.x, a.y + s.y)); dl->PopClipRect();
        { paper::Font f(paper::fBlack, board ? 19.f : 22.f); ImGui::PushStyleColor(ImGuiCol_Text, paper::kInk); ImGui::TextUnformatted(board ? "CONTROLS" : "PLANNER"); ImGui::PopStyleColor(); }
        { const ImVec2 p = ImGui::GetCursorScreenPos(); dl->AddRectFilled(p, ImVec2(p.x + ImGui::GetContentRegionAvail().x, p.y + paper::Px(2)), paper::kInk); ImGui::Dummy(ImVec2(1, 5 * k)); }
        if (board) {
            { paper::Font f(paper::fLabel, text); ImGui::PushStyleColor(ImGuiCol_Text, paper::kRed); ImGui::PushTextWrapPos(0); ImGui::TextUnformatted("Pick something in the list, then click on the map to put it there."); ImGui::PopTextWrapPos(); ImGui::PopStyleColor(); }
            paper::Sub("The map"); Row("Right drag", "Move the map"); Row("Wheel", "Zoom");
            paper::Sub("Placing"); Row("Left click", "Put one down"); Row("Left drag", "A row, or a bigger area"); Row("R", "Turn it"); Row("Right click", "Finish a road, pipe or wire. Again: put the tool away"); Row("Backspace", "Take back the last point");
            paper::Sub("Selecting"); Row("Left click", "Select one"); Row("Shift + click", "Add one more"); Row("Double click", "The whole road, pipe or wire"); Row("Left drag", "Select an area, or move what is selected");
            paper::Sub("What is selected"); Row("R", "Turn it. With Shift: back"); Row("Ctrl + wheel", "Raise or lower it"); Row("Ctrl + C", "Copy it and place it again"); Row("Delete", "Delete it");
            paper::Sub("Always"); Row("Ctrl + A", "Select everything"); Row("Ctrl + Z / Y", "Undo, redo"); Row("Escape", "Put the tool away. Again: close Planner");
        }
        Row(Name("open"), board ? "Close Planner" : "Open Planner"); Row(Name("holograms"), host::holograms ? "Hide holograms" : "Show holograms"); Row(Name("controls"), "Hide this list");
    }
    ImGui::End(); ImGui::PopStyleVar(2);
}
}
