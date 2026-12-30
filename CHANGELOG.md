# Changelog

## Unreleased

- **Shotgun** (a new weapon, D-pad left and right, after the Submachine gun, or the key after 0): a black pump-action with a black pack for third person. One shot is 7 pellets that spread, so it hits hard close up and can hit several enemies. After each shot it is pumped, and the empty shell flies out. D-pad up or the right mouse button held zooms it a little. With Brutal Mario it fires tracers with a big muzzle flash, leaves bodies as the Submachine gun does, and has a shotgun's sound, its pump moving with it; without Brutal Mario, with its bullets and rockets Off or its sound volume at 0, it has the water's sound. With Weapons picked up in each level on, 50 coins give it. New settings: Shotgun on (On), Keyboard key for the Shotgun (the key after 0), distance from the camera (50), zoom (55), fire rate (10 tenths of a second), pellets per shot (7), spread (100 percent), range (40 metres), push (300 percent), shots to defeat (1), water per shot (24), hit size (100 percent), blob size (40 percent) and goop it cleans (100 percent).
- **Chainsaw** (a new weapon, D-pad left and right or key 0): hold R (RT) to rev it and saw whatever is right in front of Mario. An enemy sawn through is cut in half: the halves fall, topple over and lie there for a while before they fade and the enemy counts as defeated. Across from the ground, top to bottom in a jump. It needs no water. With Brutal Mario, blood sprays while you saw and the halves bleed. New settings: Chainsaw on, Keyboard key for the Chainsaw (0), Chainsaw time to cut an enemy in half (4 tenths of a second), Chainsaw halves lie there (5 seconds, 0 for none), Chainsaw volume. Cutting in half needs the newest of Allebale's game builds; on others the enemy is defeated whole.
- **Punches and kicks:** Y punches, punches again, then kicks, as in Super Mario 64, and is a jump kick in the air. While that is on, Y does nothing else; turn "Y punches and kicks" off to look around and aim with Y again. B stays as the game has it. One punch defeats a small enemy. New settings: Mario can punch and kick enemies (On), Y punches and kicks (On), Punches and kicks as in Super Mario 64, with no enemy there too (On), Punches and kicks to defeat an enemy (1), Punch and kick push (100 percent).
- **Other mods' enemies:** shots, the Bazooka's burst and the fire and electric goop now reach enemies another mod makes itself, such as Christmas Additions' gingerbread men, gnomes, bauble Bob-ombs, toys, Spinies, Lakitu and Krampus (with Christmas Additions 1.20.0). Any mod can take part: see `src/others.h`.
- **Colour Help:** burning and electric goop take the colours chosen in the Colour Help mod.
- **Brutal Mario: the Rifle leaves a body:** a Rifle kill has its top blown off, and the rest rolls away and bursts after Brutal Mario's "Rolling corpses burst after this many seconds", as the Submachine gun's do.
- **Submachine gun range** (setting, metres, 30 as it was): how far its shots reach and hit, from 5 to 600 metres.
- **Zoom with the right mouse button:** holding it zooms the Rifle (as D-pad up does, sniper scope and all) and now the Submachine gun too, which zooms less: it has a red dot sight (a 3D model in its blue) on its top in place of its carrying handle, with the First Person crosshair in its glass, and zoomed the whole gun comes up into the middle of the view, aimed down the sight (the First Person crosshair in its glass), the tracers and the flash from its muzzle there. Let go and the zoom ends. While it zooms, the right click doesn't dive. New settings: Right mouse button held zooms the Rifle and the Submachine gun (On), Submachine gun zoom (45), Submachine gun red dot sight while zoomed (On). D-pad up zooms the Submachine gun too.
- **With Brutal Mario loaded:** a Submachine gun kill becomes a corpse Brutal Mario rolls about (on a game that can hold one still), every shot that reaches an enemy leaves a bullet hole, and characters can be shot (Brutal Mario kills them and makes them ghosts).
- **With Brutal Mario loaded:** a Rifle or Bazooka shot (two from the Submachine gun) defeats an enemy, and the Bazooka's bursts at once (Brutal Mario is told), the Rifle and Submachine gun play gunshot sounds and the Bazooka's burst a rocket explosion (Allebale's recordings, at Brutal Mario's sound volume), and an enemy thrown against a wall and defeated there bursts into gore.
- **Bullets and rockets with Brutal Mario** (its setting FLUDD Weapons fire bullets and rockets, not water): the Rifle and Submachine gun fire bullets, seen as tracers with a muzzle flash and a spark where they hit, and the Bazooka fires a rocket trailing smoke that explodes in fire and smoke. They hit as before and still use FLUDD's water. Goop weapons and the Portal gun are unchanged.
- **Portal gun** (a new weapon, D-pad left and right or key 9): left click or RT (R) fires the blue portal, right click or LT (L) the orange one, onto the wall, floor or ceiling you aim at (while it is out the clicks don't jump or dive and L doesn't aim over the shoulder; the clicks need the newest game). Walk, jump or fall into one and you come out of the other, your speed turned with you, so falling into a floor portal from high up flings you out of a wall one. Hold D-pad up to close both. Each shot has its own laser sound, and coming out of the blue and the orange portal each have their own sound. Black goop's speed goes through the portals with you. So does a rocket jump's. In first person (First Person 1.3.3 or newer) you come out looking away from the portal. In third person Mario faces out of the portal with the camera turned behind him (on a game too old for that he keeps facing the way he went in). No fall damage for 5 seconds after coming out of a portal. Portal entry size: make portals easier to go into when you are fast (Settings, FLUDD Weapons). FLUDD's water, the goop, the guns' water bullets and the bazooka's balloon go through the portals too; a shot aimed at a portal goes on through it. Characters and enemies fall into floor portals and walk into wall ones too (Characters and enemies go through portals too, on by default). So do thrown fruit and other moving things (Thrown fruit and other moving things go through portals too, on by default). Spawn a test cube (Settings, FLUDD Weapons): it falls, can be pushed and goes through the portals. The Portal gun dresses FLUDD in a white shell look (Portal gun in a white shell look, on by default). A sign in the middle of the screen shows which portals are open. It needs no water. With Weapons picked up in each level on, a blue coin gives it (or 75 coins, or a 1-Up). New settings: Portal gun on, Keyboard key for the Portal gun (9).
- **Carried rockets fly to the middle of the screen** (setting, On): the bottle rockets FLUDD carries on its nozzle (Pinna Park's roller coaster, Super Mario Eclipse's Warship Island and Mario's dream) went the way the nozzle's model happened to point, with Mario's speed and their fall pulling them aside. Now each one is aimed, as it is fired, at what the middle of the screen shows, its fall counted in.
- **3D Grass on every Remastered build:** goop found Remastered's grass only where it sat two places after the game's own tables; on a Remastered build with mod API 1.9 (custom levels, parts, bodies) it is further on, and pressing and burning the grass did nothing. It is now looked for by its mark wherever it is. Other games are as before.
- **No wall bumps (setting, off by default):** flying into a wall fast in the air no longer knocks Mario back off it, dazed; he slides on along the wall instead. The wall slide you wall jump from stays as it was.

## 1.4.1

- **Back in, from the 1.3.1 and 1.3.2 pre-releases** (1.4.0 left them out by mistake): shooter aim in
  third person (hold L: over-the-shoulder camera, crosshair, mouse aim, its settings), Coin Magnet, the
  rocket jump controller button, goop on 3D Grass, and Mario turning and diving properly while aiming.
- **Ice goop without another mod:** a setting, Black goop or ice goop (Ice goop by default).
- **New Recommended settings:** ice goop, third-person rocket jumps on, no health cost for rocket jumps, goop leaves 3D Grass alone.

## 1.4.0

- **Stable game:** built with the final mod SDK 1.8.0, for the stable game (launcher Stable 1.2.0 and newer). No more pre-release, and no rebuild warning.

- **Ice goop:** black goop can turn to ice when another mod asks for it (the Christmas Additions mod
  does): white-blue ice instead of black, just as slippery and fast, and enemies it touches freeze
  solid where they stand, pale blue, before they are defeated. Mods ask through the
  `fludd-weapons.goop` service (`set_ice`).

## 1.3.0 (pre-release)

Needs the launcher's Beta build of the game (Mod API 1.8 beta 2 or newer). On the stable game, use 1.0.3.

### The big change

- **The weapons now live entirely in this mod.** The game no longer has weapons of its own, so
  every weapon's shots, hits, models, sounds and effects are the mod's, built on the mod API's
  general tools (water drops, actors, models, FLUDD's pose).
- **Recommended settings preset:** a Settings preset row, Recommended (every default, from
  Allebale's tested values) or Custom.

### New weapons

- **Fire goop:** burns enemies and characters standing in it, and throws enemies into nearby fire.
- **Electric goop:** shocks enemies and characters standing in it.
- **Black goop:** slippery goop Mario runs fast through, with turning in the air after a jump off it.
- Goop settings: puddle size, water use, goop on walls, burns or shocks before a defeat, hurting
  friendly characters, and goop quality from Very low to Very high (Medium by default).

### Weapons and controls

- Each weapon can be turned off (skipped by the D-pad and its key).
- A keyboard key for each weapon (1 to 9 and 0, or none).
- Split-screen co-op: each player chooses and fires their own weapon, and their shots, pushes and
  goop are their own, seen right in both views.

### Bazooka

- Rocket jumps: strength 130 percent, a key to throw enemies up (height setting), no rocket jump
  damage when a key shot hits an enemy (on), enemies popped in the air, and self-damage can now
  take your last health.
- Air shots defeat enemies (setting, off), fire rate 0.8 s, burst size 130 percent, third person
  push and burst size up to 1000 percent.
- New setting: **Bazooka leaves graffiti symbols for FLUDD in third person** (on).

### Hits and bosses

- Bosses take hits: Proto Piranha, Petey Piranha, Phantamanta, Gooper Blooper's teeth, Chain Chomp
  and Shadow Mario (every Rifle and SMG shot at him hits).
- Rifle and SMG shots give the game's own water hit when they reach their target; FLUDD's own
  spray can defeat enemies (setting).
- Characters' goop, hiding pictures, fruit, balls and graffiti all react to the weapons.

### Fixes

- No shots or weapon models in a stage's opening, cutscenes or talks.
- Weapon models no longer float in the air after a graffiti portal.
- The Rifle's scope is drawn under the HUD.
- No grey water puddles under goop, and less slowdown with goop around.
- Loading a save state goes straight back into play.

## 1.0.3

The Bazooka's burst and push and the Rifle's blob for first and third person, the empty click and
filling up in water, the roller coaster, choosing under the sea.
