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
#define PLANNER_API 3      // `version` in the table says which one the player has: ask it before you use what came later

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
    PLAN_HIDDEN = 2,     // the player cannot pick it from the list; only your mod adds it
    // since version 3, for building in 3D. The map knows them as well
    PLAN_SPREAD = 4,     // THING: drawn from corner to corner, like a foundation. Its options "width" and "length" take that size; Planner adds them when you have none
    PLAN_UPRIGHT = 8,    // LINE without join: stands upright, like a wall. w is its thickness, h its height
    PLAN_OPENING = 16,   // THING: goes in an upright line and leaves a hole of its size there, like a door. w runs along the wall. An option "sill" is how high it starts
    PLAN_ON_WALL = 32,   // THING: hangs on the side of something, like an outlet. Its back is against the wall
    PLAN_ON_CEILING = 64,// THING: hangs below something, like a lamp
    PLAN_ON_TOP = 128    // SPREAD: lies on walls, like an upper floor or a roof. A click covers all walls that hang together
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
// Since version 3 a piece is as big as its options "width", "length" and "height" say, when its kind has those.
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

// ---- since version 3: what a kind looks like, and hot bars
// Your fields of these two may grow in a later version: set `size` to sizeof of it, and the rest you do not use to 0.
typedef struct PlanFace { PlanPoint p[4]; } PlanFace;             // four corners, in turn. A triangle has the last one twice

// What pieces of a kind look like, when that is no box and depends on what the player set: a roof with its slope. Told apart from
// PlanKind, for a kind that is there already
typedef struct PlanForm {
    int size;
    const char* type;
    unsigned color;      // 0xRRGGBB, its own colour. 0: its section's
    // its sides, in its own space: x to its left, y up from its foot, z forward, from its middle. Returns how many. Null: a box of its size
    int (*faces)(const PlanPiece* piece, PlanFace* out, int most);
} PlanForm;

// Where the player points while building in 3D
enum { PLAN_AIM_NOTHING = 0, PLAN_AIM_GROUND = 1, PLAN_AIM_PIECE = 2 };
typedef struct PlanAim {
    int what;
    uint32_t piece;      // the piece one looks at, or 0
    double at[3];        // the place on it
    float out[3];        // which way its surface looks there: 0, 1, 0 is a floor
    double from[3];      // the eye
    float way[3];        // the way it looks
    double away;         // metres
} PlanAim;

// One place on a hot bar
typedef struct PlanSlot {
    const char* title;   // what the player reads. Null: the title of its kind
    const char* type;    // a kind: Planner lets the player place it. Null: a tool of yours, see `aim` and `use`
    const char* count;   // a few letters in its corner, such as "12". Null: none
    unsigned color;      // of a tool's picture. 0: its kind's, or grey
} PlanSlot;
enum {
    PLAN_BAR_BUILD = 1,  // one of the bars while building in 3D. The player goes from one to the next with Tab, and may put other things on it
    PLAN_BAR_WORLD = 2   // shown out in the world, on foot, while you ask for it with ShowBar. You say which slot is in hand with Pick, from your own keys
};
typedef struct PlanBar {
    int size;
    const char* id;      // your own, such as "mymod.parts"
    const char* title;
    int flags;
    const PlanSlot* slots; int slot_count;      // at most 9
    // any of these may be null. slot: from 0
    void (*taken)(int slot);                                      // this one is in hand now. -1: none
    int (*aim)(int slot, const PlanAim* aim, char* say, int n);   // a tool, each picture while it is in hand in 3D: draw with Sketch what it would do, and say it. Return 0 when it cannot be done there
    void (*use)(int slot, const PlanAim* aim, int button);        // a tool, clicked. 0: left, 1: right
    void (*turn)(int slot, int way);                              // a tool, R: 1, or -1 with Shift
} PlanBar;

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

    // ---- since version 3, Planner 0.2.0
    int (*Form)(const PlanForm* form);                            // what a kind looks like. Tell the kind first. 0: the log says what is wrong with it
    int (*Size)(const PlanPiece* piece, double wide_long_high[3]);      // as the player set it. An upright line: its thickness, length and height
    int (*Openings)(uint32_t line, PlanPiece* out, int most);     // the doors and windows in an upright line. Returns how many
    int (*Bar)(const PlanBar* bar);                               // adds a hot bar, or replaces the one with the same id. slot_count 0: takes it away
    void (*ShowBar)(const char* id, int on);                      // a PLAN_BAR_WORLD one
    void (*Pick)(const char* id, int slot);                       // takes a slot in hand. -1: none
    int (*InHand)(const char* id);                                // the slot in hand. -1: none, or another bar is up
    void (*Build)(int on);                                        // starts and stops building in 3D
    int (*Building)(void);                                        // 1 while the player does
    int (*Aim)(PlanAim* out);                                     // 0 when the player is not building in 3D
    void (*Sketch)(const double from[3], const double to[3], unsigned color);      // a thin bright line in the world, for this picture only. Call it from `aim`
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
