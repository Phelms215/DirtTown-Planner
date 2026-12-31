// The game's list of trees for a picture, and how it looks without them. Rails of a railway are behind the trees in the same list, and stay.
// Knows nothing of the game but the layout of one entry, so test/ can try it
#pragma once
#include <cstdint>
#include <cstring>
namespace trees {
constexpr size_t ONE = 0xA0, AT = 0x40;                            // the size of one, and its place in there: x, height, z as doubles
constexpr double OFF = 1e12;                                       // farther than the game ever draws
enum Way { LEAVE, EMPTY, COPY };
// LEAVE: nothing to hide, or the numbers make no sense. EMPTY: all are trees, so the list counts none. COPY: the trees in a copy of it are moved off
inline Way How(bool list, uint64_t trees, uint64_t all) { return !list || !trees || trees > all || all >= 1000000 ? LEAVE : trees == all ? EMPTY : COPY; }
inline void Copy(uint8_t* to, const uint8_t* from, uint64_t trees, uint64_t all) { memcpy(to, from, (size_t)(all * ONE)); for (uint64_t i = 0; i < trees; i++) memcpy(to + i * ONE + AT, &OFF, sizeof OFF); }
}
