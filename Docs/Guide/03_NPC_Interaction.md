# NPC Interaction
_GTAIndia designer guide · talking, dialogue, voice-over, witnesses, adding NPCs_

## Overview
Any NPC can talk if it has a **HVDialogueComponent**. Lines live in **DataTables** built from JSON. A line can post an **EventTag** that drives the mission.

```flow
AHVCharacterBase -> AHVNPCCharacter -> AHVShopkeeper / AHVCop
| All NPCs use AHVNPCAIController (timers, crowd avoidance, no Behavior Tree)
```
BPs in `Content/Main/Blueprint/Character/NPC/`: `BP_NPC`, `Common/BP_NPC_Civ`, `Mission/BP_Witness`, `Mission/BP_Shopkeeper` (Gupta), `Gang/BP_MoneyBhai` (Bhai), `Police/BP_Cop`.

## Talk flow
```flow
Scan every 0.1 s (200 cm) -> NPC in front + CanInteract -> Prompt on HUD -> Press F / touch
Press F -> NPC faces player -> Pick row -> StartDialogue (input locked)
Show line -> Play voice + subtitle -> Post EventTag -> Tap / choice -> Next row or end
| Row pick: RowOverride, else StepDialogueRows[current step], else IdleRow
```
**Barks** are short one-liners (police, gang, witnesses): no input lock, 3D voice, no events.

## Dialogue row (FHVDialogueLine)
| Column | Meaning |
|---|---|
| Speaker / Line | Name and subtitle (Roman Hinglish) |
| Duration | 0 = wait for tap. >0 auto-advance |
| NextRow | Next row, None = end |
| Choices | Text + NextRow per button |
| EventTag | Posted to mission when shown |
| Voice | `/Game/Main/Audio/VO/<Char>/<RowName>` |

Source JSON: `Content/Main/Data/Dialogue_Phase1.json`, `Dialogue_GangWar.json`, `Barks_Police.json`, `Barks_Gang.json`. Writer's sheet `Docs/Dialogue/Dialogue_Sheet.csv` is reference only (not imported).

## Voice-over pipeline
```flow
<Char>_variations.json -> vo_batch.py (A/B takes) -> finalize_vo.py (pick, write Voice keys) -> import_vo.py in editor
| Tools in Docs/Dialogue/Tools; voices locked in Docs/Dialogue/Voice_Locks.md
```

## Witnesses (civilians who report crime)
```flow
Crime seen (2500 cm, cone) or gunshot heard (3000 cm, 60%) -> Runner picked -> Runs to phone booth -> Calls 5 s -> Police dispatched
| Reach the runner (200 cm) or swing a punch nearby (300 cm) to silence him; others cower and flee
```
Plain civilians without a witness component only react to being hit (fight or flee by Bravery).

## Key tunables
| Setting | Default | Where |
|---|---|---|
| StepDialogueRows / IdleRow / PromptText | – / None / "Baat karo" | DialogueComponent |
| DialogueTableOverride | mission table | DialogueComponent |
| Interact Radius / MinFacingDot | 200 / 0 | Player InteractionComponent |
| DefaultBarkDuration / VoiceVolume | 2.5 / 1 | Dialogue subsystem |
| Team | **Police** (C++ default) | NPC BP |
| bSelfDefense / Bravery / FleeHealthFraction | true / 0.35 / 0.4 | NPC BP |
| Witness sight, call time, intercept radius | 2500 / 5 / 200 | DA_PoliceTuning |
| Route Gait / StuckTime / GiveUpTime | Walking / 8 / 90 | RouteComponent |

## How to
### Add a talkable NPC
1. Duplicate `BP_NPC_Civ`; swap mesh + anim BP. Set **Team = Civilian**, `bSelfDefense` off for story NPCs.
2. Add `HVDialogueComponent` (name it `DialogueComponent`). Fill `StepDialogueRows` and/or `IdleRow`, set `PromptText`.
3. Add `HVMarkerPointComponent` with a `TargetId` (e.g. `Chaiwala`).
4. Add rows to the JSON (NextRow, Choices, EventTag); import into the DataTable.
5. Voice: run the VO pipeline above, add the character to `CHARACTERS` in `import_vo.py`.
6. Place on NavMesh. In the mission DA, point a step's `MarkerTargetId` at the TargetId and `CompleteOnEvent` at the row's EventTag.
7. To make the NPC walk, add a **MoveNPC** action to the step's `OnEnterActions`.

### Add a line to an existing NPC
Add the JSON row, point the previous row's `NextRow` at it, re-import. No VO = subtitle only.

### Make a shopkeeper
Duplicate `BP_Shopkeeper`. Refusal row EventTag = `Shop_Refused`; surrender row EventTag = `Hafta_Collected`. States: Idle → Refused → Fighting → Surrendered → Paid.

## Dev menu
AI tab (spawn test NPCs, tick tiers), Mission tab (post event, force surrender), Police tab (witness states, silence caller).

## Watch out
> WARN: The interaction scan only finds **Pawn** collision. Props need a Pawn-type collider.

> WARN: Only one dialogue at a time. EventTag fires when the line shows, not when it ends.

> WARN: Default witness CowerLine is the female line — override it on male witnesses.

> WARN: Two shopkeepers on one mission would both react to `Shop_Refused`.

> NOTE: Don't re-run `setup_mission_assets.py` (old paths, overwrites tables). Use `import_vo.py`. Back up `Saved/VO_Review/Final`.
