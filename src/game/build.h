// Where each version of the game keeps the few things Planner reads. Every routine is checked by its first bytes, so on a version
// it does not know Planner switches itself off and says so, and the game runs as always.
#pragma once
#include <cstdint>
#include <cstring>
struct Routine { uint32_t rva; const char* bytes; };
struct Call { uint32_t site, target; };
struct GameBuild {
    const char* id;
    uint32_t machines, items, models;                             // of the site: machines, the picture's list of things to draw, loaded models
    uint32_t site_name, site_file, site_save;
    uint32_t heading, look_yaw, look_pitch;                       // of the figure on foot
    Routine load_model, alloc, release, ground;
    int pos_slot;                                                 // a machine's position, in its table of methods
    Call frame; Routine frame_fn;                                 // runs once for each picture, when its list has been made
    uint32_t materials, grid; Routine cell;                       // the ground
    uint32_t camera; Call after_camera; Routine after_fn;         // of the site: the place of the eye, and further on the way it looks. The call is the first one after the game has set it for a picture
    uint32_t grown, trees; Call pick; Routine pick_fn;            // of the site: the list of trees to draw, which the rails of a railway come behind, and how many of it are trees. The call picks from it what is in view, for the picture and for the shadows
    Call settings; Routine settings_fn;                           // the call with which the drawing of a picture asks for the player's settings. It reads one byte of them, whether the game's own belt and meters are shown
    int hud;                                                      // where that byte is in them
    int axes_slot; Routine foot, free_sized, place_at;            // of a machine: which way it stands, what it covers, and setting all of it down elsewhere. Only for moving things
};
inline const GameBuild kBuilds[] = {
    { "8bc760ee0dcf",
      0x15760, 0x16CB0, 0x11A58,
      0x5C78, 0x5D20, 0x5DA0,
      0x1190, 0x1210, 0x1214,
      { 0xF7D020, "4157415641554154555756534881ec68" },
      { 0x1CFAA80, "5756534883ec20488d42ff4889d34831" },
      { 0x1CFA980, "4883ec28ff15aea65c00904883c428c3" },
      { 0xD19D00, "c5e057db448b81202c0000c5fa10a124" },
      30,
      { 0xEACF04, 0xF0E630 }, { 0xF0E630, "5756534883ec30c5f9efc04889cec5fa" },
      0x31B8, 0x3978, { 0x8F9FB0, "5756534c8b89580800" },
      0x35CC0, { 0x974283, 0xD5A0C0 }, { 0xD5A0C0, "555756534989cb80b9ba630100000f85" },
      0x171E0, 0x17218, { 0xCB668A, 0xC8A780 }, { 0xC8A780, "4157415641554154555756534881ec58040000" },
      { 0x9745C0, 0xB83820 }, { 0xB83820, "4883ec380fb6052d27510184c07411488d" }, 0x5F,
      31, { 0xD4E440, "4157415641554154555756534881ec58" }, { 0x1CFA990, "e9dbffffff9090909090909090909090" }, { 0xFA56B0, "4157415641554154555756534881ec68" } },
};
inline const GameBuild* FindBuild(const char* id) { for (const GameBuild& b : kBuilds) if (id && !strcmp(id, b.id)) return &b; return nullptr; }
inline bool Matches(const uint8_t* game, const Routine& r) {
    auto hex = [](char c) { return c <= '9' ? c - '0' : c - 'a' + 10; };
    for (int i = 0; r.bytes[i * 2]; i++) if (game[r.rva + i] != hex(r.bytes[i * 2]) * 16 + hex(r.bytes[i * 2 + 1])) return false;
    return true;
}
template <class T> T& At(uintptr_t p) { return *reinterpret_cast<T*>(p); }
