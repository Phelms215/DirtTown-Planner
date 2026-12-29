# Working with Planner

There are two ways in, and you can use both:

* **A text file** in your mod's folder adds things to plan. No code.
* **One C header**, `sdk/planner.h`, lets your mod read the plan, add to it, and say that something has been built.

Planner stays optional for your mod either way. `sdk/example` has a small mod that does both.

## 1. Things to plan, from a text file
Name it `<anything>.planner.toml` and put it in your mod's folder. Planner looks in the game's `mods`, the player's `mods` and the Workshop.
What is wrong in a file is left out, and `mods/modloader.log` says what and why ("planner: left out: ...").

```toml
[[kind]]
type = "mymod.pump"              # your own id. The same as another one's replaces that one
title = "Booster pump"
about = "Pushes water uphill. Put one on every long climb."
layer = "water"
size = [1.6, 2.0, 1.4]           # metres: wide, long, high
free = true
model = "models/pump.mesh"       # in your mod's folder. Without it: a frame of its size
needs = ["booster_pump 1", "concrete_m3 0.6"]

[items]
booster_pump = ["Booster pump", 5200]      # name, and about what one costs in dollars
```

### Every kind
| | |
|---|---|
| `type` | letters, numbers, dots, dashes. Start it with your mod's name |
| `title`, `about` | what the player reads. Keep `about` to a sentence or two |
| `layer` | `roads`, `power`, `data`, `water`, `gas`, `sewer`, `concrete`, `buildings`, `site`, or your own (see below) |
| `shape` | `"thing"` stands in one spot (when you leave it out), `"line"` runs from one piece to another, `"road"` is a wide strip on the ground |
| `needs` | what building one takes: `"item amount"`, or `"item amount m"` for each metre of a line or road |
| `hidden = true` | not in the list. Only code adds it |

### Things
| | |
|---|---|
| `size` | wide, long, high |
| `free = true` | any spot and any angle. Without it a thing keeps to the ground's 25 cm grid and quarter turns |
| `step` | dragging makes a row with one at least every so many metres. Without it they stand side by side |
| `link` | a line that is strung between them when the player drags a row |
| `hang` | how high up it wires go. Without it each wire hangs at its own height |
| `apart` | how far apart the wires are where they reach it |

A thing that is square, at most 20 cm high, not `free` and without a `step` is a **pad**: dragging makes a bigger one, all at one height.

### Lines
| | |
|---|---|
| `size` | the first number is how thick it is |
| `depth` | how deep it is buried. It follows the ground |
| `fall` | a drain: the least it drops, rise over run. 0.005 is half a metre on 100 m |
| `high` | overhead: how high up it hangs |
| `wires`, `apart` | overhead: how many side by side, and how far apart |
| `reach` | the longest it may be from one end to the other |
| `ends` | what it goes to, by the start of the type, with spaces between: `"power.pole building."`. Without it the player clicks a way of their own, and it may start and end at anything |

### Roads
`size = [wide, 0, thick]`, and `grade`: the steepest it may be, rise over run.

### A layer of your own
```toml
[[layer]]
id = "irrigation"
title = "Irrigation"
color = "#3c9a8c"
```

### A hologram of your own
`model` is a `.mesh` as the game loads them, standing on 0, facing +z, in metres. Planner draws it bright, as if lit from inside, so use thin bars and
one strong colour: `tools/models.py` makes all of Planner's that way.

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
    if (!asked) { asked = true; planner = PlannerBind(); }      // null when Planner is not installed
    if (!planner || !*planner->Map()) return;                   // no map is open
    ...
}
```
Bind from your first tick, not from `DllMain`: then it does not matter which mod loads first. Call everything from the game's main thread.

### Say that something is built
This is what most mods want. When the player has set a pole for real:
```cpp
planner->Built("power.pole", x, z, 1.5);        // the planned pole within 1.5 m of here is done
```
Its hologram goes away, it turns solid on the map, and its materials leave the list. It returns the piece's id, or 0 when none was planned there.
If your mod knows the piece already, use `SetState(id, PLAN_BUILT)`, or `PLAN_DAMAGED`.

What was built goes with the game's save: if the player goes back to a save from before, Planner has it as planned again.

### Read the plan
```cpp
static PlanPiece poles[256];
int n = planner->Pieces("power.pole", poles, 256);       // all whose type starts so. It returns how many there are, which may be more than fit
for (int i = 0; i < n && i < 256; i++) if (poles[i].state == PLAN_PLANNED) { ... poles[i].at ... }
```
A line or road has the ids of its two ends in `ends`. The plain points a road or pipe runs through are pieces too, of the type `plan.point`.
`Piece(id, &p)` reads one of them, and returns 0 when it is gone. `Changes()` goes up whenever anything changes, so ask for the pieces again only then.

### Add to it
```cpp
PlanPiece p = {}; strcpy_s(p.type, "mymod.pump"); p.at[0] = x; p.at[1] = y; p.at[2] = z; p.yaw = yaw;
uint32_t id = planner->Add(&p);                          // 0: it was not added
```
For a line, set `ends` to two ids. A drain runs from the first one down to the second. `layer` and `drawing` may stay empty: then it is on its kind's layer and on the drawing the player has open.
`Remove(id)` takes a piece away, and any line that hung on it.

### A kind from code
`Tell` takes a `PlanKind` with the same fields as the text file. Use it when what a piece needs has to be worked out: `needs` is a function of yours.
```cpp
PlanKind k = {}; k.type = "mymod.pump"; k.title = "Booster pump"; k.layer = "water"; k.shape = PLAN_THING; k.flags = PLAN_FREE;
k.w = 1.6f; k.l = 2; k.h = 1.4f; k.needs = PumpNeeds; planner->Tell(&k);
```

`Kinds` lists every kind there is, Planner's own, yours and other mods'.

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
`PlannerGet(1)` keeps giving you this table. Newer versions only add to its end.
