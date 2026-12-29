# Hex War II

A turn-based regimental game on a five-mile hex map of Western Europe and North Africa. The macOS app, offline browser game and command-line simulator use the same C11 rules.

**[Watch 400 linked engagements](dist/HexWar-Battles.html)** · [Pick a battle from the AI results](dist/HexWar-Results.html) · [Campaign rules and playtest findings](BATTLES.md)

Choose **Watch battles** on Mac or **Watch 400 battles** in the browser. Each of 20 independent campaigns carries survivors, damage and experience across 20 engagements. Pause to give orders, step a side or replay the current battle. The linked series uses simulated missions around historical locations and is separate from the grand campaign.

## Start playing

* **Mac** — Open `dist/Hex War II.app` or unpack `dist/HexWar-macOS.zip`. The local build targets Apple silicon, macOS 14 or later and Metal. It is ad hoc signed and has no Apple notarization.
* **WebAssembly** — Open `dist/HexWar-Web.html` in a modern browser. It contains the map, compiled WebAssembly and controls in a single file. No web server or JPEG is needed. The [workspace game](index.html) also links to the print viewer and map download.
* **Print map** — The [full-size viewer](preview.html) draws the visible area of the [19,840 × 21,888 JPEG](Western-Europe-North-Africa-1939-5mi.jpg) at 100% in the WebAssembly client. Drag, scroll, search for a town or jump to a region. The printed key sits at bottom right.

Start with **Western Front** for the full campaign. Each command can be human or computer controlled. Choose Balanced AI for both sides and press Run AI to watch, or To 1945 for the final result. See the [campaign guide](WESTERN.md) for opening positions, sources, strategy and victory conditions.

Select a unit from the active side and hover over a numbered destination to preview the route. Roads give double movement. Gold markers cost ½ point per connected road step, blue markers with gold rims mix road and terrain, and white-rimmed markers are entirely off road. Each marker shows total cost. Click to move or choose an adjacent outlined target to attack. Violet markers include the **3 MP river delay** in their total. Pay it in addition to terrain when crossing without a bridge. Infantry takes two turns to cross into open ground and three to enter woods. The regiment stays on the near bank until payment is complete. The crossing continues automatically each friendly turn.

Select a ready unit at either end of a bridge. **Click the red scissors on the map to blow the bridge.** A red hex showing a broken span marks the crossing. Use a ready unit and the green plus beside that hex to repair it. A demolished bridge blocks movement and combat over that edge in both directions. Undo reverses orders until the turn ends. Drag to pan, pinch or scroll to zoom, and use the crosshair to return to the action. On Mac, two-finger scrolling pans and Command-scroll zooms.

The order of battle shows larger commands, formation badges and subordinate regiments. Focus on a formation to center it. **Auto-order formation** gives the selected friendly land group balanced orders, leaving other groups under manual control. It can be undone as a single action. Blue and red arrows show recent moves and attacks when you clear the selection. Dashed sea lanes show the remaining voyage.

In the shorter scenarios **End turn** commits your orders and runs the opposing side or moves convoys. **Step turn** first lets the chosen policy direct any remaining units. **Autoplay** repeats that step until paused or the scenario ends. Select a unit to resume manual play. The field manual explains costs and combat. Each app saves accepted orders locally by scenario, subject to browser storage availability. The two apps do not sync. Land scenarios use separate save slots for the new river rules. Older saves remain stored under the previous rules. The convoy slot is unchanged.

## Scenarios

All scenarios use the September 1939 map. Higher commands and selected regimental names draw on historical sources. The sector groupings, deployments, strengths and objectives are simplified for play. These scenarios do not reconstruct complete orders of battle.

