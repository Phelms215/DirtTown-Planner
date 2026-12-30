// Planner SDK. This one header is all a code mod needs.
//
// Planner draws, saves and shows a plan. It does not know what any of it is for. Your mod adds its own sections and kinds to the
// list, and Planner asks your mod whenever something has to be worked out: may this stand here, how does this line run, what is
// wrong with it, what does it take. Planner's own roads, buildings and site come in through this same header.
//
// A mod that only has things to put down needs no code: a <yourmod>.planner.toml file adds them. See docs/sdk.md.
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
#define PLANNER_API 2      // `version` in the table says which one the player has: ask it before you use what came later

// What a piece is doing. Planner only draws holograms for PLANNED ones.
enum { PLAN_PLANNED = 0, PLAN_BUILT = 1, PLAN_DAMAGED = 2 };

// How a kind is drawn on the map.
enum {
    PLAN_THING = 0,      // stands in one spot
    PLAN_LINE = 1,       // runs from one piece to another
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
    char section[24];
    char drawing[48];    // the drawing it belongs to
    int state;           // PLAN_PLANNED, PLAN_BUILT or PLAN_DAMAGED
    double at[3];        // metres on the map: x, height, z
    float yaw;           // radians
    uint32_t ends[2];    // lines and roads: the two pieces they join. Otherwise 0
} PlanPiece;

typedef struct PlanNeed { char item[48]; double amount; } PlanNeed;

// A heading in the list on the left, with its own switch and colour.
typedef struct PlanSection {
    const char* id;      // your own, such as "mymod"
    const char* title;   // what the player reads
    unsigned color;      // 0xRRGGBB, on the map and for its holograms
    void (*check)(void); // called after the plan changed: look at all of your pieces at once and call Warn for what is wrong. Null: nothing
} PlanSection;

// Something the player may set on a piece, before it is placed or after: a width, a size, a rating. Kept as a note under its key.
typedef struct PlanOption {
    const char* key;
    const char* title;   // "Width"
    const char* unit;    // "m", or ""
    double least, most, step, usual;
} PlanOption;

typedef struct PlanPoint { double x, y, z; } PlanPoint;
typedef struct PlanNode { double x, y, z, rose; int fixed; } PlanNode;      // rose: how far the move took it up or down. fixed: something that did not move is joined there
typedef struct PlanFact { char title[32]; char text[64]; } PlanFact;        // one line about a piece: "Load", "12 kVA"

// The answers your mod gives. Leave out what you do not need: Planner then does the plain thing named here. A piece that is still
// being drawn has id 0, and its options are already on it: ask with Option(piece, key).
typedef struct PlanKind {
    const char* type;    // your own id, such as "mymod.pump"
    const char* title;   // what the player reads
    const char* about;   // one or two plain sentences: what it is and what it is for
    const char* section; // the id of a PlanSection
    int shape;           // PLAN_THING, PLAN_LINE or PLAN_ROAD
    int flags;
    float w, l, h;       // metres. THING: width, length, height. LINE: w is its thickness. ROAD: w is its width, unless it has an option "width"
    float step;          // THING: how far apart they stand when the player drags a row. 0: side by side
    const char* link;    // THING: a LINE type that goes between them when the player drags a row. Null: none
    const char* model;   // full path of a .mesh for its hologram as a wire cage, and the bright edges of the solid one. Null: a box of its size
    const char* solid;   // the same thing with its faces closed, which Planner draws see-through. Null: a box of its size, or none when there is a model
    const PlanOption* options; int option_count;

    // THING: may move or turn it, or refuse with a reason. Return 0 to refuse. Null: anywhere on the map, on the ground
    int (*place)(PlanPiece* piece, char* why, int n);
    // LINE: may its next end go to this piece? from: the end it has already, or null. Null: it makes points of its own
    int (*join)(const char* type, const PlanPiece* from, const PlanPiece* to, char* why, int n);
    // LINE and ROAD without join: the way through what the player clicked, with its heights. A clicked point has a height only where it joins
    // something: otherwise y is not a number. say: a line for the player, such as how long it is. Returns how many points. Null: straight, on the ground
    int (*route)(const PlanPiece* piece, const PlanPoint* clicked, int count, PlanPoint* out, int most, char* say, int n);
    // the same after the player moved, turned or pasted some: give each point that is not fixed its height on the new ground.
    // links: two indexes for each stretch. Null: each keeps its height over the ground
    int (*settle)(const PlanPiece* piece, PlanNode* nodes, int count, const int* links, int link_count);
    // LINE: where strand number `strand` hangs or lies between its ends. Returns how many points, 0 when there is no such strand. Null: one, straight
    int (*path)(const PlanPiece* piece, int strand, PlanPoint* out, int most);
    // what to tell the player about it, while it is drawn and when it is selected. Null: its length
    int (*facts)(const PlanPiece* piece, PlanFact* out, int most);
    // what building one takes. Null: nothing
    int (*needs)(const PlanPiece* piece, PlanNeed* out, int most);
} PlanKind;

typedef struct PlannerApi {
    int version;

    // ---- the list: sections, and the things a player can plan
    int (*Section)(const PlanSection* section);                   // add one, or replace the one with the same id. 0: the log says what is wrong with it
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

    // ---- for working things out
    double (*Ground)(double x, double z);                         // height in metres. Not a number off the map
    double (*Option)(const PlanPiece* piece, const char* key);    // what the player set, or its usual value
    void (*Warn)(uint32_t id, const char* text);                  // only from a section's check: a mark on the map at this piece, and a line in the list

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

    // ---- since version 2, Planner 0.1.1
    // Moves and turns a piece: its id, notes and lines stay. y as NAN: onto the ground. 0: there is none, or it is a line, which follows its ends
    int (*Move)(uint32_t id, double x, double y, double z, float yaw);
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
    return get ? get(1) : 0;                                      // an older Planner answers as well
}
#endif
