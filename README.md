# Project Walker

A mech prototype on the same stack as PolyGun (C++17, raylib, Dear ImGui, CMake, the same core / app / ui layering).
Pick one of six world powers, design a walker in the workshop, and fight: a campaign with research and operations, or a sandbox with everything unlocked.

## Play

- **Windows 10/11:** download `ProjectWalker-Setup.exe` from the [latest release](https://github.com/LusciousLuchs/ProjectWalkerTank/releases/latest)
  and run it (no administrator rights needed; Windows may warn that it's unsigned: More info > Run anyway). Or take the
  zip, unzip it anywhere and run `walker.exe`.
- **Linux (64-bit):** `curl -fsSL https://github.com/LusciousLuchs/ProjectWalkerTank/releases/latest/download/install-linux.sh | bash`,
  then `projectwalker` (or the app menu). `projectwalker --uninstall` removes it.
- **Updates:** the game updates itself each time it starts (as PolyGun does). Saved designs live in
  Documents/OAB Foundry/Project Walker/Designs and are never touched by installing, updating or uninstalling.
- **Build it yourself:** see *Building* below.

### Controls (battle)

| Key | Action |
|---|---|
| W A S D | walk (relative to where your torso faces) |
| Mouse | aim; the torso turns toward the crosshair at its own turn rate |
| Left click / Space | fire weapon group 1 |
| Right click | fire weapon group 2 |
| Esc | pause |

In the workshop, drag with the left mouse button to orbit the mech and use the wheel to zoom.

## What is in the prototype

The design follows the owner's workbook (`Project_Walker_Complete_Design.xlsx`, Dec 2026). Numbers, operation briefs
and the research costs are placeholders: the workbook leaves them open.

- **Two modes:**
  - **Campaign:** pick one of six factions. You start with a biped and the basic tier-1 kit. Win operations on your
    faction's four fronts (twelve operations) to earn research points, and research new walker classes, weapons and
    shield generators across four tiers. The enemy's technology keeps pace with yours. Saves go in
    Documents/OAB Foundry/Project Walker/Campaigns (one per faction).
  - **Sandbox:** straight into the workshop: every frame and every weapon, any mix. Who you fight as (colours and
    battle trait) is optional, in the workshop's top bar. Choose the enemy, a second enemy for a three-way
    battle, tanks, infantry, stealth helicopters and stealth fighters, and the hold objective.
- **Settings** (main menu and pause menu): window or full screen, size, vertical sync, frame rate limit, graphics
  engine, quality, interface size (automatic: bigger on bigger screens), mouse sensitivity, invert, field of view.
  Saved in Documents/OAB Foundry/Project Walker/settings.json. F11 switches full screen. The main menu links to the
  OAB Discord. Buttons blip and chirp (master and interface volume in Settings).
- **Six factions, all hostile to one another** (see the Codex in-game). Each has its own equipment and a battle trait:
  - **The Tianxia Compact** (China, North Korea, Mongolia, Russia): electronic warfare. They only show on enemy sensors
    within 160 m or just after they fire, and missiles aimed at them steer badly. 125 mm cannons.
  - **Tahaluf Alhilal** (the Middle East, the Alliance of the Crescent): missiles. Only they build the Saqr (Falcon)
    ATGM, and later the Saqr salvo launcher.
  - **The Brussels Pact** (US, Britain, France, Germany, Poland): information. Every enemy is on the map for the first
    30 seconds. The R-30 rotary cannon from the start, 105/120 mm cannons, the Lance advanced laser.
  - **The Sankofa League** (Africa): fire and heat. Incendiary rockets that set the ground alight, thermite batteries,
    and late on a plasma projector. Walkers standing in fire burn and heat up.
  - **The Confederación de Gran Colombia** (South America): kinetic weapons. No lasers or plasma; the 60 mm gun at
    tier 2 and the only railguns (experimental at tier 3, advanced at tier 4).
  - **The Grand Empire of the Rising Sun** (Japan, South Korea, Oceania): shields a tier before everyone else and the
    Bulwark shield array (tier 3) and the Kagami mirror array (tier 4, lasers and plasma glance off it): the most
    advanced shields of any power. The Type 25 chain gun at tier 1, 105/120 mm cannons.
- **Walker classes:** biped, tripod, quadruped, hexapod and octopod, researched in that order by every faction. Leg
  count and size (light, medium, heavy, super-heavy) are separate choices in any combination.
  - **Legs** (2, 3, 4, 6 or 8): fewer legs are faster and more agile; more legs carry more weight, hold the guns
    steadier (tighter spread) and add hardpoints on a longer back (6 legs +1, 8 legs +2), but are slower and turn worse.
  - **Size** (light, medium, heavy, super-heavy): sets tonnage, armour, structure, reactor, cooling and the hardpoints.
- **Equipment by tier:** tier 1 for everyone: machine guns, autocannons, unguided rockets, ATGMs, a SAM launcher
  (shoots down aircraft), grenade launchers and a melee ram. Tier 2: tank cannons and mortars. Tier 3: lasers
  (everyone but Gran Colombia), railguns (Gran Colombia only), artillery. Tier 4: the factions' advanced weapons.
- **Anti-air gets better with each tier** (all factions): SAM launcher (T1, aircraft often beat it with flares), 35 mm
  flak cannon (T2, dual-purpose: air bursts at aircraft with no lock to decoy, armour-piercing shells at walkers and
  tanks), advanced SAM (T3, seeker sees stealth aircraft at 250 m and is
  harder to decoy) and the long-range SAM battery (T4, 900 m, sees stealth at 500 m, rarely decoyed).
  `walker_balance aa` measures each against one helicopter and one jet.
- **The workshop**: a weapon on each hardpoint (small / medium / large slots; a bigger slot takes a smaller gun) in two
  fire groups; armour tier, reactor, shield generator, heat sinks; hull shape, cockpit, leg style, armour plating, ten
  detail parts, three paint colours, five patterns, emblems and a hull number. Live stats with warnings. In the
  campaign it only offers what you have researched. Designs save as JSON in Documents/OAB Foundry/Project Walker/Designs.
- **Shape the hull like in Sprocket** (the workshop's Hull tab): pick corners or plates and drag the coloured arrows,
  push the front or back plate out into a new section, cut rings and edges in, mirror both sides, undo and redo (Ctrl+Z,
  Ctrl+Y). Every plate has its own thickness: plates weigh their area times thickness, armour comes from how thick they
  are, and a hull too small inside starves the reactor. Weapons go where you click on the hull. (Next: legs you shape
  yourself, then shots that bounce or go through depending on where and at what angle they hit.)
- **Battles:** destroy the enemy; hold the ground (90 seconds in the zone in the middle with no enemy in it); or a
  three-way battle where two enemies fight you and each other.
- **Support units** (enemy NPCs; only walkers are player-controlled, and victory counts enemy walkers): older main
  battle tanks (heavy armour, a slow-turning 900 m/s gun), infantry squads (rifles; every other squad has an ATGM team;
  a walker crushes them underfoot), stealth helicopters (stand off at 300 m and fire ATGM pairs) and stealth fighters
  (fast attack runs with missile pairs). Stealth aircraft show on sensors only close in (helicopter 150 m, fighter
  110 m) or for 3 s after they fire. Campaign operations bring more of them front by front: tanks and infantry from the
  start, helicopters from the second front, fighters from the second half. Sensors: you only see enemies within 320 m (the radar and the markers).
- **Combat**: shields soak damage first and recharge out of fire (lasers strip them fast, bullets and railguns glance off);
  directional armour (hits from behind hurt more); structure damage knocks out weapons and slows the walker; heat and
  overheating; reactor power limits fire rate; AI walkers keep their preferred range, strafe, use cover, lead their
  shots, and hunt for enemies they can't see.
- **Procedural low-poly look**: every mech is built from its design. Legs walk with a real stepping gait and two-bone IK,
  so 2, 3, 4, 6 and 8 legs all move properly.

Balance is tunable in one place: the faction tables in `src/core/factions.cpp` and the chassis and weapon tables in
`src/core/mech.cpp`; research and operations in `src/core/campaign.cpp`. `walker_balance` plays 40 one-on-one fights for
every pair of factions and prints the win rates (full faction kit); `walker_balance 1` (to 4) uses only what each faction
has researched by that tier.

## Building

```
cmake -S . -B build && cmake --build build -j && ./build/walker_tests      # headless core and tests (Linux)
cmake -S . -B build -DWALKER_NATIVE_APP=ON && cmake --build build -j        # the game, natively on Linux (X11; Vulkan via bgfx, -DWALKER_BGFX=OFF for plain OpenGL)
cmake -S . -B build-win -DCMAKE_TOOLCHAIN_FILE=cmake-mingw-toolchain.cmake && cmake --build build-win -j   # Windows .exe from Linux (MinGW-w64)
```

Screenshots without a display: `xvfb-run walker --scene battle --demo --faction 2 --legs 3 --size 2 --frames 600 --shot out.png`
(`--scene menu|pick|codex|hangar|setup|battle`, `--legs L`, `--size S`, `--enemy F`, `--count N`, `--seed S`, `--window WxH`).

## Releases

The version is set in one place, `project(ProjectWalker VERSION x.y.z)` and `WALKER_STAGE` in CMakeLists.txt. Raising it
and pushing to main runs `.github/workflows/release.yml`: tests, the Windows zip and installer (`tools/make_windows_zip.sh`,
`tools/make_installer.sh`, `installer/walker.nsi`), the Linux package (`tools/make_linux_package.sh`) and
`installer/install-linux.sh`, published as a public GitHub release with the newest section of CHANGELOG.md as its notes.
Installed copies find it through `src/app/updater.cpp` and update themselves.

## Source layout

```
src/core/   the game with no graphics. The tests use this layer alone.
  factions.*  the six powers: traits, theatres, lore, liveries (technology multipliers all neutral for now)
  mech.*      frames (leg layouts x sizes), weapons (tiers, who builds them), designs, stats, enemy designs, JSON
  campaign.*  research tree, operations, the player's campaign and its save file
  sim.*       the battle: movement, sensors, shields and armour, projectiles, fires, support units (tanks, infantry, aircraft), objectives, AI
src/app/    raylib
  draw3d.*    flat-shaded low-poly primitives with a transform stack
  mechgfx.*   building a mech from its design; the walking gait and leg IK
  game.*      screens, cameras, effects, the battle view
  updater.*   the self-updater (from PolyGun): GitHub releases, WinHTTP + zip on Windows, curl + tar on Linux
  paths.*     the player's folder in Documents
src/ui/     Dear ImGui: menu, campaign (sides, operations, research), settings, codex, workshop, deployment, battle HUD
src/main.cpp
tests/      core tests and the balance sweep
```
