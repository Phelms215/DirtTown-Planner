// While one of our screens is open, some keys are for it and the game's window does not get to see them: Escape, or the game's menu would open on top.
// While building in 3D it is every key but Shift, Ctrl, Alt and the F keys: the game goes by which keys are down, whatever ImGui says about who has the
// keyboard, and the body one left standing would walk along with W, A, S and D, over the edge of the map
#pragma once
namespace escape {
void Hold(bool on, bool all = false);
bool Pressed();                                                    // since the last time this was asked
int Number();                                                      // the number that was pressed since then, 0 to 9, or -1
bool Next(int* key, bool* down);                                   // the keys kept from the game, one after the other: Windows' number of it, and whether it went down. false: no more
}
