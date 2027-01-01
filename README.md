# Planner for Dirt Town

Plan a job before you dig it. Draw it on a map of the site, see it standing in the world as holograms, and get the list of what it
takes to build. Or fly over the site and design a building in 3D, wall by wall. Planner brings roads, buildings and site things. Other mods add their own sections to the list, and do their own
calculating while you plan: see [the SDK](docs/sdk.md).

![The drawing board](docs/board.jpg)

![The same plan out on the site](docs/world.jpg)

## Install
1. Install the Dirt Town Mod Loader 4.0 or newer, by veilednet.
2. Download `Planner-0.5.0.zip` from [Releases](https://github.com/Phelms215/DirtTown-Planner/releases). Put the zip in the game's `mods` folder as it is, or unpack it there.
3. Start the game and open a map. Press **F6**.

For single player: multiplayer has not been tried.

Made for Dirt Town 0.2.0 (`8bc760ee0dcf`) and its staging5 version (`d92831bb5c11`). On another version Planner stays off and says so in `mods/modloader.log`, until it is updated.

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

## Building in 3D
**Ctrl + F6**, or "Build in 3D" over the map. You leave your body where it stands and fly over the site. The game's own belt and meters are out of the way, with a menu in their place.

| | |
|---|---|
| Fly | `W A S D`, `Space` up, `Shift` down, `Ctrl` faster, the mouse to look |
| Menu | Two rows of tabs: `Q` for the upper one, `Tab` for the lower one, `Shift` goes back. `1` to `9` or the wheel takes a piece in hand |
| Mouse | It is free when you start, to pick a piece from the menu. Hold the right button to look around. Once you have picked, the crosshair shows where the piece goes. `E` switches between the two. A right click on a picture puts that piece in your favorites |
| Foundation | Drag from corner to corner. It is level, a bit above the highest ground under it |
| Walls | Click from corner to corner, right click to stop. They snap to the edge of the foundation, to each other and to straight lines. Hold `Alt` to go freely |
| Rectangle, circle, arc | `G`. For walls, roads, curbs and lines: four walls with two clicks, a roundabout with a click in the middle and one for its size |
| Doors, windows | Point at a wall. The wall gets a hole of that size |
| Facades, finishes | Point at a side of a wall. Brick, siding, stone or tile covers that side and leaves the doors and windows free. Set where it starts and ends to have two on one wall |
| Stairs, ramps | Click where they start. The menu says how high and deep each step is, and the list of warnings when they are too steep. Below an upper floor they reach its top by themselves, and the floor gets an opening where they come up. `Ctrl` + wheel sets another height, and that stays |
| Floors, roofs | Point at a wall: one click covers the whole building. Or drag a part of it. `R` turns the ridge |
| Sizes | `Ctrl` + wheel changes what is in brackets over the menu, such as the height. `T` goes to the next one. With an empty hand it changes what you look at |
| Empty hand | `0`. Click something to move it, `X` removes it. A middle click takes the same thing in hand |
| Layers | `L` shows and hides each tab's pieces, and the drawings |
| Move things | `F`. For what really stands on the map, not the plan: a grid supply, a pallet, a machine. Point at it and click, point at where it goes and click again. `R` or the wheel turns it, a right click leaves it where it was, `Ctrl + Z` puts it back. No crane needed. Loose pieces such as single boards and bags are carried by hand |
| Undo, redo | `Ctrl + Z`, `Ctrl + Y`, or the strip at the top |
| Stories | `Page Down` takes off the roof, then the floor above, to work inside |
| Trees | `V` hides them, and shows them again |
| Materials | `M` |

A building is part of the plan like all else: it is on the board too, and can be moved with its foundation, copied and saved as a blueprint.
The materials are those of plain wood framing, with a tenth more for what is cut off. The holograms are a plan: nothing is built yet.

**Sites.** Press "New site" on the right of the board, drag a rectangle on the map and type a name. "Open in 3D" puts you over it with an orange
border around it. You can only build and change things inside the border. When you stop, you are back on the board. A site can be renamed, drawn again and
deleted, and `Ctrl + Z` takes that back too. What is planned on it stays when you delete it.

**Trees in the way.** "Hide trees" over the map, or `V` in 3D. Trees, stumps and logs are only out of sight: they still stand there, and you see them
again as soon as you close Planner.

**Controls.** F1 shows or hides the list of controls: all of them beside the board and while building in 3D, and a small card with the main keys out in the world. Each stays
the way you leave it.

**Holograms.** What is planned stands in the world in its color and at its full size, solid and see-through or as a wire cage: the button over
the map switches. Roads have stakes along both edges as high as the fill, and lines run where their mod says. Shift + F6 switches them on or off.

**What the customer wants.** When you sign a job of Scenarios, the customer's drawing shows up by itself, in blue: on the board, on the ground and in 3D. What you have to stay
off is red. You cannot change it. Hide it on the right side of the board, draw your own beside it, or press **Copy to** and change the copy. It goes when the job is done.

**Set the stakes.** Select a road and press **Set the stakes**: the game's own grade sticks go in along its middle, at the height of the finished road, close together in
curves and where the slope changes, and up to 25 m apart where it is straight. Then drive up in your dozer or grader and turn on Hold grade. Select one stretch and the
whole road gets them, straight on through a crossing. A side road is staked on its own.
- The sticks hold no width. Hold grade keeps the blade level to both sides as far as you drive, and the lines the game draws beside them do not follow the road's width. The button says how wide your road is.
- **Marks** chooses what they show: the top of the finished road, or the ground under its stone and asphalt, which you grade first.
- A pipe or another line that goes in a trench gets them along the bottom of that trench.
- A foundation, a parking lot or a pad gets them 1 m outside its edge, at the height of the ground it stands on.
- The game has eight colors of sticks. Planner only uses colors that are empty, mostly one, and two or more for a long or winding road and for a roundabout. When none is empty it says so.
- Press it again after you changed the plan, and Planner's own sticks are replaced. **Pull the stakes** takes them out. Sticks you set, moved or raised yourself are never touched.
- They are normal sticks, saved with your map. Stakes of a road you deleted from the plan are under **Other stakes** on the right.

**Drawings.** A plan can have several, such as "West yard" and "Water". Each can be hidden on its own, and so can each sort of thing on the left.

**Materials.** What the plan still takes, with dirt to dig and fill, and about what it costs. What is built drops out of it.

**Look out for.** A road that is too steep or crosses another, two things in one spot, and whatever other mods find wrong. A click on one
shows where it is.

**Blueprints.** Select some pieces and save them under a name, to put them down again on any map. One comes with Planner: a street with four houses.

Another mod can tell Planner that you built something. Without one, select it and press "It is built".

## Your files
Everything is in the `planner` folder of your Dirt Town profile (`%APPDATA%\Dirt Town\<number>\planner`): `plans`, one for each save, and `blueprints`.
Your plan is kept beside your saves, not in them. Two things change a map: **Move things** and **Set the stakes**. What you moved stands there when you save, and so do the sticks. Take the mod out and your saves load as before.

Go back to an older save and the plan is as it was then: the plans of your last ten saves, and of one a day for a month, are in `kept` in that folder, 200 MB at most.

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

## License
MIT, see [LICENSE](LICENSE). What it is built with: [THIRD_PARTY.md](THIRD_PARTY.md).
