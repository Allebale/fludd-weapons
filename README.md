# FLUDD Weapons

A mod for the Super Mario Sunshine PC port: FLUDD fires a Rifle, a Submachine gun or a Bazooka.

- D-pad left and right choose the weapon, R fires.
- D-pad up zooms the Rifle, with a sniper scope.
- The Bazooka's burst throws enemies and fruit, and rocket jumps you in first person while you hold Left Ctrl or Left Shift, as Team Fortress 2's crouch (or always, or never, in the settings).
- Long range, Shadow Mario difficulty and every weapon's numbers are in the mod's settings.
- Weapons made for bosses (a setting): Proto Piranha, Petey Piranha, Big Chain Chomp, Phantamanta
  and Eely-Mouth's teeth take a set number of Rifle, Submachine gun and Bazooka shots.
- The Rifle aims itself at the enemy nearest the middle of the view.
- The Bazooka's burst cleans a large area of goop; how much goop each weapon cleans, and the
  Bazooka's goop area, are settings.
- Friendly characters covered in goop wash clean in 1 Bazooka shot, 2 Rifle shots or 42 Submachine
  gun shots.
- A Bazooka hit on an enemy already in the air pushes it forward, not up (a setting).
- The Bazooka's shot seen flying: a streak of water, or a small or big green water balloon that
  bursts where it lands (a setting).
- Each rocket jump costs Mario 1 health, as in Team Fortress 2, and he cries out (settings, on by
  default). With rocket jumps on, an enemy the Bazooka defeats drops a heart beside its coin: 1
  health back.
- Weapons off on Pinna Park's roller coaster (its own rockets); FLUDD's jet pack under the sea.

- The goop weapons: fire, electric and black goop out of FLUDD, puddles and wall goop where it lands.
- The Portal gun (`src/portals.h`): left click fires the blue portal and right click the orange one (a game
  with the mouse's buttons as keys; the clicks then no jump or dive); R fires a blue then an orange portal onto the wall, floor or ceiling aimed
  at (first person: the view's aim; holding L: the crosshair; else the middle of the screen). Mario going into
  one comes out of the other with his speed turned with him. D-pad up: the other colour next; held: both
  closed. The portals are glowing ovals: there is no view through them.

All of it is this mod's own, built on the mod API's general tools (API 1.8: `api->water`,
`api->actor`, `api->models`, `held_fludd->pose`), so it needs a game with them; the game itself has
no weapons. Works with the [First Person mod](https://github.com/Allebale/sms-first-person-mod) for
the weapons held in view.

## Install

Unzip the release into the game's `mods` folder.

## Build

```
cmake -S . -B build -A x64 -DSMS_MODS_OUT=C:/path/to/the/game/mods
cmake --build build --config Release
```

The SDK is the copy in `sdk/` (Chase's mod SDK with `api->held_fludd`, from Allebale's SDK fork).
