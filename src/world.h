// Holograms: what is planned, drawn in the world where it will stand
#pragma once
#include <cstdint>
namespace world {
void Site();                                                       // another map: its models are loaded anew
void Draw(uintptr_t site);                                         // once for each picture
void Again();                                                      // something was switched on or off
}
