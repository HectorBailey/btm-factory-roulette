// Factory roulette, the synced half: a btm handler module (btm's specs/hooks.md). It rolls, keeps what the
// slots of each player's factories hold, one set for all of a type, and gives the units their modifiers. A Buy or a Roll that the player can't pay for at once is a crate
// that the factory builds (crate.py), so it is queued and paid for as a unit is, and it is gone when it is done. Integers only, so every machine computes the same.
//
// From the player: a build order holds the unit type in 32 bits and btm uses the low 16, so the slot rides in the high 16. The
// client (mod/panel.lua) can only change a build count, so it sends a count that is a message: what << 6 | n.
// To the player: a client can't read the store, but it sees the places of its own units' orders. So what a factory holds is said in
// Wait orders that stand for a few ticks, a word in each.
typedef int i32;
typedef unsigned u32;
typedef short i16;
typedef unsigned short u16;
typedef unsigned char u8;
typedef struct __attribute__((packed)) { u32 v; } pu32;
typedef struct __attribute__((packed)) { u16 v; } pu16;

#include "work/factories.h"  // made from factories.py: FACS

#define EXPORT __attribute__((visibility("default")))
#define HOOK(n) __attribute__((import_module("hooks"), import_name(#n)))
EXPORT u32 g_game, g_simGlobals, g_extTdf, g_blockBase, g_modRegion;
HOOK(Send) i32 Send(const void *effect, i32 size);
HOOK(Self) i32 Self(void);
HOOK(Store) u32 Store(i32 mod);
HOOK(StoreWrite) i32 StoreWrite(i32 offset, const void *src, i32 size);
HOOK(Random) i32 Random(void);
HOOK(FindMod) i32 FindMod(const char *name);
HOOK(StoreSize) i32 StoreSize(i32 mod);

static u32 r32(u32 a) { return ((const pu32 *)a)->v; }
static i32 ri(u32 a) { return (i32)r32(a); }
static u32 r16(u32 a) { return ((const pu16 *)a)->v; }
static u32 r8(u32 a) { return *(const u8 *)a; }
static u32 ref(u32 offset) { return offset ? *(volatile u32 *)&g_blockBase + offset : 0; }
static float rf(u32 a) { union { u32 u; float f; } v = {r32(a)}; return v.f; }
void *memset(void *p, int c, unsigned long n) {
  for (volatile u8 *d = p; n--; d++) *d = (u8)c;
  return p;
}
void *memcpy(void *restrict to, const void *restrict from, unsigned long n) {
  volatile u8 *d = to;
  for (const u8 *s = from; n--;) *d++ = *s++;
  return to;
}

// Field offsets: btm's core/src/play/layout_gen.rs.
enum { G_PLAYERS = 7011, G_WEAPONS = 11507, G_POOL = 82769, G_UNITS = 82775, G_DEF_COUNT = 82831, G_DEFS = 82843, G_TICKS = 232007 };
enum { P_SIZE = 331, P_ENERGY = 140, P_METAL = 152, P_ALLIED = 264 };
enum { U_SIZE = 280, U_MOTION = 0, U_LIST = 92, U_CARRIER = 134, U_POS_X = 106, U_POS_Y = 110, U_POS_Z = 114, U_DEF = 146, U_TYPE = 166, U_PLAYER = 255, U_BUILD_LEFT = 260, U_HEALTH = 264, U_FLAGS = 272 };
enum { ALIVE = 1 << 28, DYING = 1 << 14 };
enum { D_SIZE = 585, D_UNITNAME = 32, D_ENERGY = 390, D_METAL = 394, D_BUILDTIME = 490, D_MAX_HEALTH = 506, D_BUILD_RATE = 510, D_FLAGS = 577, D_FLYING = 1 << 11, W_SIZE = 277, W_RELOAD = 228 };
enum { M_VELOCITY = 8, M_FLAGS = 46, MF_BLOCKED = 4, MF_MODE = 3, FLYING = 2 };
enum { O_KIND = 4, O_TARGET = 22, O_TICKS = 54, O_RADIUS = 58, O_NEXT = 74 };
enum { ECONOMY_REQUEST = 2, ECONOMY_INCOME = 4, WEAPONS_DAMAGE = 256, WEAPONS_SPAWN = 266, ORDERS_ADD = 288, ORDERS_QUEUE_BUILD = 289, ORDERS_COMMAND = 295, ORDERS_CANCEL = 296, UNITS_SET_BUILD_STATE = 364, UNITS_MOVE = 366, SCRIPTS_START = 416 };
enum { K_BUILDING_BUILD = 12, K_PARALYZE = 27, K_WAIT = 66, HIT = 1, RECLAIMED = 5, UNMAKE = 9, HEAL = 10, PARALYSE = 2 };

// ---- what the two halves share: mod/panel.lua has the same numbers

// a slot past the last is the construction unit's own square, and the two after it are the crates'
enum { SLOTS = 5, BUILDER_SLOT = 6, ROLL_SLOT = 7, BUY_SLOT = 8, TAKE = 32, MOST = 40 };
enum { SAY_KEEP = 9, SAY_DISCARD = 10, SAY_ASK = 11, SAY_DOORS = 12 };
enum { ROOM = 1 };  // so many rolls can wait behind the one to place. None does, as there is one Buy or Roll at a time, but none is lost if two come at once
enum { SCRAP_OFF = 70 };  // the percent that a Scrap unit costs less
enum { MARK_X = 64, MARK_Z = 31000 };  // a build order's place until the factory starts it: its slot, and that it is one of these
enum { WORDS = 1 + SLOTS + 2, WORD_MARK = 0x7000, SAY_TICKS = 12, LONG = 0x3fffffff };
static const char *const ROLL_CRATE[2] = {"RLROLL1", "RLROLL2"};  // by the factory's level; crate.py has what they cost
static const char *const BUY_CRATE[2][SLOTS] = {{0, "RLBUY12", "RLBUY13", "RLBUY14", "RLBUY15"}, {0, "RLBUY22", "RLBUY23", "RLBUY24", "RLBUY25"}};

