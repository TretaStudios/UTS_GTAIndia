# Handover: ammo drops from raid cops (2026-12-03)

**Status:** the code is written but **not compiled yet**. Ankush builds it.

## What it does
- During the gang war (Mission 2 raid, L_Basti), a dead raid cop *may* drop an ammo box beside his body.
- The player walks over the box to pick it up (auto-pickup). It gives rounds for one gun the player owns, and a HUD toast shows "+8 Pistol".
- Allies, Bhai and cops walk through boxes.

**How a drop is decided** (`DA_AmmoDrops`):
1. No owned gun in `Rules`, or every one is full → no drop. This doesn't count as a miss.
2. Chance = `DropChance` (0.5). If the player's total reserve is below `LowAmmoFraction` (30 %), the chance is `LowAmmoChance` (0.9) instead.
3. **Pity:** after `PityAfterMisses` (3) kills in a row with no drop, the next kill always drops.
4. **Which gun:** a weighted random pick among owned guns that aren't full. The gun in hand counts ×`EquippedWeightMultiplier` (2). The amount is a random value between `MinRounds` and `MaxRounds`.

**Performance (mobile):**
- A pool of `MaxActiveDrops` (3) boxes is spawned hidden at raid start. Boxes are never spawned or destroyed mid-fight.
- When the pool is full, a new drop recycles the oldest box.
- No Tick: lifetime (20 s), blink (last 3 s) and the "player stood on it while full" re-check (2 Hz, only while he's on it) all run on timers.
- No shadow and no physics. Each drop does 2 line traces (scatter and floor, WorldStatic only).

**Reset:**
- A raid restart and reaching the van clear every box.
- A mission fail leaves the boxes until the restart.

## Files
| File | What |
|---|---|
| `Source/GTAIndia/Main/Gangwar/HVAmmoDropTuning.h/.cpp` | **new**: `UHVAmmoDropTuning` (`DA_AmmoDrops`) + `FHVAmmoDropRule` |
| `Source/GTAIndia/Main/Gangwar/HVAmmoDropSubsystem.h/.cpp` | **new**: World Subsystem with the roll, pity, weighted pick, pool and dev mode |
| `Source/GTAIndia/Main/Combat/HVAmmoPickup.h/.cpp` | **new**: the pooled box actor (engine cube placeholder, 30×20×15 cm) |
| `Source/GTAIndia/Main/Gangwar/HVRaidEncounterTuning.h` | **appended** `AmmoDrops` (`TObjectPtr<UHVAmmoDropTuning>`) |
| `Source/GTAIndia/Main/Gangwar/HVEncounterManager.cpp` | calls added: Prewarm (StartRaid), TryDropForKill (HandleCopDied), ClearAll (DoRestart, HandleVanReached); dev menu section |
| `Content/Main/Python/setup_ammo_drops.py` | **new**: creates `DA_AmmoDrops` and assigns it to `DA_RaidEncounter` |

No `Police/*` and no `BT_Cop` changes. No art assets: the box uses `/Engine/BasicShapes/Cube` (approved placeholder).

## Editor steps
1. Close the editor, then build `GTAIndiaEditor Win64 Development` (new UCLASSes and a new UPROPERTY, so Live Coding is not enough).
2. Open the editor and run `Content/Main/Python/setup_ammo_drops.py`: Output Log → Python → `exec(open(r"D:\Naresh\UnrealProject\GTAIndia\Content\Main\Python\setup_ammo_drops.py").read())`.
   - It's safe to skip: with the slot empty, the C++ defaults are used.
3. Optional: tune `/Game/Main/Data/DA_AmmoDrops`. Add a rule row per gun (e.g. `Rifle`, weight 1, 15–30 rounds).
4. Optional text: `Toast Format` defaults to `+{Rounds} {Weapon}`. Put any Hinglish wording in the asset, never in C++.
5. Later (needs art approval): make a BP child of `HVAmmoPickup` with a real mesh, plus a sound on `On Ammo Picked Up`. Then set it as `Pickup Class` in `DA_AmmoDrops`.

## Dev menu: Raid tab → "Ammo drops"
- **Info:** on floor / pool / drops / kills rolled / miss streak.
- **Drop mode:** Normal → Always → Off.
- **Drop a box 3 m in front of the player**, and **Clear all boxes**.

## In-engine test checklist (L_Basti, start Mission 2 / dev Raid → Start)
1. [ ] The raid starts and the info row shows pool = 3 and on floor = 0.
2. [ ] Drop mode **Always**: kill a cop → a grey box appears on the floor beside the body (not floating, not inside a wall).
3. [ ] Walk over it → reserve goes up, the toast shows "+N Pistol", and the box disappears.
4. [ ] Empty mag + 0 reserve: picking up a box auto-reloads the gun in hand.
5. [ ] Full reserve (dev: give ammo until 120): the box stays when walked over. Fire a few shots while standing on it → it gets picked up within 0.5 s.
6. [ ] Kill 5 cops fast in Always mode without collecting → at most 3 boxes on the floor, and the oldest is recycled.
7. [ ] Leave a box → it blinks at about 17 s and is gone at 20 s.
8. [ ] Drop mode **Normal**, full-ish reserve: about half the kills drop, and never more than 3 kills in a row without a drop (watch the miss streak).
9. [ ] Low reserve (< 30 %): almost every kill drops.
10. [ ] Allies, Bhai and cops walking over a box don't take it.
11. [ ] Fail → restart the raid → all boxes are gone. The same happens after reaching the van.
12. [ ] Drop mode **Off**: no drops.
13. [ ] Phone (RMX3710): `stat unit` during a fight with 3 boxes out shows no change in Game ms compared with before.

## Risks / notes
- The floor trace is WorldStatic only. A cop dying on a WorldDynamic-only prop (e.g. a movable crate) puts the box at the body's capsule height. Tell me if that shows up.
- The box only counts the player's guns listed in `Rules`. The default is only `Pistol`, so add the other guns.
