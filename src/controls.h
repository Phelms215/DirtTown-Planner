// The list of controls: beside the board while that is open, one while building in 3D, and a small card out in the world. Each is switched on and off by itself, and stays so
#pragma once
namespace controls {
constexpr float WIDE = 264, GAP = 8;                               // at 1080 lines
enum Where { WORLD, BOARD, BUILD };
bool On(Where w);
void Toggle(Where w);
void Draw(Where w, float x, float y);                              // its upper left corner. y is its middle, but for the board
}