// A rolled unit in 32 bits: which unit (4), its rarity (3), then up to three modifiers of a kind (3) and a strength (5) each.
enum { SCRAP, STANDARD, REFINED, ADVANCED, PROTOTYPE, LEGENDARY, TIERS };
enum { NO_MOD, DAMAGE, ARMOUR, RATE, SPEED, REPAIR, BUILDING, KINDS };
static const u8 CHANCE[TIERS] = {22, 34, 24, 13, 6, 1};
static const u8 HOW_MANY[TIERS] = {2, 0, 1, 2, 3, 3}, LOW[TIERS] = {20, 0, 8, 15, 28, 45}, HIGH[TIERS] = {40, 0, 20, 32, 50, 80};
enum { SURE_AFTER = 4 };  // so many rolls with nothing Advanced or better, and the next has only those
enum { BUILDER = 15, PLAIN = STANDARD << 4, PLAIN_BUILDER = PLAIN | BUILDER };  // the number a construction unit has in every factory's rolls
enum { BUILDER_CHANCE = 10 };  // one roll in so many is one; never the roll that comes with a slot, as it couldn't fill it

static u32 tier_of(u32 v) { return v >> 4 & 7; }
static u32 kind_of(u32 v) { return v & 15; }
// A crate has a number of its own, with a rarity there is none of: whose factory type's it is, and whether it was a Buy.
enum { CRATE = 7, CRATE_BUY = 1 << 7 };
// The percent of one of a rolled unit's modifiers, below 0 for Scrap, and 0 when it hasn't that one.
static i32 percent(u32 v, u32 kind) {
  u32 t = tier_of(v);
  if (!v || t >= TIERS) return 0;
  for (u32 m = v >> 7, i = 0; i < 3; i++, m >>= 8) {
    if ((m & 7) != kind) continue;
    i32 p = LOW[t] + (HIGH[t] - LOW[t]) * (i32)(m >> 3 & 31) / 31;
    return t == SCRAP ? -p : p;
  }
  return 0;
}

// ---- the store

// What a player's factories of one type hold between them. It outlives them: a new one has what the last one had.
typedef struct {
  u32 slot[SLOTS], rolled;  // what was rolled waits for the player to place it, 0 when nothing does
  u32 builder;  // what the construction unit's square holds, 0 for a plain one
  u16 type[SLOTS];  // the unit type each slot makes
  u16 version;  // counts its changes, so that every factory says each one, and the player's half can tell old words from new
  u8 bought, dry;  // `bought` is 0 until the first factory of the type is heard from
  u8 waits, taken;  // how many rolls wait behind `rolled`, and a count of those placed or discarded
  u32 wait[ROOM];
} Set;
typedef struct {
  i32 unit, player;
  i32 say;  // the ticks its words still stand, 0 when they are gone
  u32 turn;  // counts what it has said
  i32 shutter;  // the ticks until the doors over the rolled unit make their second sound, 0 for none
  u16 seen;  // the version of its set that it said last
  u8 factory, unused;  // `factory` is its place in FACS
  i32 spare[2];
} Lab;
// NUMBERS is every unit number there can be: 10 players of 3200 units, the most that btm lets a mod raise the unit limit to.
enum { LABS = 256, PLAYERS = 10, SETS_AT = LABS * sizeof(Lab), NUMBERS = 32064, VARIANT_AT = 28672, READY_AT = VARIANT_AT + 4 * NUMBERS, LEFT_AT = READY_AT + 3 * 4 * NUMBERS, STUN_AT = LEFT_AT + 4 * NUMBERS, STORE = STUN_AT + 4 * NUMBERS };
_Static_assert(sizeof(Lab) == 32 && sizeof(Set) == 48 && SETS_AT + PLAYERS * FAC_COUNT * sizeof(Set) <= VARIANT_AT, "the sets fit before the variants");
_Static_assert(STORE == 798208, "mod.json has the store's size");

static u32 word(i32 at, i32 unit) { return unit > 0 && unit < NUMBERS ? r32(Store(Self()) + (u32)at + 4 * (u32)unit) : 0; }
static void set_word(i32 at, i32 unit, u32 v) {
  if (unit > 0 && unit < NUMBERS) StoreWrite(at + 4 * unit, &v, 4);
}
static u32 variant(i32 unit) { return word(VARIANT_AT, unit); }

// ---- Dastardly: the units of Dastardly Dan, a computer player of another mod (github.com/CubeB/btm-dastardly-dan). When he is in the match
// every unit that his factories roll is one, beside whatever rarity and modifiers it has: it wears his hat and moustache (dastardly.py), and
// its hits can stun for a while, as an Arm Spider's do. Nobody else rolls one, but one that is captured stays what it is.

#define DASTARDLY (1u << 31)  // the bit of a unit's variant that no modifier uses
enum { DAN_AT = 184320 - 64 };  // in his mod's store, a bit for each player that he plays (`DAN_AT` in its src/keep.rs)
// A Spider's stun is 900 ticks. Every unit of an army has this one, so it is short, and a unit that had one is safe from the next for a while.
enum { STUN_CHANCE = 10, STUN_SECONDS = 5, SAFE_SECONDS = 5 };

static i32 is_dans(i32 player) {
  i32 dan = FindMod("Dastardly Dan");
  return dan >= 0 && StoreSize(dan) >= DAN_AT + 4 && r32(Store(dan) + DAN_AT) >> player & 1;
}

