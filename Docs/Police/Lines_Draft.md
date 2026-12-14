# Phase 1b lines — DRAFT (Roman Hinglish, subtitles only). Approve / edit before Stage 2.

Row names go into `Barks_Police.json` (`DT_Barks_Police`). Duration = seconds on screen (non-blocking bark).

## Witnesses
| Row | Speaker | Line | When |
|---|---|---|---|
| `Wit_Saw` | Aadmi / Aurat | "Arre! Gupta ji ko maar raha hai!" | sees the crime (first witness only) |
| `Wit_Runner` | Aadmi | "Main police ko phone karta hoon!" | runner starts running |
| `Wit_Calling` | Aadmi | "Hello, chowki? Kirana dukaan pe maar-peet ho rahi hai!" | starts the call |
| `Wit_Reported` | Aadmi | "Haan saab, maine dekha usko. Jaldi aao!" | call done |
| `Wit_Caught` | Aadmi | "Nahi bhai, maine kuch nahi dekha! Kasam se!" | player reached him (Silenced) |
| `Wit_Scared` | Aadmi | "Maaf karo bhai, main chup rahunga!" | punch near him (Silenced) |
| `Wit_Cower` | Aurat | "Bachao! Koi bachao!" | the other witness cowers |
| `Wit_Gunshot` | Aadmi / Aurat | "Goli chali! Bhaago!" | hears a gunshot |

## Havaldar (constable)
| Row | Line | When |
|---|---|---|
| `Cop_LeaveChowki` | "Phone aaya hai… chalo, dekhte hain kaun hai." | report filed, leaves chowki |
| `Cop_Suspicious` | "Ae, idhar aa!" | partial match |
| `Cop_Question` | "Kahan se aa raha hai? Kirana wale ke yahan tha kya?" | questioning starts |
| `Cop_Question` choices | "Paise de do (₹500)" / "Kuch nahi kiya, saab" | bribe dialogue choice |
| `Cop_Bribed` | "Hmm… theek hai. Aaj maine kuch nahi dekha. Nikal." | bribe paid |
| `Cop_NoMoney` | "Jeb khaali hai? Toh seedha khada reh!" | bribe picked, < ₹500 |
| `Cop_Deny` | "Kuch nahi kiya? Dekhte hain…" | "Kuch nahi kiya" picked |
| `Cop_Warn1` | "Chal, jaa. Dobara dikha toh andar." | 1st warning, he walks off |
| `Cop_Warn2` | "Phir se tu? Aakhri baar bol raha hoon — nikal yahan se!" | 2nd warning (more alert) |
| `Cop_IgnoredCall` | "Ae! Sunai nahi deta kya?" | ignored "Ae, idhar aa" (violation) |
| `Cop_Takedown` | "Bahut ho gaya. Ab toh tu gaya!" | takedown starts |
| `Cop_Chase` | "Ruk! Ruk ja, saale!" | chase starts |
| `Cop_SeenCrime` | "Police! Ruk wahin!" | sees a crime live |
| `Cop_Search` | "Kahan gaya… yahin kahin hoga." | search starts |
| `Cop_GiveUp` | "Bhaag gaya. Agli baar nahi bachega." | search ends |
| `Cop_Arrest` | "Chal, thane chal!" | arrest |

## HUD / screens
| Key | Text |
|---|---|
| HUD prefix | "Police ko pata hai: " |
| Shirt | Red "Laal shirt" · Blue "Neeli shirt" · White "Safed shirt" · Green "Hari shirt" · Yellow "Peeli shirt" |
| Headgear | None "bina helmet" · Helmet "helmet pehna tha" · Cap "topi pehni thi" |
| Face | open "chehra dekha hai" · covered "chehra dhaka tha" |
| Example | "Police ko pata hai: Laal shirt, bina helmet, chehra dekha hai" |
| Toast on report | "Kisi ne police ko khabar kar di!" |
| Toast on silence | "Gawah chup ho gaya." |
| Arrest end screen title | "Giraftaar!" (death stays "Mission Failed") |
| Restart button with a checkpoint | "Checkpoint se shuru karo" |
| Wanted block heading (top-right) | "WANTED" → or "Police ki nazar mein" |
