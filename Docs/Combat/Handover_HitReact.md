# Handover — melee hit window + procedural hit flinch (2026-11-30)

**Status:**
- Built OK.
- `DA_Melee_Cop`: all 5 attacks set to `TraceSource = HeldWeapon` (the lathi) by `Content/Main/Python/setup_melee_trace.py`.
- Not play-tested.
- Plan: `Plan_HitReact.md` (approved). Reference recording: `2026-11-30 15-03-39.mkv`. It showed the old red debug sphere at the attacker's waist, not on the fist or the lathi.

## 1. Melee hits come from the striking limb (`UHVCombatComponent`)
- **Before:** one sphere in front of the waist, checked once at `HitTime`.
- **Now:** at `HitTime` a **hit window** opens for `HitWindowLength` (0.18 s, scaled by the PlayRate). A **box** follows the striking hand, foot or weapon and is **swept** from its last position to the current one 30 times a second (`TraceRate`), so a fast swing can't pass through a body.
- **One hit per body per swing.** A mesh hit (it knows the **bone**) wins over the capsule.
- **The window closes when:** its time ends, the attack ends, a new combo attack starts, the attack is **cancelled** (`CancelAttack`: stagger, death, surrender), or the montage is **interrupted** (hit react, another montage). Interrupted = the attack is over and the combo resets.
- **Hit stop:** unchanged look (attacker + victim slow to `HitStopDilation` for `HitStopTime`). The attacker's window, chain and end timers are now **pushed by the freeze**, so the rest of the swing stays in sync with the slowed animation. A second victim in the same swing releases the first one. `EndPlay` always restores normal speed.

**Per attack, in the melee data asset (Attacks array → Trace):**
| Setting | Meaning |
|---|---|
| Trace Source | **AutoLimb** (default): of `AutoTraceSockets` (hand_r, hand_l, foot_r, foot_l), the one pushed furthest forward when the window opens. **Socket**: `TraceSocket` (+ optional `TraceSocketEnd`, box between the two). **HeldWeapon**: bounds of the static mesh held in a hand (a lathi); AutoLimb if nothing is held. **FrontSphere**: the old waist sphere. |
| Trace Socket / Trace Socket End | for Socket mode (any bone or socket name) |
| Trace Half Size | box half size, cm (14) |
| Hit Window Length | seconds the box stays live after Hit Time (0 = one check) |
| Hit Time | when the window **opens** (same field as before) |

Asset level: **Auto Trace Sockets**, **Trace Rate** (30).

## 2. Hit flinch when no hit animation is assigned (`UHVHitReactComponent`, on every `AHVCharacterBase`)
- **Order:** the attack's `VictimHitReact` → the victim's `HitReactMontage` → **procedural flinch** of the struck part.
- **Flinch:** the bones from the hit bone outward (`head`, `spine_03` = chest + arms + head, `upperarm_l/r`) blend to physics, get one push along the blow, and ease back to the animation over `FlinchTime` (0.3 s). Legs stay animated.
- **Melee:** the struck bone comes from the sweep. A capsule hit uses the flinch bone closest to the impact.
- **Guns:** the bullet's bone, pushed along the shot, for every gun hit on a living character. A killing shot still goes to the death ragdoll.
- **Mobile:** at most **2** flinches in the whole game (`MaxActiveFlinches`), none off-screen or beyond 25 m from the camera, and a 30 Hz timer only while blending. It is skipped while ragdolled. Death in mid-flinch hands the bodies to the ragdoll.
- **Settings:** the Hit React Component's class defaults on any character Blueprint: `bEnableFlinch`, `FlinchTime`, `FlinchMaxWeight` (0.6), `MeleeImpulse` (350), `GunImpulse` (250), `MaxDistance`, `FlinchBones`.

## Dev menu (Home) → Player → Combat
- **Draw hit boxes, all fighters (PC only)**: yellow box = live, red = it hit something, orange line = the sweep path.
- **Hit-stop** (the player's punches).
- **Hit flinch (no-montage hit react), all characters** + **Flinches running now**.

## Test checklist
- [ ] Draw hit boxes on: the box rides the fist on punches and the foot on the kick (attack 3), not the waist.
- [ ] Punch the air next to an enemy (the fist misses): no damage. A real fist contact: damage + hit stop + flinch.
- [ ] Each enemy is hit at most once per punch (enemy bar drops once).
- [ ] Lathi cop: the box covers the lathi (HeldWeapon). His swings land when the stick reaches you.
- [ ] Punch the face → the head flinches. Body → the chest. Arm → that arm. Gun shots: the same by bone.
- [ ] Gupta / goon / cop / player all flinch when no hit montage is assigned. The cop (who has a hit montage set) plays the montage instead.
- [ ] Hit an attacker mid-swing: his window closes, the combo resets, he can't hit you with that swing anymore.
- [ ] Hit stop feels the same. The next combo punch still chains at the right moment.
- [ ] Kill with a punch or a shot during a flinch: a normal ragdoll, no stiff limbs.
- [ ] Phone: a fight with 3–4 fighters, `stat unit` game thread < 20 ms. "Flinches running now" is never above 2.
