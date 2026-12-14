# Phase 1 dialogue — DRAFT (needs user approval)

Roman Hinglish, subtitles only. Tap to advance. Becomes `Content/Main/Data/DT_Dialogue_Phase1` (JSON import).

## 1. Bhai — intro (adda)
| Row | Speaker | Line | Event |
|---|---|---|---|
| Bhai_01 | Bhai | Aa gaya, Bihari? Kaam ki baat sun. | |
| Bhai_02 | Bhai | Kirana wala Gupta do hafte se hafta nahi de raha. | |
| Bhai_03 | Bhai | Jaa, ₹2000 leke aa. Pyaar se de toh theek… warna tu samajhdaar hai. | Mission_AcceptHafta |

Objective → **"Kirana dukaan se hafta vasool karo"**

## 2. Shopkeeper (kirana)
| Row | Speaker | Line | Next / choices |
|---|---|---|---|
| Shop_01 | Gupta | Haan bhai, kya chahiye? | Choices: **Pyaar se maango** → Shop_P1 · **Dhamkao** → Shop_T1 |
| Shop_P1 | Tu | Gupta ji, Bhai ka hafta de do. Jhanjhat kyun karna? | Shop_P2 |
| Shop_P2 | Gupta | Kaunsa Bhai? Ek paisa nahi milega. Nikal! | Event Shop_Refused |
| Shop_T1 | Tu | Hafta nikaal, warna dukaan nahi bachegi! | Shop_T2 |
| Shop_T2 | Gupta | Dhamki deta hai? Chhotu, Raju — maaro isko! | Event Shop_Refused |

→ fist fight. At ≤ 30 % HP:

| Row | Speaker | Line | Event |
|---|---|---|---|
| Shop_Surrender | Gupta | Bas, bas! Mat maar… le, ₹2000. | Hafta_Collected (+₹2000) |

Objective → **"Bhai ke paas wapas jao"**

## 3. Bhai — return
| Row | Speaker | Line | Event |
|---|---|---|---|
| Bhai_R1 | Bhai | Shabaash. Pehla kaam, saaf kaam. | |
| Bhai_R2 | Bhai | Ye rakh — ab iski zaroorat padegi. | |
| Bhai_R3 | Bhai | Aaj raat kuch bada hone wala hai. | Mission_HaftaComplete (gives pistol) |

Objective → **"Raat ka intezaar karo"** (Phase 2 stub)

## Idle barks (interact again)
- Bhai (before hafta): "Abhi tak yahin hai? Jaa, Gupta ke paas!"
- Gupta (after paying): "Aur kya chahiye ab? Jaa yahan se…"
