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
- Design the mech, detail it, attach weapons; fight other mechs. "This game is about making mechs and then fighting
  them": favour design freedom in the workshop.
- Walker frames: 2, 3, 4, 6 or 8 legs. The owner: "leg count isn't the only determining factor for weight and size":
  legs and size (light / medium / heavy / super-heavy) are separate choices in any combination (mech.cpp LEGS x SIZES).
- **Sprocket-style designer (the owner, Dec 2026: "build the mech like in Sprocket", "using some of the stuff from
  PolyGun, optimize this around player designing mechs"; planned, after the graphics overhaul, which the owner chose to
  finish first).** The owner's choices: the hull is shaped freely (PolyGun-style face/corner editing) with a thickness
  per plate, and **angles matter in combat** (where a shot lands and at what angle decides bounce or penetration; thin
  spots are real weak points). Legs: **2 to 4 joints each**, placed on the hull by the player; the player **shapes**
  them (segments, lengths, bend directions, limits, foot) and the game works out the walk, which the player **tunes**
  (stride, step height, lift, gait order). Leg counts stay **2, 3, 4, 6 or 8**.
  **Phase 1 done (Dec 2026): the hull.** `core/hull.*` (`HullShape`: rings x corners, a thickness per plate, mirror
  twins found by position, extrude/cut/remove, raycast, JSON), `MechDesign::hull` (empty: the frame's own hull in
  `hullStyle` with `TIER_MM[armorTier]` plates via `hullOf`) and `hpPlace` (`hardpointOf`; sim muzzles use it),
  `app/hulledit.*` (the Hull tab: pick, arrows, undo; the walker stands still and the camera looks at the hull).
  Stats for a shaped hull: armour mass = frame armorMass x plate volume / (frame box area x 45 mm); armour points =
  frame armour x (average mm / 45)^0.92; reactor x min(1, volume / half the frame box). A box at 45 mm equals standard
  plating (tested). Still to do: phase 2 legs (task), phase 3 angle-based hits (the battle still uses the frame's
  hit cylinder and an armour pool). Screenshots: `--scene hangar --hull 0..3`.
