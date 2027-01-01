# Working with Planner

Planner knows how to plan: the map, putting things down, lines and roads, holograms, materials, blueprints, undo, saving. It does not know what
anything is *for*. Your mod adds its own sections and things to the list, and Planner asks your mod whenever something has to be worked out.

Planner's own roads, walls and roofs come in through this same SDK (`src/own`), and can do nothing that yours cannot.

* **A text file** in your mod's folder adds things to put down. No code.
* **One C header**, `sdk/planner.h`, does that too, and lets your mod do the thinking while the player plans.

Planner stays optional for your mod either way. `sdk/example` is a small mod that does both.

## 1. From a text file
Name it `<anything>.planner.toml` and put it in your mod's folder. Planner looks in the game's `mods`, the player's `mods` and the Workshop.
What is wrong in a file is left out, and `mods/modloader.log` says what and why ("planner: left out: ...").

```toml
[[section]]                      # a heading in the list, with its own switch and color
id = "mymod"
title = "My mod"
color = "#3c9a8c"

[[kind]]
type = "mymod.pump"              # your own id. The same as another one's replaces that one
title = "Booster pump"
about = "Pushes water uphill. Put one on every long climb."
section = "mymod"
size = [1.6, 2.0, 1.4]           # meters: wide, long, high
free = true
model = "models/pump.mesh"       # in your mod's folder. Without it: a frame of its size
needs = ["booster_pump 1", "concrete_m3 0.6"]

[items]
booster_pump = ["Booster pump", 5200]      # name, and about what one costs in dollars
```

| | |
|---|---|
| `type` | letters, numbers, dots, dashes. Start it with your mod's name |
| `title`, `about` | what the player reads. Keep `about` to a sentence or two |
| `section` | yours, or another one: `roads`, `buildings` and `site` are always there |
| `shape` | `"thing"` stands in one spot (when you leave it out), `"line"` runs from one piece to another, `"road"` is a wide strip on the ground |
| `size` | a thing: wide, long, high. A line: how thick. A road: how wide |
| `needs` | what building one takes: `"item amount"`, or `"item amount m"` for each meter of a line or road |
| `free = true` | any spot and any angle. Without it a thing keeps to the ground's 25 cm grid and quarter turns |
| `step` | dragging makes a row with one at least every so many meters. Without it they stand side by side |
| `link` | a line that goes between them when the player drags a row |
| `hidden = true` | not in the list. Only code adds it |
| `color` | its own, such as `"#d8c090"`. Without it: its section's |
| `options` | what the player can set: `["amps, Fuse, A, 5, 30, 5, 15"]` is key, title, unit, least, most, step, usual |
| `spread = true` | drawn from corner to corner, like a foundation |
| `upright = true` | a line that stands like a wall. `size` is its thickness, 0 and its height |
| `on` | where it goes: `"wall"` hangs on one, `"opening"` goes in one and leaves a hole, `"ceiling"` hangs below one, `"top"` lies on the walls, `"side"` covers one side of a wall and leaves its openings free |
| `run = true` | a line that goes through a building in 3D: along walls, floors and ceilings, with square corners, such as a pipe or a wire |

An option called `width`, `length` or `height` is the size of the piece, and `sill` is how high an opening starts.

### Its place in the 3D menu
The menu has two rows of tabs. Say under which ones your things go; the same thing may be under several:
```toml
[[tab]]
id = "mymod"                     # the upper row
title = "My mod"
order = 100                      # Planner's own are 10, 20, 30 and 90
[[tab]]
id = "mymod/pumps"               # the lower row, under it
title = "Pumps"
order = 1

[[kind]]
type = "mymod.pump"
tabs = ["mymod/pumps", "site/lots"]
```
A tab with nothing in it is not shown. Without `tabs` a thing is under a tab with its section's name. Planner's own tabs are `foundations` (`subroad`,
`building`, `parking`), `exterior` (`walls`, `inside_walls`, `windows`, `doors`, `stairs`, `facades`, `floors`, `roofs`), `interior` (`walls`, `doors`, `stairs`,
`floors`, `finish`) and `site` (`fences`, `lights`, `lots`, `marks`). In the layers a thing goes with its first tab.