// ---- effects

static void set_name(i32 *at, const char *text) {
  volatile u8 *d = (volatile u8 *)at;
  for (i32 i = 0; i < 31 && text[i]; i++) d[i] = (u8)text[i];
}
static void add_order(i32 how, u32 factory, i32 kind, i32 x, i32 y, i32 z, i32 a, i32 b) {
  i32 e[11] = {how, (i32)factory, kind, 1, 0, 1, (i32)((u32)x << 16), (i32)((u32)y << 16), (i32)((u32)z << 16), a, b};
  Send(e, sizeof e);
}
// An order is taken out by its place, to 16 either way, so the four crates of a Buy, whose types follow each other, are 17 apart.
static void build_order(i32 how, u32 factory, u32 type, u32 slot) {
  add_order(how, factory, K_BUILDING_BUILD, (i32)(slot * MARK_X + (slot == BUY_SLOT ? (type & 3) * 17 : 0)), 0, MARK_Z, (i32)(type | slot << 16), 1);
}
static void cancel(u32 factory, i32 kind) {
  i32 e[3] = {ORDERS_CANCEL, (i32)factory, kind};
  Send(e, sizeof e);
}

// ---- the unit types, looked up by name

static i32 is_named(u32 def, const char *name) {
  for (u32 i = 0;; i++) {
    u32 c = r8(def + D_UNITNAME + i);
    if (c >= 'a' && c <= 'z') c -= 32;
    if (c != (u8)name[i]) return 0;
    if (!c) return 1;
  }
}
static u32 type_named(u32 game, const char *name) {
  u32 defs = ref(r32(game + G_DEFS));
  for (u32 t = 1, n = r32(game + G_DEF_COUNT); t < n; t++) {
    if (is_named(defs + D_SIZE * t, name)) return t;
  }
  return 0;
}

// ---- rolling

static u32 below(u32 n) { return (u32)Random() % n; }

static u32 roll(i32 sure, const Fac *f, i32 swap) {
  u32 kind = swap && !below(BUILDER_CHANCE) ? BUILDER : below(f->count), left[5], n = 0;
  // a construction unit is never Scrap or Standard, as the factory has a plain one already: the others keep their odds to each other
  u32 poor = kind == BUILDER ? CHANCE[SCRAP] + CHANCE[STANDARD] : 0, at = poor + below(100 - poor), t = 0;
  while (t < LEGENDARY && at >= CHANCE[t]) at -= CHANCE[t++];
  if (sure && t < ADVANCED) t = ADVANCED;
  u32 v = kind | t << 4;
  // what it can have: see factories.py's `pool`. REPAIR is last, as Scrap has none
  if (kind == BUILDER || f->builds >> kind & 1) left[n++] = BUILDING;
  else if (f->armed >> kind & 1) left[n++] = DAMAGE, left[n++] = RATE;
  left[n++] = ARMOUR;
  if (t == SCRAP || !f->no_boost) left[n++] = SPEED;
  if (t != SCRAP) left[n++] = REPAIR;
  for (u32 i = 0; i < HOW_MANY[t] && n; i++) {
    u32 k = below(n);
    v |= (left[k] | below(32) << 3) << (7 + 8 * i);
    left[k] = left[--n];
  }
  return v;
}

// A sound at a factory. Only the match can make one, and only as a weapon's: these are weapons that do nothing else and are gone in the
// same tick (weapons/roulette.tdf, whose numbers these are).
enum { LATCH = 233, SERVO = 234, SERVO_AFTER = 13 };
static void sound(u32 factory, i32 weapon) {
  u32 u = ref(factory);
  i32 e[10] = {WEAPONS_SPAWN, 0, weapon, ri(u + U_POS_X), ri(u + U_POS_Y), ri(u + U_POS_Z), 0, 0, 0, 0};
  Send(e, sizeof e);
}

static void deal(Set *set, const Fac *f, i32 swap) {
  u32 v = roll(set->dry >= SURE_AFTER, f, swap);
  set->dry = tier_of(v) >= ADVANCED ? 0 : set->dry + 1;
  if (!set->rolled) set->rolled = v;
  else if (set->waits < ROOM) set->wait[set->waits++] = v;
}

static void next_roll(Set *set) {
  set->rolled = set->waits ? set->wait[0] : 0;
  if (set->waits) {
    set->waits--;
    for (u32 i = 0; i < set->waits; i++) set->wait[i] = set->wait[i + 1];
  }
  set->taken++;
}

// Money to a player when it is above 0, and from them when it is below. It goes to the player's own account, as a unit's is lost with it.
static void money(i32 player, float energy, float metal) {
  i32 in = metal > 0;
  union { i32 i[6]; float f[6]; } e = {{in ? ECONOMY_INCOME : ECONOMY_REQUEST, player, 0, 3}};
  e.f[4] = in ? energy : -energy;
  e.f[5] = in ? metal : -metal;
  Send(&e, sizeof e);
}

// What the player's half asks for. Anything out of turn is left out, whoever sent it. A place or a discard says which roll it is for by
// the count of those before it, so that a second click can't place the next one unseen.
static void hear(Lab *lab, Set *set, u32 game, u32 factory, u32 what, u32 n) {
  u32 slot = (n & 7) - 1;
  i32 now = set->rolled && n >> 3 == (set->taken & 7);
  if (what == SAY_KEEP && now && slot < set->bought) {
    if (kind_of(set->rolled) == BUILDER) {
      set->builder = set->rolled;
    } else {
      set->slot[slot] = set->rolled;
      set->type[slot] = (u16)type_named(game, FACS[lab->factory].unit[kind_of(set->rolled)]);
    }
  } else if (what != SAY_DISCARD || !now) {
    if (what == SAY_ASK) lab->say = SAY_TICKS;
    if (what == SAY_DOORS) sound(factory, LATCH), lab->shutter = SERVO_AFTER;
    return;
  }
  next_roll(set);
  set->version++;
}

