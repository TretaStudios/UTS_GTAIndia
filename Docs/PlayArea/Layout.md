# PlayArea v3 — street layout (250 m)

Map: **250 m × 250 m**, centre (0,0), +X east, +Y north. Perimeter wall at ±125 m. The point lists below are the authored 500 m coordinates; the script multiplies them by `SCALE = 0.5` (so halve them: house gali is y = 35 m, x -65…-30 m). Street widths are unchanged.
Top-down render of the generated data: `Docs/PlayArea/playarea_v3_topdown.png` (0.5 m/px, north up).

## Streets (hand-authored in `define_streets()`)
| Name | Width | Shape | Points (m) |
|---|---|---|---|
| Main Road | 7 | smooth S-curve (one sine period, `y = 55·sin(πx/245)`) | x −246 → 246, passes (0,0) |
| G1 house gali | 4 | L + bends. **Straight E–W run at y = 70, x −130…−60 = player house gali** | (-60,-38) (-60,70) (-130,70) (-140,130) (-90,165) (-90,205) |
| G2 zig-zag | 4 | zig-zag, north-east | (60,38) (60,90) (105,105) (95,150) (140,165) (130,215) (170,235) |
| G3 south curve | 4 | smooth curve | (40,27) (25,-30) (-5,-80) (-50,-120) (-110,-140) (-170,-150) (-225,-140) |
| G4 east T | 4 | L-turn | (190,36) (190,100) (230,125) |
| G4b T arm | 4 | dead end | (190,100) (150,95) |
| G5 south-east curve | 4 | smooth, long | (122,55) (118,10) (140,-40) (190,-70) (210,-120) (180,-170) (120,-190) (60,-185) |
| G6 south-west L | 4 | L + dog-leg (crosses G3) | (-150,-52) (-150,-100) (-190,-120) (-190,-170) (-130,-195) (-80,-195) |
| G7 west curve | 4 | smooth, long | (-200,-30) (-205,20) (-175,60) (-195,110) (-170,165) (-200,200) (-170,235) |
| G8 north connector | 4 | zig-zag | (-90,205) (-30,190) (10,215) (60,200) (130,215) |
| G9 mid connector | 4 | bends, T onto G5 | (-5,-80) (60,-80) (75,-120) (120,-135) (165,-55) |
| G10 south connector | 4 | bends, T onto G5 | (-80,-195) (-20,-200) (30,-215) (60,-185) |
| A1 | 2 | dog-leg, dead end | (-60,20) (-30,20) (-30,45) (-5,45) |
| A2 | 2 | dog-leg, dead end | (60,64) (25,64) (25,90) (-10,90) (-10,110) |
| alley1…26 | 2 | **generated** off the 4 m gallis / road every 22–38 m, alternating sides: 60 % dog-leg (12–22 m, shift 7–12 m, 8–22 m), 40 % straight 15–35 m. All dead ends. | seed 7 |

Totals (after scaling): 7 m ≈ 274 m, 4 m ≈ 1.4 km, 2 m ≈ 0.5 km (26 generated alleys).

## Rules the generator enforces
- Shacks keep **≥ 0.45 m** from every street edge, so a 2 m alley is ≥ 2.9 m wall-to-wall (never < 1.5 m).
- Generated alleys must stay ≥ 3.2 m of building depth away from every other street and ≥ 6 m from the player house.
- Shack footprints never overlap (exact rotated-rectangle test, 8 cm minimum gap).

## Sketch (not to scale, north up)
```
 -250,+250                                                   +250,+250
   |  G7~~~        G1-----G8--zig--G2~~zag                         |
   |   ~  \          |  \__/   \__/   \                            |
   |   ~   L--[house]-+          T---G4 (T, dead-end arm)          |
   |   ~       y=70   |        A2/A1 dead-end dog-legs            |
   |   ~~~~~~~~~~~~~~~+~~~~~~~~~~~~~~~====\                        |
   =====\\__ MAIN ROAD 7 m (S-curve) __/=======\\___              |
   |       ~~~G6      \  G3 curve          \  G5 curve (long)     |
   |      L--+  \______/\____  G9 --bend--T  \____                 |
   |   dog-leg  G10 connector -------------T-- G5 loop             |
 -250,-250                                                   +250,-250
 26 more 2 m dead-end alleys branch off every gali (see PNG).
```