A thing that is square, at most 20 cm high, not `free` and without a `step` is a **pad**: dragging makes a bigger one, all at one height, and other
things stand on it. A line or road from a text file goes straight along the ground from click to click. For anything smarter, use code.

`model` and `solid` are `.mesh` files as the game loads them, standing on 0, facing +z, in meters. `model` is the thing as thin bright bars: that is the
wire cage, and the edges of the solid look. `solid` is the same thing with closed faces, which Planner draws see-through. Use one strong color, and make
faces that are seen from both sides. `tools/models.py` makes Planner's that way.

## 2. Blueprints
A plan a player saved as a blueprint is a text file in their `planner/blueprints` folder. Put it in a `blueprints` folder in your mod and everyone
with your mod has it in the list, with your mod's name behind it. This is an easy way to hand out a job for your map.

## 3. From code
Copy `sdk/planner.h` into your project. It needs nothing else.

```cpp
#include "planner.h"
static const PlannerApi* planner;

static void Tick(uintptr_t site) {
    static bool asked = false;
    if (!asked) { asked = true; planner = PlannerBind(); if (planner) AddOurs(); }      // null when Planner is not installed
    ...
}
```
Bind from your first tick, not from `DllMain`: then it does not matter which mod loads first. Call everything from the game's main thread.

### Add a section and what is in it
```cpp
static void AddOurs() {
    const PlanSection s = { "mymod", "My mod", 0x3C9A8C, Check };   planner->Section(&s);
    const PlanOption size = { "size", "Pipe size", "cm", 5, 60, 5, 20 };       // least, most, step, usual
    PlanKind k = {}; k.type = "mymod.line"; k.title = "Line"; k.section = "mymod"; k.shape = PLAN_LINE; k.w = .2f;
    k.options = &size; k.option_count = 1; k.join = Join; k.path = Path; k.facts = Facts; k.needs = Needs;   planner->Tell(&k);
}
```
Texts and options are copied. `Kinds` lists every kind there is, yours and other mods'.

### Do the thinking
Each of these is a function of yours in `PlanKind`. Leave out what you do not need.

| | when Planner asks | what you answer |
|---|---|---|
| `place` | a thing is put down | move or turn it, or refuse with a reason the player reads |
| `join` | a line is about to go to a piece | whether it may, and if not why. A line with `join` goes from thing to thing |
| `route` | the player clicks a line or road along its way | the way through those clicks, with its heights, and a sentence about it |
| `settle` | some of it was moved, turned or pasted onto other ground | the new height of each point |
| `path` | the hologram is drawn | where each strand hangs or lies between its two ends |
| `facts` | a line is being joined, or a piece is selected | lines such as "Load", "12 kVA" |
| `needs` | the list of materials is made | what building this piece takes |
| `check` (in `PlanSection`) | the plan changed | look at **all** your pieces at once, and `Warn(id, "...")` for each thing that is wrong |

`check` is where a mod works out a whole network: read your pieces with `Pieces`, do your sums, and warn. `sdk/example` adds up what a run of lights
draws and warns when one socket cannot give it.

For the sums: `Ground(x, z)` is the height of the ground, and `Option(piece, key)` is what the player set. A piece that is still being drawn has id 0
and is on no plan yet, but `Option` knows its settings and its `ends` are filled in.

If one of your functions crashes, Planner carries on without its answer and the log says which one it was.

### What the player can set
Each `PlanOption` gets a minus and a plus, before the piece is placed and when it is selected. The value is kept on the piece as a note under its key.
A road with an option called `width` is drawn that wide.

### Building in 3D
Everything you add can be placed in 3D as it is. These flags of a `PlanKind` say how it goes there, the same as in a text file: `PLAN_SPREAD`,
`PLAN_UPRIGHT`, `PLAN_OPENING`, `PLAN_ON_WALL`, `PLAN_ON_CEILING`, `PLAN_ON_TOP`. All of this section came with version 3.
`PLAN_ON_SIDE`, which covers one side of a wall, and `PLAN_RUN`, a line along walls and floors, came with version 4, and so did the tabs:
```cpp
if (planner->version >= 4) { planner->Tab("mymod", "My mod", 100); planner->Tab("mymod/pumps", "Pumps", 1); planner->Under("mymod.line", "mymod/pumps, site/lots"); }
```
`Under` works for any kind there is, also one from your text file.