- **The design workbook is the basis for everything in the campaign** (the owner, Dec 2026:
  `Project_Walker_Complete_Design.xlsx`; summarised in src/core/factions.hpp and the README). In short: Campaign
  (pick one of six factions, research, operations; Supreme Commander inspiration) and Sandbox (everything unlocked,
  unrestricted mixing). All six factions are hostile; no allies. Only walkers are player-controlled; aircraft and
  infantry may appear as NPCs (sim `Unit`: old main battle tanks, infantry squads, stealth ATGM helicopters, stealth
  fighters; the owner, Dec 2026: "as tiers go up, the AA weaponry also improves": SAM T1, flak T2 (dual-purpose, the owner: "also DP as anti-mech and
  anti-armor": AP shells at ground targets, `FLAK_GROUND_MUL`), advanced SAM T3,
  long-range SAM T4, `walker_balance aa`). Every faction starts with a biped; no faction leg
  restrictions; classes biped > tripod > quadruped > hexapod > octopod researched by all. Enemy progression keeps pace
  with the player's. Tier 1 kit for all: autocannons (35 mm), rockets, SAM (every walker can carry one), ATGM, MG,
  grenade launchers, melee; tier 2 tank cannons; tier 3 railguns (Gran Colombia only) and lasers (all but GC).
  Historical names in the workbook are visual inspiration only.
- **Open in the workbook (placeholders in the code, ask before treating as settled):** every number, the number of tiers
  (4, provisional), campaign stories and mission structure (12 operations per faction, 3 per front, is ours), Tianxia's
  endgame, Pact laser timing (we put the Lance at tier 4), the Empire's starter (25 mm chain gun) and shield timing
  (tier 2), Hawaii, Gran Colombia charged shot vs shields, Sankofa thermal values and their tier 3 (thermite is ours),
  Tahaluf tier 4 (the Saqr salvo is ours), artillery tier (we put mortars at 2, the howitzer at 3), research costs.
- Faction names (the owner's choices): **The Brussels Pact** ("Pact"), **The Tianxia Compact** ("Tianxia"),
  **Confederación de Gran Colombia** ("Gran Colombia"), **The Sankofa League** ("Sankofa"), **Tahaluf Alhilal**
  ("Tahaluf"; the owner kept this name over the workbook's "T'khalif al Hilal"; tagline "The Alliance of the Crescent"), **The Grand Empire of the Rising Sun** ("Empire", from the workbook).
- Parked earlier owner calls (from before the workbook and the reset): the Sankofa League as the lowest tech and cheapest
  faction. Ask before bringing it back.
- Faction traits in battle (factions.hpp `Trait`): Pact recon (all enemies on sensors for the first 30 s); Tianxia
  jamming (seen only within 160 m or 2.5 s after firing; missiles at them steer at half rate); Sankofa fires (walkers of
  other teams inside burn and heat; fires don't stack); Gran Colombia kinetic only; Tahaluf missiles; Empire shields.
- **The Empire has the most advanced shields** (the owner, Dec 2026): at every tier from 2 its best shield outclasses
  anyone else's: standard at tier 2 (others tier 3), the Bulwark array at tier 3, the Kagami mirror array at tier 4
  (ours: Bulwark capacity, recharges sooner and faster, lasers and plasma glance off it, `MechStats::shieldMirror`;
  numbers are placeholders). Both arrays are Empire-only in the campaign; the sandbox mixes freely.

- **Godot port (the owner, Dec 2026: "can we port this to Godot"; chose "port now").** Godot 4: the rules
  (`src/core`: battle, mechs, hull, campaign, factions) stay C++ as a GDExtension; screens, visuals and sound are rebuilt
  in Godot. The legs designer (phase 2) and the sound design are built in Godot, after the port.
  Layout: `gdext/` (the extension: `WalkerRules` static calls into core, `WalkerMech` a MeshInstance3D that walks a
  design; register.cpp), `godot/` (the Godot 4.7 project: `walker.gdextension`, scenes, scripts, `shaders/walker.gdshader`
  which reads g3's material code). The 3D models are not redrawn: draw3d/mechgfx/unitgfx compile with `WALKER_G3_SINK`
  (g3 collects triangles instead of calling rlgl) and `gdext/convert.cpp` turns them into an ArrayMesh each frame
  (winding flipped for Godot). Build: `cmake -S . -B build-gd -DWALKER_GODOT=ON` (godot-cpp 10.0.0-stable by
  FetchContent, `FETCHCONTENT_SOURCE_DIR_GODOTCPP` for a local copy; API 4.7) then `cmake --build build-gd --target
  walker_gd` -> `godot/bin/libwalker.linux.x86_64.so`. Run: `godot --path godot`; screenshots: `godot --path godot
  --resolution 1440x810 -- --shot out.png --frames 30 [--scene menu|workshop|battle|campaign|hub|codex ...]` under xvfb
  (Vulkan on lavapipe). Windows: `cmake -S . -B build-gd-win -DCMAKE_TOOLCHAIN_FILE=cmake-mingw-toolchain.cmake
  -DWALKER_GODOT=ON -DCMAKE_BUILD_TYPE=Release` + `--target walker_gd` -> `godot/bin/libwalker.windows.x86_64.dll`
  (needs only KERNEL32/msvcrt), then `godot --headless --path godot --export-release "Windows Desktop"
  ../out/godot-win/ProjectWalker.exe` (export_presets.cfg; templates 4.7.2 in ~/.local/share/godot/export_templates;
  the exe embeds the game, the DLL sits next to it). Same with "Linux" for a Linux build (tested: the exported game runs).
  Never rebuild the .so while Godot runs (it hangs). Still to port: the Hull tab's shape editor, sounds.
- **Sound design (the owner, Dec 2026: "the sound design is kind of just non-existent").** Direction: **mixed by
  faction** (each power sounds different, e.g. Sankofa rough and diesel, Empire clean and electric, Pact rugged
  hardware). Source: **free-for-commercial-use licensed libraries** (CC0 and similar), layered and processed per
  weapon and walker, with credits in the game. The synthesised button sounds (`app/uisound.*`) are placeholders.

**Balance reset (Dec 2026, the owner: "we're gonna change up the balance, so remove all strengths and weaknesses for
now").** Every faction has the neutral TechProfile (all x1, no field repairs, no exploding reactors, no orbital or air
support). Factions differ only by equipment and trait. The old numbers are in commit adf5f72; `BattleConfig::supportForAll`
keeps the orbital test running. Measure with `walker_balance` (full kit) and `walker_balance 1`..`4` (campaign tiers).

## Technical notes
- Coordinates: y up, yaw 0 faces +z, positive yaw turns toward +x. A mech's local +x is its LEFT (hardpoint labels
  follow that), and `PlayerInput::strafe` positive moves toward +x.
- `Battle::step` is deterministic for a given seed and inputs (the tests check this). The app steps it at 120 Hz.
- Teams: 0 the player, 1 the enemy, 2 a second enemy (three-way). `Mech::seenBy` (bit per team) is the fog of war:
  AI targets, missile locks, HUD markers and the radar use it. The campaign hangar filters parts through `Unlocks`
  (sandbox: `all`); `lockedParts` blocks deploying anything not researched. Screenshot scenes: `--scene camppick |
  camphub | research | operation --faction F --op N --tier T`, battle options `--tanks N --infantry N --helis N --jets N
  --hold --three F --pitch P`; `--scene lineup` parks one of each support unit in front of the camera.
- UI: Dear ImGui 1.92 with embedded fonts (`tools/embed_fonts.py` -> src/ui/fonts.inc): Exo 2 for text, Orbitron
  (the unmodified variable font: its licence reserves the name) for titles via `fontText`/`beginPanel`/`title`; scaled
  by `rlImGuiSetContentScale` (our addition to rlImGui: ImGui lays out in a logical screen of pixels / scale, so every
  panel is designed for 1440 x 810 and grows as one; use `ImGui::GetIO().DisplaySize`, never `G.screenW`, for UI layout,
  and `toUi()` for world-to-screen points). Settings (`src/app/settings.*`, `CFG`, settings.json in the player's folder;
  screenshot runs use the defaults); the menu links the OAB Discord (PolyGun's invite). Sandbox skips any faction pick
  (`G.sandboxFaction`, the workshop's "Fight as"). Interface sounds are synthesised at start (`app/uisound.*`: hover
  blip on a new ImGui HoveredId, chirp on a click, `confirm()` for deploy); screenshot runs open no audio device. Cyan glass theme in `uiSetup`, corner brackets on every panel (`decorateWindows`), HUD
  gauges `bar`, weapon rows and radar drawn by hand.
- Rendering (render.cpp, `rnd::`): g3 (draw3d.cpp) emits world-space triangles with normals and a material code in
  the texcoord (u metal, v rough; v>=2 glow; u -1 ground, -2 rock); render.cpp lights them per pixel (GGX sun, 3D
  shadow map with PCF, sky/ground ambient, 8 point lights, height fog, ACES) into an offscreen picture, then SSAO,
  bloom and FXAA to the screen. Frame: `begin, setLights, shadows(casters), beginMain, ... unlit()/lit() for sprites,
  endMain, post`. `WALKER_GFX=low|flat`. Backface culling off. Batch size 12000, clip 0.3/4000 (CMakeLists.txt).
- **Vulkan (the owner, Dec 2026: "just do the Vulkan port").** As in PolyGun: `WALKER_BGFX` (ON by default) replaces
  raylib's drawing layer with `src/gfx2/rlgl_bgfx.cpp` (PolyGun's file; bgfx.cmake v1.172.9657-622 by FetchContent;
  `FETCHCONTENT_SOURCE_DIR_BGFXCMAKE/BX/BIMG/BGFX` for local copies). Engine order: Vulkan, then Direct3D 12 (Windows),
  then OpenGL; env `WALKER_RENDERER=vulkan|d3d12|opengl`; the menu's version line names the engine. Our raylib copy
  already carries PolyGun's `GUNSMITH_BGFX` patches. Every GLSL shader in render.cpp has a `@gfx2:<name>` marker and a
  line-for-line port in `src/gfx2/shaders` (vs_wworld, fs_wlit/wsky/wdepth/wssao/wdown/wup/wpost, world.sh);
  **change both together**, then run `tools/build_shaders.sh <shaderc> <bgfx src>` (shaderc: bgfx.cmake with
  `BGFX_BUILD_TOOLS=ON`, target shaderc) and commit `gen/` (SPIR-V, GLSL 330, DXIL). Rules for the ports: uniforms
  vec4/mat4 only; samplers by fixed slot (`samplerStage`: texture0/srcTex 0, depthTex 1, occTex 2, bloomTex 4,
  shadowMap 7), never a sampler named `texture0` in a post shader (raylib forces it to unit 0); `gl_FragCoord` only in
  `main` (DirectX), no `mat2`, no int bit ops, no HLSL words as names (`lit`, `line`, `point`, `sample`). Measured here
  (lavapipe Vulkan vs the OpenGL build, mean difference out of 255): battle 0.55, demo fight 0.60 (the hangar turns by
  real time, so compared by eye). Screenshots need `mesa-vulkan-drivers` (lavapipe). bgfx's own OpenGL did not start
  under xvfb here (it falls through to Vulkan); the Windows exe is not run here. MinGW needs `CMAKE_SYSTEM_PROCESSOR
  x86_64` in the toolchain (bx's SSE flags). `-DWALKER_BGFX=OFF` builds the plain raylib OpenGL renderer.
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
