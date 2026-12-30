# Working with Planner

Planner knows how to plan: the map, putting things down, lines and roads, holograms, materials, blueprints, undo, saving. It does not know what
anything is *for*. Your mod adds its own sections and things to the list, and Planner asks your mod whenever something has to be worked out.

Planner's own Roads section comes in through this same SDK (`src/own`), and can do nothing that yours cannot.

* **A text file** in your mod's folder adds things to put down. No code.
* **One C header**, `sdk/planner.h`, does that too, and lets your mod do the thinking while the player plans.

Planner stays optional for your mod either way. `sdk/example` is a small mod that does both.

## 1. From a text file
Name it `<anything>.planner.toml` and put it in your mod's folder. Planner looks in the game's `mods`, the player's `mods` and the Workshop.
What is wrong in a file is left out, and `mods/modloader.log` says what and why ("planner: left out: ...").

```toml
[[section]]                      # a heading in the list, with its own switch and colour
id = "mymod"
title = "My mod"
color = "#3c9a8c"

[[kind]]
type = "mymod.pump"              # your own id. The same as another one's replaces that one
title = "Booster pump"
about = "Pushes water uphill. Put one on every long climb."
section = "mymod"
size = [1.6, 2.0, 1.4]           # metres: wide, long, high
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
| `needs` | what building one takes: `"item amount"`, or `"item amount m"` for each metre of a line or road |
| `free = true` | any spot and any angle. Without it a thing keeps to the ground's 25 cm grid and quarter turns |
| `step` | dragging makes a row with one at least every so many metres. Without it they stand side by side |
| `link` | a line that goes between them when the player drags a row |
| `hidden = true` | not in the list. Only code adds it |

A thing that is square, at most 20 cm high, not `free` and without a `step` is a **pad**: dragging makes a bigger one, all at one height, and other
things stand on it. A line or road from a text file goes straight along the ground from click to click. For anything smarter, use code.

`model` and `solid` are `.mesh` files as the game loads them, standing on 0, facing +z, in metres. `model` is the thing as thin bright bars: that is the
wire cage, and the edges of the solid look. `solid` is the same thing with closed faces, which Planner draws see-through. Use one strong colour, and make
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
brought `Move`.