`Form` says what a kind looks like when that is no box: a color, and a function that gives its sides for what the player set. Roofs do it so.
Planner keeps the answer until something in the plan changes, so work it out from the piece and the plan alone.
```cpp
PlanForm f = {}; f.size = sizeof f; f.type = "mymod.dormer"; f.color = 0xB04030; f.faces = Faces;   planner->Form(&f);
```
`Size(&piece, s)` is how wide, long and high a piece is as the player set it, and `Openings(wall, out, most)` the doors and windows in a wall: take them
off what the wall needs.

### Walls and roofs of your own
A line with `PLAN_UPRIGHT` is a wall like Planner's own, whatever it is made of. It takes every door and window, its corners join those of any other wall, a floor
or roof goes over it with one click, facades cover it, and outlets, pipes and wires go on it. A kind with `PLAN_SPREAD | PLAN_ON_TOP` and a `Form` that gives its
faces is a roof. Without `faces`, `PLAN_ON_TOP` is a floor one can walk on: stairs below it leave an opening.

### Stairs of your own
Since version 5. Tell the kind first, then say how one walks up it. Floors above leave an opening for it, and its option `height` is set to reach the floor.
```cpp
PlanClimb c = {}; c.size = sizeof c; c.type = "mymod.ladder"; c.flights = MyFlights; c.landings = MyLandings;      // no landings: null
if (planner->version >= 5) planner->Climb(&c);
```

### Tools of your own in the menu
A bar of up to nine places, under the tab "Tools".
```cpp
const PlanSlot slots[] = { { nullptr, "mymod.outlet" }, { "Tape measure", nullptr, nullptr, 0xE0B020 } };
PlanBar b = {}; b.size = sizeof b; b.id = "mymod.bar"; b.title = "Electric"; b.flags = PLAN_BAR_BUILD;
b.slots = slots; b.slot_count = 2; b.aim = Aim; b.use = Use;   planner->Bar(&b);
```
A slot with a `type` is a kind, and Planner does the placing. A slot with only a `title` is **a tool of yours**: while it is in hand `aim` is asked for each
picture, with the place the player points at. Draw there with `Sketch`, and write what the player should read. `use` is a click, `turn` is `R`. What `use`
changes in the plan is one undo. Call `Bar` again to change it, for instance
the few letters in a slot's corner.

`PLAN_BAR_WORLD` is a bar out in the world, on foot, for tools of any kind: `ShowBar(id, 1)` shows it and `Pick(id, slot)` says which slot is in hand.
Which keys do that is up to your mod. The game's own tools have 1 to 8.

`Build(1)` starts building in 3D, `Building()` says whether the player does, and `Aim(&a)` where they point. `sdk/example` has a bar with a tape measure.

### Say that something is built
This is what most mods want. When the player has set one for real:
```cpp
planner->Built("mymod.pump", x, z, 1.5);        // the planned pump within 1.5 m of here is done
```
Its hologram goes away, it turns solid on the map, and its materials leave the list. It returns the piece's id, or 0 when none was planned there.
If your mod knows the piece already, use `SetState(id, PLAN_BUILT)`, or `PLAN_DAMAGED`.

What was built goes with the game's save: if the player goes back to a save from before, Planner has it as planned again.

### Read the plan
```cpp
static PlanPiece pumps[256];
int n = planner->Pieces("mymod.pump", pumps, 256);       // all whose type starts so. It returns how many there are, which may be more than fit
for (int i = 0; i < n && i < 256; i++) if (pumps[i].state == PLAN_PLANNED) { ... pumps[i].at ... }
```
A line or road has the ids of its two ends in `ends`. The plain points a line or road runs through are pieces too, of the type `plan.point`.
`Piece(id, &p)` reads one of them, and returns 0 when it is gone. `Changes()` goes up whenever anything changes, so ask for the pieces again only then.