// ---- a factory

// A long Wait stands behind the units to build, so that a message, which comes after it, is never started before it is read. The
// words stand behind that. This is how many Waits there are, and whether they are in their place.
static i32 waits(u32 first, i32 *right) {
  i32 n = 0;
  *right = 1;
  for (u32 o = first; o; o = ref(r32(o + O_NEXT))) {
    if (r8(o + O_KIND) == K_WAIT) n++;
    else if (n && r8(o + O_KIND) == K_BUILDING_BUILD && (r32(o + O_TICKS) >> 16 || ri(o + O_RADIUS) < 64)) *right = 0;
  }
  if (!n) *right = 0;
  return n;
}

// Says what the factory's set holds: its slots, and what was rolled and waits for a place.
static void speak(Lab *lab, const Set *set, u32 factory) {
  u32 w[WORDS] = {set->bought | (u32)set->waits << 3 | (u32)set->taken << 7 | (u32)set->version << 16};
  for (i32 i = 0; i < SLOTS; i++) w[1 + i] = set->slot[i];
  w[1 + SLOTS] = set->rolled;
  w[2 + SLOTS] = set->builder;
  lab->turn++;
  for (u32 i = 0; i < WORDS; i++) add_order(ORDERS_ADD, factory, K_WAIT, (i32)(WORD_MARK | (lab->turn & 0xff) << 4 | i), (i32)(w[i] & 0xffff), (i32)(w[i] >> 16), SAY_TICKS * 4, 0);
}

static i32 has_message(u32 u) {
  for (u32 o = ref(r32(u + U_LIST)); o; o = ref(r32(o + O_NEXT))) {
    if (r8(o + O_KIND) == K_BUILDING_BUILD && !(r32(o + O_TICKS) >> 16) && ri(o + O_RADIUS) >= 64) return 1;
  }
  return 0;
}

// How many of a slot's orders a factory has, with the one being built.
static i32 orders_of(u32 first, u32 slot) {
  i32 n = 0;
  for (u32 o = first; o; o = ref(r32(o + O_NEXT))) n += r8(o + O_KIND) == K_BUILDING_BUILD && r32(o + O_TICKS) >> 16 == slot;
  return n;
}

// Takes the last `n` of a slot out of the queue. The one being built goes last: it is the first order, which is the one CANCEL finds.
static void take_out(u32 factory, u32 first, u32 slot, i32 n) {
  i32 stay = orders_of(first, slot) - n;
  for (u32 o = first; o; o = ref(r32(o + O_NEXT))) {
    if (r8(o + O_KIND) != K_BUILDING_BUILD || r32(o + O_TICKS) >> 16 != slot || stay-- > 0) continue;
    if (!r32(o + O_TARGET)) build_order(ORDERS_COMMAND, factory, r32(o + O_TICKS) & 0xffff, slot);
    else if (o == first) cancel(factory, K_BUILDING_BUILD);
  }
}

// Buys or rolls: at once when the player has all of its metal and energy, and otherwise as a crate in the queue, which is paid for while
// it is built. There is one at a time: no other until what came of the last is placed or discarded, in any of the player's factories of the
// type. `spent` is what the player has paid in this tick, which the accounts don't show yet.
static void add_crate(const Lab *lab, Set *set, u32 game, u32 factory, u32 first, u32 slot, float *spent) {
  i32 busy = orders_of(first, BUY_SLOT) + orders_of(first, ROLL_SLOT) + set->waits + (set->rolled != 0);
  const Lab *labs = (const Lab *)Store(Self());
  for (i32 i = 0; i < LABS; i++) {
    if (!labs[i].unit || labs[i].unit == lab->unit || labs[i].player != lab->player || labs[i].factory != lab->factory) continue;
    u32 other = ref(r32(ref(r32(game + G_UNITS) + U_SIZE * (u32)labs[i].unit) + U_LIST));
    busy += orders_of(other, BUY_SLOT) + orders_of(other, ROLL_SLOT);
  }
  if (busy || (slot == BUY_SLOT && set->bought >= SLOTS)) return;
  u32 level = FACS[lab->factory].level, account = game + G_PLAYERS + P_SIZE * (u32)lab->player;
  u32 type = type_named(game, slot == BUY_SLOT ? BUY_CRATE[level][set->bought] : ROLL_CRATE[level]);
  if (!type) return;
  u32 def = ref(r32(game + G_DEFS)) + D_SIZE * type;
  float energy = rf(def + D_ENERGY), metal = rf(def + D_METAL);
  if (rf(account + P_ENERGY) < spent[0] + energy || rf(account + P_METAL) < spent[1] + metal) {
    build_order(ORDERS_ADD, factory, type, slot);
    return;
  }
  spent[0] += energy;
  spent[1] += metal;
  union { i32 i[6]; float f[6]; } pay = {{ECONOMY_REQUEST, lab->player, (i32)factory, 3}};
  pay.f[4] = energy;
  pay.f[5] = metal;
  Send(&pay, sizeof pay);
  if (slot == BUY_SLOT) set->bought++;
  deal(set, &FACS[lab->factory], slot != BUY_SLOT);
  set->version++;
}

