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
- Walker frames: 2, 3, 4, 6 or 8 legs. The owner: "leg count isn't the only determining factor for weight and size":
  legs and size (light / medium / heavy / super-heavy) are separate choices in any combination (mech.cpp LEGS x SIZES).
- "This game is about making mechs and then fighting them": favour design freedom in the workshop.
- The Sankofa League is the lowest tech of the five and the cheapest overall (the owner's call).
- "The Old Alliance" is named **The Brussels Pact** (the owner's choice; "Pact" in the HUD). It was "The Atlantic Concord" as a working name before that.
- South America is the **Confederación de Gran Colombia** (the owner's choice; "Gran Colombia" in the HUD), formerly "The Bolivarian Confederation".
- The Chinese-led bloc is **The Tianxia Compact** (the owner's choice; "Tianxia" in the HUD), formerly "The Eastern Coalition".
- Africa is **The Sankofa League** (the owner's choice, an homage to Ghana; "Sankofa" in the HUD), formerly "The African Union".

**Balance reset (Dec 2026, the owner: "we're gonna change up the balance, so remove all strengths and weaknesses for
now").** Every faction now has the neutral TechProfile (all x1, no field repairs, no exploding reactors, no orbital or
air support), empty strengths/weaknesses and tech level 0; the UI hides those lines. The brief above is parked until
the new balance is designed; the old numbers are in commit adf5f72. Still faction-specific: lore, liveries, each
faction's signature weapon (and the railgun is still Tianxia-only), and the loadouts the AI builds for each faction.
`BattleConfig::supportForAll` keeps the orbital test running.

## Technical notes
- Coordinates: y up, yaw 0 faces +z, positive yaw turns toward +x. A mech's local +x is its LEFT (hardpoint labels
  follow that), and `PlayerInput::strafe` positive moves toward +x.
- `Battle::step` is deterministic for a given seed and inputs (the tests check this). The app steps it at 120 Hz.
- Rendering is raylib immediate mode through `g3::` (draw3d.cpp): convex solids, normals from geometry, one sun.
  Backface culling is off. Batch size is raised to 12000 elements in CMakeLists.txt.
- Installing and updating (ported from PolyGun, names changed): version in CMakeLists.txt (`project VERSION`,
  `WALKER_STAGE`) -> generated `version.hpp` (`version::text()`); `tools/version.sh` prints it for scripts. Pushing a
  raised version to main publishes a PUBLIC release in this repository (release.yml): `ProjectWalker-Setup.exe` (NSIS,
  per-user, `$LOCALAPPDATA\Programs\ProjectWalker`, HKCU `Uninstall\ProjectWalker`), `ProjectWalker-<v>.zip` (one
  folder; what the Windows updater takes), `ProjectWalker-Linux.tar.gz` (folder `ProjectWalker`, binary `walker`) and
  `install-linux.sh` (`~/.local/share/projectwalker`, command `projectwalker`). `update::start()` at launch (not for
  screenshot runs unless `WALKER_UPDATE_API` is set); the menu waits behind `forcedUpdateScreen` while it checks (up to
  8 s) or fetches, then restarts into the new version. Env `WALKER_NO_UPDATE`, `WALKER_UPDATE_API=<url of a release
  JSON>` (testing), `WALKER_PORTABLE` (no Documents folder), install script `WALKER_FROM`, `WALKER_GITHUB_API/WEB`.
  Player files: `paths.cpp` Documents/OAB Foundry/Project Walker/Designs (old `designs/` next to the game moved over).
  Tested here: the Linux in-game update (0.1.0 -> a fake 0.1.1 from a local server, restarted into it), install script
  install / --update / --uninstall. The Windows side is PolyGun's tested code with names changed, not run here (no Wine).
  The icon (`tools/make_icon.py` -> assets/logo/walker.ico/.png) is a placeholder.
- Each version bump makes a public release that every player's copy updates to: only raise it when the owner wants a
  release out, and add a short CHANGELOG.md section (in game terms) first.
