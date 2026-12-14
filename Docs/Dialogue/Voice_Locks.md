# Voice locks (ElevenLabs)

VO script rule: text in **Devanagari** + a v3 delivery tag, e.g. `[calm, menacing] आ गया, बिहारी? ...काम की बात सुन।`. Subtitles stay Roman Hinglish.

| Character | Voice (library name) | Voice ID | Model | Settings | Test file | Locked |
|---|---|---|---|---|---|---|
| Bhai | Danish Khan - Rich, Poetic Narrator | m6ybhpNPDDgyT2aEYE04 | eleven_v3 | stability 0.5, similarity 0.8 | Saved/VO_Review/test/Bhai_01_DanishKhan_v3_Dev.mp3 | 2026-12-08 |
| Player (Tu) | Yadavji – Local Bihari Conversations | IHl72D4EkKljDVAjDhsj | eleven_v3 | stability 0.5, tag `[Bihari accent, ...]` | Saved/VO_Review/test/Player_ShopP1_Yadavji_BihariA.mp3 | 2026-12-08 |
| Gang allies (all, shared) | Tukya - Mumbai Tapori Character Voice | i8poXNEuNSxv1iFNrrq3 | eleven_v3 | stability 0.5, tag `[Marathi accent, ...]` | Saved/VO_Review/test/Gang_Forget_Tukya_v3.mp3 | 2026-12-08 |
| Gupta (shopkeeper) | Bhola - Gruff and Comic | KJoVndFL5L6d6P19lOUk | eleven_v3 | stability 0.5, tag `[Bihari accent, comic, ...]` | Saved/VO_Review/test/Gupta_Bhola_v3.mp3 | 2026-12-08 |
| Havaldar | Tukaram - Confident Marathi Creator | 9K2UKMcmIbg94SvrWWlu | eleven_v3 | stability 0.5, **speed 1.1**, tag `[thick Marathi accent, Mumbai police havaldar, hurried]`; original words unchanged | Saved/VO_Review/test/Cop_LeaveChowki_Tukaram_mhrush_v3.mp3 | 2026-12-08 |
| Police guards / raid cops (subordinates) | Raunak M - Excited Social Media Creator | BkueYlteGtCqHILZlONN | eleven_v3 | stability 0.5, tag `[Bollywood comedian style, Mumbai Bambaiya accent, exaggerated rubbery pitch, mock-angry, no laughing]`; original words | Saved/VO_Review/test/Guard_Shout_RaunakM_v3.mp3 | 2026-12-08 |

| Witness (male, all Aadmi rows) | Bunty - Shaky male tone | aJvi405YOjCcIpwXXQn8 | eleven_v3 | stability 0.5, tag `[young man, scared/funny ...]` | Saved/VO_Review/Witness/ | 2026-12-08 (picked by Claude, user to confirm) |
| Witness (female, Wit_Cower) | Kriti - Fearful, Anxious Character | 49QFhMCjH5UKXIZ8gs7u | eleven_v3 | stability 0.5, tag `[young woman, ...]` | Saved/VO_Review/WitnessF/ | 2026-12-08 (picked by Claude, user to confirm) |

Finals default to take **A** (Bhai: user picked all A). Change a pick in `Docs/Dialogue/Tools/finalize_vo.py` PICKS → re-run it → re-run `import_vo.py` (no credits). Speaker mapping: `Havaldar` → Havaldar voice; `Police` → guard voice.

**Gupta wording:** funny Bihari dialect, e.g. "Ka? Kaun Bhai? Ekko paisa nahi milega... niklo hiyan se!" (draft for approval before changing JSON).

**Gang:** one voice for every ally; vary per ally with the stability or tag (and optional pitch in UE). Picked take used the original Hindi wording plus a Marathi-accent tag (not the Marathi-mix rewrite).

**Player wording:** light Bihari dialect (version A), e.g. "Gupta ji, Bhai ka hafta de dijiye na... kaahe jhanjhat mol le rahe hain?" All player lines need a Bihari rewrite → draft for approval before changing `Dialogue_Phase1.json` / `Barks_Police.json`.