// Another unit in a slot, from whichever factory, is another in every queue: the ones not begun are all laid again, in their order.
// Says whether there was one to change.
static i32 swap_queued(const Set *set, u32 factory, u32 first) {
  i32 old = 0;
  for (i32 again = 0; again < 2; again++) {
    for (u32 o = first; o; o = ref(r32(o + O_NEXT))) {
      u32 ticks = r32(o + O_TICKS), slot = ticks >> 16, type = ticks & 0xffff;
      if (r8(o + O_KIND) != K_BUILDING_BUILD || !slot || slot > BUY_SLOT || r32(o + O_TARGET)) continue;
      u32 now = slot <= SLOTS ? set->type[slot - 1] : type;
      if (!again) {
        old |= now != type;
      } else {
        build_order(ORDERS_COMMAND, factory, type, slot);
        build_order(ORDERS_ADD, factory, now, slot);
      }
    }
    if (!old) return 0;
  }
  return 1;
}

static void start_unit(i32 unit, u32 off, u32 v) {
  static const union { float f; u32 u; } ALL = {1.0f};
  set_word(VARIANT_AT, unit, v);
  if (tier_of(v) == SCRAP) set_word(LEFT_AT, unit, ALL.u);
  if (v & DASTARDLY) {
    i32 hat[19] = {SCRIPTS_START, (i32)off, 1};
    set_name(hat + 4, "Dastardly");
    Send(hat, sizeof hat);
  }
  u32 parts = 0;
  for (u32 k = DAMAGE; k < KINDS; k++) {
    if (percent(v, k)) parts |= 1u << (k - 1);
  }
  if (!parts) return;
  i32 s[19] = {SCRIPTS_START, (i32)off, 1};
  set_name(s + 4, "SetParts");
  s[14] = 2;
  s[15] = (i32)parts;
  s[16] = (i32)tier_of(v);
  Send(s, sizeof s);
}

static void run_lab(Lab *lab, Set *set, u32 game, u32 units, u32 factory, u32 u, float *spent) {
  const Fac *f = &FACS[lab->factory];
  u32 first = ref(r32(u + U_LIST));
  i32 spoke = lab->say, built_more = 0, told = 0, right;
  for (u32 o = first; o; o = ref(r32(o + O_NEXT))) {
    if (r8(o + O_KIND) != K_BUILDING_BUILD) continue;
    u32 ticks = r32(o + O_TICKS), type = ticks & 0xffff, slot = ticks >> 16, target = r32(o + O_TARGET);
    i32 radius = ri(o + O_RADIUS), what = radius >> 6;
    if (slot) {
      i32 built = target ? (i32)((target - units) / U_SIZE) : 0;
      if (built && (slot == ROLL_SLOT || slot == BUY_SLOT) && !variant(built)) {
        set_word(VARIANT_AT, built, lab->factory | CRATE << 4 | (slot == BUY_SLOT ? CRATE_BUY : 0));
      } else if (built && slot <= BUILDER_SLOT && !variant(built)) {
        u32 v = slot == BUILDER_SLOT ? set->builder : set->slot[slot - 1];
        if (slot == BUILDER_SLOT) {
          v = v ? v : PLAIN_BUILDER;
        } else if (type != set->type[slot - 1]) {
          // begun in the tick its slot was given another unit: a plain one of its own kind
          for (v = 0; v < f->count && type != type_named(game, f->unit[v]);) v++;
          v |= PLAIN;
        }
        start_unit(built, target, is_dans(lab->player) ? v | DASTARDLY : v);
      }
      continue;
    }
    if (what < 1 || what > SAY_DOORS) continue;
    i32 back[11] = {ORDERS_QUEUE_BUILD, (i32)factory, -radius};
    set_name(back + 3, f->unit[0]);
    if (type != type_named(game, f->unit[0])) continue;
    Send(back, sizeof back);
    told = 1;
    i32 n = radius & 63;
    if (what > BUY_SLOT) {
      hear(lab, set, game, factory, (u32)what, (u32)n);
      continue;
    }
    if (n & TAKE) {
      take_out(factory, first, (u32)what, n & (TAKE - 1));
      continue;
    }
    if (what > BUILDER_SLOT) {
      add_crate(lab, set, game, factory, first, (u32)what, spent);
      built_more = 1;
      continue;
    }
    u32 v = what == BUILDER_SLOT ? PLAIN_BUILDER : set->slot[what - 1], made = !v ? 0 : type_named(game, kind_of(v) == BUILDER ? f->builder : f->unit[kind_of(v)]);
    if (!made) continue;
    for (n = n > MOST ? MOST : n; n > 0; n--) build_order(ORDERS_ADD, factory, made, (u32)what);
    built_more = 1;
  }
  if (!told && swap_queued(set, factory, first)) built_more = 1;
  if (lab->seen != set->version) lab->seen = set->version, lab->say = SAY_TICKS;
  i32 begin = lab->say == SAY_TICKS && spoke != SAY_TICKS, end = !begin && lab->say == 1, n = waits(first, &right);
  if (lab->say > 0) lab->say--;
  if (lab->shutter > 0 && !--lab->shutter) sound(factory, SERVO);
  if (begin || end || built_more || !right) {
    for (; n > 0; n--) cancel(factory, K_WAIT);
    add_order(ORDERS_ADD, factory, K_WAIT, 0, 0, 0, LONG, 0);
    if (lab->say) speak(lab, set, factory);
  }
}

static u32 unit_at(u32 game, i32 unit) { return unit > 0 && unit < (i32)r16(game + G_POOL) ? ref(r32(game + G_UNITS) + U_SIZE * (u32)unit) : 0; }

// ---- a unit's modifiers that work each tick

