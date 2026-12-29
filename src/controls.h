// The list of controls: beside the board while that is open, and a small card out in the world. Each is switched on and off by itself, and stays so
#pragma once
namespace controls {
constexpr float WIDE = 264, GAP = 8;                               // at 1080 lines
bool On(bool board);
void Toggle(bool board);
void Draw(bool board, float x, float y);                           // its upper left corner. In the world y is its middle
}
