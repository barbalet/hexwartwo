# Hex War II · Linked battles

Open **HexWar-Battles.html** to watch both computers. Open **HexWar-Results.html** to pick a battle by campaign and inspect the three test runs. Extract the full ZIP first so all links work offline. On Mac, **Watch battles** in the header opens the same linked mode using the C engine and Metal map.

## Playback and commands

- **Watch** plays the current battle, holds the result on screen, then advances. The speed control goes from half speed to 10×. The last battle stops automatically.
- **Pause** lets you command the active side with normal orders. Select a counter to inspect its orders. **End side** hands over after your orders. **Step side** delegates remaining orders to the computer for one side.
- **Next battle** finishes outstanding turns with balanced AI before transferring survivors. **Replay** restores the current opening positions, including the strength and records earned in earlier battles.
- The two selectors jump to a campaign or engagement. Jumping rebuilds prior results for that campaign with balanced AI, replacing your current series progress. Use the numbered links on the results page for a separate preview that leaves your browser save intact. The browser and Mac app save independently.
- Arrows show recent orders. The web viewer animates the paths and shows losses in red. Open the regiment records to inspect prior survivals, current strength and combat losses. Stars mark veteran units.

## What is simulated

The new series contains 20 independent campaigns of 20 engagements. Five sector visits per campaign cover 90 distinct towns, with some sectors revisited. Each visit has four simulated actions. The September 1939 map, underlying road and river network, unit roles and movement rules are shared with the main game. The grand campaign, original Defense of the Saar, Hold Carentan and Channel build-up remain separately playable.

Each sector has an attack bearing and a map anchor. The engine selects connected land hexes, preferring roads near the intended positions. Each side fields five regimental or equivalent counters drawn from two formation pools. The operation names and periods provide context. These are game-designed actions with representative rosters, including hypothetical counterattacks. They do not claim to reconstruct 400 separately documented battles or exact historical orders of battle.

| Mission | Attacker's objective | Round limit |
|---|---|---:|
| Vanguard | Take the forward post | 5 |
| Broad front | Control at least two of three objectives | 7 |
| Counterattack | Reverse the main offensive and retake the town | 6 |
| Breakthrough | Control both the town and the exit | 8 |

The attacker moves first. One round gives each side one turn. Objective control persists when a unit leaves. At the deadline the defender wins if the attacker has failed the objective. Wiping out a force ends the engagement immediately. Starting after round three, the weaker side withdraws at the end of a round if it has at most 11 combined strength and is losing on objectives. Each battle earns the winning side one campaign point. Equal scores draw.

## Unit continuity

Within a campaign, a survivor keeps its identity, role, formation and remaining strength, then recovers up to two points before the next engagement. Two prior survivals raise its strength limit from six to seven. Four raise it to eight. These bonuses represent effectiveness and cohesion. A destroyed regiment retires permanently for that campaign. Fresh formations fill its place, drawing first on unused named units, then on numbered reserve formations.

Each new engagement redeploys the survivors. Locations, bridge states, crossing orders and objective control reset. The campaign path is fixed. A defeat changes the force available later but does not skip a sector. A new campaign resets the roster and score.

## Computer playtest

Each condition ran all 400 battles. Results count deterministic games and should be interpreted as behavior under the specified policies.

| Setup | Allied wins | Axis wins | Attacker wins | Review flags |
|---|---:|---:|---:|---:|
| Linked, both balanced | 198 | 202 | 196 | 0 |
| Fresh forces, both balanced | 165 | 235 | 181 | 2 |
| Fresh forces, defender holds | 205 | 195 | 351 | 104 |

The linked run took 3,471 side turns and produced 5,076 attacks. Both sides attacked in every engagement. The Allies won eight campaigns, the Axis won seven and five were drawn. The winning side changed in 147 engagements when carryover was removed. Fresh starts change unit composition, damage and experience together. This comparison cannot isolate the effect of experience alone.

The screen flags no attacks, only one side firing, at least four final side turns without a move or attack order, or a wipeout with the winner retaining at least 80% of its starting strength. The fresh balanced test flagged quiet finishes at Barfleur (152) and Le Havre (268). Static defenders can fire but cannot reposition. Their 104 quiet finishes and 49 wins make static defense the clearest weakness. The linked results show activity and completion. Human difficulty and historical accuracy still need independent evaluation.

## Reproduction

Run these from the repository root. Rebuild after changing the rules or catalog.

    make battles
    .build/hexsim battles linked
    .build/hexsim battles fresh
    .build/hexsim battles hold
    .build/hexsim battles report
    make check
    make check-web
    make browser
    swift test --scratch-path .build/swift

The simulator writes one row per battle to standard output and summaries to standard error. The report command outputs HTML. The C catalog is in Sources/HexCore/Operations.inc and the rules in Sources/HexCore/Battles.inc. The browser uses the same C functions through WebAssembly. Saved orders replay from the start of the current operation or the selected entry point.

## Historical background

For campaign context, see the [RAF chronology for France and the Low Countries](https://www.raf.mod.uk/what-we-do/our-history/air-historical-branch/second-world-war-campaign-narratives/campaign-in-france-and-the-low-countries-sep-1939-jun-1940/), the [U.S. Army campaign histories](https://history.army.mil/Publications/Publications-Catalog/Campaigns-of-World-War-II-A-World-War-II-Commemorative-Series/), and Canada's accounts of [Market Garden](https://www.canada.ca/en/department-national-defence/maple-leaf/rcaf/2019/08/the-rcaf-and-a-bridge-too-far.html) and [the Scheldt](https://www.canada.ca/en/news/archive/2014/10/minister-fantino-marks-70-sup-th-anniversary-battle-scheldt.html). The main game guide WESTERN.md gives the background to the sampled roster.
