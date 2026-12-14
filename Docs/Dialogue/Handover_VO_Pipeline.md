# Handover — Voice-over pipeline, Bhai pilot (2026-12-08)

## What exists
- **Voices locked:** `Docs/Dialogue/Voice_Locks.md` (Bhai, player, gang, Gupta, havaldar, guards; witnesses still open).
- **Generation (ElevenLabs, key from env `ELEVENLABS_API_KEY`, never printed):**
  - `Docs/Dialogue/Tools/eleven_vo.py`: `check` (credits, free), `search` (library previews, free), `tts` (one line; skips existing files).
  - `Docs/Dialogue/Tools/vo_batch.py SPEC.json`: A/B takes per line + `review.html`. Spec example: `Docs/Dialogue/VO/Bhai_variations.json`.
  - VO text = Devanagari + v3 tag; subtitles stay Roman Hinglish in the DataTables.
- **Review → final:** takes in `Saved/VO_Review/<Character>/`; picked takes copied to `Saved/VO_Review/Final/<Character>/<RowName>.mp3` (+ `preview.html`, play-all). ⚠ `Saved/` is not source-controlled: back up `Final/`.
- **Bhai:** 15 finals (all A + Bhai_01). The heat intros `Raid_Intro_Reported` / `Raid_Intro_Clean` are imported but not linked (no rows until M9).

## Files changed
| File | Change |
|---|---|
| `Source/GTAIndia/Main/Phase1/HVDialogueSubsystem.h/.cpp` | Plays a row's `Voice`: dialogue = 2D, barks = attached to the speaker. A new line stops the previous one; End/tap stops it. Timed rows and barks last ≥ clip length (`bTimedLinesWaitForVoice`, `VoiceTailSeconds` 0.2, `VoiceVolume` 1). **Header changed → full build.** |
| `Phase1/HVDialogueTypes.h` | Comment only. |
| `Gangwar/HVEncounterManager.cpp`, `HVGangAIController.cpp` | Comments only. |
| `Content/Main/Data/Dialogue_Phase1.json`, `Dialogue_GangWar.json`, `Barks_Gang.json` | `"Voice"` key added to the 13 Bhai rows (`/Game/Main/Audio/VO/Bhai/<Row>.<Row>`). Line text unchanged. |
| `Content/Main/Python/import_vo.py` | New. Imports `Final/<Character>/*.mp3` → `/Game/Main/Audio/VO/<Character>/` (UE 5.6 imports mp3), creates `SA_VO_Bark` (400 cm full, 2500 cm falloff) on bark waves, and merges **only** `Voice` into the existing DataTables (editor edits kept). |
| New folder | `Content/Main/Audio/` (VO + attenuation). |

## Editor steps
1. Close the editor → full build (`GTAIndiaEditor`, Development or DebugGame).
2. Open the editor → Output Log → Python: `py "D:/Naresh/UnrealProject/GTAIndia/Content/Main/Python/import_vo.py"` → expect `HVVO done, no errors`.
3. Check `Content/Main/Audio/VO/Bhai` (15 sounds) and that `DT_Dialogue_Phase1` row `Bhai_01` → Voice = `Bhai_01`.

## Test checklist (PIE, then phone)
1. Talk to Bhai: Bhai_01 → 02 → 03 play in his voice, with the subtitles unchanged.
2. Tap mid-line: the voice stops and the next line starts (no overlap).
3. Bhai_Idle (talk again before the hafta) plays.
4. Return with the hafta: R1 → R2 → R3 play; the pistol is still given.
5. Raid: Raid_Intro plays; in the fight Bhai_Hit / Bhai_LowHealth / Bhai_NearVan come from Bhai's position and fade with distance; a bark subtitle stays until its clip ends.
6. Shoot Bhai: Bhai_FriendlyFire / Bhai_FFWarning play.
7. Other speakers (Gupta, cops, allies, witnesses) are still subtitle-only, no errors in the log.
8. Phone: lines are audible, no hitch on first play (if there is one, switch the waves' Loading Behavior to "Retain on Load").

## Update 2026-12-08: all characters
- **Every DataTable row is voiced (64 rows)**: Bhai, Gang (Tukya), Player (Yadavji), Gupta (Bhola), Havaldar (Tukaram 1.1×), PoliceGuard (Raunak M), Witness (Bunty) and WitnessF (Kriti). Finals = take A plus the locked test takes (`finalize_vo.py`).
- **Gang gaali (approved):** 5 Barks_Gang lines changed (Grudge, BhaiAttacked, CopDown, Reinforcements, FriendlyFire_1). `import_vo.py` copies a voiced row's Line too, so the subtitle matches the audio.
- **No overlap:** one bark voice at a time (a newer bark cuts the old); a conversation line stops any bark; barks during a conversation are subtitle-only; a tap cuts the current line. Only `.cpp` changed → Live Coding.
- `import_vo.py`: all 8 folders, adds `DT_Barks_Police`, 3D bark rows found automatically (Barks_* rows with Duration > 0), and a **verify** step that lists any row without a working Voice.
- Listen-through: `Saved/VO_Review/Final/story.html` (all 64 lines in story order, Play all).

### Steps
1. Live Coding (Ctrl+Alt+F11) or a build.
2. `py "D:/Naresh/UnrealProject/GTAIndia/Content/Main/Python/import_vo.py"` → expect four "every row voiced" lines and `HVVO done, no errors`.

### Full gameplay test (PIE, then phone)
1. **Bhai intro:** 01 → 02 → 03 voiced; tap mid-line cuts cleanly.
2. **Gupta:** Shop_01 → pick *Pyaar se* (player Shop_P1 → Gupta P2) and, in a second run, *Dhamkao* (T1 → T2). The fight starts; surrender line plays; Shop_Idle on re-talk.
3. **Witnesses:** during the beating, Wit_Saw / Wit_Runner / Wit_Calling come from the witness (3D, fade with distance); intercept → Wit_Caught / Wit_Scared; female Wit_Cower; gunshot → Wit_Gunshot.
4. **Havaldar:** after a report: Cop_LeaveChowki / Cop_Dispatch; partial match → Cop_Suspicious → questioning (Cop_Question, 2D) → bribe (player Cop_BribeOffer → Cop_Bribed) or deny (Cop_DenyAnswer → Cop_Deny); Warn1/Warn2, IgnoredCall, Chase ("saale"), Search, GiveUp, Arrest.
5. **Police guards:** Cop_Shout / Cop_Combat / Cop_DrawGun / Cop_OfficerHit in Raunak's comic voice, clearly different from the havaldar.
6. **Back to Bhai:** R1 → R2 → R3; pistol given.
7. **Raid:** Raid_Intro; gang barks (cover, reload, zone clear, cop down, reinforcements) and Bhai barks come from the speaker; friendly fire lines (incl. gaali) on shooting allies/Bhai.
8. **Overlap:** never two voices at once: a bark during a conversation shows a subtitle only; rapid barks cut each other.
9. **Subtitles** match the audio (esp. the 5 changed gang lines); a timed line/bark stays until its clip ends.
10. **Phone:** all audible, no hitch on first play (if there is one: the waves' Loading Behavior → Retain on Load), 30 fps.

## Next characters
Make `Docs/Dialogue/VO/<Character>_variations.json` (copy the Bhai spec, change `voice_id`/`speed` from Voice_Locks) → `vo_batch.py` → user picks → copy to `Final/<Character>/<Row>.mp3` → add `"Voice"` keys in the JSON → add the folder to `CHARACTERS` and bark rows to `BARK_ROWS` in `import_vo.py` → run it.
