# Planner for Dirt Town

Plan a job before you dig it. Draw it on a map of the site, see it standing in the world as holograms, and get the list of what it
takes to build. Planner brings roads, buildings and site things. Other mods add their own sections to the list, and do their own
calculating while you plan: see [the SDK](docs/sdk.md).

![The drawing board](docs/board.jpg)

![The same plan out on the site](docs/world.jpg)

## Install
1. Install the Dirt Town Mod Loader 4.0 or newer, by veilednet.
2. Download `Planner-0.1.1.zip` from [Releases](https://github.com/Phelms215/DirtTown-Planner/releases). Put the zip in the game's `mods` folder as it is, or unpack it there.
3. Start the game and open a map. Press **F6**.

For single player: multiplayer has not been tried.

Made for Dirt Town 0.2.0 (`8bc760ee0dcf`). On another version Planner stays off and says so in `mods/modloader.log`, until it is updated.

## Using it
Pick something on the left, then click on the map.

| | |
|---|---|
| Something that stands | Click for one. Drag for a row. `R` turns it |
| A pad or gravel | Drag for a bigger one. It is level, and the list says how much to dig and fill |
| A road | Click along its way, right click to finish. It keeps to a grade a truck can climb. Set its width before you draw it, or select it and set it later |
| A line from another mod | Click along its way, or from one thing to the next, whichever its mod asks for |

**Change it.** Click a piece to select it, drag to move it, `R` to turn it, `Delete` to take it away. Shift adds to what is selected, a drag
over the map selects all in it, and a double click takes a whole road or line. Ctrl + wheel raises or lowers it. `Ctrl + Z` takes back
anything. A road that is moved, or comes out of a blueprint, is laid again to fit the ground there. 

**Controls.** F1 shows or hides the list of controls: all of them beside the board, and a small card with the main keys out in the world. Each stays
the way you leave it.

**Holograms.** What is planned stands in the world in its colour and at its full size, solid and see-through or as a wire cage: the button over
the map switches. Roads have stakes along both edges as high as the fill, and lines run where their mod says. Shift + F6 switches them on or off.

**Drawings.** A plan can have several, such as "West yard" and "Water". Each can be hidden on its own, and so can each sort of thing on the left.

**Materials.** What the plan still takes, with dirt to dig and fill, and about what it costs. What is built drops out of it.

**Look out for.** A road that is too steep or crosses another, two things in one spot, and whatever other mods find wrong. A click on one
shows where it is.

**Blueprints.** Select some pieces and save them under a name, to put them down again on any map. One comes with Planner: a street with four houses.

Another mod can tell Planner that you built something. Without one, select it and press "It is built".

## Your files
Everything is in the `planner` folder of your Dirt Town profile (`%APPDATA%\Dirt Town\<number>\planner`): `plans`, one for each save, and `blueprints`.
Planner never writes to your saves. Take the mod out and they load as before.

Keys: `mod_configs\planner.ini` in the game's folder. The game picks up a change within a second.

## For modders
A small text file adds things to plan, with no code. One C header does the rest: [docs/sdk.md](docs/sdk.md).

## Building
Windows with WSL, the Visual Studio 2022 Build Tools, Python 3 with numpy, and g++ for the tests.
```
test/run.sh                                  # tries all that does not need the game
./build.sh                                   # build/planner is the mod
DIRT_TOWN="/mnt/c/.../Dirt Town" ./build.sh install
```
`src/plan` knows nothing of the game and is what the tests try. `src/game` is the only part that does: all addresses are in `build.h`,
each with the bytes that must be there. If one does not match, Planner stays off.

## Licence
MIT, see [LICENSE](LICENSE). What it is built with: [THIRD_PARTY.md](THIRD_PARTY.md).