### Build what is planned
For a mod that puts up the real thing, piece by piece. Most of this came with version 4: ask `planner->version >= 4` first.

* **Where it stands.** `sdk/planner.h` says for each sort of kind what `at` and `yaw` mean. In short: `at` is the middle of the piece's foot, at the height
  of its underside. The top of a foundation is `at[1]` plus its height, a floor lies on the walls at `at[1]`, and a window's `at[1]` has the sill in it.
* **A wall** has no place of its own. `Line(id, from, to)` gives its foot from one end to the other, as Planner draws it. Where two walls meet, both reach
  through the corner. `Size` gives its thickness, length and height, and `Openings` its doors and windows.
* **Any shape.** `Faces(id, out, most)` gives the sides of a piece on the map: a wall with its holes, the slopes of a roof. It returns how many there are.
* **The opening for stairs.** `Gaps(floor, out, most)` gives the rectangles that are left open in a floor, in the floor's own space, and which stairs each is for. They
  move with the stairs, so read them again after `Changes`. `Faces` of the floor has them too. Version 5.
* **Stairs.** `Flights(id, out, most)` gives each flight from the bottom up: the middle of the foot of its first riser, which way one walks up, how wide it is, and how
  many steps of what run and rise. `Landings` gives what is between them. One more riser goes from the last step of a flight up to the landing. Version 5.
* **Pipes and wires.** Each straight part is a piece of its own. The middle line of one goes from `Piece(ends[0])` to `Piece(ends[1])`, and `Size` gives its thickness
  and how long it is, up and down as well since version 5.
* **What the player set.** `Kinds` lists the options of each kind, and `Option(&piece, key)` reads one, such as `pitch`.
* **Your own hologram.** `TakeOver(id, 1)` tells Planner that you draw this piece. It then leaves its own hologram out, on foot and in 3D. The board and the
  materials stay. This is not saved: say it again after a map was opened. When the piece is built, use `SetState` as always.

```cpp
double from[3], to[3], s[3]; PlanPiece wall;
if (planner->Piece(id, &wall) && planner->Line(id, from, to) && planner->Size(&wall, s)) { ... s[2] is how high it is ... }

PlanFlight up[4]; const int flights = planner->version >= 5 ? planner->Flights(stairs, up, 4) : 0;
for (int f = 0; f < flights && f < 4; f++) for (int i = 0; i < up[f].steps; i++) { ... the top of this tread is at up[f].at[1] + up[f].rise * (i + 1) ... }
```
Planner does not know which side of a wall is outdoors. `sdk/example` has a tool that reads a wall this way.

### Sites
A site is a rectangle on the map with a name. The player draws it on the board and opens it in 3D, to build on that piece of ground only. Version 4 as well.
```cpp
PlanSite lot = { 0, "Lot 4", { x0, z0 }, { x1, z1 } };   uint32_t id = planner->SetSite(&lot);      // id 0 makes a new one
planner->OpenSite(id);                                    // the player is over it, building
```
`Sites` lists them, `SetSite` with an id changes one, `RemoveSite` takes one away and leaves what is planned on it. `SiteOpen` is the one the player
is building on. If the `use` of a hot bar tool changes something outside the border then, all it did with that click is taken back.
A site is no piece: `Pieces` does not list it.

### Set stakes
Planner can put the game's own grade sticks along a line of yours, so that the player turns on Hold grade and digs to it: a trench for a pipe, a ditch, a
rail bed. You give the line with the heights to grade to, and it picks the places. Since version 6.
```cpp
PlanPoint bottom[] = { { x0, y0 - 1.2, z0 }, { x1, y1 - 1.2, z1 } };      // as many as you have: bends and slopes are followed to 2 cm in height and 10 cm to the side
PlanStakes s = {}; s.size = sizeof s; s.key = "mymod.trench.12"; s.name = "Water main"; s.kind = PLAN_STAKES_LINE; s.points = bottom; s.count = 2;
char why[160]; if (planner->version >= 6 && !planner->Stake(&s, why, sizeof why)) ml->Toast(why);
```
`PLAN_STAKES_PAD` takes the corners of a pad instead, three or more, each with its height. All of a pad is the outline around its corners: one with a corner that goes in is filled out.