// A builder's work: the engine makes a step on what it builds each tick, and this adds to that, or takes some back, with what it costs.
// What is sent here takes the place of what the engine and any damage make of the unit in the same tick. So it is done once in
// WORK_TICKS, for the steps that were made since, and with this tick's own step reckoned in; and the end is left to the engine, which
// finishes a unit only in a step of its own.
enum { WORK_TICKS = 15 };
static void run_builder(i32 unit, u32 off, u32 u, i32 more) {
  u32 o = ref(r32(u + U_LIST)), target = o ? r32(o + O_TARGET) : 0, t = ref(target);
  union { u32 u; float f; } left = {t && r16(t + U_TYPE) ? r32(t + U_BUILD_LEFT) : 0}, before = {word(LEFT_AT, unit)};
  if (!(left.u << 1)) {
    if (before.u) set_word(LEFT_AT, unit, 0);
    return;
  }
  u32 def = ref(r32(t + U_DEF));
  i32 health = ri(def + D_MAX_HEALTH), time = ri(def + D_BUILDTIME);
  float now = left.f, dropped = before.f - now, a_tick = dropped / (float)(WORK_TICKS - 1);
  // others may be at the same unit: this one's steps are reckoned, and how many it made is seen from the drop
  float step = time > 0 ? (float)(r16(ref(r32(u + U_DEF)) + D_BUILD_RATE) / 30) / (float)time : 0;
  if (step > 0 && before.u && dropped >= step) {
    float worked = dropped < step * (float)WORK_TICKS ? dropped : step * (float)WORK_TICKS;
    float extra = worked * (float)more / 100.0f, end = a_tick * 3.0f + step, then = now - a_tick - extra;
    if (then < end) extra -= end - then, then = end;
    if (now - a_tick > end && (more < 0 || extra > 0) && then < 0.999f) {
      i32 hp = (i16)r16(t + U_HEALTH) + (i32)(now * (float)health) - (i32)(then * (float)health);
      left.f = then;
      i32 e[4] = {UNITS_SET_BUILD_STATE, (i32)target, (i32)left.u, hp < 1 ? 1 : hp > health ? health : hp};
      Send(e, sizeof e);
      union { i32 i[6]; float f[6]; } c = {{extra > 0 ? ECONOMY_REQUEST : ECONOMY_INCOME, (i32)r8(u + U_PLAYER), (i32)off, 3}};
      if (extra < 0) extra = -extra;
      c.f[4] = rf(def + D_ENERGY) * extra;
      c.f[5] = rf(def + D_METAL) * extra;
      Send(&c, sizeof c);
    }
  }
  set_word(LEFT_AT, unit, left.u);
}

// A Scrap unit is paid for in full as it is built, and the discount is given back for each part that is done. What it was given back for
// is kept where a builder keeps what it works on, as an unfinished unit builds nothing.
static void discount(i32 unit, u32 u) {
  union { u32 u; float f; } before = {word(LEFT_AT, unit)}, left = {r32(u + U_BUILD_LEFT)};
  if (!before.u || before.u == left.u) return;
  u32 def = ref(r32(u + U_DEF));
  float part = (before.f - left.f) * (float)SCRAP_OFF / 100.0f;
  money((i32)r8(u + U_PLAYER), rf(def + D_ENERGY) * part, rf(def + D_METAL) * part);
  set_word(LEFT_AT, unit, left.u << 1 ? left.u : 0);
}

// The engine gives all of a unit's metal for a reclaimed one, and to its owner for one that is taken out of the factory. The discount on it is
// taken back, or Scrap could be made into metal.
static void undo_discount(i32 unit, i32 attacker, i32 how) {
  u32 game = *(volatile u32 *)&g_game, u = unit_at(game, unit);
  if (!u || !variant(unit) || tier_of(variant(unit)) != SCRAP || (how != RECLAIMED && how != UNMAKE)) return;
  union { u32 u; float f; } left = {word(LEFT_AT, unit)};
  if (!left.u && r32(u + U_BUILD_LEFT) << 1) return;
  u32 by = how == RECLAIMED ? unit_at(game, attacker) : u;
  float metal = rf(ref(r32(u + U_DEF)) + D_METAL) * (1.0f - left.f) * (float)SCRAP_OFF / 100.0f;
  if (by && metal > 0) money((i32)r8(by + U_PLAYER), 0, -metal);
}

// The engine's paralysis stops a unit's guns and orders, but one that was on its way goes on. One that a Dastardly unit stunned is held: it is put
// back where it was, after the engine has made this tick's step. Its way is kept, so that it goes on from there afterwards.
static i32 held(i32 unit, u32 off, u32 u, i32 tick) {
  u32 first = ref(r32(u + U_LIST)), motion = ref(r32(u + U_MOTION));
  if (!first || r8(first + O_KIND) != K_PARALYZE || word(STUN_AT, unit) >> 16 <= (u32)tick / 30 + 1) return 0;
  if (motion && !r32(u + U_CARRIER) && (ri(motion + M_VELOCITY) || ri(motion + M_VELOCITY + 8))) {
    i32 m[5] = {UNITS_MOVE, (i32)off, ri(u + U_POS_X), ri(u + U_POS_Y), ri(u + U_POS_Z)};
    Send(m, sizeof m);
  }
  return 1;
}

