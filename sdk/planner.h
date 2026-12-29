// Planner SDK. This one header is all a code mod needs.
//
// Most mods do not need code at all: a <yourmod>.planner.toml file adds things to plan. See docs/sdk.md.
//
// Planner is optional for your mod. Call PlannerBind() from your first tick, not from DllMain, so it does not matter which
// mod loads first. It returns null when Planner is not installed: carry on without it.
//
// Call everything here from the game's main thread (your tick, frame or window callback). Texts you hand over are copied.
#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
#define PLANNER_API 1

// What a piece is doing. Planner only draws holograms for PLANNED ones.
enum { PLAN_PLANNED = 0, PLAN_BUILT = 1, PLAN_DAMAGED = 2 };

// How a kind is drawn on the map.
enum {
    PLAN_THING = 0,      // stands in one spot: a pole, a slab, a house
    PLAN_LINE = 1,       // runs from one piece to another: a wire, a pipe
    PLAN_ROAD = 2        // a wide strip on the ground, drawn in curves, that keeps to a grade
};
// Extras, added together.
enum {
    PLAN_FREE = 1,       // any spot and any angle. Without it a thing snaps to the ground's 25 cm grid and quarter turns
    PLAN_HIDDEN = 2      // the player cannot pick it from the list; only your mod adds it
};

typedef struct PlanPiece {
    uint32_t id;
    char type[48];       // the kind's id
    char layer[24];
    char drawing[48];    // the drawing it belongs to
    int state;           // PLAN_PLANNED, PLAN_BUILT or PLAN_DAMAGED
    double at[3];        // metres on the map: x, height, z
    float yaw;           // radians
    uint32_t ends[2];    // lines and roads: the two pieces they join. Otherwise 0
} PlanPiece;

typedef struct PlanNeed { char item[48]; double amount; } PlanNeed;

typedef struct PlanKind {
    const char* type;    // your own id, such as "mymod.pump"
    const char* title;   // what the player reads: "Water pump"
    const char* about;   // one or two plain sentences: what it is and what it is for
    const char* layer;   // "roads", "power", "water", "gas", "sewer", "data", "concrete", "buildings", "site" or one of yours
    int shape;           // PLAN_THING, PLAN_LINE or PLAN_ROAD
    int flags;
    float w, l, h;       // metres. THING: width, length, height. LINE: w is its thickness. ROAD: w is its width, h its depth of surface
    float reach;         // LINE: how far apart its two ends may be. 0: any distance
    float depth;         // LINE: metres under the ground. 0: not buried
    float high;          // LINE: metres up its ends it hangs. 0: from their feet
    float grade;         // ROAD: the steepest it may be, as rise over run. 0: no limit
    float fall;          // buried LINE: the least it must drop, as rise over run, for a drain. 0: it need not
    float step;          // THING: how far apart they stand when the player drags a row. 0: side by side
    int wires;           // LINE overhead: how many side by side. 0 counts as 1
    float apart;         // and how many metres from one another. THING: the same where wires reach it, when it is not the line's own
    float hang;          // THING: metres up it that every wire hangs. 0: each line at its own height
    const char* ends;    // LINE: what it may join, as starts of types with spaces between ("power.pole building."). Null or "": it makes its own points
    const char* link;    // THING: a LINE type that is strung between them when the player drags a row. Null: none
    const char* model;   // full path of a .mesh for its hologram. Null: a see-through box of its size
    int (*needs)(const PlanPiece* piece, PlanNeed* out, int most);      // what building one takes. Null: nothing
} PlanKind;

typedef struct PlannerApi {
    int version;

    // ---- kinds: the things a player can plan
    int (*Tell)(const PlanKind* kind);                            // add one, or replace the one with the same type. 0: something in it is wrong, the log says what
    int (*Kinds)(PlanKind* out, int most);                        // every kind there is. Returns how many

    // ---- the plan of the map that is open
    const char* (*Map)(void);                                     // "" when no map is open
    int (*Pieces)(const char* type, PlanPiece* out, int most);    // all whose type starts with this; "" for all. Returns how many
    int (*Piece)(uint32_t id, PlanPiece* out);                    // 0: there is none
    uint32_t (*Add)(const PlanPiece* piece);                      // returns its id, or 0
    int (*Remove)(uint32_t id);                                   // and any line that hung on it
    int (*SetState)(uint32_t id, int state);                      // tell Planner when something gets built: its hologram goes away
    int (*Built)(const char* type, double x, double z, double within);      // the planned piece of this type nearest to here is now built. Returns its id, or 0
    int (*Note)(uint32_t id, const char* key, char* out, int n);  // your own data on a piece. It is saved with the plan
    void (*SetNote)(uint32_t id, const char* key, const char* text);
    unsigned (*Changes)(void);                                    // goes up whenever the plan changes, so you need not compare it yourself

    // ---- materials and money
    int (*Needs)(const char* drawing, PlanNeed* out, int most);   // what is still to be built takes this much. "" for all drawings
    void (*PriceFrom)(double (*price)(const char* item));         // an economy mod answers what an item costs; below 0: it does not know. Replaces the prices in data files

    // ---- blueprints, as text
    int (*Copy)(const uint32_t* ids, int n, double x, double z, char* out, int room);         // returns its length, 0 when there is no room
    int (*Paste)(const char* blueprint, double x, double y, double z, float yaw, const char* drawing, char* why, int n);      // returns how many pieces. 0: `why` says why not. y as NAN: each lands on the ground

    // ---- the window
    int (*IsOpen)(void);
    void (*Show)(int open);
    int (*Holograms)(void);                                       // 1 when they are switched on
} PlannerApi;

typedef const PlannerApi* (*PlannerGetFn)(int version);
#ifdef __cplusplus
}
#endif
#ifdef _WIN32
#include <windows.h>
static inline const PlannerApi* PlannerBind(void) {
    HMODULE h = GetModuleHandleA("planner.dll");
    PlannerGetFn get = h ? (PlannerGetFn)(void*)GetProcAddress(h, "PlannerGet") : 0;
    return get ? get(PLANNER_API) : 0;
}
#endif
