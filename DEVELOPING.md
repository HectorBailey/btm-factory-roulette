# Working on Factory roulette

A mod for [btm](https://github.com/ozgb/btm): a factory's build squares are slots, and each slot will be filled by rolling for an
original unit with random modifiers that also change its model. Design: https://claude.ai/artifact/SiPe22iXt9yRzNaLzN4X2T

    ./play.sh --test --fullscreen    # Arm: a Kbot Lab, a vehicle plant and an aircraft plant, some targets, plenty to spend
    ./play.sh --core --fullscreen    # the same as Core
    ./play.sh --sea --fullscreen     # a shipyard of each side
    ./play.sh --arm2 --fullscreen    # Arm's Level 2: Kbot lab, vehicle plant and aircraft plant
    ./play.sh --core2 --fullscreen   # the same as Core
    ./play.sh --sea2 --fullscreen    # an advanced shipyard of each side
    ./play.sh --fullscreen           # the game's own menus, for a skirmish
    ./play.sh --vets --test --fullscreen    # any of these with Veterans too
    ./play.sh --xmas --test --fullscreen    # any of these with the Christmas mod too

**So far (0.13.0):** the Level 1 and Level 2 labs, plants and shipyards of both sides, 16 factories. Each type starts with its construction unit, one plain unit and four slots to buy.
All of a player's factories of a type share one set of slots, which outlives them: a lab built after the last one was lost has the same units.
Another unit in a slot changes the ones still queued from it, in every factory.
**Buy**, a cross and its price, is on every blank square, grey on all but the next one: it opens that slot and rolls. **Roll**, with the dice, only rolls, and has the row of Attack and D-Gun, which no factory can use.
Both are done at once when the player has the metal and energy. Otherwise they are a crate that the factory builds, queued, paid for as it is built and taken out as a unit is. There is one at a time for a factory type: the next waits until the last is placed or discarded. What was rolled shows in a window with the factory's slots, behind the game's own shutters:
click a slot to put it there, or discard it. One Roll in ten is a construction unit, always Refined or better, which takes the place of the factory's own. In a slot, left
click builds one, Shift five, right click takes one out. Hovercraft, seaplanes and the Krogoth Gantry are as in the normal game. Everyone in a
match needs the mod, built from the same game files: the digest that `build.sh` prints has to match.

| | Chance | Modifiers |
| --- | --- | --- |
| Scrap | 22% | two faults of 20 to 40% |
| Standard | 34% | none |
| Refined | 24% | one of 8 to 20% |
| Advanced | 13% | two of 15 to 32% |
| Prototype | 6% | three of 28 to 50% |
| Legendary | 1% | three of 45 to 80% |

They are damage, armour, fire rate, speed and self-repair (never on Scrap). A unit with no weapon has no damage or fire rate, and one that builds has
build speed. Nothing from a Level 2 aircraft plant is ever faster (`NO_BOOST` in `factories.py`, counted by `tests/air.sh`), as it would get past any
defence; its Scrap can still be slower. After four rolls with nothing Advanced or better, the next is one of
those; the game doesn't say so. At Level 1 a slot costs 150, 200, 275 then 350 metal and a roll 100; at
Level 2 a slot 300, 400, 550 then 700 and a roll 250. Each costs three times that in energy too.
A Scrap unit costs 70% less metal and energy to build, and leaves no wreck.

Ranks for kills are a mod of their own since 0.12.0, `../btm-veterans`. The two go together: load Veterans after this one.

## How it works

It uses btm's mod API only.

- **Which slot a unit is from:** a build order holds the unit type in 32 bits and btm uses the low 16, so `slots.c` puts the slot in the
  high 16. The client can only change a build count, so `mod/panel.lua` sends a count that is a message (`slot << 6 | n`), and
  `slots.c` swaps it for orders of its own. Until the factory starts an order its place is unused, and says the slot to the panel.
- **Messages:** a permanent Wait order stands behind the units to build, so a message that comes after it is read before the factory could
  start it. What a factory holds goes to the player the same way: Wait orders that stand for 12 ticks, with 32 bits in the place of each. A
  client sees only its own orders.
- **Shared slots:** the store has a `Set` for each player and factory type, with a version. Each factory says it again when the version is not the one it
  said last, and the panel leaves words with an older version.
- **With Christmas:** `christmas.sh` makes a copy of the Christmas mod (`../btm-xmas`, only read) to load after this one. Stacked as they are the two work,
  but both change the models of 18 construction units and decoys, and a player sees the later mod's: hats without the rolled parts. The copy has both.
- **Sounds:** a client script can't make one, so the match does: `roulette.tdf` has two weapons (233 and 234) that do nothing but sound, and
  `slots.c` spawns them at the factory.
- **The shutters** are `battlestart` of the battle room's screen, made taller by `make_files.py`.
- **Rolls** are the match's: the mod's own random stream. **Buy and Roll** are ten unit types with one model (`crate.py`), a type for each price. The engine builds and
  charges for them; when one is finished the match half removes it (kill type 9: no noise, no wreck) and deals what it held.
- **Scrap's discount** is given back as the unit is built, as a mod can't change a type's price for one unit. The engine pays a reclaimed or cancelled unit back in
  full, so the discount is taken back then. Most wrecks hold 80% of a unit's metal, more than Scrap costs, so a Scrap unit's `Killed` script leaves none
  (`script` in `make_files.py`; `tests/scrap.lua` with `tests/shared.txt` measures the price and the wrecks). It goes to the player's account: a unit's own is lost with it.
- **Dastardly:** the units of Dastardly Dan, a computer player of the mod btm-dastardly-dan. `slots.c` finds that mod by its name and reads in its store which
  players he plays (`DAN_AT`, there in `src/keep.rs`). His units have bit 31 of their variant set, which no modifier uses, and `on_hurt` (`UnitDamaged`) deals
  the stuns: a damage of the engine's paralysing kind. The engine's paralysis stops guns and orders, but a unit on its way goes on, a real Spider's victim
  too, so `held` puts one of ours back each tick. What it needs to know of a unit is a word of the store behind the rest (`STUN_AT`).
- **The hat and the moustache** are one piece, `ddan`, that `dastardly.py` adds to every built model, with a script `Dastardly` that shows it. It finds the
  place by itself; `PLACES` is for a unit where that isn't good enough. The piece is kept low in the model and lifted by the script, as the game takes how
  far a unit sees from the highest point of its model, hidden pieces too: a hat in its place would change that for everyone.
- **Computer players that roll** (AI Plus and Dan, `src/roulette.rs` there) know a version of this mod by the size of its store: tell them when it changes.
- **Parts:** `make_files.py` adds them to the unit's model as pieces of their own, with a band for each rarity's paint. The unit's script hides them
  all in `Create`, and `SetParts(bits, rarity)`, which `slots.c` starts when the factory begins the unit, shows the right ones.
- **Damage and armour** are the `DamageAmount` hook, **faster fire** the game's veteran reload (`VeterancyLevel`, in steps of 6%, added to the levels a unit has), **slower fire** a pace
  kept by `WeaponFired` and `CanFire`, **speed** an extra step each tick (UNITS_MOVE), and **self-repair** a healing hit a second.
- **Build speed** is work added to, or taken from, what the builder is at every 15 ticks (UNITS_SET_BUILD_STATE), with its cost. It comes out a few
  percent under the number on the card, as the last stretch is the engine's.
- **A unit** is a file in `units/` (`units/README.md`), `factories.py` says which factory rolls it, and `check.py UNIT` draws and measures it.
- **Pictures** are the model in the stance of the original build picture, found by rendering the plain unit until the two matched.

## Tests

`tests/three_players.sh NAME MODS` plays three copies at the highest unit limit, 3200 a player, where unit numbers go past 6143.

`tests/run.sh NAME FRAMES SCRIPT` plays a script in a real match with no window (`DIRECTOR` picks the Lua player, `SCENARIO` the match), and
`tests/three_players.sh NAME MODS` plays three at the highest unit limit, and `tests/two_players.sh` plays two copies against each other. Run `./build.sh | tail -1 > work/digest` first.
`tour.lua` and `builders*.lua` also wait for a slow construction unit, which can't be rolled since 0.7.1: they never end by themselves.

`factory-roulette/` is the built mod, which players download from this repo. For a new version raise the version in `manifest.py`, build, replace
`factory-roulette/` with `dist/mod`, commit and push, and publish the new link in btm-lobby under the same mod id. Never rewrite the history, as
published links name its commits. Building needs `../btm` and `../btm-xmas` (its reader of the game's files) beside this folder.

`dist/` and `work/` hold modified game files too, and aren't for sharing. `art/` has the scripts of the mock-ups, and
`art/parts.py` the parts.

The factory isn't selected while its window is open: the pointer over the window would be the factory's order cursor.
`at_once.lua` (paid at once, queued when short, one at a time) goes with `tests/lab.txt` and `tests/poor.txt`, and `cancel.lua` (what a cancelled unit costs) with `tests/shared.txt`.
