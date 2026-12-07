# Project Walker: read this first

A mech design-and-combat prototype by the owner of PolyGun (Project-Gunsmith-3D), on the same stack and layering.
See README.md for the feature list, controls, build commands and source layout.

## Working with the owner
- The owner is the game designer, not a software engineer. Talk in game terms, keep replies short and about what
  changed in the game, make the technical decisions yourself, and ask only about real design choices.
- Measure before claiming balance: run `./build/walker_balance` before and after a change and report the table.
- At the end of a piece of work: commit, push, and give a Windows build (MinGW-w64, `cmake-mingw-toolchain.cmake`)
  plus screenshots (`xvfb-run` with `LIBGL_ALWAYS_SOFTWARE=1`, `--shot`).

## The owner's design brief
- Design the mech, detail it, attach weapons; fight other mechs. Five factions (see src/core/factions.hpp for the
  faction strengths and weaknesses the owner set, verbatim in the comment there).
- Walker classes: 2 legs small, 3 legs, 4 legs medium, 6 legs heavy, 8 legs super heavy.
- "The Old Alliance" is named **The Brussels Pact** (the owner's choice; "Pact" in the HUD). It was "The Atlantic Concord" as a working name before that.
- South America is the **Confederación de Gran Colombia** (the owner's choice; "Gran Colombia" in the HUD), formerly "The Bolivarian Confederation".
- The Chinese-led bloc is **The Tianxia Compact** (the owner's choice; "Tianxia" in the HUD), formerly "The Eastern Coalition".
- Africa is **The Sankofa League** (the owner's choice, an homage to Ghana; "Sankofa" in the HUD), formerly "The African Union".

## Technical notes
- Coordinates: y up, yaw 0 faces +z, positive yaw turns toward +x. A mech's local +x is its LEFT (hardpoint labels
  follow that), and `PlayerInput::strafe` positive moves toward +x.
- `Battle::step` is deterministic for a given seed and inputs (the tests check this). The app steps it at 120 Hz.
- Rendering is raylib immediate mode through `g3::` (draw3d.cpp): convex solids, normals from geometry, one sun.
  Backface culling is off. Batch size is raised to 12000 elements in CMakeLists.txt.
