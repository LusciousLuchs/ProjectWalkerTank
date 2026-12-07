# Project Walker

A mech prototype on the same stack as PolyGun (C++17, raylib, Dear ImGui, CMake, the same core / app / ui layering).
Pick one of five world powers, design a walker in the workshop, then take it into a skirmish against another faction.

## Play

- **Windows:** download `ProjectWalker-windows.zip` from the latest release (or the build artefact), unzip, run `walker.exe`.
- **Build it yourself:** see *Building* below.

### Controls (battle)

| Key | Action |
|---|---|
| W A S D | walk (relative to where your torso faces) |
| Mouse | aim; the torso turns toward the crosshair at its own turn rate |
| Left click / Space | fire weapon group 1 |
| Right click | fire weapon group 2 |
| Q | orbital strike on the crosshair (Brussels Pact only) |
| E | bomber run over the crosshair (Brussels Pact only) |
| Esc | pause |

In the workshop, drag with the left mouse button to orbit the mech and use the wheel to zoom.

## What is in the prototype

- **Five factions**, each with its own technology profile, livery, signature weapon and lore (see the Codex in-game):
  - **The Tianxia Compact** ("all under heaven"): the Asian states under the Chinese banner, with North Korea, Mongolia, Russia and Iran.
    Strong shields, weak armour, strong missiles, the strongest cannons, and the only railguns in the world.
  - **The Brussels Pact** (what is left of NATO, run from its old headquarters in Brussels): strong shields,
    weak armour, strong missiles, middle-of-the-road cannons, plus **orbital strikes** and **air support**.
  - **The Confederación de Gran Colombia**: South America conquered under Argentina and Chile, named after Bolívar's Gran Colombia. Strongest cannons and
    energy weapons, weak armour and shields. The glass cannon.
  - **The Sankofa League** (Africa) and **Tahaluf Alhilal**: strong armour, weak shields, weak energy weapons, the strongest
    missiles and rockets. They are cheaper, so with equal budgets they field more walkers; the Sankofa League is the lowest tech
    of the five and by far the cheapest (5 walkers where most field 3). Each has one quirk of its own:
    Sankofa field crews slowly repair armour mid-fight; Tahaluf reactors explode when a walker dies and their walkers run cool.
- **Walker frames: legs and size are separate choices**, in any combination (a super-heavy biped, a light octopod):
  - **Legs** (2, 3, 4, 6 or 8): fewer legs are faster and more agile; more legs carry more weight, hold the guns
    steadier (tighter spread) and add hardpoints on a longer back (6 legs +1, 8 legs +2), but are slower and turn worse.
  - **Size** (light, medium, heavy, super-heavy): sets tonnage, armour, structure, reactor, cooling and the hardpoints.
- **The workshop**: chassis; a weapon on each hardpoint (small / medium / large slots; a bigger slot takes a smaller gun)
  in two fire groups; armour tier, reactor, shield generator, heat sinks; hull shape, cockpit, leg style, armour plating,
  ten detail parts, three paint colours, five patterns, emblems and a hull number. Live stats: load, speed, shields,
  armour, structure, firepower, range, power and heat, with warnings. Designs save as JSON in `designs/`.
- **17 weapons**: machine guns, autocannons, scatter cannons, lasers, railguns, rockets, guided missiles, a howitzer,
  plus each faction's signature weapon.
- **Combat**: shields soak damage first and recharge out of fire (lasers strip them fast, bullets and railguns glance off);
  directional armour (hits from behind hurt more); structure damage knocks out weapons and slows the mech; heat and
  overheating; reactor power limits fire rate; AI walkers keep their preferred range, strafe, use cover and lead their shots.
- **Procedural low-poly look**: every mech is built from its design. Legs walk with a real stepping gait and two-bone IK,
  so 2, 3, 4, 6 and 8 legs all move properly.

Balance is tunable in one place: the faction tables in `src/core/factions.cpp` and the chassis and weapon tables in
`src/core/mech.cpp`. `walker_balance` plays 40 one-on-one fights for every pair of factions and prints the win rates.

## Building

```
cmake -S . -B build && cmake --build build -j && ./build/walker_tests      # headless core and tests (Linux)
cmake -S . -B build -DWALKER_NATIVE_APP=ON && cmake --build build -j        # the game, natively on Linux (X11)
cmake -S . -B build-win -DCMAKE_TOOLCHAIN_FILE=cmake-mingw-toolchain.cmake && cmake --build build-win -j   # Windows .exe from Linux (MinGW-w64)
```

Screenshots without a display: `xvfb-run walker --scene battle --demo --faction 2 --legs 3 --size 2 --frames 600 --shot out.png`
(`--scene menu|pick|codex|hangar|setup|battle`, `--legs L`, `--size S`, `--enemy F`, `--count N`, `--seed S`, `--window WxH`).

## Source layout

```
src/core/   the game with no graphics. The tests use this layer alone.
  factions.*  the five powers: technology multipliers, traits, lore, liveries
  mech.*      frames (leg layouts x sizes), weapons, designs, stats, auto-generated enemy designs, JSON
  sim.*       the battle: movement, shields and armour, projectiles, AI, orbital and air strikes
src/app/    raylib
  draw3d.*    flat-shaded low-poly primitives with a transform stack
  mechgfx.*   building a mech from its design; the walking gait and leg IK
  game.*      screens, cameras, effects, the battle view
src/ui/     Dear ImGui: menu, faction pick, codex, workshop, deployment, battle HUD
src/main.cpp
tests/      core tests and the balance sweep
```
