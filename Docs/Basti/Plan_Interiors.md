# L_Basti interiors — plan v2, LIGHT (awaiting approval)

Small walk-in spaces for exploration and visuals only. These are not designed rooms: hollow boxes with a door gap and 1–2 props. Everything comes from `basti_layout.json`, and any of it can be broken out for hand edits.

| Building | Inside (minimal) |
|---|---|
| **Player house** (2 storeys, opposite Bhai's adda) | Ground room plus an upper room. A simple straight stair. PlayerStart on the upper floor, with a window or balcony gap facing the adda. Props: a bed box. |
| **Bhai's adda** | **Ground floor only**: one room about 6 × 5 m with a 2 m door gap. Props: a table and a bench. 2 `Gang.Idle` markers. The floors above stay solid. |
| **Police chowki** | One room with a door gap. Props: a desk. |
| **Enterable shacks** | **5%** (about 8–10) of the 1-storey brick shacks facing a gali. A hollow room with a door gap and 1 random prop (crate or bed). |

- **Rules:** door gaps are 1.2 m wide × 2.2 m high, and rooms are at least 3.5 m inside. No doors that open, no interior lights, no furniture sets, no back doors.
- **How:** a small `hollow_room()` helper (4 walls with a door gap, plus a roof slab) emits into the existing HISM batches, so there are no new draw calls. Enterable shacks are picked by a separate seed, so every other shack stays identical. That's about +100 instances.
- **BhaiAdda:** the current solid hand-edited adda is restored first, then rebuilt hollow on the ground floor. You can break it out again after.
- **Check:** NavMesh probes into each interior, plus 1 screenshot from the PlayerStart.
