# Factory roulette

A mod for Total Annihilation, played with [btm](https://github.com/ozgb/btm) 0.2.0 or later. Your factories no longer build a fixed list
of units: you roll for them.

- Each type of factory starts with its construction unit and one plain unit. All of your factories of that type share their slots.
- **+** buys the next slot and rolls a unit for it. **Roll**, with the dice, rolls another one. Place it in a slot or discard it: there is
  one roll at a time.
- Both cost metal and energy. If you have enough, you get the roll at once. If not, it joins the factory's queue and is nanolathed.
- A rolled unit is Scrap, Standard, Refined, Advanced, Prototype or Legendary. Its modifiers (damage, armour, fire rate, speed,
  self-repair, build speed) show in its name and on its model. Scrap is the weakest, but costs 70% less to build (it leaves no wreck). The better ones cost no more than usual. Level 2 aircraft never get a speed boost.
- One Roll in ten is a better construction unit.
- Since 0.12.0 units no longer earn ranks here: that is a mod of its own, [Veterans](https://github.com/HectorBailey/btm-veterans). Load it after this one
  to play with both. Don't use it with an older Factory roulette, which has ranks itself.
- Since 0.13.0 [Dastardly Dan](https://github.com/CubeB/btm-dastardly-dan), a computer player of another mod, makes **Dastardly** units when he
  plays with this one. See below. Without him in the match nothing changes.

It covers the Level 1 and Level 2 Kbot labs, vehicle plants, aircraft plants and shipyards of both sides: 124 units. Hovercraft, seaplanes and
the Krogoth Gantry are as in the normal game. Saved games are untested, and the game's own computer player doesn't roll.

You need your own copy of Total Annihilation, and everyone in a match needs the same version of the mod.

- With [btm-lobby](https://github.com/ozgb/btm-lobby): find "Factory roulette" under Mods and add it to the room.
- By hand: load the [`factory-roulette/`](factory-roulette) folder as btm's
  [user guide](https://github.com/ozgb/btm/blob/v0.2.0/USER_GUIDE.md#loading-a-mod) says, with `--mod-set`.

The game, and the models, scripts, pictures and sounds that the mod is made from: Total Annihilation, by Cavedog Entertainment.

The source is in this repo too: see [DEVELOPING.md](DEVELOPING.md).

## Dastardly units

Every unit that Dan builds in one of these factories is Dastardly, on top of its rarity and modifiers: it wears a crooked top hat and a curled moustache, and its hits
can **stun**, as an Arm Spider's do. A stunned unit stands still and doesn't shoot.

| | |
| --- | --- |
| Chance | 10% for a hit, and one chance a second at most for each of his units, so quick guns are no better at it than slow ones |
| How long | 5 seconds (a Spider's is 30) |
| Afterwards | nothing of his stuns the same unit again for about 5 seconds |
| Never stunned | aircraft, and what is still being built |

Nobody else gets them. A Dastardly unit that you capture keeps its hat, its moustache and its stun.