- The sticks are set over the next ticks. `Staked(key)` is below 0 until then, and afterwards says how many stand as they were set.
- The same `key` again replaces them, and `Unstake(key)` pulls them. Do that when the trench is done: the game has only eight colors, and each set takes one that is empty.
- Sticks the player set or moved are never touched. When no color is empty `Stake` gives 0, and `why` says so in words for the player.
- `Trench(type, depth)`: for lines of yours that lie in a trench, a pipe for example. Planner then offers "Set the stakes" when the player selects one, with the marks at the bottom, and you need none of the above.
- A line is level across to both sides, without an end: the game's sticks hold no width. Tell the player how wide to dig.
- They are saved with the map by the game. Which ones are yours is kept with the plan, under the key.

### Show what a customer wants
`Sheet` lays a drawing of yours over the player's plan, in blue: on the board, in the world and while building in 3D. The player can hide it and copy its roads into
a drawing of their own, but not change it. It takes no materials, gives no warnings and is not in `Pieces`.

```c
PlanPoint way[] = { { 300, NAN, 440 }, { 312, NAN, 395 }, { 330, NAN, 330 } };      // NAN: on the ground
PlanMark marks[] = {
    { PLAN_MARK_STRIP, "New road", way, 3, 6.0, 0, "road.asphalt.6" },      // the last one: what it becomes when it is copied
};
PlanSheet sheet = { sizeof(PlanSheet), "mymod.job", "The county's road", marks, 1 };
if (planner->version >= 6) planner->Sheet(&sheet);
```

- `PLAN_MARK_AREA` is a border on the ground, `PLAN_MARK_KEEP_OUT` the same in red, `PLAN_MARK_SPOT` one place with a tall pole. A strip with `deep` is a bridge deck that thick.
- It is not saved. Give it again after a map opened, once `Map()` says which.
- The same `id` again replaces it, and `count = 0` takes it away.

### Add to it
```cpp
PlanPiece p = {}; strcpy_s(p.type, "mymod.pump"); p.at[0] = x; p.at[1] = y; p.at[2] = z; p.yaw = yaw;
uint32_t id = planner->Add(&p);                          // 0: it was not added
```
For a line, set `ends` to two ids. `section` and `drawing` may stay empty: then it is on its kind's section and on the drawing the player has open.
`Remove(id)` takes a piece away, and any line that hung on it.

`Move(id, x, y, z, yaw)` moves and turns one, when yours turned out to stand somewhat else than planned. It keeps its id, its notes and the lines on it.
Give `NAN` as `y` to have it on the ground. It came with version 2, so ask first:
```cpp
if (planner->version >= 2) planner->Move(id, x, NAN, z, yaw);
```

### What it takes
```cpp
static PlanNeed list[64];
int n = planner->Needs("", list, 64);      // all that is still to be built. Or the name of one drawing
```
Each has an item and an amount. A shop can offer just that, or a job can ask for it.

### Notes on a piece
`SetNote(id, "mymod.pressure", "4")` keeps a text of yours on a piece, and `Note` reads it. It is saved with the plan and copied with it. The note
`name` is what the player typed in as its name on the map.

### Prices
An economy mod can answer what things cost: `PriceFrom(MyPrice)`, with `double MyPrice(const char* item)`. Below 0 means you do not know it, and the
price from the text files counts.

### Blueprints
`Copy` turns pieces into the text of a blueprint, `Paste` puts one down. Give `NAN` as the height to have everything land on the ground there.

### The window
`IsOpen`, `Show(1)` and `Holograms`.

## What stays the same
`PlannerGet(1)` keeps giving you this table. Newer versions only add to its end, and `version` in it says how much is there: 2 since Planner 0.1.1, which
brought `Move`, 3 since 0.2.0, with building in 3D and hot bars, 4 since 0.3.0, with sites, `Faces`, `Line` and `TakeOver`, 5 since 0.4.0, with `Gaps`, `Flights`,
`Landings` and `Climb`, and 6 since 0.5.0, with `Stake`, `Staked`, `Unstake`, `CanStake`, `Trench` and `Sheet`.