* **Western Front** runs from 3 September 1939 to 8 May 1945 across 227 dates. The two sides alternate for 454 command turns. [Guide and opening roster](WESTERN.md).
* **Defense of the Saar** starts on 7 September 1939. Hold two of three objectives for six days. The fictional Saar regiments are grouped into three sectors under [Army Group C and First Army](https://www.lexikon-der-wehrmacht.de/Gliederungen/Armeen/1Armee-R.htm). The opposition represents the [French Second Army Group](https://atf40.fr/ATF40/divers/Genie1940.pdf#page=10). See the [map of the Saar offensive](https://atlasfrance.hypotheses.org/files/2023/05/carte_offensive_sarre.pdf).
* **Channel build-up** is a fictional logistics exercise starting on 10 November 1943. Send three regiments of the U.S. 9th Infantry Division from Oran, Algiers and Tunis to different British ports within ten days. One convoy can leave per day. The historical [9th Infantry Division voyage to Liverpool](https://achh.army.mil/history/book-wwii-huertgenforest-9thid-9thidsurg1944/) began in Sicily.
* **Hold Carentan** starts on 13 June 1944. Hold one objective for up to four turns as the U.S. 101st Airborne Division against German parachute and motorized infantry. PIR means Parachute Infantry Regiment and GIR means Glider Infantry Regiment. See the [U.S. Army University Press Carentan staff ride](https://www.armyupress.army.mil/Portals/7/educational-services/staff-rides/VSR/Normandy/Carentan/Carentan_Read_Ahead_and_Guidance.pdf#page=17) and [Utah Beach to Cherbourg](https://history.army.mil/portals/143/Images/Publications/catalog/100-12.pdf#page=107).

## Automated playtests

Run the local simulator from the project directory. The first argument selects a scenario, the second selects a policy, and the third is a repeat count from 1 to 10,000. Defaults run every combination once. Repeats test determinism. For a mix of different orders, run `make check`.

```sh
dist/hexsim all all 1 > dist/playtests.csv
dist/hexsim west all 1 all > dist/western-campaign.csv
dist/hexsim west roster > dist/starting-positions.csv
dist/hexsim saar balanced 10
dist/hexsim convoy hold 1
dist/hexsim carentan passive 1
```

Each CSV row records the scenario, policy, run, completed turn, objectives held or ports reached, total remaining strength on each side, outcome and state digest. The outcome is 1 for victory, 0 during play and −1 for defeat. The simulator exits with an error on invalid state, unfinished games or inconsistent final digests.

| Policy | Land orders | Convoys | Saar | Channel | Carentan |
| --- | --- | --- | --- | --- | --- |
| balanced | Attack weak targets and move toward open objectives | Longest first | Win, turn 6 | Win, turn 9 | Win, turn 2 |
| hold | Attack from current positions | Shortest first | Loss, turn 6 | Loss, turn 10 | Win, turn 2 |
| passive | No new orders | No departures | Loss, turn 4 | Loss, turn 10 | Loss, turn 1 |

These are regression results for the current scenarios. A deterministic win is not a measure of historical probability or game balance.

## Scale and historical scope

The base date is 1 September 1939. The 349 × 409 grid has 142,741 regular hexes measuring 5 statute miles between opposite vertices. Each radius is 2.5 miles, or 32 pixels in the JPEG. Adjacent centers are 2.5 × √3 miles apart, approximately 4.33 miles. These are projected distances. Lambert azimuthal equal-area centered at 43° N, 5.5° E preserves area, with small local variations in ground distance. Coordinates count from 001 at the top left, column then row. Even-numbered rows on the sheet shift half a column east.

The sheet covers Western Europe through Berlin and the western Mediterranean through Tripoli. The geometry, borders, roads, forest cover and selected cities are generalized for play. Gold lines connect adjacent road hexes. International borders and rivers follow edges. A bridge represents a road crossing a river edge. The 426 crossings are inferred from the game network. Their positions and the road alignments are approximate, and the sheet omits minor waterways.

Each counter represents one regiment or equivalent formation in the campaign. Each hex can hold one counter. Three bars group six strength points into battalion-sized steps. These track combat effectiveness. For a historical comparison, see [Columbia University's account of 1944 U.S. infantry organization](https://ccnmtl.columbia.edu/services/dropoff/schilling/mil_org/milorgan_99.html).

## Map data and credits

* Natural Earth [physical](https://www.naturalearthdata.com/downloads/10m-physical-vectors/) and [cultural](https://www.naturalearthdata.com/downloads/10m-cultural-vectors/) data supply modern base vectors. Period adjustments and small features are defined in `tools/period.inc`. Historical context includes the [USF 1939 maps](https://fcit.usf.edu/holocaust/MAPS/map005.htm) and [Bartholomew's 1938 automobile map](https://www.davidrumsey.com/luna/servlet/detail/RUMSEY~8~1~299488~90070576%3ABartholowmew-s-Automobile-Map-of-Eu).
* [NOAA ETOPO5](https://www.ngdc.noaa.gov/mgg/global/relief/ETOPO5/TOPO/ETOPO5/) provides relief and depth.
* Forest cover is a modern proxy. Stefan Kern (2021), [MODIS Collection 6 Global Yearly Forest and Vegetation Cover Fraction, version 2019_fv0.02](https://www.fdr.uni-hamburg.de/record/8561), Universität Hamburg, [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). The year 2000 grid was sampled, classified into terrain, and adjusted for selected wooded areas. Source data retain their own licenses.

## Build and verify

The [public C interface](Sources/HexCore/include/HexCore.h) covers map queries, formation and scenario metadata, legal orders, routes, undo and turn resolution. The [C core](Sources/HexCore/HexCore.c) owns all game state and pathfinding. Edit its deployment and scenario tables to add exercises. The SwiftUI client in [Sources/HexWar](Sources/HexWar) uses Metal for the hex grid, terrain, roads, borders and waterways. A SwiftUI Canvas overlays units, bridges, labels and orders. The web client uses Canvas and [a WebAssembly adapter](campaign.js). Native game instances own separate storage. Each WebAssembly instance hosts one game.

The generated map data are included. Normal builds need no geography downloads. Run these commands from the project directory.

| Command | Tools and output |
| --- | --- |
| `make mac` | Xcode with Swift 5.9 or later, the macOS SDK and Metal. Builds the app, ZIP and simulator in `dist/`. The Swift package can also be opened in Xcode. |
| `make sim` | Any C11 compiler. Builds `.build/hexsim` without Apple frameworks. |
| `make playtest` | Builds the C simulator and writes `dist/playtests.csv`. |
| `make battles` | Builds the offline viewer, runs all 400 engagements under three conditions and creates the results page, CSVs and portable ZIP. |
| `make history` | Runs both sides on Balanced and records turns, changes of control, pending river crossings and objective occupancy under `dist/history/`. |
| `make check` | Native C tests with address and undefined behavior sanitizers. Covers map topology, river delays, bridge orders, undo and 304 mixed games. |
| `make test` | Native checks plus Swift and Metal tests. The renderer test skips when Metal is unavailable. |
| `make web` | Clang targeting wasm32 and wasm-ld. Set `WASM_CC` and `WASM_LD` for custom paths. The C packaging tools build the offline HTML, module and browser map data. |
| `make check-web` | Node 18+ runs WebAssembly verification and compares the browser module against the C simulator on every turn. |
| `make browser` | Node, Chrome and the Playwright JS package. Tests both WebAssembly pages, bridge controls, phone layout, saving and offline play. Use `PLAYWRIGHT_MODULE` for a nonstandard package path. |
| `make print` | C11, pkg-config, Cairo and libjpeg. Generates `dist/Western-Front-print.jpg` in 512-row bands. Use `SCALE=32` for full resolution or `JPEG=path` to change the output. Font metrics and label placement can differ from the original JPEG. |

### Rebuilding the geographic data

The native game, simulator, campaign reports and JPEG export all build without Python, JavaScript or a browser. Only the WebAssembly client and its browser tests use JavaScript. The map preview loads the same compiled C geography as the game.

Run `make geography` to download and process the original sources using curl, unzip and the C map compiler. Use `make geography CACHE=/path/to/cache` to reuse a local cache. The importer targets the Natural Earth 10m shapefiles, ETOPO5.DOS and the 2000 MODIS fv0.02 netCDF layout on a little-endian host. The fixed 1939-seed forest variation samples are stored as little-endian floats in `tools/forest-noise.f32` to preserve the board exactly.

Edit `tools/places.txt`, `tools/labels.txt`, `tools/period.inc` or `tools/routes.txt` for changes to towns, regional captions, boundaries or routes. Run `make geography`, then rebuild the desired targets. `Sources/HexCore/map.inc` is the compact map. `tools/art.inc` adds road and river names, town offsets and regional labels for printing and the web client.