static void run_unit(i32 unit, u32 off, u32 u, i32 tick) {
  u32 v = variant(unit), f = r32(u + U_FLAGS);
  if (v && tier_of(v) == SCRAP && f & ALIVE && !(f & DYING) && r32(u + U_BUILD_LEFT) << 1 && (tick + unit) % WORK_TICKS == 0) discount(unit, u);
  if (!(f & ALIVE) || (f & DYING) || r32(u + U_BUILD_LEFT) << 1) return;
  if (held(unit, off, u, tick) || !v) return;
  u32 motion = ref(r32(u + U_MOTION)), def = ref(r32(u + U_DEF));
  i32 speed = percent(v, SPEED), repair = percent(v, REPAIR), building = percent(v, BUILDING);
  if (speed && motion && !r32(u + U_CARRIER) && !(r8(motion + M_FLAGS) & MF_BLOCKED)) {
    i32 vx = ri(motion + M_VELOCITY), vy = 0, vz = ri(motion + M_VELOCITY + 8);
    if (r32(def + D_FLAGS) & D_FLYING) {
      if ((r8(motion + M_FLAGS) & MF_MODE) == FLYING) vy = ri(motion + M_VELOCITY + 4);
      else vx = vz = 0;
    }
    if (vx || vz) {
      // the place is set after the engine has made this tick's step, so it is that step and the extra
      i32 m[5] = {UNITS_MOVE, (i32)off, ri(u + U_POS_X) + vx + vx / 100 * speed, ri(u + U_POS_Y) + vy, ri(u + U_POS_Z) + vz + vz / 100 * speed};
      Send(m, sizeof m);
    }
  }
  if (repair > 0 && (tick + unit) % 30 == 0 && (i16)r16(u + U_HEALTH) < ri(def + D_MAX_HEALTH)) {
    i32 n = repair * ri(def + D_MAX_HEALTH) / 4500;
    i32 e[6] = {WEAPONS_DAMAGE, (i32)off, (i32)off, n > 0 ? n : 1, HEAL, 0};
    Send(e, sizeof e);
  }
  if (building && (tick + unit) % WORK_TICKS == 0) run_builder(unit, off, u, building);
}

// ---- a crate that is done: it goes, with no noise or wreck, and what it held is dealt

static void open_crate(i32 unit, u32 off, u32 u) {
  u32 v = variant(unit), f = r32(u + U_FLAGS), fac = kind_of(v), player = r8(u + U_PLAYER);
  if (!(f & ALIVE) || (f & DYING) || r32(u + U_BUILD_LEFT) << 1 || fac >= FAC_COUNT || player >= PLAYERS) return;
  i32 at = SETS_AT + (i32)(player * FAC_COUNT + fac) * (i32)sizeof(Set), buy = (v & CRATE_BUY) != 0;
  Set set = *(const Set *)(Store(Self()) + (u32)at);
  if (buy && set.bought < SLOTS) set.bought++;
  deal(&set, &FACS[fac], !buy);
  set.version++;
  StoreWrite(at, &set, sizeof set);
  set_word(VARIANT_AT, unit, 0);
  i32 e[6] = {WEAPONS_DAMAGE, (i32)off, (i32)off, 30000, UNMAKE, 0};
  Send(e, sizeof e);
}

// ---- the hooks

EXPORT i32 on_frame(i32 hook, const i32 *args, i32 count, const i32 *current, i32 *out) {
  (void)hook, (void)count, (void)current, (void)out;
  u32 game = *(volatile u32 *)&g_game, units = r32(game + G_UNITS), pool = r16(game + G_POOL);
  u32 lab_type[FAC_COUNT];
  for (u32 i = 0; i < FAC_COUNT; i++) lab_type[i] = type_named(game, FACS[i].name);
  const Lab *labs = (const Lab *)Store(Self());
  float spent[PLAYERS][2];
  memset(spent, 0, sizeof spent);
  for (u32 k = 1; k < pool; k++) {
    u32 off = units + U_SIZE * k, u = ref(off), type = r16(u + U_TYPE);
    if (!type) continue;
    u32 fac = 0;
    while (fac < FAC_COUNT && type != lab_type[fac]) fac++;
    if (fac == FAC_COUNT) {
      if (tier_of(variant((i32)k)) == CRATE) open_crate((i32)k, off, u);
      else run_unit((i32)k, off, u, args[0]);
      continue;
    }
    if (r32(u + U_BUILD_LEFT) << 1) continue;
    i32 at = -1, player = (i32)r8(u + U_PLAYER);
    for (i32 i = LABS - 1; i >= 0; i--) {
      if (labs[i].unit == (i32)k) { at = i; break; }
      if (!labs[i].unit) at = i;
    }
    if (at < 0) continue;
    Lab lab = labs[at];
    if (lab.unit != (i32)k || lab.player != player || lab.factory != fac) {
      // a computer player's factory never sends a message, and is left alone
      if (!has_message(u)) continue;
      memset(&lab, 0, sizeof lab);
      lab.unit = (i32)k;
      lab.player = player;
      lab.factory = (u8)fac;
    }
    if (player >= PLAYERS) continue;
    i32 set_at = SETS_AT + (player * FAC_COUNT + (i32)fac) * (i32)sizeof(Set);
    Set set = *(const Set *)(Store(Self()) + (u32)set_at);
    if (!set.bought) {
      set.slot[0] = PLAIN;
      set.type[0] = (u16)type_named(game, FACS[fac].unit[0]);
      set.bought = 1;
      set.version = 1;
    }
    run_lab(&lab, &set, game, units, off, u, spent[player]);
    StoreWrite(at * (i32)sizeof lab, &lab, sizeof lab);
    StoreWrite(set_at, &set, sizeof set);
  }
  return 0;
}

// A unit number is used again, so a new unit starts with nothing, and a dead factory's place is free.
EXPORT i32 on_created(i32 hook, const i32 *args, i32 count, const i32 *current, i32 *out) {
  (void)hook, (void)count, (void)current, (void)out;
  if (variant(args[0])) set_word(VARIANT_AT, args[0], 0);
  static const i32 WORDS_OF[] = {READY_AT, READY_AT + 4 * NUMBERS, READY_AT + 8 * NUMBERS, LEFT_AT, STUN_AT};
  for (i32 i = 0; i < 5; i++) {
    if (word(WORDS_OF[i], args[0])) set_word(WORDS_OF[i], args[0], 0);
  }
  const Lab *labs = (const Lab *)Store(Self());
  i32 none = 0;
  for (i32 i = 0; i < LABS; i++) {
    if (labs[i].unit == args[0]) StoreWrite(i * (i32)sizeof(Lab), &none, 4);
  }
  return 0;
}

