# Comment colours (WrapInComment / `g.comment`)

Colour = **purpose**, so you can read a graph's structure at a glance.

| Purpose | Colour | Use for | RGB (linear) |
|---|---|---|---|
| `Input` | green | input events, touch / key handling | 0.15, 0.65, 0.25 |
| `Logic` | blue | gameplay logic, state changes | 0.20, 0.45, 0.90 |
| `Tuning` | orange | tunable values, magic numbers | 1.00, 0.55, 0.10 |
| `Debug` | red | prints, debug draws, dev-only | 0.90, 0.15, 0.15 |
| `Data` | purple | getters, casts, lookups, data prep | 0.60, 0.30, 0.85 |
| `Misc` | grey | everything else | 0.50, 0.50, 0.50 |

Title convention: `[Input] Jump pressed`, `[Debug] log hit` — the bracket repeats the purpose so it survives in text exports.

- Unknown purpose → `ERROR` (nothing created). Names are case-insensitive in C++, exact in `bp.py`.
- The export prints `box w= h= color=#RRGGBB purpose=<name> members=N1,N2`; a hand-picked colour prints no `purpose=`.
- **Members** are not stored by the engine: they are the nodes whose (estimated) centre lies inside the box. AutoLayout uses the same rule to re-fit boxes.
- Colours live in `Private/BlueprintGraphMetrics.h` (`Purposes()`); change them there and in this table.