EXPORT i32 on_destroyed(i32 hook, const i32 *args, i32 count, const i32 *current, i32 *out) {
  undo_discount(args[0], args[3], args[4]);
  return on_created(hook, args, count, current, out);
}

// The last of a Scrap unit's discount is given here.
EXPORT i32 on_finished(i32 hook, const i32 *args, i32 count, const i32 *current, i32 *out) {
  (void)hook, (void)count, (void)current, (void)out;
  u32 v = variant(args[0]), game = *(volatile u32 *)&g_game;
  if (tier_of(v) == CRATE) return 0;
  if (v && tier_of(v) == SCRAP) discount(args[0], unit_at(game, args[0]));
  return 0;
}

enum { DEATH = 30000 };  // a damage of this or more is a death that the engine orders

EXPORT i32 on_damage(i32 hook, const i32 *args, i32 count, const i32 *current, i32 *out) {
  (void)hook, (void)count;
  if (args[3] == PARALYSE || args[3] == HEAL || args[3] == UNMAKE || current[0] >= DEATH || current[0] <= 0) return 0;
  i32 more = 100 + percent(variant(args[2]), DAMAGE);
  i32 armour = 100 + percent(variant(args[0]), ARMOUR);
  if (more == 100 && armour == 100) return 0;
  i32 d = (current[0] * more + 50) / 100;
  d = (d * 100 + armour / 2) / armour;
  out[0] = d >= DEATH ? DEATH - 1 : d;
  return 0;
}

// A Dastardly unit's hit can stun what it hits. Quick guns and slow ones are to be alike, so a unit has one chance a second at most. A unit's
// word at STUN_AT has the second it last had a chance in, as one that shoots, and above it the second until which nothing stuns it, as one
// that is shot at.
EXPORT i32 on_hurt(i32 hook, const i32 *args, i32 count, const i32 *current, i32 *out) {
  (void)hook, (void)count, (void)current, (void)out;
  i32 unit = args[0], by = args[3];
  if (args[4] != HIT || args[2] <= 0 || !(variant(by) & DASTARDLY)) return 0;
  u32 game = *(volatile u32 *)&g_game, u = unit_at(game, unit), from = unit_at(game, by);
  if (!u || !from || args[2] >= (i16)r16(u + U_HEALTH) || r32(u + U_BUILD_LEFT) << 1 || r32(ref(r32(u + U_DEF)) + D_FLAGS) & D_FLYING) return 0;
  u32 owner = r8(u + U_PLAYER), mine = r8(from + U_PLAYER);
  if (owner == mine || owner >= PLAYERS || mine >= PLAYERS || r8(game + G_PLAYERS + P_SIZE * mine + P_ALLIED + owner)) return 0;
  u32 now = r32(game + G_TICKS) / 30 + 1, shot = word(STUN_AT, by), hurt = word(STUN_AT, unit), first = ref(r32(u + U_LIST));
  if ((shot & 0xffff) == (now & 0xffff) || hurt >> 16 > now || (first && r8(first + O_KIND) == K_PARALYZE)) return 0;
  set_word(STUN_AT, by, (shot & 0xffff0000) | (now & 0xffff));
  if (below(100) >= STUN_CHANCE) return 0;
  set_word(STUN_AT, unit, (now + STUN_SECONDS + SAFE_SECONDS) << 16 | (hurt & 0xffff));
  u32 units = r32(game + G_UNITS);
  i32 e[6] = {WEAPONS_DAMAGE, (i32)(units + U_SIZE * (u32)unit), (i32)(units + U_SIZE * (u32)by), STUN_SECONDS * 30, PARALYSE, 0};
  Send(e, sizeof e);
  return 0;
}

// A faster weapon uses the levels of the game's own veterans, each of which takes 6% off the reload. They are added to what is there: the
// game's own for the unit's kills, or another mod's, as Veterans has.
EXPORT i32 on_level(i32 hook, const i32 *args, i32 count, const i32 *current, i32 *out) {
  (void)hook, (void)count;
  i32 p = percent(variant(args[0]), RATE);
  if (args[1] != 2 || p <= 0) return 0;
  i32 level = current[0] + ((100 - 10000 / (100 + p)) + 3) / 6;
  out[0] = level > 16 ? 16 : level;
  return 0;
}

// A slower one: each shot has a time it is due, and is held until then. After a hold the weapon takes a moment to line up again, so
// the next is due from the time this one was, not from when it came: the pace comes out right. Each of a unit's three weapons has a time of its own.
EXPORT i32 on_fired(i32 hook, const i32 *args, i32 count, const i32 *current, i32 *out) {
  (void)hook, (void)count, (void)current, (void)out;
  i32 p = 100 + percent(variant(args[0]), RATE);
  if (p >= 100) return 0;
  u32 game = *(volatile u32 *)&g_game, tick = r32(game + G_TICKS), due = word(READY_AT + 4 * NUMBERS * args[1], args[0]);
  u32 pace = r16(game + G_WEAPONS + W_SIZE * (u32)args[2] + W_RELOAD) * 100 / (u32)p;
  set_word(READY_AT + 4 * NUMBERS * args[1], args[0], (due && tick < due + pace ? due : tick) + pace);
  return 0;
}
EXPORT i32 on_may_fire(i32 hook, const i32 *args, i32 count, const i32 *current, i32 *out) {
  (void)hook, (void)count, (void)current;
  u32 until = word(READY_AT + 4 * NUMBERS * args[1], args[0]);
  if (until && r32(*(volatile u32 *)&g_game + G_TICKS) < until) out[0] = 2;
  return 0;
}
