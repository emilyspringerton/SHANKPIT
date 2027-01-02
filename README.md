# SHANKPIT Game Architecture Document

**Project page:** https://emilyspringerton.github.io/SHANKPIT/ — built from `site/` and published by
`.github/workflows/pages.yml` on every push to `master` that touches the site or the docs. `site/README.md` has the
pipeline and the one repository setting it needs.

## Current Status (2026-08-26)

CI is green (`ShankPit Factory` #784+) after a real fix: the cutscene system and spatial
audio engine (both real, shipped features) had never been added to the Windows client's hardcoded
mingw build command, so every CI run since build #721 failed with undefined references. Also
fixed: helicopter HUD text was overlapping into unreadable garbage — the real flight physics
(enter/fly/hover) were never actually broken, just unreadable.

**New since**: CTF-with-bots (MODE_CTFB) now randomly picks Voxworld or Oil Tanker instead of
always Oil Tanker; story-mode enemies got real abilities (2 new threat roles, RedGarden-style
squad AI and abilities — graphics stay stubs for now, abilities do not); GOLDENBAND skinned-mesh
support landed (S144-02 Stage B). See `CHANGELOG.md`.

## What SHANKPIT is right now

At a high level, SHANKPIT currently includes:

- a lobby/client app with local and networked play flows
- a UDP server-authoritative game server
- multiple local and networked game modes
- linked scenes connected by portals
- terrain-backed worlds in addition to box/block geometry
- team modes including team deathmatch and capture the flag
- bot support for local team modes and online cold-start scenarios
- a growing retro rendering stack with procedural textures, sky, fog, and stylized lighting
- persistent skin selection
- **sound engineering primitives from PARENA** (2026-09-27): `packages/audio/audio_dsp_gen.c` is C
  compiled from PARENA `stdlib/audio` (biquads, compressor/expander/de-esser/limiter, BS.1770
  loudness, plus DJ mixer/deck/MPC-sampler curves); `audio_chain.c` runs filter chains authored in
  IDUNA's NOCK Sounds tab. Set `SHANKPIT_SOUND_CHAIN=<name>` to run a NOCK chain over the whole
  engine mix (fetched from `SHANKPIT_SOUND_CHAIN_URL`, default
  `https://okemily.com/api/v1/nock-sound-filters`) -- with no chain set, the mixer path is
  byte-for-byte the old one. `make test-audio-chain` proves the C runner matches NOCK's TypeScript
  render bit-for-bit (max |diff| 0 over 24,000 samples). Not yet played through in a live session
  with a real chain against production IDUNA.
- test coverage for protocol and gameplay regressions. :contentReference[oaicite:2]{index=2} :contentReference[oaicite:3]{index=3} :contentReference[oaicite:4]{index=4}

---

## Current game modes

**Main menu (2026-12-21, BIG_O start to finish).** Four tiles: **QUEUE**, **STORY**, **TRAINING** (was TRAIN) and
**CONSTRUCT**, plus CUSTOMIZE (skins, sprays). SURVIVAL, STORY and ZOMBIES are one mode now, STORY: a menu entry that
still asks for SURVIVAL or ZOMBIES starts STORY. CAVE-001, SOLO and the SURVIVAL -> MODES submenu are gone; TYLER is
its cabinet in the CONSTRUCT. The dev flags still reach the old modes directly (`--zombies`, `--survival`, `--lab`,
`--edit-map`). Verified in the real client under Xvfb (`--menu`, screenshot; STORY starts from the tile).
**BIG_O**, the arcade roguelike, is the BIG O machine in the CONSTRUCT (or `--bigo`); see its section below.

The modes below are the older list, kept for reference:

- **JOIN** — connect to the online deathmatch flow
- **TDMO** — online team deathmatch with bots supporting cold start
- **SOLO** — local single-player deathmatch flow
- **TRAIN** — local training-oriented flow
- **TDMB** — local team deathmatch with bots
- **CTFB** — local capture the flag with bots. :contentReference[oaicite:5]{index=5}
- **THE ARCADES IN THE CITY** — in STORY and ARCADE, any shop called ARCADE: its machines play BRAWLPIT, BEDROCK RACERS (the rocket cars), SHANKPIT 460 and
  SHANKPIT GF, and the city waits. E plays, Shift+M steps back. `docs2/specs/BIGO_ARCADE.md` (with sound, by keyboard and mouse, a
  controller or thumbs; the map marks them, and there is one four blocks from your house. Tried on Linux only; no online matches).
- **BEDROCK RACERS** — rally racing (`MODE_RACE`), started from the arcade cabinet in the CONSTRUCT hub; see below.
- **PROTECT THE VIP** — 6v6 rounds on destructible maps (`MODE_VIP`), from its cabinet in the CONSTRUCT hub; see below.

Internally, the client also recognizes additional local mode IDs such as `battle`, `tdm`, `training`, `recorder`, and `garage`, but the player-facing lobby is currently centered on the six modes above. :contentReference[oaicite:6]{index=6}

---

## OS menu = HTML + CSS (2026-10-15)

The lobby's tile grid is no longer hand-placed GL rectangles: each page is a small generated HTML document with a
plain stylesheet (`packages/pellegrino_embed/os_menu_embed.c`), laid out and painted by PELLEGRINO -- the PARENA
browser engine -- into an offscreen surface that the lobby draws as one textured quad. Clicks go through the
engine's link hit-test back to the tile index. `make test-os-menu` (headless) and `make test-os-menu-gl` (needs a GL
display) check it; `SHANKPIT_OS_MENU=classic` selects the old grid. Regenerate the vendored engine with
`scripts/gen_pellegrino_embed.sh` (needs sibling `../PELLEGRINO` and a built `../PARENA/parena`). Status: tested in
isolation; the whole lobby has not been built/run with it on the dev box yet, and the skin/level/spray overlays,
title and the small corner buttons are still hand-drawn GL.

## Quest log that teaches the engine: DEVQUEST (2026-12-17)

Press **J** in the game for the quest log. Each quest teaches one real thing (layers, zombie brains, the Orb,
mods), or is an open bug or feature. Nobody ticks a quest off by hand: it completes when the engine dispatches
its REFLUX event, or when its `check:` command passes. A tracker top-right shows the current quest.

- Quests are plain files in `quests/` (format: `quests/README.md`). The running game rescans the folder every
  2 s, so **publishing a quest is saving a file** (`bin/devquest new <id>`).
- Every completion is appended to `var/devquest/completions.jsonl` (player, human or agent and model, points,
  time taken). `bin/devquest board` is the leaderboard.
- `bin/devquest list|next|show|new|check|board` (all with `--json`) is the contract for humans and agents:
  [`docs/DEVQUEST_API.md`](docs/DEVQUEST_API.md). The HTTP half on IDUNA is specified there, not built.
- Bug and feature quests ship a test that fails today: `make test-quest-zombie-hunger` (zombies lose their
  appetite when they see you), `make test-quest-zombies-hear` (Tutorial 1, walkthrough in
  `BIG_O/docs/tutorials/01_ZOMBIES_HEAR_GUNSHOTS.md`).
- Engine: `packages/devquest/` (no SDL, shared by every game), `make test-devquest`.

**Autopilot for agents and CI.** `SHANKPIT_AUTOPILOT="1500:key:shift+m;2500:key:j;3200:shot:/tmp/a.png;3500:quit"`
presses keys, types text and saves PNG screenshots from inside the client, so under `xvfb-run` an agent can boot
the game, act, look and quit with no human. Verified: the first two quests complete themselves this way.

**`--dev`: the app spins up its own development server.** `bin/shank_lobby --zombies --dev` starts
`bin/shank_server --zombies` on UDP 6971 (`BIGO_DEV_PORT`), shows it starting and ready on screen, dispatches
`DEV_SERVER_READY` (3240), reuses a server already on the port, and stops its own on exit (`var/dev/server.log`).
Others join with `--host <ip> --port 6971`. Verified headless: ready in ~0.7 s. Linux/macOS only so far; the client
itself keeps playing the local sim.

Limits: quests run in the client's local sim (`--zombies`); a networked server does not track quests yet, so
`event` completions are self-reported (see the Trust section of the API doc).

**BIG_O Steam slice chain (2026-12-18).** Twelve quests, `quests/bigo.200`-`bigo.310`, are BIG_O's core loop
(forest, zombies, DNA, crystals, generated items, cloning, enchanting, depth, trading; design in
`BIG_O/docs/CORE_LOOP_AND_LOOT.md`). Each completes on its own REFLUX id in the new 3300-3399 family. Quest 1 is
built: in the LAB (`bin/shank_lobby --lab`; the MODES submenu is gone since 2026-12-21), the green **FOREST GATE** station (E) loads **the forest**,
a second WASM level from PARENA (`assets/levels/forest/forest_level.wasm`, source `PARENA/stdlib/big_o/forest/`), in
front of the lab; entering it dispatches `FOREST_ENTERED` (3300). `make test-forest-level` (20 checks, the quest's
`check:`), `make forest-level` / `check-forest-level` rebuild or verify the committed module. Verified in the real client
under Xvfb (screenshots), and the Windows sources compile under mingw (`make check-windows`); not run on Windows itself.
Quest 2, **Something Stirs**: six zombies live in the forest level (PARENA `forest_zombies.prn`), their hunger,
aggression and mood are `zombie_values.c` ported bit for bit (hunger fix included: left alone they get hungry and come
for you); Space or J swings; a zombie's first lunge dispatches `FOREST_ZOMBIE_ENGAGED` (3301). `make test-forest-zombies`
replays every zombie step through the C `zombie_tick_dt`. Quest 3, **Harvest**: a body keeps its DNA; walking over it claims it (3304), and
`forest_loot_host.c` credits the phone's lab samples and dispatches `ZOMBIE_DNA_HARVESTED` (3320); `make test-forest-loot`. Quest 4, **It Glints**: a dying zombie may drop a crystal (PARENA `forest_crystals.prn`: drop chance by depth, six suffixes by weight); it lands with a claim (3305) that the host turns into `LOOT_CRYSTAL_DROPPED` (3321), and picking it up adds to `Phone.crystals`; `make test-forest-crystals`. The lab screen does not show crystals yet. DevQuest 22, **Grove**: the forest's trees are grown, not modelled: PARENA `grove.prn` grows eight trees from the level seed and depth tier (deeper = more branching, stranger) and the two back rows draw them; growing dispatches `FOREST_TREES_GENERATED` (3303); `make test-grove` (same seed, same trees). PARENA has no translation module yet (crystal names are English in the level's text table), which the Steam
localisation plan needs.

**DevQuests 13 and up (2026-12-18).** Fourteen more, `quests/bigo.400`-`bigo.530`: fighters, localisation, fonts,
settings and saves, cosmetics, life quests, the procedural grove, the lab as the menu, runtime scenes, the shared PvP
forest and its instances. Each file has a dev text (the body) and a `player_text:`, and a REFLUX id or a `check:`.
Quest 13 is built, and since 2027-01-01 every one of BRAWLPIT's sixteen fighters has moves and a body of their own (five are from TYLER's hero bible: GARY, THE FROG,
THE PIZZA, MNM, THE GHOST). It began with **LAMPWING**, BRAWLPIT's eleventh fighter and the first with its own move set and its own
animation set (a lantern mine, a silk tether that reels opponents in, a glide, a backward blink, a jab-jab-launcher
string, and a moth drawn from code; source in `PARENA/stdlib/brawlpit/`). The BRAWLPIT level announces it as REFLUX
1102 `BP_CHARACTER_ADDED`; `make check-brawlpit-fighters` is the quest's check (the committed module through the real
fighter select, plus PARENA's per-slot behaviour test). Quest 13 is repeatable (`repeat: a`, one credit per new
fighter). Seen in the real client under Xvfb; not played on Windows itself.

## Boot behaviour (2026-10-16, 2026-11-08, 2026-12-21)
**`./bin/shank_lobby` boots onto a bare menu: STORY** (since 2026-12-24), the open city; **ARCADE** (PLAY until then), a BIG_O run; **COZYTOWN** (SNUGPIT at first; since 2026-12-28), the cozy one; **RUNS**,
the runs you have played, to watch again; once there is a saved story **NEW STORY**, which asks before it starts over; and the languages
(it began on 2026-12-21 with "just have 1 button for now play thats all we need just play"). Click one, or the arrow keys and Enter. Esc on the run's death screen comes
back to it. SETTINGS is a button on it since 2026-12-25. The old menu (QUEUE / STORY / TRAINING / CONSTRUCT, CUSTOMIZE, the LOGIN / APPS corner buttons)
and the old boot into the CONSTRUCT hub are kept behind `SHANKPIT_FULL_MENU=1`. Explicit flags (`--bigo`, `--construct`,
`--survival`, `--lab`, `--city`, `--edit-map`, `--menu`) still win. Before that it booted into the CONSTRUCT hub, and
before that straight into a ZOMBIES game with BRAWLPIT in front of it. BRAWLPIT now loads minimized behind any world
(**Shift+M** opens it; `--no-level` does not load it at all).

## Camera and mouse: World of Warcraft / GFD controls (2026-12-21)

Founder: "make shankpit work like wow or GFD for movement we want to be able to zoom out more with the mouse wheel and then move
the camera with leftclick and move the char and camera with right click just like how GFD works in the survival wasm". On foot, in
every mode except MODE_TYLER (its episodes own the camera), local and online:

- **Wheel:** all the way in is first person (the shooter, unchanged). Out is third person, up to **90 units** (it was 20), 1.5x a
  notch. **V** jumps between the two.
- **Left drag** turns the camera alone, so you can look behind you while running. Let go and it swings back behind the hero
  while you move (settings: CAMERA FOLLOW).
- **Right drag** turns the hero and the camera. **Both buttons** run forward.
- **W/S/A/D** move relative to the hero; the **left/right arrows** turn.
- **A left click** (no drag) fires once at what is under the cursor. **Shift + left** holds the trigger, **Shift + right** is the
  secondary / the scope. With CLICK TO MOVE on (off by default), a click on the ground walks there instead.
- A gamepad keeps the old scheme (the hero faces the camera). Android touch is unchanged.
- **Not the same as SURVIVAL:** Q / E do not turn (they are the Ultimate and the ability here), there is no Tab targeting, and a
  click is one shot, not an attack order. In a vehicle the camera is still the vehicle's own.

Rules: `PARENA/stdlib/camera/mouse_drag_mod.prn` with the other camera mods; the heading and the follow are
`packages/render/camera_view.c`. **Fixed on the way:** the wheel's distance never reached the screen (every third-person view was
drawn at 6 units), and looking down put the camera under the hero instead of above. **Tests:** `make test-camera-unify`,
`make test-camera-view`. The autopilot can now use the mouse (`wheel`, `cursor`, `mdown`, `mup`, `move`, `where`).
Checked in the real client under Xvfb in BIG_O. **Not tested:** by hand, online, on Windows, or with a gamepad.

## STORY: BIG_O's city as an open world (2026-12-24)

Founder: "ok lets name the current mode ARCADE and start working on STORY", "STORY can mostly be sandbox for now GTA style open world".
The same engine, city and fighting as ARCADE below, without the run: no draft, no level-ups, no pack that fires for you, no clock.

- **Home:** a house in the suburbs of one city that never changes, with a bed (E: sleep to 20:00 or 08:00, and save) and a car in the
  driveway. Leave another car at your door and that one is yours instead.
- **Money:** you start with $120. Taxi fares pay, and crates, shrines, The Men's wallets, BIG RIG and THE DUCK. Stand in a shop and press
  E (or tap the hand): supermarkets, petrol stations and corner shops sell food, armour and a repair; the party store (pink on the map)
  sells a shotgun $350, rifle $500, sniper $900, katana $1,600 and launcher $4,000. You begin with the knife, the hammer and a magnum.
- **Traffic:** people drive about, up to four near you by day. They stop for you and honk. **F** beside one that is slow or standing takes the
  car and leaves them in the road (`packages/simulation/bigo_traffic.c`, `make test-bigo-traffic`).
- **Heat:** five wrenches under the clock. Killing people, blowing up cars and pumps and shooting in earshot fill them, and The Men
  drive up, as a squad, in their black sedan or the hit squad's van, 15 to 25 s after somebody has called them (`make test-bigo-ride`): three at one wrench, four at two, the hit squad (six, in helmets, one with a shield) at three, eight at five; cars and dogs from
  two on, and at four **a helicopter**: its gun is a ring that walks after you, each of its missiles has a ring where it will land
  (`docs2/specs/BIGO_HELICOPTER.md`). They have to see you: what is in front of them, 62 units off on foot, 44 in a car, 30 crouched, less
  at night. Under the wrenches it says whether they do, and the map shows what each of them sees and where they are searching. Out of
  sight they search where they last saw you, and the wrenches blink, then go out one by one, about half a minute each. Kill a whole squad and
  the next one is sent to see why nobody answers.
- **The dead** notice you with their eyes (13 units by day, 18 at dusk, 24 at night; about half that when you stand still or crouch, less
  than half from behind) or by a shot. By day they are few and slow and you can walk away from one. None of them hang about your house.
- **Day and night:** citizens by day and hardly a zombie; after dark the other way round. Killed zombies are biomatter, and E with the
  knife or hammer out raises your horde, as in ARCADE.
- **Death** is a morning: 08:00, at home, a tenth of your money gone. The street outside is clear.
- **Saved** in `var/bigo_story.txt`: money, guns, the car, the day and the hour, every few seconds and whenever you leave.
- **Missions:** three: THE BLACK CASE, BELOW THE VAULT and BLACK DUCK, in that order. The first: Hana waits near your house (violet on the map) and gives you a case for the door with ARCHIVIST
  on it, downtown; the violet line leads to where the yard behind the shops opens. The Men hear of it on the way. Knock (E): the door opens
  unless one of them is close behind you and looking. $600. Q, twice, looks into the case, and she said not to.
  BELOW THE VAULT (2026-12-30; founder: "a high security lab mission", "make a whole lab facility underground"): four floors under the university's vault, B2 to B5, with sealed
  doors, passes to find, cameras and guards on their rounds; an eye on the screen says how much they have seen of you, a lab smock or overalls get you past the upper two. A box from the last room, to the same door; $2,500.
  The floors are open without the mission too, and in ARCADE. `docs2/specs/BIGO_BELOW_THE_VAULT.md`, `make test-bigo-lab`. BLACK DUCK is GUNN's (`docs2/specs/BIGO_BLACK_DUCK.md`).
  A mission is data: `story_jobs.prn` (`scripts/gen_story_jobs.sh`), run by `packages/simulation/bigo_job.c`.
- **The office:** PLANK LEGAL, over the crossing from your own block. Walk in and watch: fourteen people (front desk, two guards by day and
  one by night, six desks, an assistant, the chief, visitors) come to work, type, fetch coffee, walk up to each other's desks and talk,
  meet at ten, lunch in pairs and go home. The dead or a gun send them out by the further door; the guards shoot. ARCADE has offices
  downtown and on the strip. `packages/world/bigo_offices.c` (the building and where one can walk), `packages/simulation/bigo_office.c` (the
  people), `make test-bigo-office`; `./bin/bigo_office_test say` prints a day. Only the ground floor of the low building is open: the tall one
  behind it is a shell, there are no stairs, and what they do is not on a run's tape.
- **The sea:** the city ends at the water, some 2,500 units (a minute's run) east of home, or a drive down any street that way: a promenade, a
  beach, piers with boats, a lighthouse. It is the fifth of the THINGS TO DO. Under water The Men do not see you. See "The sea" below.
- **Vessels:** nine kinds, F for the wheel of any: skiff, jet ski, speedboat, trawler, tugboat, a schooner that sails by the wind, The Men's patrol boat, a container ship and an oil tanker 330
  units long. Two small ones and often a bigger one lie at a pier; ships lie at anchor off the coast and pass behind them. Come alongside, F at the gangway, walk up to the bridge. The eighth thing to do.
- **Islands:** seven seconds out by boat is a pirate haven, where a smuggler sells guns by day and by night. Beyond it are more, for ever. Digging up
  treasure ($420 to $1,310, often with a gun) is the sixth thing to do. On The Men's own island being seen is two stars.
- **NEWELL UNIVERSITY** (2026-12-26), two blocks north of your house, a gold ring on the map: a science facility that is run like a grand hotel, with
  a campus round it. Founder: "make it even better more art, more dining facilities, coffee shops, basically like a university campus". Nine houses,
  29 floors, all of them open: the HELIX (nine storeys round an atrium with a turning DNA helix, two banks of four glass lifts, laboratories, offices, a gaming
  lounge, a gallery, a room of glass), a library, a refectory, a hall with a forest and a sea in it, an observatory, a house for the arts, a student
  union. 22 counters where you can eat and drink (**E**), 25 pictures and 14 sculptures the game draws itself, 72 students who live there like Sims
  (six needs, friends, lectures, a tray and a seat for lunch, machines, a dance floor, and the lifts, which you share; look at one and a card says who it is and how they are), and something under the Helix that is guarded. Two lifts in every other house with a stair: twenty in all. A robot barista in the lobby, a six-axis arm that GOLDEN BAND's physics drives, makes your coffee while you watch. Four giant aquariums: one ten storeys high round the helix, one you walk through in a glass tunnel. In one: **1** to **9**, or tap the panel. Lunch there is the seventh of the
  THINGS TO DO. ARCADE's cities have one too. `docs2/specs/BIGO_NEWELL_UNIVERSITY.md`; `make test-bigo-campus`, `make test-bigo-campus-life`.
  Seen in the Linux client only: not on a tablet, on Windows or on a real graphics card.
- **Your days are kept:** RUNS on the menu has a list of STORY's own; see "Every run is recorded" below.
- **Not there yet:** more missions; people behind the counters. Seen in the Linux client with simulated input, not on a tablet or on Windows.
- `packages/simulation/bigo_story.{h,c}` (on ARCADE's own `bigo_run_tick`), `apps/lobby/src/bigo_story_draw.c`, `story_host.h`; every number
  in PARENA `story_rules.prn` (`scripts/gen_story_rules.sh`); `make test-bigo-story`, and
  `make test-bigo-story-play`, a player who plays the mission from the bed to the door through the whole game (`make sim-bigo-story-play` for a table).
  `bin/shank_lobby --story-city` goes straight in.
  To look at things: `SHANKPIT_STORY_FRESH=1`, `SHANKPIT_STORY_CASH=dollars`, `SHANKPIT_STORY_HEAT=points`, `SHANKPIT_START_POS=x,y,z,yaw`.

## COZYTOWN: the cozy one (2026-12-28, SNUGPIT until 2027-01-02)

Founder: "adding COZYPIT or whatever its called to shankpit native", "taken to the next level with like gatherable trade goods and crafting".
The haven isle off STORY's city with five neighbours, a garden and nobody bad on it, and a town on the next one. Press **COZYTOWN** on the menu, or `bin/shank_lobby --cozytown`.

- 85 goods: 33 to gather, mine, fish and grow, 52 to make, in ten trades that you get better at. Sell them, send them off on orders, give them away.
- Six things to build with the neighbours, from a string of lanterns to a balloon. Nothing can be lost and nobody can be hurt.
- **The neighbours have lives of their own**: needs, work, news that grows as it is told, crazes and tunes that go round, friendships that differ from game to
  game. Talk with E, answer with 1 2 3; one of them may come along with you. No scripts: seven small rules, `packages/simulation/bigo_cozy_folk.c`.
- **A skateboard** (since 2027-01-01): H gets you on it. W pushes along, a click (a controller's X) pushes hard, SPACE ollies (hold it to wind up), SPACE again in the air is a kickflip, A and D in the air spin you, S in a turn is a power slide, and coming down along an
  edge is a grind. There is a **skate park island** in the strait, with 232 m of concrete, real vert walls all round it, a half pipe, and a bowl made of ground (it is in ARCADE and STORY too, without the board). Real physics, three tricks, no score. `packages/simulation/bigo_skate.c`, `make test-bigo-skate`, `docs2/specs/BIGO_SKATE.md`. Seen in the Linux client
  by script; nobody has played it by hand or listened to it yet.
- **A town of people nobody wrote** (2027-01-02): a ferry goes from the first island, where the critters teach you, to a bigger one. Up to 32 people live there, a new one every second day, each with a past, a
  character, a trade and something they want, all rolled when you start a game. They make each other's goods, remember, make friends, fall out, marry, leave, build houses and make things with the town's own history on them. Talk to
  them, trade at prices that follow what is short, read the town book, buy a plot and have a house built. **NEW TOWN** on the menu rolls other people. Nobody dies. `packages/simulation/bigo_town.c`,
  `make test-bigo-town`, `docs2/specs/COZYTOWN_TOWN.md`. Seen in the Linux client by script; not played by hand.
- **A soundtrack of its own** (2027-01-02): seven pieces, for the town, the pirate island you wash up on, a house of your own, work, friends, the garden and the night; what you are about says which
  plays. Scores and instruments are PARENA (`cozy_music.prn`), there are no recordings. `make cozy-album OUT=dir` writes them as WAV, `make test-cozy-music`. Checked by measuring, not yet by ear.
- E does what the prompt says, Q the other thing, B the bag. Saved in `var/bigo_cozy.txt`.
- The game from GF's `cozy` branch and GoblinFoxDragon's trades, on ARCADE's own `bigo_run_tick`: `packages/simulation/bigo_cozy.c`,
  `apps/lobby/src/bigo_cozy_draw.c`, `cozy_host.h`; numbers in PARENA `bigo_cozy_rules.prn`; `make test-bigo-cozy`. All of it: `docs2/specs/BIGO_COZY.md`.
- **Status:** plays from start to end in the headless test, and the village and its menus were looked at in the real client on Windows by script. **Not yet:** played by
  hand, balanced for people, translated, or tried on a phone. The neighbours were looked at in the Linux client only.

## BIG_O: an arcade roguelike in an endless generated city (2026-12-21)

Founder: "the megabonkification of shankpit ... the city ... all procedurally generated via seed ... like a biome that we
are basically trapped in it can repeat forever in all directions ... terrainification like in megabonk ... they can
always reach the top of the level ... slap deadweight 2 right into it as the roguelike upgrade element ... delivered as
an arcade machine in the construct".

**Play:** run `bin/shank_lobby` and press **ARCADE** (called PLAY until 2026-12-24). You can also use the **BIG O**
machine in the CONSTRUCT hub (F; `SHANKPIT_FULL_MENU=1 bin/shank_lobby` boots there) or `bin/shank_lobby --no-level
--bigo` (`SHANKPIT_BIGO_SEED=0x5EED` fixes the city, `SHANKPIT_BIGO_KIND=1..8` what kind of city it is). Choose one of three Ultimates (1/2/3). The zombie director's horde
comes for you, and from 45 s the **Giant Zombie Bugs** come too. **Your backpack fires when you do**
(2026-12-22): hold the trigger and each weapon in it fires on its own clock, at its own targets. In a car it fires by itself. Kills give XP and Flow. Each level pauses the city on three
parts for the backpack, or on powers that change how you play (below). **Q** spends Flow on your Ultimate at tier 100/200/300. When you die you get the
time, kills, level, score and the bug tally (best kept in `var/bigo_best.txt`). **R** gives a new city; **Esc** goes
back to the menu, or to the CONSTRUCT if you started at the machine.

**The backpack (the old one, back; founder 2026-12-22: "bring back the old backpack system - allow the new one to still exist like
these more powerful options").** You start with a level 1 Pulse Laser (105 at the nearest zombie within 110 m, once a second). An
ordinary level offers three **parts**: a new one, or a level of one you have. The first comes at 20 XP. A level also gives 12
health back and 4 % more damage.

- **Weapons**, each on its own clock: Pulse Laser (more beams), Railgun (through a line of them), Siege Cannon (into the crowd).
- **Power-ups:** Generator (damage), Amplifier (fire rate), Titanium Beam (reach), Bulwark Plate (turns hits aside), Mender
  (heals), Battery (Flow), Aether Ore (XP), Cryo-Vent (slows what you hit), Clone Vat (zombies of your own, three at most), Crypt
  (your kills may rise for you). Five levels each, the Clone Vat three.

**The powers.** Every fifth level, every rooftop shrine and every dead scientist offers two powers beside one part. A power is a
rule with a price (founder: "they should impact how you play the game"). The part is how you say no.

| Kind | Card | What it does | What it costs |
|---|---|---|---|
| How you fight (one at a time) | LAST ROUND | the last bullet in the magazine is a siege shell | no laser (your other weapons stay) |
| | DEADEYE | stand still a moment: the next shot is a slug through the whole line | silent while you move |
| | SHARK | at a run the pack fires three times as fast | slow down and it stops |
| | BUTCHER | a kill at arm's reach heals you and fills your gun | the pack only reaches 30 m |
| How you survive | BORROWED TIME | death waits 6 s; four kills and it lets go | 20 maximum health each time |
| | BREAKER | your shield breaking blasts everything near | it does not recharge; ten kills restore it |
| | BLOOD PRICE | Q always works | 35 health when you have no Flow |
| | COLD BLOOD | hold fire 3 s and your next shot is an ambush: eight beams at triple damage | every shot wakes the street |
| What you are to the city | GRAVEDIGGER | every fifth kill rises yours and goes for what you shoot at | every squad of The Men has one more |
| | PUBLIC ENEMY | each of The Men after you is one more beam (five at most) | they come now, and twice as often |
| | GETAWAY | running them down mends the car, crashes barely hurt it | on foot you bleed, down to 25 |
| | CAR BOMB | bail out: the car drives on and goes up where it hits | every car you leave goes up |
| | METEOR | you land like a shell, the higher the harder | the pack is silent in the air |

At the wheel the fighting power rests and the pack is what you built.

**The strains (founder: "this is about collecting DNA from different zombie types").** From 25 s on, a growing part of the horde
(20 % up to 60 %) is a coloured specialist. A dead one leaves a strand of DNA for 25 s; walk or drive over it to harvest it.
Three strands of a colour splice it into you, then six, then nine. Founder, the same day: "we cant tell". So each strain has a
body of its own shape, its name over its head, its colour round its edge and on the map; its strands are labelled; the first one
you meet gets a card saying what it does to you and what its DNA gives; and the harvest list says so all the time.

| Strain | How to know it | What it does to you | Spliced into you |
|---|---|---|---|
| FROST | blue, ice on its back | its bite slows you 40 % for 2.2 s | your pack slows them |
| ROT | green and swollen | its bite rots you, 10 health over 4 s, through the shield | your pack rots them |
| JITTER | yellow, lean, on the run | 1.75 times as fast, frail | you run 8 % faster each time |
| TITAN (from 45 s) | orange, huge | 1.8 times the size, four times the health, double bite, slow | +20 maximum health each time |
| CLIMBER (from 60 s) | red, long arms and claws | goes up walls after you, tears through them when you are inside, never loses your trail | hold jump at a wall to climb it |

**Music (founder: "can we steal some of the music from GFD it should start playing the meadow theme and then when it gets going
transition to the zombie night music").** GoblinFoxDragon's own soundtrack, the PARENA code Hamr World plays, synthesized live
(`packages/kikoryu_music/`, `apps/lobby/src/bigo_music.c`):
- A run opens on **Meadow**. After 16 s at the earliest, once five of them are on you, or eight are dead, or The Men are out, or 75 s
  have gone, it crossfades into **Zombie Night** at the next bar and stays there. A new run is Meadow again.
- Zombie Night's drums and lead play while it is a fight: a zombie within 45 m, a kill, or The Men; and 16 s after.
- `SHANKPIT_MUSIC=0..100` is its volume (50; 0 is off). There is no slider yet.

**Your own horde (founder: "when you hit e with the hammer it just raises your hoarde and it's power depends on the DNA that you
have collected").** The dead leave **biomatter**, red lumps, bigger from bigger bodies; walk or drive over it. Knife or hammer out (**1** or **8**), **E**:
up they come, one for every 6 biomatter, 12 at most. In BIG_O this replaces the knife's and the hammer's own E.
- **The DNA you have collected** (all of it, also what is already spliced into you) decides which strains rise, in the proportion
  you harvested them, and how strong each is: about 8 % more health and bite a strand of its colour, up to 2.5 times. FROST's bite
  slows, ROT's goes on hurting. With no DNA they are plain zombies.
- **They have their own AI** (founder: "the horde needs their own AI to fight the city horde"). Each picks its own fight several
  times a second: one enemy each, whoever is on you first. JITTER meets them far out, TITAN takes the bugs, The Men and the
  scientists, CLIMBER hunts The Men and the scientists twice as far, FROST and ROT spread their bites round. They go round
  buildings and keep out of your line of fire.
- **The city horde fights back:** a zombie that is bitten, or has one of yours nearer than you, turns on it.
- **The red ones throw** (founder: "RED zombies should be able to pick up allied zombies and THROW them into the opponents horde
  (the enemy horde can do that too)"). A CLIMBER, yours, the city's or a scientist's, takes hold of one of its own, holds it over
  its head for 0.75 s and throws it up to 48 m, ahead of whoever is running, where the other side stands thickest. Nothing after
  that is scripted: the landing bowls over every zombie within 6 m, the one thrown gets up biting among them, and it lands as
  what it is (FROST freezes them, ROT rots them, a JITTER comes down clawing; a TITAN is too big to throw). Shoot the thrower and it
  drops its load; shoot the load out of the air and it lands dead. A ring marks where it will land: red is theirs. Stand in it and
  it costs you 12 health and throws you aside, but it never kills you. The city only throws at a horde: raise none and it throws nobody.
  `packages/simulation/bigo_throw.c`, `make test-bigo-throw`.
- **A TITAN throws your car** (founder: "if a titan catches you in a car it picks up the car and throws it!"). Let one get within
  about 10 m while you do under 60 km/h and it has you: a second over its head, then 20 to 48 m through the air, into your horde if
  that is in reach. The car lands on its wheels with 110 of its 300 hull gone, you lose 15 health (it never kills you), and
  everyone near the landing goes down. Faster than 60, you can run it down instead; kill it while it holds you and the car just
  drops. Then no car is picked up for 7 s. Your own TITANs do it to The Men's cars.
- They wear their strain's body with your blue round the edge; the ring at their feet is their health. They fight at street level: they do not climb.
- **It makes the game easier.** The bot, ten cities, four minutes each: 7 of 10 runs survived with a horde, 3 of 10 without (measured
  before the TITAN's car throw). Not evened out, and not played by hand.
- Code: `packages/simulation/bigo_horde.c`; every number and choice in `PARENA/stdlib/shankpit/bigo_run_rules.prn`; `make test-bigo-horde`.
  `SHANKPIT_BIGO_HORDESHOW=1` with `--bigo` starts you with biomatter and DNA.

**The enemy scientists (founder: "enemy scientists that have their own zombie hordes ... this is the multiplayer").** Their body is the founder's own
model (2026-12-26, `scientist_rigged.glb` through GOLDENBAND, `bigo_scientist_draw.c`). From 75 s one
comes, a second may from 210 s, a third from 360 s, each with a horde of one strain. They do what you do: take DNA off the
ground, turn wild zombies into theirs, hold more the more DNA they have (5 to 12), send them at you and at each other, and shoot
a ray of their own. Killing one drops the DNA they carried, frees the horde and opens an offer of powers.
- **An actor-level API** (`packages/simulation/bigo_rivals.h`): a seat is played only through `bigo_rival_observe` (plain numbers)
  and `bigo_rival_act` (move, raise, harvest, ray, attack, guard); an action that is not allowed is refused with a reason and
  changes nothing. `bigo_rivals_set_policy` puts any player in a seat. By default it is a PARENA rule
  (`PARENA/stdlib/shankpit/bigo_rival_rules.prn`).
- **Not online yet.** Nothing sends the views and actions over a network. Today the scientists are bots on your machine; the
  interface is what a second person's client would use.

**The bodies** (`apps/lobby/src/bigo_bodies.c`) are skins in SHANKPIT's skins system, not the mannequin: The Men (dark suit, hat,
glasses, pistol), the wild horde by class (shambler, walker, runner, brute, alpha), the five strains, the scientist. Every mode with
these people in it uses them; an NPC given a kit by its level's author keeps it. The dead fall over stiffly instead of using the ragdoll. `SHANKPIT_BIGO_STRAINSHOW=1` and
`SHANKPIT_BIGO_CASTSHOW=1` (or `2`) with `--bigo` show the cast.
They and the guns (`ink_guns.c`) are drawn with `ink_model.c`: tapered bars with cut corners, over sheets painted at startup (no image
files). A cell of a sheet is a multiplier where 0.8 means "the colour asked for", so one torn shirt does for every colour of shirt.

**The rocket launcher** has to be found: on rooftops (the likeliest are the towers with stairs) or dropped, rarely, by the
dead. It is then on **0**, and it comes with **jets**: hold the right mouse button with the launcher in hand and you fly. The tank
is Pharah's hover jets from Overwatch times 1.618 (founder): 3.2 s of thrust, about 60 units up, and it fills only while you stand
on the ground, in 3.6 s. Empty, they still slow your fall. **Shield packs** also wait on rooftops. Both have a column of light. Roofs without stairs need a jump or CLIMBER DNA.

**The katana (6) is a sword** (founder, 2026-12-23: "can we have real sword combat like mount and blade?", "make it like a wow swing timer
... it should sync up with the beat of the music"). Hold fire to wind up, let go to cut; how you move as you press picks the side (left,
right, overhead, a thrust), and right mouse guards on the side you move. The blade itself does the hitting, and how fast it goes is the
damage. The bar under the crosshair fills with the music: click as it meets its line and the cut is quicker, worth more and, dead on,
comes back the other way for nothing. Cuts and parries feed the groove combo there already was. Some of The Men carry one; a red arrow
says which side to guard. On a tablet: the shield button guards, dragging from FIRE picks the side, and a tap on the weapon bar picks a
weapon. It works in every mode and online, where there is no swing timer (players there share no music clock). Code:
`packages/simulation/sword.h` (the fight), `sword_combo.h`, `sword_world.h`, `apps/lobby/src/sword_client.h` (what you see and hear);
rules: PARENA `sword_rules.prn`. `make test-sword test-sword-world test-android-touch`. A duel to practise in:
`SHANKPIT_BIGO_BLADES=1 SHANKPIT_BIGO_CLOCK=150 ./bin/shank_lobby --bigo`. Seen in the Linux client only; not yet played by hand or on a tablet.

**BIG RIG** (founder, 2026-12-23: "a giant stompy trucky boss for the giant open parkinglot area ... a ton of HP but he shouldnt really
chase you out of his area too far but his area is huge") is a semi fifty units tall, one to each parking lot (the PARK district, 624
a side; one run in four starts beside one). He kneels in the middle until you are within 120 or shoot him. The map shows him in orange.

- **The stomp:** a ring closes on where the foot will land. Run, then jump the shockwave. **The gun:** its fire follows you slower than you run;
  walls stop it. **The leap**, below half health: he comes down where you stood when he took off.
- **His windscreen** takes triple. No single hit takes more than 900, so an Ultimate does not finish him. He has 14,000 health plus 50 for every second the run has lasted, 40,000 at most.
- **He keeps to his lot** and the street round it. Leave it by 150 and he goes home and mends.
- **He flattens** whatever he steps on, whoever's it is: lead the horde under him.
- **He pays** two and a half levels, full Flow, three shield packs, the launcher, a choice of two powers and 2,500 score, once for each lot.
- `packages/simulation/bigo_rig.c` walks him, places his feet and tests hits on the joints that `apps/lobby/src/bigo_rig_draw.c` draws. Rules: PARENA
  `bigo_rig_rules.prn` (`make regen-bigo-rig-rules`). `make test-bigo-rig`. `SHANKPIT_BIGO_RIG=50` with `--bigo`: he gets up half dead and you do not die.

**THE DUCK** (founder, 2026-12-23: "bring in DUCK the hero from apocalpyse city ... as a raid boss ... both hordes are feared by duck
periodically and he walks around putting down dragon eggs so he is trying to basically fear you into the eggs to hatch the baby dragons
... have it drop one of the three legendary katanas", "the first time you max your horde that should trigger duck") comes once a run, six
seconds after your horde is first full. He is three times your size, walks, never hurries, and has 36,000 health plus 90 for each
second the run has lasted (90,000 at most). Nothing takes more than 700 off him at a time.

- **The eggs:** he puts two down every few seconds, later three, one of them behind you. Tread on one, or have anybody afraid tread on
  one, and it hatches in three quarters of a second. Shoot it (50 health) and it does not, even while it cracks.
- **The quack:** a violet ring says how far, a strip on the ground says which way you will run, red if there is an egg on it. Then
  both hordes run and so do you, for two seconds and a bit, without your hands. Your own steering still counts for something: lean away
  from the eggs. Out of the ring, or with a katana raised towards him in the last two thirds of a second, it goes past you.
- **The yank:** step off the line, or you are beside him. **The bill:** do not stand beside him.
- **At 65% and 30%** there is smoke, eggs where he was, and he is somewhere else. Under 30% every egg goes up and comes down in a ring
  round you, with the quack to follow: break a gap in it.
- **A baby dragon** keeps a little off, breathes on you up close and spits fire from further away, at where you were going. A raised katana
  turns it. It pays nothing.
- **He pays** two and a half levels, full Flow, four shield packs, 4,000 score, and one katana, left on a folding chair. It is yours for
  the rest of the run: **MASAMUNE** (a quarter more damage, gives back 15% of it as health), **MURAMASA** (double and a bit, but a cut that
  meets nobody costs you 4 health), **MIKAZUKI** (winds up a third quicker, and on the beat its cut reaches twice as far).
- Who he is comes from TYLER `multiverse_heroes.md` (103) and the episodes he is in. Code: `packages/simulation/bigo_duck.c`,
  `apps/lobby/src/bigo_duck_draw.c`; rules: PARENA `bigo_duck_rules.prn`, `sword_legend_rules.prn` (`make regen-bigo-duck-rules
  regen-sword-legend-rules`). `make test-bigo-duck`. `HORDE=2 DUCK=1 make sim-bigo`: fair bots lose 6 fights in 15, good ones 1 in 8, about
  two and a half minutes each. `SHANKPIT_BIGO_DUCK=30` with `--bigo`: he comes at once with that much left and you do not die;
  `SHANKPIT_BIGO_LEGEND=1|2|3` hands you a blade.
- Seen in the Linux client only. Not played by hand, not heard, not run on a tablet or on Windows.

**Languages** (founder, 2026-12-23: "Add buttons to the main menu for the translations start with a few", then "a thoughtful and demure
collection of the asian languages"). Under the tiles on the main menu there is a button for each of 13, in its own letters: English,
Spanish, French, German, Brazilian Portuguese, Simplified and Traditional Chinese, Japanese, Korean, Thai, Vietnamese, Indonesian, Hindi. Click one, or reach it with the arrow
keys and ENTER, and the menus, BIG_O, the runs you watch and the pause menu are in it, now and the next time you start.

- The game goes on writing English everywhere. What draws a line passes it through `tr()` (`packages/ui/lang.c`), which knows the
  finished line with its numbers and names in it, so the simulation, the recorded runs and the tests know nothing of languages, and a
  run recorded in one is watched in another. Text that would not fit its box in a language is drawn smaller there.
- The phrases are PARENA `stdlib/shankpit/words.prn`, every language side by side (377); the languages, how the 5x7 font writes their
  accents, and where a line of each may break, are `stdlib/ui/lang.prn`. `make regen-lang` after changing either. `make test-lang` reads
  all of it: nothing missing, the same gaps, a letter for everything.
- **Letters the 5x7 font cannot be given** are bitmaps baked from open fonts into PARENA `stdlib/ui/glyphs.prn` (240 KB), only those the
  phrases use: Fusion Pixel 12px for Chinese, Japanese and Korean, each region's own shapes; Noto Sans for Thai and Hindi, whose marks
  and joined letters are shaped as they are baked, so the game needs no text engine. Vietnamese is the 5x7 font with its marks added.
  After changing a phrase in one of these, run PARENA's `tools/ui_glyphs_gen.py` before `make regen-lang`; the test names a letter that is
  missing. `packages/ui/lang_gl.h` draws them, a texture a language. The fonts' notices ship in `assets/fonts/GLYPHS-OFL.txt`. `make lang-missing` lists what BIG_O says that the file does not have.
- **The translations are Claude's first pass and no native speaker has read them.** Other modes are English but for the words their
  HUD shares, and so are the forest, the quests and the key bindings screen. This is 13 of the 22 languages of quest `bigo.420`;
  Russian, Ukrainian and Arabic would need a sheet too, and Arabic runs from right to left. Seen in the Linux client only, not on a tablet or on Windows.

**Every run is recorded** (founder, 2026-12-23: "so we can watch them again in the client ... as data for ML ... clips for the
trailer"). **RUNS** on the menu lists them (`apps/lobby/src/run_shelf.h`): a picture of each, its city, when, level, kills, score, how long it is and how
much of it you have watched; newest, best or longest first; it scrolls under a finger, the wheel or the arrow keys, and the bin asks once before it
deletes. **V**, or **WATCH IT** on a tablet, on the screen at the end of a run plays that run.

**And every day of STORY** (founder, 2026-12-26: "story mode replays runs with nice affordances very thoughtful very demure"). RUNS has two lists, ARCADE and STORY. A
day is a recording of its own, from when you wake until you go to bed, die or leave; one that begins after seven in the evening is a night. A row says what kind of day it was in
one thing (the job you did, THE DUCK, treasure, the whole city after you, a day at the wheel, a quiet day), which hours it had and the light of them, fares, what came in, and in the
corner of the picture the most wrenches there were out for you. Newest, wildest or longest first. **The star** (S) keeps one, of either list: it is never cleared away to make room and has no bin.
Watching a day never touches your saved story.

**Watching one is like a video on the web** (founder, 2026-12-25; `apps/lobby/src/run_player.h`). Click or drag along the bar: over it a curve shows where
the killing was, dots mark BIG RIG, THE DUCK and the swords, thin lines the levels. The controls go away after three seconds and come back when you move or tap.

| | mouse and keys | tablet |
|---|---|---|
| play, hold | click, SPACE, K | the button in the middle |
| 10 s back, on | J, L (5 s: arrow keys) | tap twice on the left, on the right |
| anywhere | the bar, 0 to 9, HOME, END | the bar |
| speed, 0.25 to 8 | the 1X button, < and > | the 1X button |
| this run from its start or the one before, the next | P, N | the buttons |
| sound, the game's own HUD, camera | M, H, C | the buttons |
| one picture on or back | , and . while it is held | |
| chapters: the list of them, the next, the one before | V or the name beside the time; SHIFT and the arrows | the name beside the time |
| over a stretch where nothing happens (STORY) | SKIP THE QUIET, ENTER | SKIP THE QUIET |
| keep it | S, the star | the star |
| full screen, back to the list | F, ESC | the arrow, the Back key |

It goes on where you left it, and at the end offers it again, the next one or the list. The cameras are the one you played with, one behind you, and
the broadcast cameras. **The red button** (or **F2**) films through those into an mp4 beside the recording (`var/runs/`; needs ffmpeg, so not on
a tablet; no sound). While it films, the replay moves on one video frame per picture, so a slow machine takes longer but the clip is smooth.
The director's own choice of camera is hit and miss between buildings: **F3**, then **F4** and `[` `]`, to choose yourself.

In a day of STORY the hour in the city stands beside the time and its light runs along under the bar; the curve shows how much there was to see, and the chapters are wrenches,
losing The Men, fares, what you bought, the jobs, treasure, islands, bosses, midnight and your bed (`packages/simulation/bigo_diary.{h,c}`). Next is the day that came after. HUD,
counters and what people say are drawn as you saw them. Not in it: your phone when you had it open, the drivers' horns and what an office does all day.

- **Going back** (`packages/simulation/bigo_reel.{h,c}`): a tape is only read forwards, so a second reader runs ahead, puts the whole state by every few
  seconds and notes the bosses, the levels and every shot at a wall. To go somewhere is to take the last state before it and read on, build the city
  there again and put the holes back. A 15-minute run is read ahead in 0.4 s and a jump takes a few milliseconds on a desktop (up to 25 more for
  the fallen to settle). `make test-bigo-tape` jumps about a run 144 times: the world is the one that playing up to there gives, to the byte.
- **The file** (`packages/simulation/run_tape.h` has the format): `var/runs/YYYYMMDD_HHMMSS_<city>.tape`, about 0.5 MB a minute. Lines of text name every
  table, field and scale; then come the changes, tick by tick. Your view, keys, buttons, weapon, the cards you took: every tick
  (16 ms). Zombies, cars, The Men, your horde, shots, pickups, the run itself: every 50 ms. The city is not in it, only its seed, so
  a recording looks right as long as the city generator still builds that city.
- **As data:** `scripts/run_tape.py var/runs/*.tape` sums them up, `--npz out.npz` writes numpy arrays, `--csv hero` one table, and `Tape(path)` goes
  through one tick by tick. `TAPE=dir make sim-bigo` has the bot write as many as you like.
- **Kept:** runs of 3 s and more and days of 20 s and more, the newest 512 MB of each, and all that have a star. While one is recorded a note of how it goes is written beside it every ten
  seconds, so a day that ends with the app being closed still says what it was (CUT SHORT) and plays up to there. `SHANKPIT_RUN_TAPE=0` records nothing. On Android they are in the app's own storage, out of reach of
  other apps; getting them off waits for the upload to IDUNA.
- The rules are PARENA (`run_tape_rules.prn`, `make regen-run-tape-rules`; what the controls and the list do: `run_player_rules.prn`, `make regen-run-player-rules`); `bigo_tape.c` says what the tables are and `run_tape_host.h` is the client's end.
  `make test-bigo-tape`. Recording does not change a run: the bot's runs are the same with and without it.

**Difficulty is measured** (founder: "run some simulations"): `make sim-bigo` (`SKILL=0|1|2`, `GIVE=n` holds one card) has a bot
play the real game headless. Fourteen cities per skill, runs capped at 5 minutes, with heat and then with The Men on the clock: a
good player lives 180 s (median; 140 s with heat), a fair one 92 s (121 s). 10 of the 28 bots died within 90 s (8 with heat), all
before a Man came; 8 were still alive at 5 minutes (10). The Men deal about 30 % of the damage (42-54 %). Runs differ a lot from city to city, so read
these as "about as hard as before". The first offer comes at 37-45 s, the second at 62-71 s. The Men first came at 1:00, on top of the
first scientist at 1:15, and 15 of 28 runs ended between 73 and 90 s; at 1:30 it is 7. The
powers are not evened out, on the founder's word.
The bot does not drive, climb or hide, so it says nothing about GETAWAY, CAR BOMB or CLIMBER DNA. None of
this has been play-tested by hand.

## APOCALYPSE_CITY: your horde against theirs, with heroes (2026-12-22, shelved 2026-12-23)

**Shelved until BIG_O is sorted out** (founder, 2026-12-23): no button on the menu. The code and its tests stay, and `--apoc` still starts it.

Founder: "i want a hybrid of both games i want the shooter but lets bring in the heroes too! ... add this to SHANKPIT as a second game
mode after play". **Offline for now, against a bot.** Start it with `bin/shank_lobby --no-level --apoc`.

- **The match:** two cores on one avenue of the BIG_O city. Every 30 s both sides send a wave. Whatever you kill walks in your next
  one, and its DNA decides what your wave is made of. A core only takes damage while your horde is standing at it. After 10
  minutes the healthier core wins.
- **Heroes:** eight of REDGARDEN's (THE UNICORN, THE DUCK, DOC WHEEL, THE MORRIGAN, GARY, BELETH, MICHAEL, GUNNR), picked with 1 to 8.
  Each has three abilities on **Q, E and F**, with REDGARDEN's names. Their reach and power are new, for a shooter. Every 15 kills is a level, and
  levels make abilities stronger against the horde.
- **Guns** are SHANKPIT's own. Die and you are back at your core in 6 s, and they get six bodies for it.
- **The heroes have bodies** (2026-12-23), ultra low poly (under 400 triangles each), looks from TYLER's `multiverse_heroes.md`: they turn on the pick screen, are the faces on the HUD,
  hold your gun in the match and strike a pose for each ability (THE MORRIGAN charges as a wolf). They are skins like the others
  (`SKIN_HERO_*`), so the SKINS menu lets you wear them in the other modes that show your skin. The models are
  `packages/render/hero_bodies.c`, the same file REDGARDEN draws: change it there, then `scripts/sync_hero_bodies.sh`.
  `make test-hero-bodies` checks them and that both copies match.
- `packages/simulation/apoc.c` (no globals, so a server can own it), numbers in PARENA `shankpit/apoc_rules.prn`, the war in
  `bigo_war.c`. `make test-apoc`, `make test-bigo-war`; `make sim-apoc` plays every hero, bot against bot.
- **Limits:** not online yet, not play-tested by hand, heroes not balanced (THE MORRIGAN, MICHAEL and GUNNR win most in the bot matches, which are
  few). Plan: `docs/BIGO_WAR_NORTHSTAR.md`.

**The match HUD** (ARCADE and APOCALYPSE_CITY; founder: "less overlapping text more like wow"): your portrait with health and shield just left
of the crosshair (your rival's on the right), a round minimap with a tracker under it, icon buttons with a cooldown sweep, pictures of the guns on the action bar. `apps/lobby/src/game_hud.c`.

**The Men (founder 2026-12-22: "this isnt a stealth game it turns out the men can just be a hard enemy that comes and tries to
silence you").** Heat, stars, witnesses and the crows' eyes are gone. Nothing you do calls The Men and nothing hides you.
- **They come on the clock:** the first two after a minute and a half, then a squad every 40 s, sooner and bigger every minute, up to six every 24 s
  after five and a half minutes. The ones you kill are not replaced before the next squad.
- **They know where you are,** and fight as a squad (founder 2026-12-25: "more like the squad of commandos from half life 1 or 2";
  `packages/simulation/bigo_squad.c`, `docs2/specs/BIGO_SQUADS.md`, `make test-bigo-squad`). Two of them fire at a time, in bursts, never twice from one spot;
  the others go round you, get behind things to change magazines, come nearer while the rest cover them, and run in with a shotgun. Sit still and one throws
  a grenade: a ring shows where. They run from yours. What they do they say, over the radio, and the words stand over their heads. From the third
  minute (three wrenches in STORY) it is the hit squad: plates and helmets, a shield (go round it, or blow it up), breachers, a red light that stops moving just
  before the shot. After four and a half minutes (four wrenches) a helicopter comes with them. A zombie has about 60 health; one of The Men 170 at first, up to 420 later.
- **They are enemies like the rest:** your pack, your zombies and your Ultimates go for them, frost slows them, Glacial Prison holds them.
  One pays 8 to 16 XP and 25 Flow. They used to be left alone by the pack.
- **Citizens** walk the streets, wait for a taxi, and are pirates for now, all of them one kind of person (`citizen_avatar.h`, PARENA
  `forgedinface/citizen.prn`): a face, a hat, a coat of their own. They run from the dead; one who is bitten to death gets up again a few
  seconds later in the same clothes, and every zombie has somebody's on. `make test-bigo-people`. Killing one costs nothing. Crows are scenery.
- **Shield packs:** the queue mode's, dropped now and then by what you kill (zombies 4 %, The Men 25 %, giant bugs 40 %).
  Walk or drive over one to fill your shield.
- The horde also hardens with time: from the first minute, 1 % more health a second, six times at most.

**On a tablet** (`ShankPit_OG`): tap a card to take it, the ultimates at the start as well (2026-12-23). It lights under your finger and is
taken when you let go on it; slide off to change your mind. Thumbs that were already on the glass when the cards came up take
nothing (PARENA `touch_rules.prn`, `touch-card-takes`). The Q, E and G icons over the bar are those keys under a finger: the ultimate, your
horde or the gun's own, the pheromone; hold one to keep it down. When it is over there are two buttons, A NEW CITY and BACK. The F button
is held like the key is (2026-12-24: it used to send the press alone, so a car's door never opened). `make lobby-touch` is the client on a computer with these controls, for a touch screen or the
autopilot's `fdown` / `fmove` / `fup`.

**Taxi missions (founder: "add Taxi missions just like crazy taxi citizens should flag you down").** Citizens stand at the kerb, waving, each in
a ring: **red** is a block or two, **yellow** three or four, **green** five to seven. Stop any street car in the ring and they jump in.
- The clock runs (a red one has about 15 s, a green one near a minute). The minimap draws the way along the streets, a marker floats over
  where they are going with the metres left (at the side of the screen when it is behind you), and chevrons stand at the corners you turn at.
- Stop in their ring in time and they pay XP, Flow and score: half as much again if you were quick, half as much again in a real taxi, and
  10 % more for each one in a row. Too slow and they get out; blow the car up and you have lost them. The clock waits while you choose a card.
- `packages/simulation/bigo_taxi.c`, PARENA `taxi_rules.prn` (`scripts/gen_taxi_rules.sh`), `apps/lobby/src/bigo_taxi_draw.c`.
  `make test-bigo-taxi` drives them in every kind of car (the bus and the big rig too) through the real city: somebody who brakes for the corners needs about half the clock,
  and at 32 km/h it is not enough. `SHANKPIT_BIGO_TAXISHOW=tier[,km/h]`: in a car, it drives itself, to look at. Runs recorded before this
  still play; new ones have the fares in them. You cannot hit a waiting fare, they jump back, and nothing hunts them.

**Cars (founder: "the city should have the bedrock racer cars and it should let you drive them through the zombie
horde").** BEDROCK RACERS cars are parked in the streets, always one near the start. **F** gets in and out, W/S/A/D drive,
Space is the handbrake. Running things over scales with speed and counts as yours. The bodywork takes
70 % of a hit on your health and wears out. These cars have a long-travel **suspension** (`BuggyState.susp`,
numbers in `rally_rules.prn`): they ride over bodies, kerbs and blocks up to about 1.2 m, and lean with the ground.
Race cars are untouched by it.
- **Fourteen kinds** (2026-12-23 and 25, founder: "can we add a few new cars?", "lets take it as an opportunity to add more cars to the
  city"), the same one in the same street for a city, and more of what belongs in a neighborhood. The rally car, and on its wheels a
  hatchback (light, turns best, 170 km/h), a taxi, a pickup, a van and a muscle car (0-140 in 6 s, 250 km/h); a boxy **off-roader**, a **long
  wagon** on a truck's frame, a **sports coupe** with a wing (it corners), a **SWAT van**, a **box truck**, a **school bus** and a **big rig
  with its trailer**. The Men have a long black **sedan** with fins and white walls that nobody else drives. Mass, power, grip, gearing, hull, size,
  paint, shape and engine note are PARENA `street_car_rules.prn` (`scripts/gen_street_car_rules.sh`);
  `apps/lobby/src/street_car_draw.c` draws them in the enemies' ink. **A car keeps its paint whoever gets in.** `make test-bigo-cars` drives
  them all; `SHANKPIT_BIGO_CARSHOW=ahead,turn,kind,paint` puts one in front of you.
- **The long ones are as long as they look** (`street-car-size`; `physics.h` `buggy_long_push`, `buggy_tow`; `bigo_cars.c` `car_box`): walls,
  bullets, people and other cars meet all of a bus, and it turns away from a wall its tail swings into. The trailer follows its hitch, cuts
  corners, folds when you back up (78 degrees, no more) and swings round what it meets. A heavy one hardly slows down for what it runs over.
- **They blow up** (2026-12-22). Bullets, rockets, blasts and hard crashes all wear the hull (300 on the rally car). At a quarter it burns, with
  a 5 s fuse and a GET OUT warning; at nothing it explodes. A blast hurts everything within 12 m, sets off cars beside it
  and pays you for what it kills. Five magnum rounds do it. Into a wall: 30 km/h is free, 70 costs about half the car,
  120 destroys it, throws you out and takes 45 health.
- **They fly and they corner.** Sprung cars have their own low gravity: about 1 s in the air off a ramp that gave 0.2 s
  before. On the throttle they turn 15-40 % tighter between 20 and 100 km/h; top speed is about the same.
- **The Men drive** from 2:30, to run you down (their squads come by car from the first): one black car, two from 4:30, three from 5:30. They follow the streets, slow for
  corners, run you over, and come round again. Shoot the car out from under them; when it burns they get out and walk.

- **Fixed for every wheeled car:** a ramp box was a solid wall to vehicles. Wheels now read the ramp's real surface.
- **Fixed for every mode with a shield: zombies, bugs and The Men could not hurt you.** The hit never told the shield's regen
  clock, so the next tick put the whole shield back. The headless tests did not run the regen and never saw it.
- **Tests:** `make test-bigo-men` (25 checks), `make test-bigo-cars` (42, the real vehicle physics).
  `SHANKPIT_BIGO_CLOCK=s` starts a run as if s seconds had gone by (debug).
- **Verified in the real client** under Xvfb: getting in, driving at 159 km/h over zombies and a Man, The Men hunting and
  shooting; a parked car
  shot until it blew up; a car driven into walls until it did; The Men's car reaching the hero through the streets. **Not tested:** by hand, with sound, or on a gamepad. The other modes the
  two fixes reach (nextown ZOMBIES, SURVIVAL) are harder now and have only been checked by their test suites.

**The Giant Zombie Bugs (founder: "we have parena code for a nn for zombie bug brain for molt and everything can we add
those enemies to the game give them a model that would fit the game").** These are witness_ai's own Giant Zombie Bugs.
Every move is decided by the hand-written 8-input / 8-hidden network in `PARENA/stdlib/shankpit/giant_bug_brain.prn`
(hunger, pain, swarm, molt pressure ... -> attack / flee / swarm drives). In BIG_O they are feral: no The Men holds
their key (`witness_ai_set_bugs_unleashed`), and they hear the loud pack from 160 m.
- One comes at 45 s, 130 m out (beyond the laser), and one more every 75 s survived, four at most.
- A bug feeds on the horde until hunger, or your laser's pain, turns its attack drive on you. Each zombie it eats makes
  it stronger and faster.
- **The molt, new:** `giant_bug_molt`. The run's clock fills `molt_pressure` (35 / 50 s per instar, +25 % a meal).
  When it fills, the bug sheds its shell (a pale husk stays behind) and comes out the next instar: 900 -> 1600 -> 2600
  HP, harder bites.
- **The model** (`bigo_client.c`, `draw_bug`): a hunched armoured thorax, a swollen three-segment abdomen whose seams
  glow the horde's green and pulse faster as the molt comes, red eyes, working mandibles, antennae, and six jointed legs
  on a tripod gait. Pale for a hatchling, teal at instar 2, black-violet at instar 3, 1x / 1.35x / 1.75x. A ring at its
  feet shows its health.
- A dead bug pays 10/18/30 XP and 30/50/80 Flow, and lies on its back for 4 s. A zombie a bug ate gives you nothing.
- `SHANKPIT_BIGO_BUGSHOW=1` puts all three instars in front of you when the run starts (a debug view).
- **Fixed for every witness spawn:** a spawn reuses a player slot and kept the last body's `in_strafe`. A fresh bug in a
  recycled zombie's slot slid away from the hero for good. `init_bot_player` now clears the inputs, and the bug tick
  zeroes strafe.

- **The city** (`packages/world/bigo_city.{h,c}`, numbers in `PARENA/stdlib/shankpit/bigo_city_rules.prn`): a seeded,
  endless grid of blocks in thirteen districts, each a patch about three blocks across: houses where the city is thin, towers
  where it is thick.
  **No two arrivals look alike (2026-12-25):** the seed also deals the *kind* of city (`bigo-kind-*`): OLD PORT, SUNBELT, HILL
  TOWN, CITY OF TOWERS, MILL TOWN, GARDEN CITY, NEON DESERT, LONG BLOCKS. Its kind decides how wide each street is (five tiers,
  from an alley 12 wide to a boulevard of 44 with a planted middle; two blocks with a green way between them read as one long
  block), how high and how stepped the hills are, how much the streets wind, which districts there are and what they are called,
  the houses and their colours, what is on the shops, the trees (leafy, October, palm, pine, poplar, bare), the light in the
  haze and the hour you arrive. Each has a name (GULL RIDGE, COYOTE STRIP), shown when you get there, and one landmark two or
  three streets away that you see over the roofs: a clock tower, a water tower with the name on it, a radio mast, a ring, a
  power station, a glass house, a big wheel or a spire (`bigo_city_icon`, `apps/lobby/src/city_icon.h`). ARCADE never deals a
  kind you had in your last three runs. STORY's city and runs recorded before this are kind 0 and did not move.
  New blocks (`packages/world/bigo_hoods.{h,c}`, `city_hoods.h`): ranch houses, rowhouses with stoops, blocks of flats, trailer
  parks, motels with a pool, self storage, greens, and strip malls of up to eight shops with a sign by the road and a diner.
  Two shops in a strip mall are open, with shelves, machines, lanes, booths or a workshop inside, and things to take.
  **It stands on hills (2026-12-24):** every crossing has its own height (low and gentle where the city is thick, high and
  rough where it thins out into houses), the streets roll from one to the next, never steeper than ten degrees, and
  whatever is built stands on ground levelled for it. The ground is a heightfield (`packages/world/bigo_ground.{h,c}`, a
  height every 4 units, drawn by `apps/lobby/src/city_land.h`), not boxes, and every point outdoors is walkable. Streets between houses bend (`bigo_street_off`).
  In a HILL TOWN they climb up to 14.5 degrees.
  One street in twelve is a sunken highway with bridges over it (`bigo_highway`).
  Landmark towers carry switchback ramps to a roof shrine. The founder's lofts (`build_loft_city`) and municipal
  buildings are baked at phi^2 (`tools/bake_bigo_prefabs.py` -> `packages/world/bigo_prefabs_gen.h`) and stamped into
  the lots near you, walk-in; farther ones are shells.
- **The sea (2026-12-25)**, after a prompt the founder pasted (`docs2/specs/BIGO_WATER_AND_COAST.md`): OLD PORT ends at the water three or six
  streets east of where you start (in STORY's city it is street 12): a promenade, a beach, piers on legs, lighthouses, buoys, fish, weed, and open sea
  as far as you care to go. MILL TOWN, GARDEN CITY, LONG BLOCKS and CITY OF TOWERS have a canal instead of a sunken highway about half the time.
  **You** wade, swim, dive (look down and go forward, or crouch), rise with Space, and Space at the top leaps out on to a pier. **F** takes a boat, 72
  units a second flat out against your 42 on foot; it rides the same waves you see (`ocean.h`, lift, pitch and roll from `vessel.h`) and can be shot
  and blown up. **Everybody else** stops where it gets deep, drowns when thrown in, and a car that goes in floods and puts you out.
  Where the water is: `packages/world/bigo_water.{h,c}`; what it does: `packages/simulation/bigo_sea.{h,c}` and `shankpit_water_step` in
  `shared_movement.h`; how it looks: `apps/lobby/src/city_water.h`; numbers: PARENA `bigo_water_rules.prn`. `make test-bigo-water` walks the shore, swims,
  sails, drowns zombies and compares the drawn wave with the one that lifts the hull, bit for bit. `SHANKPIT_BIGO_KIND=1` is OLD PORT.
  **Vessels (2026-12-26)**, founder: "Add more vessels. Jet ski, schooner whatever u think oil tankers etc" (`docs2/specs/BIGO_FLEET.md`, `make test-bigo-fleet`): every hull floats and steers by its own
  numbers; decks carry you while they sail; hulls shove each other by weight; at two wrenches and more The Men come in patrol boats with a gun in the bow; a tanker goes up in sixteen places, burns on the
  water and settles on the bottom. Checked headless and by pictures on Linux; not tried on a real tablet.
  **Islands (2026-12-25)**, founder: "ok do islands" (`docs2/specs/BIGO_ISLANDS.md`): out past the buoys, for ever, one to most cells of 416 m: a
  sandbank, a haven of pirates, a wood full of the dead, a wreck you can go into, a rock with a lighthouse, an outpost of The Men, a crater a boat gets
  into. Each has its own shape, name, jetty and boats, and something buried under a red X: stand on it and press E. The crew that buried it gets up.
  Bottles off the piers have maps in them. `packages/world/bigo_isles.{h,c}` (the land and what stands on it), `packages/simulation/bigo_treasure.{h,c}`
  (digging, who is there), `apps/lobby/src/city_isles.h` (how it looks), PARENA `bigo_isle_rules.prn`. `make test-bigo-isles` lands on, walks up and
  digs at hundreds of them; `./bin/bigo_isle_test say` lists STORY's.
  **Cover and climbing (2026-12-25)**, founder: "can we start working on gears of war affordances? like the taking cover and climbing, shooting from
  behind cover etc" (`docs2/specs/COVER_AND_CLIMBING.md`): C puts your back to whatever is there and high enough, a car, a wall, a corner; the view goes
  over your shoulder; right mouse leans out and aims, left mouse alone fires blind, Space goes over it or up it, and a jump and a hand get you onto a roof.
  The Men cannot see or hit you behind it, keep you there for a while, and come round. Nothing in a level is marked for it: the code asks the world with rays,
  so it works in every mode on your own machine and stops working when the wall is gone. Parked cars are solid now, and walls stop bullets. The Men do
  the same to you: they run behind barriers, cars and corners, kneel, come up to shoot, and go down again, and the streets have barriers, planters, crates and
  bricks along the kerbs for both of you. **Shift** (the stick held right up on a tablet) is a run between them, while your breath lasts. Not in games over the
  network yet. `make test-cover`.

  **BLACK DUCK (2026-12-25)**, STORY's second mission, founder: "one of the lawyer pirates recruits you ... make it somewhat mysterious like the ffxi quests"
  (`docs2/specs/BIGO_BLACK_DUCK.md`, which spoils it): the day after THE BLACK CASE somebody at PLANK LEGAL wants a word, and then noodles, and you are driving. What
  he wants after that the game does not explain. What you carry is in CARGO on your phone (P, or its icon on a tablet). `make test-bigo-counsel`.
- **Clothes:** WARDROBE on the phone (P) has five things for THE BIG O to wear: his own violet coat, a civilian suit, a lab smock, janitor's overalls and field gear. You see him turn round in
  each before you put it on; after that he has it on in ARCADE, STORY and COZYTOWN, seen from outside, on his sleeves when you look through his eyes, in the replay of the run, and the next time you
  play. Another skin from the SKINS menu goes over all of it.
  **They do something** (`packages/simulation/bigo_clothes.c`): The Men look for the clothes they saw. Two seconds out of their sight and into something they have not seen you in today, and they have
  lost you; if they see you change, or know those too, nothing comes of it, and they remember until tomorrow. In a smock or overalls the university takes you for staff: a stack out of the vault that
  no guard sees you take is not missed (they look away for about six seconds in sixteen; the words by the gold say when). The app says what an outfit would do for you just now. Not yet played by hand.

  **Tigersharks (2026-12-26)**, the founder's model (`docs2/specs/BIGO_TIGERSHARK.md`): a shark on two legs that the enemy scientists made. Every second scientist
  has one at his heels: a bite, claws, and a jump kick with a ring where it comes down; shoot the gills when it goes round you, side on; kill him first and nobody
  holds it. Another lives in the sea of OLD PORT and of STORY's city: a fin round you, then nothing, then it has you. In THE CRATER, in STORY too, a scientist sits
  on the rock and two go round him. In ARCADE the bot of `make sim-bigo` meets them; no person has yet. `make test-bigo-shark`.

  **With a controller (2026-12-29)**, founder: "can we work on making all the menues and the cards etc work with the controller? especially the D pad" (`docs2/specs/CONTROLLER.md`):
  the D-pad moves a light over every menu, card, shelf, lift and replay control, A takes, B goes back, and what the screen says names the controller's own buttons. In play it has the
  guns, the ultimate and the scent. Tried with a virtual controller through all of them; not yet with a real one. `make test-pad-menu`.

  **Raptors (2026-12-25)**, founder: "add velociraptor enemies that start spawning after you defeat duck / they should be coordinated high speed pack hunters"
  (`docs2/specs/BIGO_RAPTORS.md`): one of THE DUCK's eggs was not a dragon's. A pack comes up all round you, one of them shows itself in front, and the ones you
  are not looking at go for you together, at 60 to 70 units a second to your 42. Over cars and barriers without slowing down, up the wall if you are on a roof; kill one
  and the rest break off, let the last one run and it comes back with more. Her model, thirteen clips, through GOLDENBAND. `make test-bigo-raptors`.
  In STORY they are there from the first day (2026-12-28), about their own business until you come too near.
  **And nobody animates their legs any more** (2026-12-28), founder: "I want to do the same treatment, but for the velociraptors" (the dogs'): a body weighed out of
  her model, a real two-legged robot's motors, physics, and two trained networks, one that goes and leaps and lands, one that gets up. Hit one hard and it goes down, gets
  its legs under it and comes on. Neck, arms and jaw are still her clips, and so is a climb. The physics of a pack of eight takes half a millisecond a frame on a desktop core; not
  measured on a tablet.
  **So they look like machines too** (2026-12-28), founder: "we need to reskin the model so it looks like a robot raptor because it moves like a robot because it was trained to
  be one": green enamel on steel over her skeleton, a brass motor at every joint the physics drives, eyes that go from amber to red when it is after you, four lights on its back
  for what is left in it, a scorched wreck when it is dead, and a machine's voice (`apps/lobby/src/raptor_shell.c`).

  **Robot dogs (2026-12-25)**, founder: "add robot dogs; use GOLDENBAND; use real servo data use RL powered animations" (`docs2/specs/BIGO_HOUNDS.md`):
  The Men bring them, in black coats and ties, one with the first squad in ARCADE and up to four later, in STORY from two stars on and in the yard of
  their island. They run you down, leap, and have you by the leg; in STORY they smell you where The Men cannot see you, until you are in water. **How
  they move is not animated:** each is a physics robot with a real quadruped's masses and twelve servos with their maker's torque-speed curves,
  driven fifty times a second by networks trained with reinforcement learning in GOLDENBAND (`packages/goldenband/gquad.{h,c}`, physics and
  inference in PARENA `stdlib/goldenband`). So a hit staggers them, a shot leg limps because its servos have lost torque, and a dog on its back
  works itself up again. `packages/simulation/bigo_hound.{h,c}` (their will), `apps/lobby/src/bigo_hound_draw.c` (their look), PARENA
  `bigo_hound_rules.prn`, `assets/goldenband/robot_dog/` (body, clips, policies). `make test-bigo-hounds`; `SHANKPIT_BIGO_HOUNDS=3` puts three round you.
  Limits: no breath, so you can stay down for good; nobody is seen aboard the ships that pass; the weather does not change the waves; the first minutes at
  the coast were seen in the Linux client with simulated keys and simulated touch, not on a tablet or on Windows. Runs recorded before this play back
  in their city as it was, without the sea.
- **Houses and shops (2026-12-24)**, after a painting by the founder (`packages/world/bigo_lots.{h,c}` puts the boxes,
  `apps/lobby/src/city_lots.h` draws the rest): a suburb block is six or eight houses round an alley, boards in eight
  colours, pitched roofs, lawns, fences, garages, two of them open. A shopping patch has one petrol station (canopy, four
  pumps, a corner shop, a neon party shop, a row of small shops that are shut) and two supermarkets behind car parks,
  open when they are in the blocks next to yours. The pumps go up when shot, rammed or caught in a blast, and light each
  other (`packages/simulation/bigo_pumps.c`); cars stand in the driveways and car parks, and they are yours for the taking.
  A **row of shops** (`bigo_block_rows`, `city_tall.h`) is four or five side by side with flats over them, two rows to a block
  and a yard between: one in each row is open. **Towers** are glass, stepped stone or brick; their windows light up at night.
  Lamps, power poles with wires, hydrants, bins and leafy trees are
  `bigo_props.c` and `city_props.h`: drawn, not boxes, so they cost none of the cap, and you walk through them.
- **Streaming (2026-12-22):** the city refreshes around you every 16 m you move, at any speed, and detail goes where it
  shows. A founder building starts as a shell, wears its own big walls and windows as you approach (biggest on screen
  first), opens up about 130 m out, and then gains its small things. `make test-bigo-city` drives 12 cities: no box comes
  or goes within 60 m of you (before, a third of the rebuilds changed a building within 80 m, the closest at 24 m).
  Brick you shot stays shot across a refresh while its wall is loaded. Limits: the engine's 2048-box cap is still
  reached in loft districts (without the streets in it: 1200-2044), so more is drawn; frame rate on a real GPU has not been measured.
- **The run** (`packages/simulation/bigo_run.{h,c}`, numbers in `PARENA/stdlib/shankpit/bigo_run_rules.prn`): the
  backpack above, the bugs, and six of the DEADWEIGHT doc's 16 Flow Ultimates (Final Spark, Glacial Prison, Unbreakable
  Will, Requiem, Wish, Monsoon), which hit the bugs too. Crates give XP; rooftop shrines give Flow and an offer of cards.
  The first build ran a real D2 ship on a 6x6 grid (D2's core vendored as `packages/d2`). That is gone: it confused
  more than it added. Its numbers carry on: 105 a laser shot, the 3 s rail and cannon clocks, the 0.8 carry, the 0.5
  splash.
- **Zombies on terraces:** `witness_ai_set_floor_hook` lets a level tell the director where its street surface is
  (`bigo_city_street_y`, exact: 786/786 probe points land within 0.01 of it). Without it the director looked for
  open ground at y = 2/8, found none on a raised terrace, and the first build spawned **zero zombies**.
  `witness_ai_set_route_hook` routes chasers along the street grid (`bigo_city_route`). Every street is flat or one
  ramp, so the grid is always a way up: 60/60 routed walkers reach the spawn through the real collision, against
  56/60 walking straight. Nextown and other levels are unchanged (both hooks unset).
- **Fixed for every mode: chasing zombies walked away from you.** witness_ai (and citizen_actor / citizen_life) steer
  with a `(sin, cos)` heading (`atan2f(dx, dz)` at the target). The engine has moved bodies along `shared_movement.h`'s
  `(-sin, -cos)` basis since February (`4dd03e4`). So in the real client a hunting zombie faced the player and walked
  straight away. The headless tests integrate `(sin, cos)` and never saw it. Found by logging zombie velocity against
  yaw in a BIG_O run. `witness_ai_move_yaw` turns a managed NPC's heading into the engine's yaw at the two movement
  seams (`local_game.h`, the server's loop); `story_ai` (already on the engine's basis) is untouched. The new
  `test-bigo-run` check moves zombies the engine's way and fails without the fix (150 -> 212 m, away).
  This also changes nextown ZOMBIES, SURVIVAL and story citizens: they now come at you. Not yet played by hand there.
- **The pack is loud:** each pack tick alerts the horde (`witness_ai_alert_horde`) within `bigo-pack-noise-m`:
  60 m at the start, +1 m a second, 220 m from minute 3. A cleared street refills after 25 s
  (`bigo-director-kill-memory-ms`; the sandbox keeps 3 minutes). The director wants one more zombie every 10 s survived
  (`bigo-director-bonus`, capped at the 40 slots). It was every 15 s in the build that was played.
- **Tests:** `make test-bigo-city` (21 checks: the route guarantee over 300x300 crossings x 3 seeds, determinism,
  re-centring, every ramped street and 98 landmark roofs walked through the real `resolve_collision`, the street
  surface, the horde's route), `make test-bigo-rivals` (47: the scientists' API, owned hordes, the built-in brain), `make test-bigo-run` (191 checks against real director zombies and bugs: draft, every part
  of the backpack, every power's rule and price, the strains' bites, harvesting and splicing, climbing,
  the launcher, the bugs, offers, all six Ultimates, a 90 s night with the gentle-curve guard, death).
- **Verified in the real client** under Xvfb (seed 0x5EED, autopilot taking card 1 every 3 s, the hero standing still
  and never shooting): the draft, the city, the HUD with the live pack, level-up offers, Q (Flow spent), the horde
  arriving and surrounding you, the death screen (68 s, 50 kills, level 5, score 768), and the BIG O machine in the
  CONSTRUCT launching a run on F. **Not played by hand yet**, so balance is first-pass: an idle hero dies in about a
  minute, and a moving, shooting one should last much longer.
- **Founder content, found and not patched:** many of the loft stair wells stack each flight in the same footprint,
  so the flight above blocks your head at the top of the one below. 15 of 53 loft flights climb all the way at phi^2.
  This is the same in nextown's lofts.
- **Not yet:** there is no online play. The run's XP counts the zombies the director recycles far away as kills; that
  was so in the build that was played and is part of its pace, so it was left alone (a bug's meals are not counted). City refreshes cost about 1 ms in the real client (they were 30-140 ms, one hitch each time you crossed two blocks); the first build of a run is still 13-50 ms. Re-centring was verified by walking 1.4 km
  down one street in the real client: 4 rebuilds, terraces climbed (y 14 -> 42), the pack and horde carried on.

## PROTECT THE VIP: 6v6 rounds on destructible maps (2026-12-20)

Founder: *"protect the VIP mode? give it a full game treatment use shankpit fps server for server authoritative have it be
6 v 6 build out special levels in the shankpit engine using the destructable terrain thoughtfully"*. PROTECT THE VIP is
`MODE_VIP` (112) on `shank_server --vip`. Every rule is PARENA (`PARENA/stdlib/shankpit/vip_rules.prn`), every map is PARENA
(`vip_maps.prn`, authored with `PARENA/tools/vip_maps_gen.py`), both compiled in by `scripts/gen_vip_rules.sh`. Design and
numbers: `docs2/specs/PROTECT_THE_VIP.md`.

**Play it.** In the CONSTRUCT hub walk to the black-and-gold stand-up machine beside BEDROCK RACERS and press **F**: the
lobby starts `shank_server --vip` on UDP 6978 (loopback) and joins it; bots take the other eleven seats. Or run
`shank_server --vip [--vip-map 0|1] --port N` anywhere and join it with `shank_lobby --menu --no-level --host H --port N --join`.

**The game.**
- Two teams of six. Each round one team escorts. One of them is the VIP: 260 health, pistol or knife, a little slower. The
  escort gets the VIP to either extraction (the green beacons) and holds it there for 3 s. The assassins (red beacons) kill
  the VIP, wipe the escort, or run out the 2:00 clock.
- One life a round. Sides swap after round 6, first to 7 wins, and 6-6 plays a decider round. Then the next map.
- Loadouts: everyone has the rifle, magnum, blades and the hammer. Escorts add the shotgun (close screen), assassins add the
  sniper (long sightlines).
- **Breach charges:** every player but the VIP carries one. Hold **F** on brick, wood or glass for 0.4 s. It blows 2.5 s later
  with a rocket's force: a walkable hole in brick or wood, only a crater in concrete, nothing on metal. Walls stand again
  every round.

**The maps** speak one material language: metal is the skeleton (never breaks), concrete is where you hold, brick is where you
break through, wood is cover that wears away, glass is sight without cover.
- **EMBASSY:** the VIP walks out of a besieged embassy toward a helipad or a garage. The compound has one gate; two brick
  sections in its walls are the breach routes, for the escort going out or the assassins coming in.
- **RAILYARD:** out of a brick engine depot, across a yard of metal containers laid so no lane is a straight shot, past the
  brick signal box, to the train or the road gate.
- **OLD TOWN:** authored but out of the rotation. Bots won only 13% of escort rounds there, so it needs work first.

**Bots** fill every empty seat and play the objective:
- The VIP waits until an escort is ahead on its route, and backs off when it sees an enemy.
- Escorts walk ahead of the VIP along its path.
- One escort and one assassin plant their side's authored breach.
- Two assassins hold each zone; the rest hunt where their team last saw the VIP.
- They path on a grid rebuilt the moment a wall comes down, so every blown breach becomes a route.

**Status:** `make test-vip` plays real bot matches headless. Over two matches the escorts won 11 rounds and the assassins 12;
bots blew 30 walls open. A scripted UDP client and the real lobby (under Xvfb) joined a live server and showed the warmup,
the round banner, the HUD and live play. Not yet played by a person. No spectator camera for the dead (you wait out the
round). No voice or sound cues.

## BEDROCK RACERS: rally racing as a SHANKPIT game mode (2026-12-19)

Founder: *"a full adoption of the name bedrock racers as a game mode within shankpit os ... i want to race a real rally
car with gears and everything ... server authoritative from the beginning ... bots ... like real players."* BEDROCK
RACERS is `MODE_RACE` (111) on `shank_server`. It is not the WASM Bedrock Racers client. Every rule is a PARENA mod in
`PARENA/stdlib/shankpit/`, compiled into `packages/simulation/` by `scripts/gen_rally_rules.sh`.

**Play it.** In the CONSTRUCT hub (`shank_lobby --construct`, the default boot), walk to the orange-and-blue sit-down
machine beside the BRAWLPIT cabinet and press **F**. Pick the mode, the track and the bot count (0-7), then press
**ENTER**. The lobby starts `shank_server --race` and that many `shank_racebot` processes on UDP 6977 (loopback),
then joins as a client. Quitting the net game stops every process the cabinet started.

| Control | Keyboard | Pad |
|---|---|---|
| Throttle / brake (holding brake at a standstill selects reverse) | W / S | RT / LT |
| Steer | A / D | left stick |
| Handbrake | Space | A |
| Gear up / down (the first press switches the box to manual) | E / Q (or LShift / LCtrl) | RB / LB |
| Clutch (the first press hands you the clutch and the box for good; from then the car can stall) | C (held = floored) | right stick pulled back (analog), or X |
| Back on the track | R | Y |

On a phone (SHANKPIT_OG), the stick steers and the right-hand buttons turn into pedals while a race is on. The big button is gas, the low one is brake, the top one is handbrake and F puts you back on the track. The gearbox stays automatic.

**The car** (`rally_rules.prn`, `packages/common/rally_car.h`):
- A 1230 kg four-wheel-drive hatch with a 360 Nm turbo four (7400 rpm redline, 7600 limiter).
- A five-speed sequential gearbox plus reverse. It shifts automatically until you shift yourself.
- Launch clutch, wheelspin and grip that depends on the surface: tarmac, dirt, gravel, grass, mud.
- Rotating-mass inertia, aero drag, a handbrake that breaks the rear loose, and steering lock that narrows with speed.
- The car may rotate past its grip by 1.9x up to 25 km/h (hairpins pivot), easing to 1.15x by 55 km/h (power on at speed
  stays planted): at 30 km/h on full lock it turns as tight as the tyres allow.
- Slow corners get extra sideways grip (2026-12-21, `rally-low-speed-grip-permille`): 1.25x on tarmac, 1.4x on dirt and gravel
  up to 30 km/h, gone by 70 km/h. At 30 km/h on full lock that is 6 m on tarmac and 7 m on dirt.
- Engine braking that grows with the revs (the engine's own drag, `rally-engine-drag-nm`), so a lower gear slows you harder.
- **A real clutch (2026-12-20), for drivers who want it.** Press the clutch once and you drive a sim car. The engine spins on
  its own, joined to the gearbox by a clutch that bites, slips and locks. Let it out with too few revs, or stop in gear
  without it, and the engine stalls: "STALLED" on the dash, silence. Hold the clutch in to crank it (0.7 s), or bump-start a
  rolling car by letting the clutch out in gear. A clutch driver gets neutral (R - N - 1 - 5), a clutch bar on the dash, and
  instant shifts with the clutch in. Upshifts without it still work, as on a real sequential rally box. The ECU's idle
  control lets a careful pad driver creep away at idle; a dumped clutch at idle dies in about a quarter of a second.
  Every number is PARENA (`rally-clutch-*`, `rally-stall-rpm`, `rally-idle-assist-nm`, `rally-crank-*`, `rally-bump-start-rpm`).
  A keyboard press is a quick, clean release (0.4 s pedal travel), so launch with revs up; the pad's stick is the real pedal.
  Bots and players who never touch the clutch keep the self-slipping launch and never stall.
- Tested by `make test-rally-car`: 0-100 km/h in 4.5 s on tarmac (automatic, and the same 4.5 s on a clean clutch launch),
  5.3 s on gravel, 211 km/h flat out, 100-0 in 35 m. The clutch tests: idle in neutral, a throttle blip, a dumped clutch
  stalling in 16 ticks, the starter, a launch, a slow creep at idle, engine braking (2 s off the throttle at 82 km/h:
  -2.5 km/h clutch in, -7.8 in 3rd, -13.0 after a downshift to 2nd), stopping in gear stalls and with the clutch in idles,
  a bump start, R - N - 1, determinism. Not yet driven by a person; no window here.

**Tracks** (`race_tracks.prn`):
- **STADIUM DIRT:** the stadium's rally loop, 3 laps, dirt with gravel run-off.
- **TARMAC RING:** the race track's checkpoint ring, 5 laps.
- **CITY CIRCUIT:** a street circuit in the city, 2 laps.

**Modes** (`race_rules.prn`, run by `packages/simulation/race_director.h`):
- **CIRCUIT:** first to the flag.
- **ELIMINATION:** the last car is out every lap.
- **TIME TRIAL:** a 3-minute session; the best lap wins.
- **PRACTICE:** no clock.

Each race goes lobby, grid, the 3-2-1-GO lights, the race, results with points (25/18/15/12...), then the next track
in the rotation. Players who join mid-race wait for the next one. A car stuck or off the track is put back on it.

**Bots are clients.** `shank_racebot` (`apps/racebot/main.c`, driving logic in `racebot_rules.prn`) connects over
UDP and sends the same `UserCmd` packets a player sends. The server cannot tell the two apart. Run a public race
server and a bot pool by hand:

```bash
make server racebot
./bin/shank_server --race --race-mode circuit --race-track 0 --port 6977 --beacon-port 0 &
scripts/race_bot_pool.sh 6977 5
```

**HUD and sound** (`apps/lobby/src/race_client.c`):
- The HUD shows position, lap, race, last and best times, a speedo, a rev bar with redline and limiter flash, the
  gear and AUTO/MANUAL, the standings with gaps, a minimap, the start lights and a results table.
- Every car has its own engine voice (`packages/audio/engine_dsp.h`): its pitch follows rpm, and it includes the
  limiter cut, upshift pops and tyre scrub tuned per surface. The nearest 3 rivals are panned around you.
- Lap and finish chimes play. `make test-engine-dsp` checks the pitch with a Goertzel filter.

**Tests:**
- `make test-rally-car`.
- `make test-race`: all 3 tracks with 6 bots, elimination, time trial, practice recovery, and players joining and
  leaving.
- `make test-engine-dsp`.
- Headless screenshots under Xvfb: the cabinet menu, the grid, and racing on all three tracks with manual shifting
  and the handbrake.

**Limits:**
- The Windows release builds `shank_server.exe` and `shank_racebot.exe` into `bundled/` with a guarded mingw step.
  That step has never been run, so the cabinet on Windows is unverified until a release log shows both built.
- Only played on loopback so far. How the car feels over internet latency has not been measured.
- There are no damage, pit stops or saved records yet.

---

## BRAWLPIT runs inside the world as a WASM level (T0, 2026-11-08)

Founder: *"Boot the SHANKPIT world plus BRAWLPIT as WASM, BRAWLPIT in the foreground. Shift+M toggles to the world
view and pauses BRAWLPIT."* Since 2026-12-22 it starts minimized (*"can we start with brawlpit minimized"*). The same BRAWLPIT WOTAN serves on the web, compiled from PARENA to a 225 KB wasm32 module, its sixteen fighters' pictures included
(`assets/levels/brawlpit/brawlpit_level.wasm`; the web page has the new fighters once it is rebuilt), runs inside the game process:

| Keys | What happens |
|---|---|
| (entering a world) | BRAWLPIT loads minimized: paused behind the world, at its title screen. ARCADE and APOCALYPSE_CITY hide the "Shift+M" hint; the key still works |
| **Shift+M** | BRAWLPIT <-> the world. Leaving mid-fight opens BRAWLPIT's own pause menu; the world shows a "resume / close" hint |
| **Shift+X** (world view) | closes BRAWLPIT; **Shift+M** then loads a fresh one |
| **Ctrl+Shift+J** (Cmd+Option+J on macOS) | BRAWLPIT's PARENA source (`bp_level.prn`) in the editor overlay; Escape goes back into the game. Dev boxes only: needs `../PARENA` |
| (save the source) | the game rebuilds BRAWLPIT in the background (save in the overlay with F2, or in any editor); the new build swaps in on your next entry (Escape from the source, or Shift+M) -- LEVEL_SWAPPED. A save that does not compile shows the error at `file:line` and the running build is kept. Dev boxes: `../PARENA` + LLVM 18 (MONOREPO `BOOTSTRAP.md`); builds go to `var/levels/` |

**The arcade cabinet.** The **CONSTRUCT** tile on the main menu (and **ARCADE** under APPS)
enters the CONSTRUCT hub with the world in front. Beside the spawn stands a physical arcade cabinet: lit screen in
attract mode, a BRAWLPIT / WOTAN marquee, a status light (green ready, amber loading or paused, red failed). Walk up
(within ~3 m), **F: PLAY BRAWLPIT** loads the WASM level in front; **Shift+M** brings you back to the hub with the game
paused (F resumes it), **Shift+X** closes it. If the module can't load the cabinet's screen and light go red and say so
with the host's reason; F retries. The decisions are PARENA (`lm-arcade-*` in `level_manager_rules.prn`), the object and
the glue are `apps/lobby/src/arcade_cabinet.c`. Status: logic tested (`make test-level-manager`, 64 checks); the drawn
cabinet and the F flow are verified only as far as noted in the CHANGELOG -- not run on Windows or a real GPU. Open (not
built): WOTAN-side score/stat upload from the cabinet.

While BRAWLPIT is in front the world keeps simulating but gets no keys, mouse or pad (so in ZOMBIES an idle player
can still be attacked -- the contract's choice, flagged for review). How it fits together (contract:
`docs/T0_LEVEL_WASM_CONTRACT.md`):
- **A level is a mod.** It talks to the world only through REFLUX, with the same eight `reflux_host_*` calls every mod
  uses: BRAWLPIT announces `BP_MATCH_STARTED`/`ENDED` (1100/1101) and pauses itself on `LEVEL_HIDDEN`; the host
  announces `LEVEL_LOADED`/`SHOWN`/`HIDDEN`/`CLOSED`/`LOAD_FAILED` (1000-1004). A level's dispatch outside its own
  family is refused and counted, so untrusted code can't fake "level closed" or a button press.
- **Decisions are PARENA.** `PARENA/stdlib/shankpit/level_manager_rules.prn` (chords, the state machine, the fixed
  60 Hz step, SDL key -> DOM keyCode) generates `packages/simulation/level_manager_rules.c`;
  `PARENA/stdlib/brawlpit/bp_level.prn` is the level's surface over the game. The C is plumbing:
  `packages/wasm_host/` (`wasm_host` over a vendored wasm3, labeled STOPGAP -- imports are checked by PARENA's own
  `stdlib/wasm/surface.prn` before wasm3 sees them; `level_abi`; `level_host`, the whole lifecycle with no SDL) and
  `apps/lobby/src/level_shell.c` (SDL events in, one GL quad out).
- **Rebuild the module:** `make brawlpit-level` (needs `../PARENA` and LLVM 18, MONOREPO `BOOTSTRAP.md`);
  `make check-brawlpit-level` fails if the committed module or art is stale (the build is byte-reproducible).
- **Tests:** `make test-wasm-host test-level-abi test-level-host test-level-manager` (headless: the real module driven
  like a player, every load failure, traps, the refused dispatches, all 77 state x command cases), `make level-smoke`
  (the real lobby under Xvfb with real X key events -- the minimized boot, Shift+M, keys reaching BRAWLPIT, Shift+X, reload,
  Ctrl+Shift+J; needs python-xlib and Pillow), `make check-strict-t0` (the new C at `-std=c99 -pedantic -Werror`, gcc
  and mingw, -O1 and -O2).

Status, honestly: verified on Linux under Xvfb with Mesa software GL. **Not yet run on Windows or on a real GPU.**
Windows: `make check-windows` passes (all 155 lobby sources compile under mingw against the SDL2 2.30.10 kit, link symbols clean); not run on Windows. Not forwarded to levels: gamepad, hats.
Measured on the 2.2 GHz dev box: `level_tick` ~0.01 ms, `level_render` ~7 ms (960x540 software renderer in wasm).

## In-phone PELLEGRINO browser (2026-10-16)

The in-fiction SHANKPHONE (open with `P` during a match) has a `PELLEGRINO` tile that runs a real,
embedded browser inside the phone panel — not the Apps-page launcher tile above (that one spawns a
separate window). `packages/pellegrino_browser_embed/` wraps PELLEGRINO's `embed-nav-*` API (TLS 1.2/1.3
and HTTP/3-over-QUIC; no HTTP/2) and is linked into `shank_lobby` by `make lobby` as pre-built objects
(mbedTLS fetched via `../PELLEGRINO/scripts/fetch_mbedtls.sh`; needs sibling `../PELLEGRINO`,
`../PARENA`, `../EDITOR.GAME`, and `libsdl2-ttf-dev`). Regenerate the package with
`scripts/gen_pellegrino_browser_embed.sh`. Status: verified under Xvfb in `--zombies` — page renders in
the panel (live `https://example.com/`), typing a URL navigates, Esc returns to the phone home grid.
Limits: keyboard-only (no mouse), `h3://` not yet confirmed in-game (a standalone harness did fetch
`h3://cloudflare-quic.com/`), rendering of the example.com page looks washed out, Windows/`release.yml`
not wired. Details: `docs2/specs/PELLEGRINO_PHONE_BROWSER_STATUS.md`.

## Apps page (2026-09-22, platform pivot)

The lobby menu now has a second page — a small "APPS >" button next to the title flips from the
GAMES grid above to an APPS grid listing other EINHORN_INDUSTRIAL games as launchable entries:
DEADWEIGHT, PITVIPER, IDUNA (IDUNA.GAME), REDGARDEN, EDITOR (EDITOR.GAME), PELLEGRINO, and
ZOMBIES. Selecting one (same double-click-to-activate convention the GAMES page already uses)
launches that game's own real, unmodified native binary as a child process — SHANKPIT never
reimplements another game's UI, it just launches it; PELLEGRINO's own real keybinds (address
bar, link navigation, CSS/markdown toggles, scroll/quit — see `PELLEGRINO/README.md`'s own "Keys"
section) carry over unmodified for the same reason. ZOMBIES is the one exception: it isn't a separate game, it's this
same `shank_lobby` client self-relaunched (`/proc/self/exe` on Linux, `GetModuleFileNameA` on the
Windows cross-build) with `--host 127.0.0.1 --port 6971` so it lands pointed at the zombie
sandbox server (`shankpit-zombie.service`) instead of the default queue port 6969 — you still
click Join from the fresh lobby it opens, same as launching REDGARDEN still needs its own
ticket/matchmaker step. This is the first concrete step of the "SHANKPIT is the platform, other
games are apps inside it" pivot — see `docs/SHANKPIT_OS_NORTHSTAR.md` for the full scoping.

**Honest current status (2026-09-25): real and working, including the CI-shipped binaries.**
Founder real-time: "the shankpit os apps dont work - can we get it building with the CICD
binaries for all the apps even tho we dont have the signing set up yet." `release.yml` now
checks out all five sibling app repos (DEADWEIGHT, PITVIPER, IDUNA.GAME, REDGARDEN, EDITOR.GAME —
all real, public, separate repos), cross-compiles each for Windows, and ships them in
`ShankPit_Client_*.zip`'s own `bundled/` directory. **PELLEGRINO is not yet in that CI list** —
wired into the lobby's launcher and dev sibling-repo path (2026-10-16), and real-verified by hand
(Linux build, no Bazel, under Xvfb) in that session, but `release.yml` still only cross-compiles
the original five; adding PELLEGRINO to CI's checkout/build/bundle steps is real, named follow-up
work, not done here. `bundled/` is the exact real path
`lobby_app_binary_path` already looked for. Verified for real: a byte-identical local dry run of
the workflow's own embedded build script (same commands, same directory layout, same SDL2/
SDL2_ttf mingw devel kit CI downloads) produced all five working Windows `.exe`s clean. The dev
sibling-repo fallback path (`../../DEADWEIGHT/build/dw_gui` etc.) is untouched and still works for
a local monorepo checkout — the CI-bundled path is checked first now, same
`lobby_app_binary_path` logic as before, just no longer finding nothing. **Known, accepted,
separate gap, named on purpose (not the scope of this fix)**: none of these binaries are
code-signed — Windows SmartScreen/macOS Gatekeeper will show an "unknown publisher" warning on
first run. Real, separate follow-up.

---

## Real UX screenshot testing for shank_lobby (2026-09-28)

Founder real-time: "shankpit levels is down its just a blank screen can we add some ux screenshot
testing." `scripts/ux_screenshot_test.sh` (`make ux-screenshot-test`) boots the real lobby binary
under headless Xvfb, sends a real synthetic Enter keypress via the X server's own XTEST extension
(`python3-xlib` — `xdotool` isn't assumed installed) to open the real `LOBBY_LEVEL_SELECT`
("LEVELS") overlay (it's the first, default-selected menu tile, so Enter alone opens it — no mouse
coordinates needed), screenshots both the boot screen and the overlay, and fails if either is
suspiciously close to solid black. That's the real, live symptom this repo has hit before (see
this file's own SDL_CreateWindow/MSAA note elsewhere in the CHANGELOG) and the one just reported —
not a pixel-diff, a real "did anything actually render" sanity check. Verified live just now: both
screens pass against the current `bin/shank_lobby`, real screenshots saved for review.

A companion surface with the same name — the `/admin/nock` web admin tool's own "SHANKPIT Levels"
tab — lives in `IDUNA`, not here; see that repo's own `frontend/nock/scripts/ux_screenshot_test.mjs`
and `docs/NOCK_NORTHSTAR.md`.

---

## Current worlds / scenes

SHANKPIT is now a multi-scene game rather than a single arena. The active scene list in the current construct includes:

- **Garage Osaka**
- **Stadium**
- **Voxworld**
- **Dust Compound**
- **Oil Tanker**
- **Poo Poo Island**. :contentReference[oaicite:7]{index=7} :contentReference[oaicite:8]{index=8} :contentReference[oaicite:9]{index=9}

These scenes are connected by explicit portal routing. The garage currently serves as a major hub and can route players into multiple destination worlds, while some worlds also provide return routes back to the garage or to adjacent connected scenes. :contentReference[oaicite:10]{index=10} :contentReference[oaicite:11]{index=11}

---

## Building levels offline, no IDUNA (2026-10-30)

IDUNA's NOCK editor is still the web level editor, but it is not required to author a map any more.
`--edit-map` takes a registry level name or a `.json` path, and starts a **new empty level** when that
path does not exist yet (200x50x200, ground plane on, one brick material, one spawner):

```
./bin/shank_lobby --edit-map var/maps/mymap.json   # new level (or reopen it next time)
./bin/shank_lobby --level    var/maps/mymap.json   # play it (a server needs the same path)
```

You fly as a spectator: **B** places a box on the surface under the crosshair, **X** deletes the box
under it, **M** moves spawner 0 there, **F5** saves the op log, **F6** saves the whole level to
`var/maps/<name>.json`. F6 goes through `level_boxes_save_to_file` (`packages/world/level_boxes.h`),
which writes every field the loader reads -- walls/materials, spawners, buggy spawns, lab stations,
doors and buttons, nav nodes, characters, exits, zones, edu widgets, brick damage, `enclosed`, floor
tint -- so a save/load round-trip cannot silently drop authored objects. A successful F6 also deletes
the matching `.edits.json`: those ops are baked into the saved file, so replaying the log would apply
them twice. `make test-level-save` is the round-trip test, and it also re-saves the checked-in
`var/lab/lab.json`, the story-doors demo and `assets/tyler_levels/*.json` to prove real exports
survive. `make leveltool` builds a headless `./bin/leveltool` (`info` / `map` / `check` / `save` / `new`)
-- `map` prints a top-down ASCII view (`#` walls, `S` spawner, `C` character, `E` exit, `z` zone, `D`
door, `B` button) so a layout can be eyeballed in a terminal -- `--cell <units>` zooms (centred on
`--center x,z`, else spawner 0) and `--min-height <units>` hides short geometry such as a big floor
slab; `make check-levels` round-trips every checked-in export through it, so a map can be validated
without launching the lobby.

Still NOCK-only: glTF import, the widgets/materials screens, and streaming edits into a shared live
session (F5 plus `--edit-live`). Anything the in-game keys do not cover yet can be hand-edited in the
saved JSON.

## Local NOCK: browser + game live editing, levels as code (2026-10-30)

The cloud IDUNA/NOCK tooling is not always reachable, so the map editor also runs locally, with no
network and no database:

```
make local-nock                                   # http://127.0.0.1:8787
SHANKPIT_EDIT_SESSIONS_URL=http://127.0.0.1:8787/api/v1/shankpit-edit-sessions \
  ./bin/shank_lobby --edit-map levels/starter.json --edit-live
```

The browser editor (`tools/nock_editor.html`, served by the tool) and in-game EDIT MAP join the same
live session: an edit in the browser pushes the working level (`PUT .../level` plus a `level` event)
so the game reloads it, and the game's own box / spawner / avatar events show up in the browser.
Saving writes `levels/<name>.json` -- maps are plain files -- and commits them
(`level(<name>): N walls from local NOCK`); nothing pushes automatically.

The server is `tools/local_nock.py`, wire-compatible with the IDUNA handler the client was written
against (`packages/world/edit_sync.h`). `make test-local-nock` covers level save + commit, invalid
level rejection, session create/post/poll, working-draft push/fetch, long-poll wakeup and 404s (12
checks). Two honest gaps: one live room per run, and the event log replays whole rather than honouring
`?since` (the events the client applies are idempotent, so that just refetches the level).

The PARENA port is `tools/local_nock.prn` plus the previously missing dependency
`PARENA/stdlib/net/http_server.prn` (request parsing, case-insensitive header lookup, and response
serialisation). It now emits and runs: `make local-nock-parena` builds it (needs a `../PARENA`
checkout with `.parena-bootstrap`) and serves the same API as the Python runner, with the host
boundary in `tools/local_nock_host.c`/`.h` limited to the arena, env, file/directory access and the
session strings that outlive a request -- routing, JSON, level validation and the git commit are
PARENA.

Getting there needed four real VS0 emitter fixes (2026-10-30, each verified by compiling the
generated C with `-std=c99 -pedantic -Wall -Wextra -Werror`): variadic arithmetic (`(+ a b c)`
left-folds), `set!` on a top-level `(def ...)`, `println`/`print` in the runtime, and `&` on an
already-pointer-typed value (a match-bound `Ok` payload used to emit a real `void **`). `(< a b c)`
still fails by design, with a message that says why: a real chained comparison would have to
evaluate its middle operand twice.

Both runners now pass the same 16 checks (`make test-local-nock`, `make test-local-nock-parena`):
the PARENA one filters events by `?since`, validates sources and kinds, bumps draft revisions and
falls back to the saved level. Sessions are hardened on both -- the id segment must match the live
room (a stale client gets 404 instead of writing into the current one), a level name must be
slug-shaped before any path is built (the traversal defence), bodies over 4 MiB are 413, wrong
methods are 405, unknown sources/kinds are 400, and the event log is capped at 2000 entries with the
oldest dropped. Two limits remain, both named in `mk/local_nock.mk`: the PARENA runner is one room
per process and single-threaded, so `wait` is answered immediately and a client polls again; and it
checks that a level is an object carrying a `walls` array but not each wall's fields, which the
Python runner still does.

### NOCK is an APPS entry, not a terminal to keep open

The lobby's APPS page has a **NOCK** tile (`APP_NOCK`): it starts the server itself and opens
`http://127.0.0.1:8787/` in the system browser, so there is no separate `make local-nock` shell or
`.bat` to find first. In a dev tree it launches `bin/local_nock_parena` (build it with
`make local-nock-parena`) with `--root <this checkout>`, which is what makes saves land in
`levels/` and get committed here; a packaged build looks for `bundled/dw_nock` (`dw_nock.exe`) next
to `bundled/levels` and `bundled/tools/nock_editor.html`. If the port already answers -- an earlier
click, or your own `make local-nock` -- nothing is spawned and the tile just re-opens the tab, so
clicking twice is harmless. The server is spawned detached: it outlives the lobby, so the editor
keeps working after you quit the game. Window is bounded rather than guessed (the tab opens only
after the port answers, up to 2 s). Windows has no bundled binary yet, so the tile says
`NOCK server not found` there instead of pretending it started.

## Android client: shankpit-460 in a WebView (2026-10-31)

The arena shooter ships on Android as **shankpit-460**, the PARENA-compiled
WebAssembly build, inside a WebView. No C engine port: the module has zero imports,
draws its own 640×360 framebuffer, and the Android layer is a WebView plus touch
controls (`android/`, `apps/shankpit-460/`).

- **Matchmaking** keeps the web contract (`/api/v1/shankpit460/play` + `/status`).
  With no backend configured — the only state today — the game drops into the
  **local bot match** and says so, instead of retrying a dead endpoint.
- **Touch controls** are a virtual gamepad: left stick moves, drag aims, and six
  buttons cover fire / jump / crouch / reload / ability / weapon. Raw taps start the
  match, which is also what unlocks audio.
- **Ships in every release**: `release.yml` builds the APK and uploads
  `ShankPit_Android_<build>.apk` next to the desktop zips.

Honest limits: the arena is deathmatch-only (no zombies), there is no map editing
(NOCK is desktop-only), and there are no accounts. `node
android/tools/verify-web-bundle.mjs` is the check — it boots the real wasm through
the real touch layer and proves the offline path.

## Action bars: keys 1..9,0 and Shift/Ctrl/Alt banks (2026-11-24)

The weapon keys are now a WoW/Minecraft-style action bar whose rules are a PARENA mod (`PARENA/stdlib/actionbar/`, generated to `packages/simulation/action_bar_rules.c`; host glue in `apps/lobby/src/actionbar_host.c`). `1`-`9` and `0` pick slots 1-10; Shift/Ctrl/Alt + a digit pick banks 2/3/4; Alt+mouse-wheel cycles bank 1. Bank 1 is today's arsenal (1-6 weapons, 7 the bow, 8 hammer, 9 spray can, 0 empty), banks 2-4 start empty and are filled by plugins (other mods registering `abh_register_plugin`); precedence is player bind (macro) > plugin > default. The on-screen bar is optional: `actionbar on|off` (it persists), and the hotkeys work whether it is shown or not. Status: logic tested (`make test-action-bar`, `make test-action-bar-host`); the lobby links and its `main.c` compiles, but the bar has **not been looked at on a real display yet**; no plugin ships registered, and ability/item slots are not wired.

## Flight, key bindings and desk items (2026-11-24, verified headless 2026-11-26)

- **C-110 flight.** The prop plane now flies like a (light) sim: ailerons bank it into turns, the flight path follows the nose,
  climbing costs speed, wheel brakes and a real takeoff rotation, flaps, a stall warning and a recoverable stall, and an assist
  toggle. A gamepad flies it through SDL GameController (sticks + triggers; deadzone, response curve, invert-Y). Laws are the
  PARENA mod `airplane_rules.prn`; `make test-airplane-flight` checks damping, trim and stall headless.
- **Key bindings.** Pause menu -> KEY BINDINGS: WoW-style, up to 3 keys per operation, conflicts steal the key, saved to
  `keybinds.cfg`. Decisions in PARENA `keybind_rules.prn`; `make test-keybind` (69 checks).
- **Desk items.** A desk with a notebook, pencil, pencil sharpener, eraser, pen, ruler and scissors. Walk up to pick one up;
  U uses the held item (on another for combos, e.g. pencil + sharpener), O cycles, G drops. Rules in PARENA `item_rules.prn`;
  `make test-world-items`. Client-local (other players don't see them) and not in the key-binding table yet.

Status: all of this builds and passes its headless tests; the lobby was smoke-run under Xvfb. Nobody has flown it with a real
pad or played it on a real GPU yet.

## Android client #2: Netkit — scan, SSH, view-only VNC, written in PARENA (2026-11-24)

A second Android app, separate from shankpit-460: **SHANKPIT Netkit** (`android-netkit/`, page in `apps/netkit/`). It finds devices on the
network, opens an **SSH terminal**, **watches a remote screen over VNC** (view only) and **browses Windows file sharing** (SMB, read only:
shares, folders, text preview) — the tablet end of the founder's router-Pi / iMac
setup (`docs/NETKIT_NORTHSTAR.md`).

Founder real-time: *"ensure its all parena based mods first dev."* So the logic is **not Java**. The scanner's brain, the **VNC client**, an
**SSH client** (curve25519 + ed25519 + chacha20-poly1305, with its SHA-256/512, ChaCha20, Poly1305, X25519, Ed25519 and DES all written in
PARENA) and an xterm-style **terminal** are PARENA modules (`PARENA/stdlib/netkit/`) compiled to WebAssembly — no malloc, zero imports;
the page host is PARENA → TypeScript → the one generated `nk-host.js`; the Java is a socket pipe (`TcpHub`, `Prober`, `NetInfo`, a Keystore-encrypted
store) that never interprets a byte. No libssh2, no JSch, no hand-written JavaScript.

- **Credentials never go to an unaccepted host.** First contact stops at "Trust this device?" with the SHA-256 fingerprint, after the server's
  Ed25519 signature has been verified; a remembered fingerprint that changes fails before anything is sent (asserted on the wire).
- **View only by construction**: nothing emits a key, pointer or clipboard message to a VNC server.
- **Files is read only by construction**: the PARENA SMB client signs in with NTLMv2 (SMB 2.1, every request signed, server signatures
  checked) and has no code that writes, renames or deletes. It is checked against recorded real Samba and impacket sessions and in headless
  Chromium; it has **not been run against a real Windows PC yet** (`docs/NETKIT_NORTHSTAR.md` §6c).
- **USB tab: a text editor that saves to a USB drive** plugged into the tablet (Android's folder picker), and a **VNC kit** that writes
  `setup.bat` + `setup.conf` + `NETKIT.TXT` so a Windows PC with only a keyboard can be set up blind: one Win+R line, and the script
  says each step out loud. The editor is PARENA (`nk_edit.prn`); tested by specs and headless Chromium, **not yet on a real tablet and
  stick** (`docs/NETKIT_NORTHSTAR.md` §6d).
- **It is the SHANKPHONE (2026-11-26)** (founder: *"the shankpit net kit can be the shankphone and the shankphone itself can have a button for
  survival that launches OG shankpit as a level and collection of mods"*). The app is now called SHANKPHONE, and the garage is its home
  screen. A fifth object, **Survival**, plays the OG client's SURVIVAL mode inside the page. It is a **PARENA rewrite**, not the C
  client's OpenGL: shankpit-460's PARENA engine plus the CITY level and the survival mods (`PARENA/stdlib/shankpit_survival/`): waves,
  zombies, a knife start, guns on the roads, loot chests, and death ends the run. That is one 232 KB wasm with no imports, and it runs
  offline. Touch controls: a move stick, drag the picture to look, and Fire / Jump / Crouch / Reload / Ability / Weapon buttons. On a
  phone held sideways it goes full screen. Tested headlessly (31 game checks; Chromium at tablet and phone sizes). **Not yet played on a
  real phone, and no sound yet.** The package id is still `industrial.einhorn.netkit`, so installs update in place.
- **Ships in every release** as `ShankPit_Netkit_<build>.apk` (`release.yml`; `node android-netkit/tools/verify-web-bundle.mjs apps/netkit` is the
  bundle check).

Verified headlessly against things this repo did not write — a real **OpenSSH 9.6 `sshd`**, **asyncssh**, **libvncserver** (TightVNC's lineage)
and headless Chromium (488 checks in PARENA's `make test-netkit`: 402 on the modules, 65 running the generated page in Node, 21 in a real browser under
the app's CSP including pixel-exact canvas comparisons; plus 16 JVM tests for the shell). **Not yet run on a real tablet, the router Pi or the iMac** — there is no Android device or emulator in the
build environment. Honest limits: password SSH only, one cipher/kex set (a server without them is refused plainly), no Tight/ZRLE VNC, a fixed
100×34 terminal (a tablet, not a phone), scanner = TCP-connect sweep ≤ /22; the founder's packet capture, pager, stream deck and AR/Quest parts
are not started.

### Netkit status and next steps (2026-11-24)

The founder's spec ("Custom VNC Client: Affordances and Network Map", 2026-11-23) defines **VS0** as three deliverables. Where each stands:

| VS0 deliverable | Status |
| --- | --- |
| **0. The app** (scan, device list, SSH, view-only VNC, clear errors) | Every VS0 bullet is present (audited against the code, 2026-11-24). **Never run on a real device, and never against a real TightVNC** (tests used libvncserver). Handshake read-through says it should work with TightVNC 2.x (RFB 3.8, picks VNC auth over Tight, advertises only Raw/CopyRect/Hextile). |
| **1. Windows `setup.bat`** (TightVNC service, firewall, password, `vnc-log.txt`, run from `D:\`) | **Written and reviewed** (`ops/netkit/windows/`): self-elevates, installs the TightVNC MSI as a service, port-5900 rule scoped to the local subnet, sets the password, keeps the PC awake, verifies service + listener, writes `vnc-log.txt` (incl. the iMac's Wi-Fi MAC for the Pi). 9 defects fixed in review; passes its own linter (`lint_bat.py`). **Never executed on Windows**; TightVNC MSI property names are from memory, so the real check is a wrong-password test from the tablet. |
| **2. Router Pi** (Pi 3 B on 64-bit Ubuntu: Wi-Fi AP with the phone hotspot's SSID/password on 2.4 GHz, DHCP, NAT over USB tethering, fixed iMac address, one idempotent script) | **Written and reviewed** (`ops/netkit/router-pi/`): netplan + hostapd + dnsmasq + nftables, `--dry-run`/`--check`, SSH-lockout guard, no restarts on re-run, plus SD-card cloud-init snippets. 11 defects fixed in review. Verified only by `bash -n` and dry-run rendering; **never run on a Pi** (hostapd/dnsmasq/nft/netplan aren't installed in the build environment). |

**Real gaps the audit found against "one tap on the iMac shows its desktop"** (ranked):
1. **Screen-size cap:** a Boot Camp iMac at 5120x2880 (14.7 Mpx) exceeds the client's ~9.4 Mpx framebuffer cap and fails with "Remote screen is larger than this app can show". Fix: raise the cap/wasm memory, or request a smaller pixel format, or lower the iMac's resolution for VNC.
2. The "Screen" button only appears if port 5900/5901 answered during the scan, so an asleep iMac shows no VNC button at all. Fix: always offer VNC on pinned devices.
3. Pinning is manual (and keyed by IP when ARP is blocked on Android 10+); auto-pin the first Windows+VNC device.
4. No handshake timeout after TCP connect (a server that accepts and never sends RFB hangs).
5. A Tight-only server is refused (TightVNC's default offers VNC auth, so this is unlikely).

**Next, in build order** (spec "Build order"; IDs are `EMILY/BACKLOG.md` section 635):
1. **NETKIT-3**: install the APK on the tablet and SSH into any reachable server; fix what the real device finds (soft keyboard, Back, rotation, Keystore, scanning on Android 10+ where ARP is blocked).
2. Write the Ubuntu image to the Pi's SD card with the Wi-Fi/login preset (cloud-init snippets are in the router-Pi docs), boot it, find it on the phone hotspot, SSH in from the tablet.
3. **NETKIT-2**: run the router script on the Pi; done when the iMac joins its network on its own and reaches the internet through the phone.
4. **NETKIT-1**: run `setup.bat` on the iMac (phone hotspot first, then the Pi's network); done when `vnc-log.txt` shows the service running.
5. VNC from the tablet against the iMac. If TightVNC insists on Tight/ZRLE this is where it shows; **NETKIT-4** adds those encodings (needs inflate + JPEG in PARENA first).

**Still needed from the founder:** is the iMac's Wi-Fi 2.4 GHz capable and does the phone hotspot use that band; the Wi-Fi name/password (or copy the hotspot's exactly); the tablet's Android version. Later stages (packet capture + Tap Pi, pager, stream deck, AR/Quest, and the module interface) are NETKIT-6 and stay out of VS0.

## Lighting: one environment matrix, resolved in PARENA (2026-10-30)

Founder real-time: "we have cool weather effects but it doesnt work with the ambient lighting like it
always looks too dark everywhere ... we need more of a theory of all the lighting needs to talk to each
other." That was accurate. Weather (`sky_weather.c`), the day/night preset (`retro_lighting.c`), the
pause-menu ambient slider (`ambient_rules.prn`) and the emitters each adjusted the scene alone, and
every one of them could only subtract. A stormy night at slider 0 multiplied down to near-black walls,
because nothing in the engine ever asked "how much light does the world actually get right now?".

There is now one answer per frame. `PARENA/stdlib/shankpit/lighting_rules.prn` (generated into
`packages/simulation/lighting_rules.c`, i32 permille in and out, pure and total like every other mod
here) resolves the atmosphere into six numbers, and every consumer reads them instead of deriving its
own:

| output | what it means | who uses it |
|---|---|---|
| `env-occlusion` | how much sky light the weather actually blocks (capped at 0.78, so a storm at noon is dim daylight, never night) | sun/moon dimming in `env_matrix_apply` |
| `env-light-bleed` | the share the atmosphere **scatters back** | every surface, via `retro_lighting`'s sky bleed |
| `env-ambient-floor` | hard minimum for a surface's ambient term | every surface, via `retro_lighting`'s floor |
| `env-exposure` | low-end compensation for the dimming | diagnostic/lighting state |
| `env-emissive-scale` | 0.75..1.6, inverse of scene brightness | enemy outlines, shield FX |
| `env-emitter-range-scale` / `env-emitter-spread-scale` | reach vs. spread under fog | nothing at the moment (it was the flashlight, weapon 7 until the bow) |

Three ideas carry the fix. **Scatter instead of only subtract**: the bleed is added to every surface
in the sky's own current colour, so a gloomy sky fills shaded walls rather than just removing the sun --
which is what the old chain was missing entirely. **A floor, not a taste knob**: `env_matrix_apply_surface`
lifts a surface's combined ambient term to the floor with a uniform gain (floor ÷ brightest channel)
rather than clamping each channel, so a wall keeps its hue exactly instead of washing flat, and a
player at slider 0 in a storm still gets readable geometry. **Emitters trade reach for spread**: fog shortens a
beam and the same number widens it, derived from one value so the two can never disagree.

Nothing about this is per-pixel scattering. It is deliberately *not* described as Rayleigh/Mie
anything -- it models the three things that were actually broken (scattering, the low end, and
emitter response), not a physical sky model this renderer cannot support.

**Lightning is a light source, not a screen tint.** A bolt used to only flash
`sky_weather_draw_grade`'s overlay while the world underneath ignored it. `env-flash-boost` turns the
sky's own already-smoothed bolt intensity into extra scattered light in the same bleed channel (up to
0.30), whitened because a bolt is broadband, plus a matching exposure lift -- so a strike visibly
lights the storm deck and the walls beneath it, and stops when the flash decays. No separate state to
track: it is one more term in the same evaluation.

Cost: one CPU evaluation per frame, a pure function of the day/night clock and weather profile both
sides already broadcast in the world-clock packet. No server work, no new wire fields, no per-entity
state -- so every client computes the identical matrix bit for bit (asserted), which is the property
that keeps it cheap under MMO concurrence instead of syncing lighting around.

Verified: `make test-env-matrix` (the PARENA rules' purity/clamps, the clear-weather no-op, the
stormy-night regression through the exact surface function the renderer calls, the publish→surface
wiring, determinism, and the emitter trade-off). `make test-lighting-chain` then sweeps the WHOLE chain — every lighting preset × every weather state ×
slider 0/5/10 × three face directions — and asserts the invariants that must hold for all of them: a
shaded face never gets darker, nothing ends below the floor, no result escapes [0,1] or goes NaN, the
clear-noon-vs-clear-midnight swing survives (the matrix must not flatten the world), and the same
inputs give bit-identical pixels. Supporting that needed one real cleanup: the sun/fog evaluation
moved into a GL-free `packages/render/retro_sky_eval.h`, so `retro_lighting.c` no longer drags
`<SDL2/SDL_opengl.h>` in just to do arithmetic.

Not verified: `retro_sky.c` and the lobby are GL-bound and this sandbox has no SDL2 headers, so
`make test-ambient-boost` (recipe updated for the new link dependency), the `main.c` wiring and the
live look could not be built or seen; and `apps2/`'s duplicate tree was left alone.

## Current visual direction

SHANKPIT is pursuing a deliberately stylized visual identity rather than realism-first rendering.

Key traits in the current renderer include:

- **legacy OpenGL immediate-mode rendering**
- **retro sky and retro lighting systems**
- **procedural texture hooks**
- **distance fog / haze tuning per scene**
- **WEATHER: FULL / LEGACY** (2026-12-25): for a machine that cannot keep up. LEGACY is a clear day whatever the weather is: a plain sky in a
  few triangles, the sun, the moon and the stars; no clouds, no overcast, rain, storm or lightning, no fog lying on the ground, no wind. Night and day
  go on. SETTINGS on the main menu, the in-game menu (Esc), or `/weather legacy`; kept in `shankpit_display.cfg`. What it saves: the clouds
  and the fog. Drawn without a graphics card, a frame takes 20 to 27 % less in overcast and in a storm, and the same as before on a clear day.
- **GEOMETRY: FULL / SIMPLE** (2026-12-25), next to it, or `/geometry simple`: everything in BIG_O's city has one shape, the plain one it has from a way
  off, however near you come, so nothing changes in front of you: no frames, sills and posters on the walls, no litter and cracks in the street,
  no gloss, no lamplight worked out by the pixel, trees of fewer pieces, the ground in one coarser grade. What you can walk into, stand on and hide
  behind is the same. Things still come into view at the far end of the street.
- **What a frame of the city costs** (2026-12-25): its boxes are drawn a texture at a time, only those in view and only their near sides, and a line of
  text is one draw: some 2,500 `glBegin`s a frame where there were 20,000, in both settings, with the same picture.
- **weather-driven fog** (`packages/render/sky_weather.c`, 2026-09-27): each weather profile's fog in
  `assets/skybox/default.cfg` becomes a real visibility distance (clear noon ~3000 world units, rain ~850,
  storm ~540, plus dawn radiation fog that burns off by mid-morning). The whole world pass -- fixed-function
  geometry and the GOLDENBAND skinned-mesh shader -- fades out by that distance into the same colour the sky
  washes to; the sun shows as a pale disc through thick fog. Verified with headless Xvfb screenshots of the
  default arena and VOXWORLD. Limits: fog is uniform (no ground-hugging height fog, no directional sun glare),
  emissive light panels/glow billboards are not fogged, and the story cave is left on its own fixed haze.
- **weather now reaches the walls, not just the sky dome** (`sky_weather_light_state`, 2026-10-08): a storm
  used to darken only `sky_weather.c`'s own dome/cloud/precip visuals -- `RETRO_LIGHTING_DYNAMIC`'s scene
  ambient/sun/moon/fog (`retro_lighting.c`) never read the weather at all, a real gap named since the
  2026-09-22 engine-merge pass and never closed until now. New `sky_weather_light_state` adjusts the
  already-evaluated `RetroLightingState` in place using the sky's own already-smoothed `cover`/`storm`
  (dims ambient/sun/moon, floored so a storm at noon is dim daylight, not night) and `fog_wash`/
  `visibility`/`fog[3]` (blends world fog toward the sky's real weather-matched colour, tightens draw
  distance) -- the same numbers already driving the dome, reused rather than re-derived. Called once,
  unconditionally, for every mode. Plain host C (matches this file's own existing blend math), not PARENA.
  **Not build-verified**: `sky_weather.h`'s `SkyWeather` struct holds `GLuint` fields, so the file can't
  even be parsed without real SDL2/GL dev headers, which this sandbox doesn't have -- the same pre-existing
  limitation every GL-touching change in this README already carries. Verified instead by a careful,
  field-by-field hand check against both structs' real current definitions.
- **terrain shading from sampled normals**
- **“neon brutalist” block rendering**
- stylized accent elements like hot pink trails and cyan grid motifs
- scene-specific readability tuning for larger outdoor worlds and tighter indoor spaces. :contentReference[oaicite:12]{index=12} :contentReference[oaicite:13]{index=13}

The codebase is intentionally keeping a cheap, centralized “fake baked” atmosphere model so that look-and-feel can evolve quickly without re-architecting the entire game. :contentReference[oaicite:14]{index=14}

---

## Current networking model

SHANKPIT uses a **server-authoritative UDP model**.

The current protocol includes at least these packet types:

- `PACKET_CONNECT`
- `PACKET_USERCMD`
- `PACKET_SNAPSHOT`
- `PACKET_WELCOME`
- `PACKET_DISCONNECT`. :contentReference[oaicite:15]{index=15}

The client currently includes:

- client-side command history
- interpolation state for remote players
- reconciliation correction values
- spawn synchronization logic
- snapshot timing and time offset tracking
- structured network diagnostics and timeout logging. :contentReference[oaicite:16]{index=16}

The lobby client defaults to:

- host: `shankpit.okemily.com` (S459-36 -- the old `s.farthq.com` default silently pointed at a
  stale, different box; replaced with a fresh, never-cached hostname matching BRAWLPIT's own
  `<game>.okemily.com` convention rather than fighting DNS caching on the old record)
- port: `6969`. :contentReference[oaicite:17]{index=17}

This is still an actively evolving stack. The project favors clear packet semantics, aggressive diagnostics, and playable iteration over excessive abstraction.

---

## Team play and objective systems

SHANKPIT now has real team-mode support in both rules and world presentation.

That includes:

- team base markers
- team IDs on net players
- bot identity fields on net players
- team deathmatch variants
- online team deathmatch mode (`TDMO`)
- capture-the-flag state and rendering
- CTF pedestal / base anchors
- dropped / carried / home flag rendering logic. :contentReference[oaicite:18]{index=18} :contentReference[oaicite:19]{index=19}

A dedicated regression test exists for **CTFB carry melee**, confirming that flag carry attack behavior reuses the intended melee envelope and cooldown logic. :contentReference[oaicite:20]{index=20}

---

## Terrain and world systems

The project now includes an actual terrain package rather than relying only on block-map geometry.

Current terrain support includes:

- heightfield allocation and cleanup
- height sampling
- world-space containment checks
- normal sampling
- terrain rendering in the client
- terrain debug overlays
- scene-specific route / spawn / objective anchors over terrain-backed worlds. :contentReference[oaicite:21]{index=21} :contentReference[oaicite:22]{index=22}

This matters because SHANKPIT is no longer just a box-map shooter. It is now supporting larger outdoor spaces, racetrack-style terrain, canyon spaces, island spaces, and other scene-specific layouts. :contentReference[oaicite:23]{index=23}

---

## Bots

There are currently at least two bot-side code paths in the construct:

- a more direct / older bot sender
- a dedicated `apps/bot_client` implementation with a simple “brain” file, target acquisition, reward accumulation, and autosave behavior. :contentReference[oaicite:24]{index=24}

The current bot client can:

- connect to the UDP server
- load or initialize a brain file
- track visible players by scene
- target enemies
- shoot / move / strafe
- randomly jump / crouch
- save updated brain data after hitting a reward threshold. :contentReference[oaicite:25]{index=25}

Bot support is also part of the product strategy for team modes so the game remains playable before a large human player population exists. :contentReference[oaicite:26]{index=26}

---

## Skins

The current skin list is:

- BAT
- MAYRICE
- CYBORG
- PIRATE
- NINJA
- PIMP
- VIKING
- BILL
- GENIE
- WANDERER
- PINK
- GEISHA
- ALPINE. :contentReference[oaicite:27]{index=27}

Skin selection is persisted through:

- `shankpit_skin.cfg`. :contentReference[oaicite:28]{index=28}

The lobby also includes a dedicated **SKINS** entry. :contentReference[oaicite:29]{index=29}

---

## Repo shape

From the current construct, the repo includes work across these kinds of areas:

- `apps/lobby`
- `apps/server`
- `apps/bot_client`
- `apps/tests`
- `packages/common`
- `packages/simulation`
- `packages/render`
- `packages/world`
- `services/game-server`. :contentReference[oaicite:30]{index=30} :contentReference[oaicite:31]{index=31}

This reflects the current direction of the project:

- small native apps
- reusable low-level packages
- simulation and rendering split into packages
- services separated from the core client/server gameplay binaries.
## Bullet holes and destructible brick (2026-10-01)

Two world-reacts-to-your-weapon systems, both in the lobby/server build and both with a pause-menu toggle:

- **Per-gun bullet holes.** Every hitscan shot leaves a Half-Life-style decal on the wall, a different hole per
  gun (magnum / AR / shotgun / sniper). The textures are PARENA programs rendered by NOCK and served from
  IDUNA's `nock_textures` (live fetch, checked-in fallback). `make test-bullet-hole`.
- **Built-in cityscape (restored 2026-10-02).** The procedural `SCENE_CITY` removed by the 2026-02-14 "Update ..."
  commits is back as geometry + a level entry: a 25x25 district grid of towers with alleys/ramps/ruins, an elevated
  highway ring with ramps, curbside hydrants (~1,070 collision/render boxes), soft world edge + kill plane. Pick
  **CITY (BUILT-IN)** (row 0 of the LEVELS menu) or run `shank_lobby --city`. `make test-city` (geometry, spawns, bounds)
  and a real Xvfb screenshot verify it. Honest limits: single-player local deathmatch only -- not in the server
  rotation, no portal from the garage, and the old city alive-sim (huntsman, field agents, dragon heat events) is NOT
  restored (separate card); the ground slab is unlit-dark at night.
- **Third person (fixed 2026-10-02).** The orbit camera put the camera 6 units *in front of* the player looking away
  (z sign flipped), so the character was never visible; it now sits behind. It is also pulled in so it never clips
  into a wall, and shots are aim-bridged (`packages/common/third_person.h`): the eye aims at the point the camera's
  centre ray hits, so hits land on the crosshair instead of parallax-missing. **V** toggles first/third person in a
  local match (`--city --third` starts there). `make test-third-person` + a real Xvfb screenshot verify it. Honest
  limits: the V toggle is local-match only (in a networked match `third_person` comes from the server snapshot);
  the old Feb-2026 shoulder-offset reticle/ADS camera is not restored.
- **Rotated cubes and ramps (not a grid world).** A NOCK cube can carry free rotation (`rot_x/rot_y/rot_z`, Euler degrees, Rotate-mode
  gizmo with 15-degree snap or arbitrary) and a **Ramp** checkbox (still a cube in the data; a real wedge in game). Server and client
  physics (`packages/common/obb.h`, shared) collide the player (four stacked spheres), hitscan/`trace_map` and ground height against
  oriented polytopes; walkable slopes (< 60 degrees) lift the player, steeper faces act as walls; the lobby renderer draws the
  rotation/wedge; leaving a ramp onto a plain cube steps up the small seam lip. `make test-obb` (pure math + real engine paths, ASan/UBSan);
  the live registry level `TUTORIAL_RAMP` (ramp, turned ramp, 45-degree cube, tilted plank) is a worked example and was walked
  through the real engine paths from its live export. Honest limits: never seen in a live GUI/match; rotated
  cubes skip the glass/emissive/specular extra passes and the per-fragment litbox shader and are never brick-fractured; bots,
  zombies, projectiles and buggies still treat a rotated cube as its un-rotated AABB.
- **Destructible brick.** On any level (NOCK/registry level, any mode), a box whose material is `brick`, `concrete`, `wood` or `glass`
  can be shot, blasted and breached (per-kind HP/resistance from PARENA: concrete 120 HP, wood 60, glass 10 and shatters
  on any hit; **glass** also has its own transparent `glass` shader whose cyan RGBA tint is a PARENA function,
  `on-glass-tint` in `brick_rules.prn` -- create a material with shader `glass` in the NOCK materials screen; the render
  pass is verified to compile/link on a real GL context but a glass box in a live level has NOT been screenshotted yet): the box is overlaid with ~3-unit cells, each with HP (PAPERCRAFT's Paper Engine
  decisions -- material resistance, damage tiers, distance falloff -- plus SHANKPIT weapon rules, all PARENA:
  `PARENA/stdlib/papercraft/*` + `stdlib/shankpit/brick_rules.prn`). A destroyed cell becomes a real hole: the
  surviving volume is re-expressed as ordinary collision/render boxes, so movement, hitscan, rockets and
  lighting all see it. Rockets open player-sized holes; blades don't scratch it; floors/slabs, doors and
  other materials (metal, lights) are indestructible. The server is the only authority (`PACKET_BRICK_STATE`,
  idempotent per-cell HP, repeated and refreshed so a late joiner or a lost datagram converges); cracked/gone
  cells throw papercraft-style debris and take their bullet-hole decals with them. Example level in the
  registry: **TUTORIAL_BRICK** (LEVELS menu). `make test-brick` (engine + real-engine integration, ASan/UBSan),
  `make brick-e2e` (real server + real packet clients). Honest limits: custom-level (NOCK) maps only -- the
  hand-built legacy scenes (garage, stadium, ...) are not destructible; melee does not damage brick; one shared
  900-piece geometry budget per level (a damage that would exceed it is refused, never half-applied); damage
  resets with each match.
- **Physical broken brick and falling geometry (2026-10-16).** Broken brick is no longer massless particles: it is rigid
  bodies on GOLDEN BAND's XPBD solver (`packages/goldenband/grb.c`, wrapped by `packages/simulation/brick_bodies.{h,c}`).
  A cell that is shot or blasted out throws two **shards** (0.2 m blocks; glass a thin plate) with `mass = density x volume`
  (brick ~15 kg) that inherit a fraction of the impact -- a bullet's direction at 3% of 300 m/s, a blast's radial push -- then
  drop, bounce, tumble, heap up on the floor and slide/tumble down ramps (oriented boxes and ramps collide through `obb.h`).
  Separately, **geometry that loses every connection to the world falls**: after each change a bounded flood fill
  (`bf_detect_detached`) checks the cells next to what just went; a region that reaches neither the ground nor any
  non-destructible solid (floor, frame, metal) is cut off, removed from the static collision at once and becomes one rigid
  chunk with mass = the sum of its cells -- shoot a circle out of a glass pane and the disc drops, with a seeded sideways drift
  and tumble (strongest for glass) instead of falling dead straight. Level-author geometry deliberately floated in mid-air
  keeps its majority (only the minor fragment of a cut falls). Mass is **configurable per NOCK material**: the Materials screen
  has a Density field (kg/m^3; migration `202610160005_shankpit_materials_density.sql`, exported as `density`; 0 = engine default:
  brick 1900, concrete 2400, wood 600, glass 2500 -- "made up", editable). The server only decides which cells are gone
  (the chunk id rides the `PACKET_BRICK_STATE` pad byte); each client simulates its own bodies, so they are cosmetic and
  not synced between machines. `make test-brick` covers mass, falling, piling, the ramp slide, detachment (ground, frame,
  floating, client mirror) and a glass chunk through the real engine glue. Honest limits: bodies do not collide with
  players or push anything; chunk shape is its bounding box and chunk-vs-body collision does not exist (shards pile on each
  other as cubes, a deliberate fake); chunks over 256 cells stay put; the bodies are cosmetic per client (a late joiner sees
  none of an earlier fall); not yet confirmed visually in a live match (headless tests only); the Windows build compiles the
  same code but is CI-only.

## Chat channels: SHANKPIT as the telepresence app (2026-11-17)

Founder: *"the telepresence app is shankpit itself the engine has all the features we just need to bundle in the
affordances it will start with world of warcraft style chat channels for back channeling"*. Everyone in a
networked session can talk across the whole world, in side channels, or one to one, the way WoW players do.

| You type | What happens |
| --- | --- |
| **Enter** / **/** | opens the chat box (`/` with the slash typed). The prompt shows where Enter sends: `Say:`, `[2. backroom]:`, `To [Bjorn]:` |
| text | the sticky type: Say until you pick another. Say, a channel and a whisper are sticky; yell is not |
| `/s` `/say` | nearby: 40 m, same scene |
| `/y` `/yell` `/sh` | far: 300 m, same scene |
| `/1` ... `/10` | a numbered channel. Everyone starts in **General** as `/1` |
| `/join name` | joins or creates a channel, which takes your lowest free number (WoW numbering, each player's own) |
| `/leave n` | leaves a channel |
| `/w name text` (`/t`, `/tell`, `/msg`) | whispers one person, anywhere. `/r text` replies to your last whisper |
| `/chatwho n` | lists a channel's members |
| `/name newname` | claims a display name. By default it's your IDUNA display name, else `SHANKPIT_CHAT_NAME`, else the server's `P<slot>` |
| `/chathelp` | the short version of this table |

Any other `/command` is still the macro language. Lines are coloured the WoW way: say white, yell red, channels
peach, whispers pink, notices yellow. Long messages wrap (up to 200 characters).

**How it's built (PARENA first, REFLUX everything):**
- **Rules:** every decision is `PARENA/stdlib/shankpit/chat_channel_rules.prn` → `packages/chat/chat_channel_rules.c`
  (`scripts/gen_chat_channel_rules.sh`). That covers the ops, kinds and notices; channel numbering; name and
  channel-name rules; who hears what (range, scene, membership, target); flood control (6 messages per 5 s);
  colours; sticky types; and the REFLUX family. The C is plumbing.
- **Wire:** `PACKET_CHAT` (27, `protocol.h`). The server binds a display name to each slot, so nobody can speak as
  someone else, keeps the channel table, and routes by its own view of every slot (`packages/chat/chat_server.c`).
  It also dispatches `CHAT_ROUTED` (1204) for server-side mods.
- **Client:** `packages/chat/chat_client.c` turns server packets into REFLUX rows: `CHAT_MESSAGE`/`JOINED`/`LEFT`/
  `NOTICE` (1200-1203). The chat mod polls REFLUX for the pane's lines, so any other mod (a level, the stream
  overlay, a notifier) can react to chat the same way.
- **Test:** `make test-chat-channels` (headless, 79 checks). It runs one server and five clients over a packet
  queue: names, General, numbered channels, range and scene, whispers and `/r`, sticky types, flood control, limits,
  offline, a lost hello, a dropped slot and hostile packets.
- **Not verified:**
  - The lobby wasn't built or run with this; SDL2 isn't on the dev box, so CI's lobby build is the check. The
    server's `main.c` was syntax-checked with the chat wiring.
  - While BRAWLPIT is in front it keeps Enter; press Shift+M to the world to chat.
  - UDP can drop a line (only the hello is retried).

## /ascend: your WoW guilds' Discords (2026-11-17)

Founder: *"im in these guilds and the message of the day has the discord info but i dont want to type it in on my
wotan account ... i should be able to type /ascend in the shankpit terminal to sync my discord from the wow data"*.

- **Where the data comes from:** the Collection's **GuildHerald** WoW addon logs every guild Message of the Day and
  guild info text, and the Discord invites in them. PARENA's `scripts/collection-guild-feed.sh` turns that into
  `COLLECTION_GUILD_FEED` (REFLUX rows + names) and an NDJSON log stream (`COLLECTION_GUILDS_LOG`) for community
  work.
- **In SHANKPIT's chat box:**
  - **`/ascend`** lists each guild and its `discord.gg/...` links.
  - **`/ascend join`** opens the next 5 in your browser, so Discord can take you in; the rest wait for the next
    `/ascend join`, and nothing opens twice in a session.
- **Why it doesn't join for you:** Discord doesn't let an app put a person into a server (that needs a bot already in
  each server), so joining stays one click in Discord, which also shows the servers you're already in.
- **Rules:** PARENA `stdlib/shankpit/ascend_rules.prn` → `packages/collection/ascend_rules.c`
  (`scripts/gen_ascend_rules.sh`). It decides which feed rows count, 5 links per join, and the invite-code check
  (applied again before any URL is built). The feed's rows go through REFLUX; opening links dispatches 3085.
- **Test:** `make test-ascend` (31 checks).
- **Not yet:** linking your Discord account. It would need Discord sign-in on IDUNA (the way HSRIP signs in to Twitch)
  and a Discord app from the founder.

## The global chat bridge (2026-11-17)

Founder: *"WE NEED THE CHAT BRIDGE TO WORK GLOBALY"*. A world's **General** channel joins IDUNA's cross-game chat
bus (`POST/GET /api/v1/chat/messages`). The same bus already carries GFD's MUD and server, REDGARDEN's Battlegrounds
client, BIG_O, GTA7 on EINHORN_SURVIVAL and SHANKPIT's phone app. Lines from other worlds appear in General tagged
with where they came from: `[1. General] [MC:Steve]: hi`, `[GFD:Goblin]`, `[SHANKPIT:Freya]` (another SHANKPIT
world), `[SP:Pip]` (a phone). Only General crosses; say, yell, whispers and custom channels stay in the world as
its back channels.

- **Rules:** PARENA's `stdlib/shankpit/chat_bridge_rules.prn` → `packages/chat/chat_bridge_rules.c`
  (`scripts/gen_chat_bridge_rules.sh`). It decides the sources, who shows what, what goes out, tags, the loop
  guards, and pacing (every 2 s; 25 lines a poll; 64 queued while the bus is away, oldest dropped first). The
  same rulebook compiles to Java for GTA7.
- **Loops:**
  - A world never shows its own lines.
  - Every SHANKPIT server posts as `shankpit_server`, so each remembers the ids of its own posts and skips only
    those; two SHANKPIT worlds still hear each other.
  - A line that came in over the bridge never goes back out.
  - A world joining doesn't replay history: its first reply only sets the cursor.
- **Turning it on (server):** set all three, with no defaults:
  - `SHANKPIT_IDUNA_URL`
  - `SHANKPIT_IDUNA_AGENT` (an IDUNA agent for this server, like GTA7's `GTA7-SERVER`)
  - `SHANKPIT_IDUNA_SECRET_FILE`

  The worker thread speaks HTTPS through `curl`. The secret and the bearer token only ever live in 0600 files in a
  private temp folder, never on a command line or in a log.
- **IDUNA needs** `shankpit_server` accepted as a `sender_source`, and the agent created (IDUNA PR).
- **Test:** `make test-chat-bridge` (40 checks). The worker itself isn't unit-tested (it's network code).
- **REFLUX:** 1205 a General line queued for the bus, 1206 lines shown from another world.

## The Collection overlay: Self Found on the stream (2026-11-17)

Founder: *"ship all of this into the SHANKPIT stream overlay ..."* and *"PARENA FIRST MODS FIRST REFLUX ALL THE
THINGS"*. The Collection of Value's **Self Found** WoW addon tracks every character's transactions. Each character
stays self-found until it buys or posts on the auction house, trades with a player, takes mail from any player, or
withdraws from a guild bank. It also maps every vendor it visits. This mod brings that data into SHANKPIT.

- **How it gets here:** WoW SavedVariables → PARENA's `scripts/collection-sf-feed.sh` (outside the game) → a
  feed file of REFLUX rows (3072-3075) → `CollectionBridge` dispatches them into this client's REFLUX log →
  `CollectionOverlay`, a REFLUX mod, polls them.
- **Where the decisions are:** in PARENA, `stdlib/shankpit/collection_overlay_rules.prn` →
  `packages/collection/collection_overlay_rules.c` (`scripts/gen_collection_overlay_rules.sh`). That covers which
  rows are the Collection's, the colour and order of each status, when a banner shows, lines per surface, and
  timing. The C is plumbing.
- **Turning it on:** set `COLLECTION_FEED` to the file the PARENA script writes. There is no default; while it's
  unset the overlay says so. The feed file is re-read every 5 s when it changes.
- **Ctrl+Shift+C** in broadcast mode (F3) toggles the overlay. It shows "SELF FOUND n/m", the characters in
  colour (green: since level 1; amber: since tracking began; red: broken), and a red banner when a character has
  just broken. It is drawn into the program view **before** the native stream reads the frame, so stream viewers
  see it.
- **Also built, not wired into a screen yet:** `collection_terminal` (`sf`, `sf vendors`, `sf help`) for a terminal,
  and `collection_apps_html`, a full page for the OS APPS grid (which PELLEGRINO draws).
- **Test:** `make test-collection-overlay` (headless, 51 checks). It covers the real feed PARENA's test writes, a
  character newly breaking, 300 characters through the 256-row REFLUX ring with none lost, reload-on-change, the
  "off" states and HTML escaping.
- **Not verified:** the lobby itself was not built or run with this; its CI build is the check. Not built yet: the
  social meeting terminal and 3D telepresence surfaces.

## Broadcast cameras, director and native stream (2026-10-02)

For esports: **F3** (or pause menu -> BROADCAST CAMERAS) puts you behind a camera rig. The *program* camera fills the
screen as a clean world view with a red LIVE tally; the other cameras run live in **multiview** tiles along the bottom
(program red, next-up green; **F5** toggles). A rig is any mix of fixed tripods, follow-cams, orbiters and drones, each run
by a simulated **operator** -- it lags the action by a human reaction time (rookie 700 ms, veteran 120 ms), leads a moving
subject, zooms tighter on distant action and shakes a little -- and an **auto director** that scores every player
(close to an enemy, moving fast, just got a kill, shooting, low health), holds each shot a minimum time and only cuts to a
clearly better one. **F4** hands the cuts to a human (`[` `]` pick the camera, `,` `.` pick who to watch). All of those
decisions are a PARENA mod (`PARENA/stdlib/shankpit/camera_rules.prn`, hand-derived tests, `make regen-camera-rules`).
The rig is a JSON file -- `shankpit_camrig.json`, loaded at startup, saved when broadcast turns off, round-trips exactly,
bad files are rejected -- the scene collection of a native stream. `make test-camera-rig`.

**Native stream (the OBS replacement):** **F2** (or pause menu -> STREAM OUT) pipes the *clean* program feed (no HUD, no
tiles) out as raw video into an encoder: `rtmp://...` goes out as FLV (set `SHANKPIT_STREAM_URL` or put it on the first
line of `shankpit_stream.cfg`), anything else is a file (default `shankpit_stream_out.mp4`). Targets are whitelisted before
they ever touch a shell. **The encoder is ffmpeg -- a labeled STOPGAP** (replacement PARENA H.264 encoder + RTMP muxer are
logged in `EMILY/BACKLOG.md`). **ffmpeg is NOT bundled** (card #618) -- install it onto `PATH` on Windows or Linux first: `docs/FFMPEG_INSTALL.md`.
`SHANKPIT_STREAM_SINK_CMD` swaps in any program that reads raw rgb24 on stdin.
`make test-stream-out` runs headless with no ffmpeg.

Verified live: headless Xvfb screenshots of the real lobby (`--city`) in broadcast mode -- follow cam, orbit cam, three
multiview tiles, manual camera switching -- and a 1280x720 stream of 88 whole frames captured to a raw file through the
real capture path, one frame decoded: clean program view, right way up. Honest limits: **ffmpeg is not installed on this
machine, so the actual encode/RTMP path (the ffmpeg command line) has not been run** -- only its construction and the
capture-and-pipe are tested; the stream carries no audio; it runs at the window's size; the director does not check line of
sight; cameras are not yet editable inside the game (edit `shankpit_camrig.json`, or NOCK later).

## Hammer (weapon 8, key 8) -- the demolition tool (2026-10-02)

A heavy melee tool built for destructible brick. A swing hurts a player in reach (70 damage, no headshot bonus: two
honest hits kill; slow 42-tick swing, no ammo, no reload) **and strikes the wall in front of you** (reach 7.5 units)
through the same map-damage surface hook zombie claws use; PARENA's `brick_rules.prn` counts the hammer x3 against
masonry, so a 6-thick brick wall opens in 2 swings (the magnum needs ~7 bursts; blades still do nothing).
`make test-hammer` (physics: hurt, cooldown, reach, hook) and `make test-brick-world` (real destruction).

**The model comes from NOCK.** Model the hammer in Blender, import it through the Widgets tab's glTF importer, and save it
as the widget **`MODEL_HAMMER`**. IDUNA serves it read-only at `/api/v1/shankpit-models/MODEL_HAMMER` (only `MODEL_*`
widgets are public); the lobby fetches it in a background thread at startup, caches `shankpit_model_MODEL_HAMMER.json`,
and draws its boxes in hand in first AND third person. However it was modelled, the client puts the longest axis along
the hand, the heavier end forward and scales it to fit (`packages/render/held_model.h`, `make test-held-model`). With no
widget (or offline on a first run) a built-in wooden-handle/steel-head hammer is drawn, so it is never invisible.
Honest limits: no dedicated hammer sound (reuses the katana swing), the 1p swing is the shared recoil animation, the
widget model is boxes (one per Blender mesh object, rotated parts become their bounding box), MAX_WEAPONS went 8 -> 9
so a server and client must both be on this build, and none of it has been seen in a live match yet.

## Assault rifle grenade (weapon 3, E / right click / controller LT) (2026-10-30)

The AR's ability is an underbarrel grenade, fired by **E**, by **right click**, or by the
controller's **left trigger** (fire is the right trigger). Right click is a separate input bit
(`BTN_ABILITY_2`) rather than a copy of E, because right click is also the sniper's zoom -- a shared
bit would spend the sniper's storm charges every time someone scoped. Both AR inputs share one
cooldown (260 ticks), so alternating them does not double-fire.

It is a real travelling projectile, tuned by `protocol.h`'s `AR_GRENADE_*` constants: 2.2x the base
4.0 units/tick (~9 units/tick -- fast like a rocket, but you watch it fly), `AR_GRENADE_GRAVITY`
0.22 units/tick² so it **arcs down** instead of flying dead straight, 75 damage with linear falloff
to 40% at the 4.5-unit rim. Detonation goes through the same `explode_splash` path the missile uses,
and the blast now carries the *firing weapon's own id* (`Projectile.weapon`), so it carves
destructible brick with the AR's x2 multiplier from `brick_rules.prn` instead of a rocket's x5: a
grenade opens a hole in a wall, a missile deletes the wall.

Visually it is a real GLSL fireball (`apps/lobby/src/main.c`, same hand-loaded GL 2.0 path the
other effects use): one camera-facing billboard per detonation with layered value noise over a
sphere normal, a white-hot core cooling to orange then smoke, a shockwave ring racing out ahead of
the flame, a second shell for the first third of a second, a twelve-ember spray, and a fading trail
on the round in flight. Additive blending, so it lights what it lands on. No shader support degrades
to an additive glow quad. It is **not** a port of Bedrock Racers' fire -- BR's flames are JS/WebGL2
particle data in WOTAN, and this renderer is fixed-function GL 1.x -- so the shader was written for
this pipeline.

Limits, named: net clients still render no projectiles at all (pre-existing: projectiles are not on
the wire), so in a networked match the grenade is server-side only until that is built; and the look
of the shader is unverified here (no display/GPU in this sandbox) -- `make test-ar-grenade` covers
the numbers, not the pixels.

## The spray can heals (2026-12-22)

Holding the trigger with the spray can (**9**) gives 1 health every 125 ms, 8 a second, up to your own maximum, in every mode that
lets you hold it. Health, not shield. Nothing else about the can changed. Rule: `spray-heal-*` in
`PARENA/stdlib/shankpit/shield_regen_rules.prn`; `make test-spray-heal`. Not played by hand, and not tried online.

## Magnum spray: right click dumps the cylinder (2026-11-01)

The magnum's secondary fire (right click, or the controller's left trigger) is a **held, full-auto
mag dump**: while the bit is down the revolver fan-fires every 4 ticks -- 15 rounds/s, so all eight
rounds are gone in about half a second -- and then the normal full reload starts on its own. No left
mouse is needed; holding both is the same spray. Each round is still the magnum's own 45 damage, so
the trade is the entire magazine and the reload, not a hidden damage nerf.

Accuracy is the other half of the trade. `MAGNUM_SPRAY_SPREAD` (0.16) is the widest player spread in
the roster -- four times the AR's 0.04, past even the shotgun's 0.15 -- so a spray that starts at
point blank is lethal and one pointed at something 200 units away mostly does not land. It is the
same `phys_rand_f()` jitter path every other spread weapon already uses, applied per round.

Right click is `BTN_ABILITY_2`, the bit the AR's grenade already owns, and the two do not collide:
the AR's grenade is an ability on a 260-tick cooldown, the magnum's spray is a firing mode that
spends no ability cooldown and grants no storm charges, so aiming the sniper (also right click)
still costs nothing. `protocol.h`'s `MAGNUM_SPRAY_TICKS` / `MAGNUM_SPRAY_SPREAD` are the knobs.

`make test-magnum-spray` covers it through the real `update_weapons`: the spray fires with no left
mouse, empties the 8-round cylinder in 37 ticks and starts `RELOAD_TIME_FULL` on that same tick, the
stock 25-tick left-click cadence is unchanged, a target at 5 units is hit while one at 200 on the
same line is never hit (where a single aimed shot does reach it), the bit does nothing for the
knife, and the AR's grenade still fires on it. Honest limit: verified headless only -- no window,
no muzzle flash, no audio in this sandbox, so the *feel* of the spray is unproven, and net clients
still see it only as the shooter's `is_shooting` animation.

## Boats: skiffs on Poo Poo Island's sea (2026-12-12, SP-ARCH-VES-001 steps 1-3)

- **What exists.** A boat physics slice and the server half. `packages/simulation/vessel.h` floats a probe hull on
  `ocean.h`'s wave field: buoyancy pushed along the wave normal at each probe (so a beam sea rolls her), drag along and
  across the hull, thrust, a rudder that needs flow (a stopped skiff cannot pivot), quaternion attitude clamped to
  pitch/roll limits, a recoverable capsize, beaching (she grounds in the shallows and backs off; she cannot motor across
  land), and an anchor. The numbers are a PARENA mod (`PARENA/stdlib/shankpit/vessel_rules.prn` ->
  `packages/simulation/vessel_rules.c`, `make regen-vessel-rules`), including which scenes have a sea: **Poo Poo
  Island**, whose terrain already fell to -22 m offshore, now has one at y = 0 (a swell), and the server moors three
  skiffs off its marina at boot. They ride the island's snapshot as a fourth section of `PACKET_SNAPSHOT`
  (`NetVessel`, 48 bytes); older clients stop reading before it.
- **Numbers (from the tests).** A skiff floats at a 0.38 m draft, tops out at 4.5 m/s on full throttle (water drag, not
  the 11 m/s clamp), planes 16 cm higher at speed, turns a 9 m circle in 14 s and closes it within 2 cm, and on her
  anchor stays within her 3 m rode through 20 minutes of swell (unanchored, the swell carries one ~37 m an hour).
- **Tests.** `make test-vessel` (129 checks, ASan+UBSan, `-ffp-contract=off`, includes bitwise determinism over 1000
  ticks of tempest); `make test-vessel-wire` (the real `bin/shank_server` and a UDP client that walks the portals
  Stadium -> garage -> island and reads the moored skiffs off the wire); `make check-vessel-rules`. All in CI.
- **Not yet (honest limits).** Nobody can board or steer one: boarding, the helm and passengers (`vessel_interact.h`,
  build step 4), and the client half -- reading the section, prediction, a hull model, the water surface, real menu
  controls to board/helm/leave (steps 5-6) -- are next. Boats do not persist across a server restart (the founder wants
  that, after hull ownership is scoped). Nothing draws the island's water yet, so players still walk on the seabed there. BIG_O's own
  cities have water you can see, swim in and sail on since 2026-12-25, on your own machine only ("The sea", under BIG_O).

## Vehicle controls: buggy chase camera + PARENA helicopter flight model (2026-10-02)

- **Buggy is warthog-style.** The camera is a true orbit around the buggy (mouse / right stick swing it, pitch is
  clamped), so the buggy is always framed -- the old camera sat on the wrong side of the car (a flipped z sign), which is
  why it "went behind the camera". The buggy body rotates toward the camera heading (`buggy_chase_steer_intent`),
  while driving, coasting and reversing; a parked buggy doesn't spin chasing the mouse.
- **Helicopter flight model is a PARENA mod** (`PARENA/stdlib/shankpit/heli_rules.prn` -> `packages/simulation/
  heli_rules.c`, `make regen-heli-rules`). Space/Ctrl move a *collective lever* (hover = a lever setting that relaxes back
  to it); W/S pitch and Q/E roll tilt the airframe (it lags the stick) and the *tilted thrust* is what accelerates it, so
  leaning costs lift and a hard bank sags unless you pull collective; A/D pedals command a yaw *rate* that lags. Fixed:
  the chase camera was in front of the helicopter, A/D turned the wrong way and Q/E were swapped. Without the rules
  installed `heli_simulate_step` keeps the old arcade mover.
- Tests: PARENA `make test-heli-rules` (hand-derived numbers), SHANKPIT `make test-heli-flight` (hover, climb, lean-then-go,
  sag, turn direction, buggy chasing the camera, forward/coast/reverse). Honest limits: verified headless only -- not flown
  or driven live; the server needs a rebuild/restart for helicopters to fly the new model; the duck is not changed yet.

## Buggy: walls, placement, PARENA handling, lighting (2026-10-02)

- **Walls are solid.** The buggy used to drive straight through every box (its sim had no collision at all, and one
  tick at top speed is longer than a thin wall). It now sweeps against the level's boxes -- shared by server and
  local play, so multiplayer is authoritative -- scrubs speed on a hit, drives over a curb under 0.6 units, rides on
  box tops (platforms, ramps) and drives under anything higher. A wall blasted open by destructible brick is drivable.
- **Placeable in levels.** A thin wall named `buggy_spawn` / `buggy_spawn_<degrees>` in a NOCK level -- or in a
  placed widget, so a "garage bay" is reusable and rotates with its placement -- exports a `buggy_spawns` entry and
  the buggy spawns on it (NOCK: "+ Add buggy spawn" in the level and widget editors).
- **Programmable.** Handling -- the 4-band transmission curve, top speeds, steering rate/authority, lateral grip -- is
  a PARENA mod (`PARENA/stdlib/shankpit/buggy_rules.prn`, generated into `packages/simulation/buggy_rules.c`,
  `make regen-buggy-rules`). Defaults reproduce the old constants (240-tick run: 759.6 vs 759.8 units); a different
  mod changes the buggy (verified: a 2x top-speed mod). Fixed-point permille, so it is deterministic.
- **Lighting (same sprint).** Map boxes are lit per pixel: spot lights (none in the game since the bow took the flashlight's place) are Gaussian (no cone edge, the
  beam mesh fades with no hard rim), IPS/HPS fixtures are point lights that light big walls properly. Pause menu
  has an **AMBIENT LIGHT** slider (LEFT/RIGHT, persisted in `shankpit_display.cfg`, mapping is PARENA
  `ambient_rules.prn`).
- Tests: `make test-buggy-wall`, `test-litbox-render` (live GL under Xvfb), `test-ambient-boost`. Honest limits: the
  buggy is verified headless only (no live in-game drive yet), a spawn tile's facing is its name suffix, the
  tile's own `y` is not a floor for buggies beyond the box-top rule above, and NOCK/IDUNA need a rebuild + restart
  to serve the new editor buttons and export.

## ZOMBIES sandbox (2026-10-02)

**The director and the chunked city (2026-12-21).** The sandbox now plays like an action roguelike, not a stroll.
The city is cut into **32 m chunks** as you walk (`packages/simulation/zombie_chunks.c`): a chunk record appears the
first time the director looks at it, its built-up density is measured once against the level's boxes, and it
remembers the kills made in it. The director keeps a target of living zombies within 4 chunks (128 m) of you --
**14 by day, 18 at dawn, 24 at dusk, 34 at night, plus one per two minutes survived this life (up to +6)**, capped
at 40 (was 2 by day, 12 at night, cap 16). It spawns them 2-4 chunks out (never your block or the next one), behind
buildings where it can (open ground only 96 m+ out), weighted toward built-up blocks and away from streets you
cleared in the last few minutes, and recycles zombies left more than 6 chunks behind that aren't chasing you, so
the horde follows you across the map. Zombies are more aggressive: every one hears you from 38 m by day (55 m at
night) whatever its mood, chases for 10-14 s after losing you (was 6 s), and the moment one locks on, every zombie
within 28 m of it (40 m at night) comes too. Every number is PARENA (`PARENA/stdlib/shankpit/zombie_director_rules.prn`,
`make regen-zombie-director`). Tests: `make test-zombie-chunks`, `make test-witness-ai-zombies` (pack alert, recycling
on a cross-city move, hidden spawns). Verified in the real client under Xvfb on the live nextown level (2023 boxes):
14 zombies within seconds of the 08:00 start, about 20 after a minute, a line of them running at the player.
Limits: chunks only drive the population so far (level geometry is still loaded whole); a headless sim with 40
zombies costs about 1.7 ms a tick (was 0.5 ms with 12); no wave or score loop yet.

The ZOMBIES sandbox (`shank_lobby --zombies`; its menu tile is gone since 2026-12-21, menu ZOMBIES now means STORY) starts a local sandbox on a persistent level -- the
zombies repository's default, else the registry's **nextown**, else `var/zombie/nextown_zombies.json`
(`shank_lobby --zombies` goes straight in). A day/night clock drives a BIG_O-derived population
(`witness_ai_zombies_tick`): citizens wander by day, zombies rise at dusk into a horde at night and burn off at
dawn, The Men clean up witnesses, and **five birds** (BIG_O's avian coalition: they watch the watchers and a
signaling flock's beacon wakes zombies) are there from the first tick. Every mover steers around building walls
and **learns the city roomba-style** (#522): a shared coarse grid fills in from what movers feel (a proximity ring and
whisker fan when blocked, stuck detection when they stop making progress), and A* over that learned map lets a
citizen/bug/cornered zombie back out of a dead-end pocket instead of grinding into its far wall (unit-tested with a
U-shaped trap; only `make test-witness-ai-zombies`-level verified, not played through live yet), while a hunting zombie whose way is walled off **claws the wall** -- brick breaches (other materials stay
indestructible; that is an engine limit, not a ZOMBIES one). Citizens, The Men and zombies use the UAL mannequin
(zombies the UAL-derived `zombie_*` clips) and fall as XPBD rigid-body ragdolls. F1 / exit autosave in ZOMBIES file
the wrecked level into IDUNA's **zombies repository** and make it the next ZOMBIES level; NOCK has a "Set for
ZOMBIES" button and a ZOMBIE Levels list. `make test-witness-ai-zombies`. Honest limits: local play only (the
networked client has no role info, so online zombies render with default skins); ragdolls spawn from the rest pose
(the living clip pose isn't captured); needs the IDUNA deploy for the zombies repository; rendering of the new
NPCs was exercised headless for crashes but not eyeballed in a screenshot yet.

ZOMBIES zombies **wander and get hungry** (2026-10-04) rather than always hunting: a hero within sense range
(grows with the zombie's own mood/hunger/aggression alertness) is locked on and chased/remembered for a short
window, a far one is eventually found by hunger scent, and they still spawn 72-130 units out preferring spots
**walled off by a building** so they come round a corner instead of popping into view.

ZOMBIES zombies also **think with the OG train-mode neural net** (2026-11-03) -- the shipped
`shank_brain_horde.pth` checkpoint (`packages/simulation/brain_weights.h`, 8 -> 256 -> 128 -> 4) runs once per
zombie per tick in `packages/simulation/zombie_brain.c`, and `PARENA/stdlib/shankpit/zombie_brain_rules.prn`
decides how each CLASS reads that intent: a BRUTE believes a hero 100 units away is 1200 permille away (so it
commits late and hard) and may only weave 0.35 deg, where a RUNNER reads 900 and weaves 1.5 deg, and the net's
own shoot channel commits a lunge at 300 permille on a BRUTE but needs 700 on a SHAMBLER -- so the same net
charges from AGITATED on one body and hesitates on another. This was MEASURED, not assumed: fed raw the net
walks a zombie **backwards** (fwd -0.8, 86 units of retreat in 600 ticks, in its absolute frame, its own frame,
and its own frame with true yaw -- it was trained to kite a rifle, which a zombie has no affordance for), so the
target bearing still decides *where* and the net decides *how*: the weave, the jink, the 0.55..1.0 commitment and
when to lunge. After that mapping every class closes 100 units to 0.00 in 600 ticks. Enabled in ZOMBIES only and
switchable off with `SHANKPIT_ZOMBIE_BRAIN=0`, which leaves the hand-tuned chase exactly as it was.
`make test-zombie-brain` (76 checks) and `make test-witness-ai-zombies` (ASan/UBSan) both green. Honest limits:
nothing here learns -- it is a forward pass over the shipped weights, no training path; the checkpoint's
absolute-coordinate inputs make it map-specific, and the real fix is a checkpoint trained on horde observations;
and no renderer on this box means the weave has never been watched, only measured.

Population events are now **REFLUX**-evented (2026-10-08) -- `REFLUX_ACTION_ZOMBIE_SPAWNED`/`_HARVESTED`/
`_MOOD_ESCALATED`/`_WITNESS_ESCALATED`/`_GIANT_BUG_ATE_ZOMBIE`/`_MEN_DISPATCHED`/`_MEN_RESOLVED`
(`packages/reflux/reflux_runtime.h`) dispatch at the real moment a zombie spawns/dies/goes loud, a citizen
crosses into SILENCING/ENGAGE, a Giant Zombie Bug eats a zombie, or The Men dispatch to/resolve a hunt, and the
bird flock alerts on the citizen-escalation one too (closing the avian coalition's 3rd "observing the observer"
channel). **This population now has a real subscriber** (2026-10-08, same-day continuation):
`packages/simulation/zombies_hud_bridge.c` polls the log, asks a small PARENA rules module
(`zombies_awareness_rules.prn`) which of those events deserve surfacing, and feeds a ported BIG_O/NORTHSTAR.md
§35 compass+intensity readout (`packages/common/awareness_compass.h`) -- a bottom-left `! ZOMBIE (E) 90%`-style
HUD line for 3 real seconds, drawn by `draw_zombies_awareness_hud` in `apps/lobby/src/main.c`. The bridge's own
logic is build+test-verified (`zombies_hud_bridge_test.c`, run manually, no Makefile target -- same precedent
`world_alert_bridge_test.c` already set); the HUD draw call itself is **not** build-verified in this sandbox
(no SDL2 dev headers here, and `make lobby` has a separate, pre-existing, unrelated blocker -- a missing
EDITOR.GAME sibling checkout). `make server` and `make test-witness-ai-zombies` (ASan/UBSan) are both clean.

ZOMBIES/SURVIVAL also now have a real **pheromone command tool** (2026-10-08, later the same day --
BIG_O/NORTHSTAR.md §10's own "tactical pheromone arrays... paint a target"): hold **G** to throw a marker
along your own facing (rate-limited, no spam), and a zombie that doesn't already have you locked on will
steer toward it instead of wandering -- `packages/common/pheromone.h`'s own pure targeting primitives
(ported in an earlier pass with no live consumer at all) finally have one. A zombie that already has you
locked on keeps chasing you instead -- `zombies_pheromone_should_steer_to_marker`
(`PARENA/stdlib/shankpit/zombies_pheromone_rules.prn`) is the real decision, matching this engine's own
"a hunt doesn't get cheaply interrupted" instinct. Works the same in real networked multiplayer and in the
local sandbox: `BTN_PHEROMONE` (`packages/common/protocol.h`) travels the same `UserCmd` path every other
button does (`shankpit_apply_usercmd_inputs`, `packages/common/net_sim.h`), read once per tick in
`packages/simulation/local_game.h` for whichever player pressed it. A real, live-found correctness bug
was caught and fixed in the same pass: the melee-damage check originally kept firing off the *current*
target distance even when that distance belonged to a marker, not the hero -- a zombie merely standing
near a marker could not actually hit you, but the code would have let it; fixed with a dedicated
`targeting_hero` flag. `make server` and `make test-witness-ai-zombies` (ASan/UBSan, 3 new assertions
covering cooldown, marker-recruits-a-wandering-zombie, and hero-beats-marker-when-already-locked) are both
clean. Same honest limit as BIG_O's own v0: no projectile arc, no acoustic pingers. (Checked 2026-10-08,
later the same day: citizens/The Men DO react to a commanded zombie once it escalates to HUNTING/
FRENZIED -- the flee check and the witness/dispatch chain both key on mood alone, with no regard for
whether a hero lock or a marker drove the escalation, so this needed no new code, only checking.) The
client-side G-key
binding itself is pattern-matched against already-compiling sibling code but, like the HUD line above, not
build-verified against a real SDL2/GL build in this sandbox.

## Ground between the buildings: city terrain (2026-12-19)

A custom level can ask for real ground with `"terrain": "city"` (nextown's ZOMBIES level does). Before this, a level's floor
was a flat collision plane drawn as cyan grid lines over nothing, so between the buildings you saw the sky. Now the level
gets, built at load time from its own boxes (nothing extra is stored, so moving a building in NOCK moves its sidewalk):

- **Surfaces:** asphalt under the streets, pavement (8-unit slabs) around every building and along the kerbs, grass and
  worn dirt in the yards, and grass with dirt and gravel lots out past them. Grass, dirt and gravel meet along wobbly
  edges; kerbs stay straight. On nextown: 65% grass, 16% asphalt, 9% dirt, 5% gravel, 5% pavement.
- **Height:** exactly y = 0 within 500 units of every structure and of the terrain's own edge, so nothing in the city
  moves and the terrain meets the plane beyond with no step. Out in the open it eases into low rolling hills, up to 30
  units high and never steeper than 0.15. Players, horses and trees stand on the hills. The ground plane beyond the
  terrain is drawn as flat grass to its edge.
- **PARENA:** which surface a cell is and how high it stands are `PARENA/stdlib/shankpit/city_ground_rules.prn`
  (`scripts/gen_city_ground_rules.sh` -> `packages/world/city_ground_rules.c`). `packages/world/city_ground.c` only
  measures distances to roads and buildings and the noise. The lobby draws it in distance-culled chunks with a shader
  that makes each surface's look from world position alone (no texture assets), lit and fogged like the box tops.
  The server builds the same heights, so multiplayer collision matches.
- **Test:** `make test-city-ground` (18 checks on nextown: the level field survives the autosave writer, flat at and
  within 400 of all 440 ground-touching boxes and along the border, gentle hills, a sidewalk round every building, the
  player stands on a hilltop, the terrain survives a scene switch, deterministic). Seen in the real client under Xvfb.
- **Limits:** the live registry's ZOMBIES level (nextown_ZOMBIES, id 111) does not carry `"terrain"` yet, so online
  play still shows the grid until that level is re-saved with it (IDUNA keeps unknown export keys as extras, so no IDUNA
  change is needed). The offline baked copy has it. NOCK has no toggle for it yet. Props placed at a fixed y = 0 out in
  the hills (other than trees) are not lifted onto them. Street lamps do not light the ground.

## City traffic and stop signs (2026-12-19)

Custom levels with streets get GTA3-style traffic: up to 8 ordinary buggies drive the streets near you, turn at
junctions, keep right in two lanes each way, follow the car in front, and go away once you are far off. The steering
and bookkeeping are in `packages/simulation/traffic.h`; the host is `traffic_host_tick` in `local_game.h`, driven by
`buggy_tick_all`. This runs in local play only (ZOMBIES uses local play), not on the multiplayer server.

- **Streets:** if any box uses a material named `road`, only those boxes are streets, so you add or remove streets in
  NOCK by painting them. Otherwise flat, long, narrow, unrotated slabs near the ground are detected as streets. The
  lobby logs `[LEVEL] traffic: N street(s)` when a level loads.
- **Stop signs:** at a junction of three or more streets the biggest street (width × length) is the major road, and
  every other street gets a stop sign. If the two biggest are within 10% of each other it is an all-way stop. A car
  stops at the line for a second, then goes once nothing with the right of way is in or coming into the junction; at
  an all-way stop, whoever stopped first goes first. The lobby draws each sign (a post with a red octagon, plus a
  plate under it at an all-way stop) and a white stop line.
- **Limits a car respects:** it never climbs more than 2 units into a junction (a buggy steps 0.6), never drives a
  lane something is standing in, and turns round at a dead end.
- **Test:** `make test-traffic` (19 checks; `LEVEL=<file>` for another level, `TRAFFIC_TRACE=1` for traces) drives two
  minutes in each of two places in nextown with the real buggy physics. Verified in the actual game headless: in
  ZOMBIES, 8 cars run, cars stop at signs and the signs are drawn. Not yet looked at by a person playing.
- **Limits:** no traffic lights, pedestrians, or reaction to being shot or rammed. Nextown's streets are about 450–650
  wide (about 100 car widths), so the traffic looks sparse on them. Box 40 stands in the main road at z −1020..90 and
  the street at z 2576 sits 12 above the main road, so the main road north of z −2751 is cut off from the south grid.

## SURVIVAL is Hamr World (2026-11-30)

The **SURVIVAL** tile (`shank_lobby --survival`) now starts **Hamr World**, the game in the SHANKPHONE's SURVIVAL pane. It is the
same PARENA source as `survival.wasm`, compiled to native code (`packages/hamr_world/`, PARENA's LLVM emitter in native mode),
and it renders bit for bit what the browser renders. The host, `apps/lobby/src/hamr_world_host.c`, handles:
- keyboard and mouse;
- touch on Android (left stick, right look, tap to click);
- leaving: Esc on the title screen, Back or F10.

**Status:** offline (the Meadow, local waves) on the desktop lobby, checked by `make test-hamr-world`: offscreen GL, the
picture pixel for pixel, play, walk, leave. The Android arm64 object links through `android-og/CMakeLists.txt`, but no APK
was built or played yet. **Not yet:** the GFD link to Goblin (server mobs, New Handington, chat), sound, Windows. Builds
without a Hamr World object (Windows) still run the old mode below.

## SURVIVAL, the old mode (2026-10-02; still the Windows build's)

The old **SURVIVAL** was local wave defence on the built-in **SCENE_CITY**. Wave *n*
is 4+3n always-hunting zombies (at most 5+n on the field), spawned hidden behind buildings near you; clear the
field and, after a 6 s rest, the next wave starts. The HUD shows the wave and zombies left; there is no
day/night, citizens or birds (that is the ZOMBIES sandbox). Logic: `witness_ai_survival_tick`
(`make test-witness-ai-zombies` drives it to wave 3). Honest limits: offline only, no score/leaderboard, no
dedicated game-over screen beyond the HUD line, tuning numbers are first guesses.

**Guns are ground items (card #487).** You start with the knife and the bow only; 12 guns (colour-coded boxes
with a light beam) lie in a ring around the spawn, and a killed zombie has a 35% chance to leave one (magnum 30 /
AR 25 / shotgun 20 / katana 10 / sniper 10 / missile 5). Walk over one to take it: it is equipped with a full
magazine, and number keys only select weapons you own. Logic: `packages/simulation/gun_items.c`
(`gun_items_test.c`, hand-derived). Limits: offline only -- not server-authoritative, so the Fortnite-style
competitive multiplayer survival map this card describes is still to do; ground is assumed flat at y = 0; no
pickup sound or on-screen prompt.

## BIG_O LAB level (2026-10-02)

`shank_lobby --lab` loads the **LAB** level: INTERRIOR_1 cloned and dressed with seven lab station
widgets created programmatically through IDUNA's `LevelStore`/`WidgetStore` API (`IDUNA/cmd/shankpit-lab-builder`, run on a DB
copy; the result is checked in as `var/lab/lab.json`, and a registry level named LAB wins if one is published). Tiles named
`lab_<kind>` export as `lab_stations`; walk up and press **E**: SPLICE bench (sample -> clone), CENTRIFUGE (2 samples -> 1 of the
next type), PCR (amplify), CLONE VAT (decant a clone, +25 hp), SAMPLE FRIDGE (read-out), CONSOLE (opens the phone's LAB app), WAR
TERMINAL (deploys your whole clone roster into the shadow war, see below). Every rule is PARENA
(`PARENA/stdlib/big_o/lab_station_rules.prn` -> `packages/simulation/lab_station_rules.c`; `make test-lab-station`,
`regen-lab-station`, `check-lab-station`). The BIG_O phone (P) and the Orb (backquote) work inside the lab; ZOMBIES kills feed the
same samples. Status: headless-verified (renders, E on the splice bench splices); **not published to the live registry** (needs an
IDUNA deploy + admin write), and the station art is blocky placeholder boxes.

## Basement shadow war (2026-10-08, "continue full game")

The basement's **async shadow war** (BIG_O/NORTHSTAR.md §1/§4: "splice, breed, deploy, command via pheromones", ending in "an
algorithmic shadow war") is live as a real, deterministic battle sim, closing the one BIG_O system
`docs2/specs/BIGO_ENGINE_MERGE_NORTHSTAR.md` §3 and this engine's own gap ledger (`packages/simulation/witness_ai.h`) both still
named as entirely unbuilt. Walk up to the LAB's new **WAR TERMINAL** and press **E**: your whole clone roster (base x trait,
`packages/common/phone.h`'s own `Phone.clones[]`/`clone_traits[]`) deploys against a same-size bot "rival cell" army, both sides
pick a command (ADVANCE/HOLD/SCATTER) and the battle resolves instantly over up to 20 deterministic ticks -- a win, loss or draw,
an Elo rating (starts at 1200, floored at 100) that actually moves, and every clone sent is expended either way. Every rule --
unit power (BRUTE > HOUND > SCAVENGER at every trait; a non-obvious one: at equal power, HOLD actually blunts ADVANCE, not the
other way around), command multipliers, per-tick damage, the deploy gate -- is PARENA (`PARENA/stdlib/big_o/shadow_war.prn` ->
`packages/simulation/shadow_war_rules.c`; `make test-shadow-war`, `regen-shadow-war`, `check-shadow-war`). Elo itself stays plain
host math (`packages/simulation/shadow_war_host.c`) for the same reason `lab_sim.c`'s own curves did: it needs real
exponentiation, not PARENA's integer-only scalar model. Dispatches `REFLUX_ACTION_SHADOW_WAR_RESOLVED` (no subscriber yet, same
"reserved for later" shape most new REFLUX actions in this engine start with).

**Verified, not just compiled:** `make test-shadow-war` (determinism, mirror-army symmetry, the HOLD-blunts-ADVANCE property, a
strict-superset army never doing worse, a malformed/out-of-range army never crashing, Elo sanity including the floor, bot-policy
determinism) and `make test-lab-station` (the real WAR TERMINAL path through a live `Phone`, end to end) are both ASan/UBSan
clean, and both PARENA regens are byte-identical on a second run. `make server` is unaffected (the lab/war system is client-local
only, same as the rest of the phone/lab). **Real, honest, deliberately NOT built here:** this is bot-only -- real two-human-crew
async PvP needs cross-session persistence (an IDUNA-backed match queue/Elo ladder), which is separate, scoped follow-up work, not
this pass's job; "quality" as a third unit dimension (named in `BIG_O/docs/SHIP_PLAN.md`'s own sketch of this system) has no real
source anywhere in the lab yet, so it isn't modeled, only base x trait; a battle is two aggregate power pools draining each
other, not individual units dying one at a time or a positional/grid fight; and the WAR TERMINAL's own client-side widget (placed
in `var/lab/lab.json` directly, since this sandbox has no reliable path to the live NOCK registry) is pattern-matched against
already-compiling sibling code, not build-verified through a real SDL2/GL `make lobby` (same pre-existing, unrelated missing-
EDITOR.GAME-checkout blocker named throughout this README).

## Architect's Orb -- EduVM scripting terminal (2026-10-02)

A tiny scripting language you write in-game that drives physical machines, ported from the GoblinFoxDragon/SHANKPIT lineage
(card #494). Available in every local mode **except the multiplayer QUEUE**.

- Press **`** (backquote) to open the Orb. **F7** compile, **F8** run, **F9** clear the slot, **F10** reset the machines, **TAB** next
  slot (8 slots: Architect Trial, Orb Scan, Legacy Motion, Bubble Sort, empty...), **`** or ESC to close. Movement is frozen while it is open.
- Scripts are `let`/`if`/`while`, integer arrays (`let a = array(5); a[0] = 3;`) and builtins (`open_gate()`, `raise_bridge()`,
  `stabilize_portal(n)`, `scan_portal()`, `move_crate()`, `print(x)` ...). A glowing orb on a plinth and a small machine bay (crate, gate, bridge,
  portal) appear a few metres ahead of where the match started and react to the scripts. Solving the Architect Trial (stability >= 100, portal
  open, bridge raised, gate open) prints ARCHITECT TRIAL COMPLETE.
- Layout: the VM is `packages/education/` (C, vendored from GFD). `eduvm_mod.c` is **generated** from `PARENA/stdlib/shankpit/eduvm.prn`
  (`make regen-eduvm` / `make check-eduvm`), the PARENA mod bindings: compile/run a slot, read the machine state, the trial rule. `make test-eduvm` runs the mod over the real VM.
- Verified headless (Xvfb): opened the Orb in SURVIVAL, ran the Architect Trial (gate/bridge/portal all set, stability 125), ran the bubble-sort slot.
- Fixed on the way: the GFD parser mis-rewound after a bare identifier, so any script whose statements began with a builtin call (not `let`) failed to compile
  ("unknown variable"). Only `let`-led scripts ever worked upstream. GFD's copy still has the bug.
- **Saveable snippets (card #495):** **F5** saves every non-empty slot to `shankpit_orb_slots.json` (next to the executable); it reloads the
  next time the Orb first opens. A background thread also fetches the snippets NOCK authors attach to the widget `ORB`
  (`GET https://okemily.com/api/v1/nock-edu-snippets?widget=ORB`, IDUNA's `nock_edu_snippets`, cached as `shankpit_edu_snippets_ORB.json`)
  and drops them into empty slots 5-8. Parse/serialize/placement are unit-tested (`make test-eduvm`). **Untested live:** the IDUNA endpoint exists in
  code and tests but is not deployed yet, and NOCK has no UI tab for it, so remote snippets are created over the admin API only.
- Limits: single-player only; the machine bay is fixed props, and snippets attach to the one `ORB` widget (per-placed-widget attachment is not built);
  the Orb is also an ORB app on the BIG_O phone (press P in MODE_STORY or MODE_ZOMBIES, ENTER on ORB; headless-verified in ZOMBIES).

### Programmable level widgets (2026-10-15, card #660)

A NOCK level can carry an `edu_widgets` array: named machines (gate, bridge, portal, crate, or a pressure-plate **sensor**) each bound
to one numeric EduVM register. Scripts in the Orb drive the level: `set_state("gate_1", 1)`, `set_reg(2, 1)`, `read_sensor(1)`,
`read_state("gate_1")` (an unwired register reads 0; scripts can never write a plate, only the host does, from a player standing on it).
A widget with `box_index` moves that wall out of the way when its state is 1, exactly like a story door (physics and render). Stand next
to a non-plate widget and press **E** to open the Orb; levels with widgets get a ready-made "Gate Sequencer" `while` loop in slot 8.
Try it: `examples/programmable/TUTORIAL_PROGRAMMABLE.json` (plate + three gates; see its README).
- Layout: schema in `packages/world/level_boxes.h` (`LevelEduWidget`), VM side in `packages/education/edu_bindings.c`, host wiring in
  `apps/lobby/src/main.c` (`lobby_edu_widgets_*`). `make test-edu-widgets` (VM builtins, sequencer loop, plate read-only, schema parser).
- **Verified:** VM builtins and loader headless; the lobby wiring (bind, plate sensing, door-style box moves, E-radius, world reset)
  ran in a stubbed harness against the real EduVM. **Not verified:** the actual lobby has not been built or run here (no SDL2/GLU), so
  drawing and the E key are untested live. Not built: NOCK editor UI / IDUNA store support for `edu_widgets` (levels are authored in JSON
  by hand today), networked play (the Orb is local-only), destructible-brick barriers in the tutorial.

## Menu: SETTINGS, CUSTOMIZE, baked levels (2026-10-02)

The last main-menu tile is **CUSTOMIZE** (SKINS, SPRAYS); a **SETTINGS** button under the APPS toggle opens
live-level downloading, bullet holes, brick debris and fullscreen (persisted in `shankpit_display.cfg`).
Every NOCK level is now **baked into the binary** (`packages/world/baked_levels_gen.h`, regenerate with
`make bake-levels` from a live IDUNA and commit the diff); the client uses those by default and never touches the
network for levels. **LIVE LEVELS: ON** prefers the network and falls back to the baked copy. A level added in NOCK
after the last bake is invisible with the setting OFF -- by design. The game server keeps resolving live
(`SHANKPIT_BAKED_LEVELS=1` makes it baked-only). `make test-baked-levels`. Not yet: the baked table has the
registry's levels at bake time only (the ZOMBIES default is baked, later zombies snapshots are not), and level
"bridge" can't be baked because IDUNA itself refuses to export it (121 boxes after flattening, max 100).

QUEUE clients now learn the level the server is on (`PACKET_QUEUE_LEVEL`, 1 Hz) and reload geometry when it
changes at a round boundary (`make test-queue-level`); previously a client kept the first level it fetched.

## Enemy outlines, shield effects, shield packs (2026-10-02)

- **Enemy outline (#538):** zombies, The Men, giant bugs and (in multiplayer rounds) other players you are not teamed
  with get a glowing inverted-hull outline from a GLSL shader -- yellow normally, pulsing red while they are in
  combat (shooting, just hit, zombie mid-attack; held 1.5 s so it does not flicker). Skinned mannequin bodies only: the
  old box-body skins have no outline. Because the queue mannequin itself is yellow, the yellow outline reads best
  against dark ground.
- **Shield hit effect (#539):** when a player's shield drops, a hex-lattice energy bubble (fresnel rim, ripple ring and a
  white-hot spot on the side the nearest other player is on) flashes around them; you get a blue screen-edge flash
  and a zap when it is you. Detection is client-side from the replicated shield value.
- **Shield break (#540):** shield reaching zero bursts the bubble (cracking lattice, expanding fade), throws ~56 blue
  shards, and plays a synthesized snare + crash cymbal (`audio_play_shield`, no sample files).
- **Shield packs (#541):** in QUEUE, a dying player has a 25% chance to drop a pack; walking onto one refills your
  shield to full (only if it is below full). Shields still do not regenerate. The server alone rolls and grants
  (`packages/simulation/shield_packs.h`, `make test-shield-packs`) and sends the whole set as `PACKET_SHIELD_PACKS`.
  **Needs the new server binary** -- an old server sends no packs and clients simply show none.
- Verified: shield + outline shaders compile and render under Xvfb/llvmpipe (screenshots of the hex bubble and of the
  real mannequin with yellow/red outline); the pack rules and wire format are unit-tested. Not yet seen in a live
  queue match (no GPU session, no running bot pool here) -- the live feel (bubble size, hit direction guess, sound
  levels) is untuned.

## Controls (Player + Vehicles)

### Core movement & combat
- `W / S`: move forward/back.
- `A / D`: strafe left/right on foot.
- `Mouse`: look (yaw/pitch).
- `Left Mouse`: fire weapon.
- `Right Mouse`: ADS/zoom (sniper narrows FOV).
- `Space`: jump. With a way to go, at something chest-high: over it; at something taller, or an edge in reach at the top of a jump: up onto it.
- `Left Ctrl`: crouch.
- `C`: take cover behind whatever is in front of you, and let go of it (left shoulder on a gamepad). Behind it `Right Mouse` leans out and aims, `Left Mouse` alone fires blind.
- `R`: reload (on foot).
- `1..6`: weapon select.
- `F`: use/interact (portal use, enter/exit vehicles).
- `E`: ability 1.

if you are crouching when you land a jump you get a speed boost while you slide

### Helicopter controls
- `F`: enter/exit helicopter when in range.
- `W / S`: helicopter forward/back thrust.
- `A / D`: helicopter yaw (turn left/right).
- `Space`: ascend.
- `Left Ctrl`: descend.
- `E`: strafe left.
- `Q`: strafe right.

### Ground vehicle controls
- `F`: toggle enter/exit ground vehicle pads where available (ex: garage pads).
- `W / A / S / D`: drive/steer with the standard movement axes.

### In the water (BIG_O)
- `W / S`, `A / D`: swim where you look; look down and go forward to dive.
- `Space`: up, and at the top a leap out on to a pier or the shore.
- `Left Ctrl`: down.
- `F`: get into a boat, and out of it. `W / A / S / D` drives it like a car.

### Debug / client toggles
- `F6`: terrain wireframe debug.
- `F7`: terrain normals debug.
- `F8`: vehicle style toggle.
- `F9`: vehicle underglow toggle.
- `F10`: vehicle worklights toggle.
- `F11`: scene points debug.
- `F12`: VS0 art direction toggle.
- `Esc` (Back on a tablet): in any game, BIG_O too, opens the in-game menu, by keys, mouse or finger; a run in BIG_O stands still behind it (RESUME / WEATHER / GEOMETRY / BULLET HOLES / BRICK DEBRIS / FULLSCREEN / QUIT TO LOBBY;
  the three toggles persist in `shankpit_display.cfg`); in the lobby, backs out of overlays.

## System Architecture

### High-Level Components

```
┌─────────────────────────────────────────────────────────────┐
│                        SHANKPIT                              │
├─────────────────────────────────────────────────────────────┤
│  apps/lobby/          │ Main game client + rendering        │
│  packages/common/     │ Shared protocol & physics           │
│  packages/simulation/ │ Local game simulation               │
│  apps/training/       │ Headless sim for ML training        │
└─────────────────────────────────────────────────────────────┘
```

## Core Components

### 1. Main Application (`apps/lobby/src/main.c`)

**Purpose**: Game client with rendering, input handling, and state management

**Key Features**:
- Three application states: `STATE_LOBBY`, `STATE_GAME_LOCAL`, `STATE_GAME_NET`
- SDL2 window management and OpenGL rendering
- Network initialization (UDP sockets)
- Input processing (keyboard, mouse)

**Rendering Pipeline**:
- 3D scene rendering with perspective projection
- HUD overlay with orthographic projection
- Dynamic FOV adjustment (zoom for sniper)
- Crosshair and hit markers

**Visual Elements**:
```
Scene Hierarchy:
├── Grid (cyan lines for spatial reference)
├── Map Geometry (gray boxes with magenta outlines)
├── Players (red boxes with colored heads)
│   ├── Body (3.8 unit height)
│   ├── Head (0.8 unit cube, color-coded by weapon)
│   └── Weapon (3rd person view)
└── First-Person Weapon (with animations)
```

### 2. Protocol Layer (`packages/common/protocol.h`)

**Purpose**: Data structures and constants shared across all components

**Key Definitions**:

```c
// System Limits
#define MAX_CLIENTS 70
#define MAX_WEAPONS 5
#define MAX_PROJECTILES 1024

// Weapon IDs
WPN_KNIFE (0), WPN_MAGNUM (1), WPN_AR (2), 
WPN_SHOTGUN (3), WPN_SNIPER (4)

// Timing Constants
#define RELOAD_TIME 60 frames (~1 second)
#define SHIELD_REGEN_DELAY 180 frames (~3 seconds)
```

**Weapon Statistics**:

| Weapon   | Damage | ROF | Count | Spread | Ammo |
|----------|--------|-----|-------|--------|------|
| Knife    | 200    | 20  | 1     | 0.0    | ∞    |
| Magnum   | 45     | 25  | 1     | 0.0    | 6    |
| AR       | 20     | 6   | 1     | 0.04   | 30   |
| Shotgun  | 64     | 50  | 8     | 0.15   | 8    |
| Sniper   | 101    | 70  | 1     | 0.0    | 5    |

**Data Structures**:

```c
PlayerState {
    // Identity & Status
    id, active, is_bot
    
    // Transform
    x, y, z, vx, vy, vz, yaw, pitch, on_ground
    
    // Input State
    in_fwd, in_strafe, in_jump, in_shoot, in_reload, crouching
    
    // Combat
    current_weapon, ammo[5], reload_timer, attack_cooldown
    health, shield, shield_regen_timer
    
    // Feedback
    kills, hit_feedback, recoil_anim
    
    // AI/ML
    accumulated_reward
}

ServerState {
    players[MAX_CLIENTS]
    projectiles[MAX_PROJECTILES]
    server_tick
}
```

### 3. Physics Engine (`packages/common/physics.h`)

**Purpose**: Movement, collision detection, and combat mechanics

**Movement System**:

```
Movement Parameters (Tuned for "Turbo" feel):
├── GRAVITY: 0.018 units/frame²
├── JUMP_FORCE: 0.61 units/frame
├── MAX_SPEED: 0.75 units/frame
├── FRICTION: 0.42 (ground only)
├── ACCEL: 1.618 (golden ratio!)
└── MAX_AIR_SPEED: 0.2 units/frame
```

**Movement Pipeline**:
1. **Friction Application** (ground only)
   - Reduces velocity based on current speed
   - Uses `STOP_SPEED` threshold for standing still

2. **Acceleration**
   - Calculates wish direction from input
   - Applies acceleration toward wish speed
   - Respects max speed limits

3. **Gravity**
   - Constant downward force when airborne

4. **Collision Resolution**
   - AABB collision with map geometry
   - Separates players from walls/floors
   - Sets `on_ground` flag for landing

**Map Structure**:

The map consists of 70+ box primitives (`Box {x, y, z, w, h, d}`):

```
Map Zones:
├── Floor (900×300 base)
├── Central Ziggurat (3-tier pyramid)
├── East/West Spires (tall pillars with platforms)
├── Spine (long walls dividing the map)
├── Ruins (scattered box obstacles)
├── Parkour Platforms (floating jumps)
├── Cover Positions
├── Alpha Base (complex multi-level structure)
├── Omega Base (mirrored complex)
└── Boundary Walls (prevent out-of-bounds)
```

**Combat System**:

**Hit Detection**:
```
Ray-Capsule Intersection Algorithm:
1. Cast ray from shooter position + eye height
2. Check sphere intersection with target HEAD
   - Position: target.y + 4.5
   - Radius: 0.8 units
3. If miss, check sphere intersection with BODY
   - Position: target.y + 2.0
   - Radius: 2.7 units
4. Return: 0=Miss, 1=Body, 2=Headshot
```

**Damage Calculation**:
```python
if hit_type == HEADSHOT and target.shield <= 0:
    damage = base_damage × 3  # Triple damage
    
# Shield absorbs first
if target.shield > 0:
    shield_damage = min(damage, target.shield)
    target.shield -= shield_damage
    damage -= shield_damage

# Remaining damage to health
target.health -= damage
```

**Shield Mechanics**:
- **Capacity**: 100 points
- **Regen Delay**: 3 seconds after last hit
- **Regen Rate**: 1 point per frame (60/sec) after delay
- **Damage Absorption**: Shields take all damage before health

**Weapon-Specific Logic**:

- **Knife**: Melee range check (100 units²) before hit detection
- **Shotgun**: Fires 8 pellets with 0.15 spread
- **AR**: Continuous fire with 0.04 spread
- **Sniper**: No spread, high damage, low ROF

### 3b. Rigid Body Physics (GOLDEN BAND `grb`, 2026-09-27)

Player movement above is still the tuned arcade controller -- unchanged. Alongside it the repo now
vendors GOLDEN BAND's formal rigid body engine (`packages/goldenband/grb.{h,c}`: 6-DOF bodies with
quaternion orientation and real inertia, XPBD hinge/ball joints with limits, effort-limited
servos, ground contact with Coulomb friction), plus its datasheet-robot loader (`grobot`) and RL
reward compiler (`grl`) -- see the GOLDENBAND repo's README for those.

**Rigid-body ragdoll** (`packages/simulation/rigid_ragdoll.{h,c}`): the multiplayer mannequin
skeleton as 17 rigid capsules with real human segment masses (Winter/Dempster fractions of a
70 kg body), ball joints with swing/twist limits and one-way knee/elbow hinges. It replaces the
point-mass `tools/ragdoll_spike` (which could only ever lie poker-straight -- no orientation
state). A 2.5 m/s chest shove falls, crumples (knees/elbows flexed, none hyperextended) and
settles in ~2 s with no ground penetration; ~0.5 ms per ragdoll per 64 Hz tick.

```bash
make test-physics                  # headless: falls, settles, stays in limits, bit-identical rerun (also in CI)
make rigid-ragdoll && ./bin/rigid_ragdoll [push_m_per_s] [seconds]
# -> tools/rigid_ragdoll/output/ragdoll_fall.gband + getup_oracle.gband (reversed fall; a get-up
#    imitation target), with real .qx/.qy/.qz/.qw channels for all 65 joints -- plays through
#    the existing gseq/skeleton path unchanged
```

**Honest status:** a tested library + tool, **not yet wired into live gameplay** (no ragdoll on
death in the lobby/server yet, no network replication of ragdoll bodies). Ground-plane contact
only -- limbs don't collide with each other or with level walls. The new Bazel targets
(`//packages/goldenband:grb_physics`, `//packages/simulation:rigid_ragdoll`) are untested
(Bazel couldn't be fetched in the authoring sandbox); the Makefile path is the tested one.

### 3c. Structural layer over destructible brick (2026-10-30)

Brick cells answer "did this shot break this cell?". `packages/simulation/structure.h` answers the
next question up: **is this piece still joined to the ground, and can the thing under it carry it?**

- **Joints at load.** Boxes whose volumes intersect are joined, not merely interpenetrating. A piece
  sunk into a concrete master is *anchored*; two crossing pieces of equal class are *pegged* (the
  virtual peg — timber is strong in shear, weak in tension). PARENA decides the strength
  (`struct_joint_strength`), which is what makes a **glass pane leaning on a brick wall not a joint at
  all** (150 permille, under the 300 threshold): it is resting, so it falls when the wall goes.
- **Support flood.** Grounded pieces spread support outward along joints. A piece that loses its last
  path to the ground is disconnected. Joints hold in both directions — a roof is held by the pillar
  as much as the pillar is held by the foundation — so only the load cascade follows gravity.
- **Load cascade.** Mass (volume × density) accumulates downward, each support passes its load to
  whatever would bear it, and each is compared with its own compression capacity (kg/m² × footprint,
  15% safety factor). A support that fails stops passing support and the check repeats (≤3 rounds), so
  a shot-out pillar drops the roof onto the next one instead of leaving it in the air.

```
[ roof ] ──peg── [ pillar ] ──anchor── [ foundation ] ──► ground
```

`structure_remove_node(g, i)` then `structure_evaluate(g)` is the whole "this piece is gone, what is
now falling?" step: pure integer/float arithmetic on a fixed graph (≤512 nodes, ≤4096 joints, indexed
only at load and after a breach — never per tick, never per entity on the wire), so the server and
every client compute identical answers.

Rules live in `PARENA/stdlib/shankpit/structure_rules.prn` (density, tensile, compression, shear,
damping, fracture kind, joint strength, load comparison), regenerated with
`scripts/gen_structure_rules.sh`. `make test-structure` runs the graph headlessly (ASan+UBSan, no GL,
no display).

**Wired into the game.** `brick_world.h` builds the graph when a level loads (one node per destructible
parent, anchored if it sits on the world floor or touches any non-destructible solid) and re-evaluates
it after a breach, inside `brick_world_flush` — so it costs nothing per tick. A piece the graph can no
longer justify is dropped whole through the new `bf_detach_parent`, becoming rigid chunks on the
existing debris path. A piece too big to be one body falls in **pieces** along its longest axis (a
300-cell deck becomes two slabs) rather than not at all, and the slab height is chosen so a part stays
under `BF_CHUNK_CELLS` even with every cell intact. All or nothing still applies: if the chunk queue
cannot take every part, nothing is detached — a half-fallen wall is worse than a standing one. Piece
mass follows the damage, so a wall carved down to a stub weighs what is left of it — and so does its
**strength**: capacity is scaled by the fraction of the piece still there, because a pier missing 90%
of its material carrying exactly as much as an intact one until its very last cell goes is the most
obvious way a structural model can look wrong. Linear in what is left, which is defensible for a
column and explicitly *not* a stress solver (a hollowed-out tube really does keep more capacity than
this says).

Two rules keep it from demolishing levels on its own:

- **Authored floating decoration is baselined, not collapsed.** A sign hanging over a doorway has no
  path to the ground at load, so it is marked handled on load and left alone. The baseline is taken on
  the support flood *before* any load verdict — reading it afterwards would baseline the overloaded
  support too, and a building the rules say cannot stand would quietly stand forever.
- **An overloaded support does come down at load.** If the rules say a piece cannot hold what is on
  it, that is a verdict about geometry you can see, and the cascade runs before the first frame.

```
3 x 20 x 3 wood post        18 x 6 x 18 brick deck
12.6M kg column capacity    3,693 tonnes over a 9 m^2 footprint
        \                          /
         +------  cannot hold -----+      -> both fall as rigid chunks (no damage involved)
the same deck on a concrete post: holds
```

Verified in `make test-brick-world`: the wood-post level loses all 7 post cells and all 72 deck cells at
load, both pieces stop being solid immediately, and two chunks are queued; a 288-cell deck (more than
one chunk) comes down as two slabs of at most 256 cells each, so size is not an escape hatch; the same
deck on a concrete post survives untouched with zero failures; the wall-only level keeps the layer
switched off. `make server` also links with the new rules file in `SERVER_SRC`.

**Not modelled, deliberately:** shear flow inside a piece, bending/buckling shape (a pillar holds its
column load or the node fails — it does not bow), fatigue, per-cell stress inside one box, and collapse
*animation* (a dropped piece is one rigid body, not a tumbling pile of brick). Those need a solver this
engine does not have, and saying so is cheaper than pretending.

### 4. Local Game Simulation (`packages/simulation/local_game.h`)

**Purpose**: Single-player/bot match logic (referenced but not shown in files)

**Expected Functionality**:
- `local_init_match(int bot_count)`: Initialize match with bots
- `local_update(...)`: Step simulation forward
- `local_state`: Global `ServerState` instance
- `USE_NEURAL_NET`: Flag to enable ML-powered bots

**Game Modes** (based on lobby inputs):
- **D Key**: Demo mode (1 bot)
- **B Key**: Bot battle (31 bots, no AI)
- **S Key**: Smart mode (31 neural network bots)
- **N Key**: Network multiplayer

*(This list predates most of the real `GameMode` enum in `packages/common/protocol.h` and is kept
here as historical UI-binding documentation, not a current mode inventory -- see that enum for the
real, current list, which now runs through `MODE_TYLER=109`: TYLER VALHANNA's cold open
(`docs2/specs/TYLER_VALHANNA_MODE_NORTHSTAR.md`), a scripted-sequence + third-person demo for the
S536 BIG_O engine-merge track, reachable via `--tyler` on the dedicated server.)*

### 5. Training Interface (`apps/training/headless.c`)

**Purpose**: Headless simulation for reinforcement learning

**Python C API**:
```c
void sim_init(int bots)
void sim_step(float fwd, float strafe, float yaw, 
              float pitch, int shoot, int jump)
ServerState* sim_get_state()
```

**Training Loop**:
```
1. Initialize environment with bots
2. For each timestep:
   a. Get game state
   b. Neural network computes action
   c. Step simulation
   d. Calculate reward from state change
   e. Update network weights
```

## Rendering System

### Camera System

**First-Person View**:
```c
Eye Height: 
- Standing: 4.0 units
- Crouching: 2.5 units

Camera Transform:
1. Translate to -player.position
2. Rotate by -yaw (Y-axis)
3. Rotate by -pitch (X-axis)
4. Offset by eye height
```

**FOV System**:
- Default: 75°
- Sniper ADS: 20° (interpolated smoothly)
- Affects sensitivity: zoom mode uses 0.05, normal uses 0.15

### Weapon Rendering

**First-Person Weapon**:
```
Animations:
├── Recoil Kick: Backward + upward motion
├── Reload Dip: Sine wave during reload
├── Movement Bob: Speed-based sine oscillation
└── Position: Offset right for normal, centered for zoom
```

**Third-Person View**:
- Body: 1.2×3.8×1.2 box
- Head: 0.8×0.8×0.8 cube (positioned at y+2.0)
- Weapon: Attached to body, rotates with pitch

**Color Coding**:
- Players match their equipped weapon color
- Dead players: dark red (0.2, 0, 0)

### HUD System

**Elements**:
1. **Crosshair**:
   - Normal: Small cross (green)
   - Sniper ADS: Full-screen crosshair (green)

2. **Hit Marker**:
   - Body hit: Cyan circle (10 frames)
   - Headshot: Magenta circle (20 frames)

3. **Health Bar** (bottom-left):
   - Dark red background (50×20px)
   - Bright red fill (width = health × 2)

4. **Shield Bar** (above health):
   - Dark blue background
   - Light blue fill (width = shield × 2)

5. **Ammo Display** (bottom-right):
   - Yellow vertical bars
   - Each bar represents 1 ammo
   - Knife shows 99 bars

## Network Architecture

**Protocol**: UDP (unreliable, connectionless)

**Server Address**:
- Primary: `shankpit.okemily.com:6969` (S459-36; the port here was also stale -- 6969 is the real,
  current port everywhere else in this doc and in code)
- Fallback: `127.0.0.1:6969`

**Socket Configuration**:
- Non-blocking mode (`O_NONBLOCK` / `FIONBIO`)
- Platform-specific initialization (Winsock on Windows)

**Expected Packet Types** (not implemented in shown code):
- Client → Server: Input state
- Server → Client: World state snapshot

## Input System

**Keyboard Bindings**:
```
Movement:
  W/A/S/D - Forward/Left/Back/Right
  Space - Jump
  LCtrl - Crouch

Combat:
  LMB - Shoot
  RMB - Aim/Zoom
  R - Reload
  1-5 - Weapon select

Menu:
  Escape - Return to lobby
  D/B/S/N - Start game modes (lobby only)
```

**Mouse**:
- Relative motion mode (captured in-game)
- Sensitivity scaling based on FOV
- Yaw/Pitch clamping (pitch: -89° to +89°)

## Performance Characteristics

**Frame Rate**: 60 FPS target (16ms delay)

**Simulation Rate**: Same as frame rate (no separate tick)

**Memory Footprint** (approximate):
- PlayerState: ~200 bytes × 70 = 14KB
- Projectiles: ~40 bytes × 1024 = 40KB
- Map geometry: ~24 bytes × 70 = 1.7KB
- Total state: ~56KB

**Rendering Complexity**:
- Draw calls: ~200 (map) + 70 (players) + HUD
- No texture loading (pure geometry)
- Immediate mode OpenGL (glBegin/glEnd)

## AI/ML Integration

**Neural Network Interface**:
- **Observation Space**: Full `ServerState` (56KB)
- **Action Space**: 6D continuous (fwd, strafe, yaw, pitch, shoot, jump)
- **Reward Signal**: `accumulated_reward` field in `PlayerState`

**Training Pipeline**:
```
Python (PyTorch/TF) ←→ C Extension ←→ Headless Sim
                    ↑               ↑
                    ctypes/cffi     game logic
```

## Future Extensions

**Potential Improvements**:
1. Projectile system (currently hitscan-only)
2. Network multiplayer implementation
3. Server-side state authority
4. Lag compensation techniques
5. Texture mapping and materials
6. Sound effects and music
7. Particle systems for effects
8. Spectator mode
9. Killcam/replay system
10. Leaderboard and stats tracking

## Dependencies

**External Libraries**:
- SDL2: Window management, input, timing
- OpenGL: 3D rendering (legacy immediate mode)
- GLU: Utility functions (gluPerspective, gluOrtho2D)
- Platform-specific: Winsock2 (Windows) / BSD sockets (Unix)

**Build Requirements**:
- C compiler (C99+)
- SDL2 development libraries
- OpenGL headers

## Code Style Notes

**Conventions**:
- Snake_case for functions and variables
- UPPER_CASE for constants and macros
- Minimal comments (code is documentation)
- Single-file compilation units
- Global state (e.g., `local_state`)

**Performance Optimizations**:
- Stack allocation for temporaries
- No dynamic memory allocation in hot paths
- Inline hit detection in combat loop
- Minimal function call overhead

## Destructible loot chests (survival, card #528, 2026-10-02)

Survival mode now scatters chests across the city road ring. Shoot, stab or blast one and it wears down (darkening toward red);
when it breaks it drops a weapon pickup where it stood. Three tiers -- wooden, reinforced, rare (gold, with a light beam). HP,
tier rarity, the per-tier drop table and per-weapon damage scaling are a PARENA mod (`PARENA/stdlib/shankpit/chest_rules.prn`,
generated into `packages/simulation/chest_rules.c`; `make regen-chest-rules` / `check-chest-rules`). Pool + geometry:
`packages/simulation/chests.c`. Tests: `make test-chests` (headless, hand-derived) and `make test-chest-rules` in PARENA.
**Honest limits:** headless-tested only, never seen in a live match; client-local (not server-authoritative) like gun pickups;
NOCK placement of chests, WOTAN rare-drop integration and EDUSCRIPT scripting are NOT built yet.

## GFD phone chat (2026-10-16)

The phone's GFD app is a live chat terminal on IDUNA's cross-game chat bus. Sign in first (phone > IDUNA), then type in GFD and press Enter: every SHANKPIT player's GFD phone sees the line under your IDUNA display name, and so does everyone in the GFD MUD via its `global` (`gc`) command, whose messages show up on the phones as `[GFD] name: ...`. Polling is every 3s, so expect a few seconds of latency. Code: `packages/gfd_chat/gfd_chat.h` (parsing unit-tested). Status: verified with two clients and a simulated MUD against a fake chat-bus server; not yet against the live IDUNA, which needs the new `shankpit` channel deployed. Windows builds have a no-op stub (chat only). The name is your IDUNA display name, not a GFD character name.


### In-phone browser on Windows (2026-10-16)
Windows builds previously linked a stub, so the phone's PELLEGRINO app said "embed surface unavailable". `scripts/build_pgb_windows.sh` now cross-compiles the real embed (mbedTLS + HTTP/3) with mingw and ships `cacert.pem` beside the exe; if that build fails it falls back to the stub. **Untested:** no mingw/Windows machine here — verified only that Linux still builds; CI builds it.

## DEADWEIGHT — the card game, played by the citizens (2026-11-03)

DEADWEIGHT's whole rule set is PARENA (`PARENA/stdlib/deadweight/card_rules.prn`: 105 cards, three
kinds in a triangle, energy, credits, hull, and a packed effect engine), and it now runs inside
SHANKPIT. `packages/simulation/dw_engine.*` is the shim: that engine plus the citizens' policy
(`stdlib/deadweight/citizen_policy.prn`) behind one flat integer ABI, native by default and swappable
for a wasm module — `dw_engine_attach_wasm` validates the table and `dw_engine_selftest` asks the
live backend for the numbers it owns. `dw_match.*` is the sequencer (20 hull, 2 energy, 3 credits, a
4-card hand, the triangle, armour, burn/regen, both fx phases for EVERY channel the catalogue carries (COPY, DISABLE, BLIND, SWAP,
REDRAW and DISCARD included), bankruptcy, a 100-round draw and `dw_ladder.*` is the citizens' ladder.

Citizens challenge each other, citizens challenge you, you challenge citizens, and you can challenge
another player — all four through one call, `dw_ladder_challenge`. They play without you: every few
seconds a citizen opens a game of its own. And they **craft their own decks from their win rate and
the current meta**: a citizen losing to the top deck rebuilds toward the answer to it, a citizen that
keeps winning keeps its identity, and both re-craft after every match, because the deck is a function
of the record and the meta rather than a stored preference.

The player's end is the phone: **P > DEADWEIGHT** shows your record, the population's meta, a
challenge waiting on you as its own PLAY / DECLINE row, and the roster — every citizen you could ask,
with their record — plus what happened in your last match, read from your own seat. A waiting
challenge also marks the tile on the home grid. `packages/simulation/dw_play.*` is the only layer
between the ladder and that screen, and SELECT never resolves a match: it names a choice, and the
host plays it through the real sequencer.

**Accept a challenge and the duel is read, not resolved.** The match is set up, then played one round
per world tick (1.2 s), with the page showing ROUND / HULL / ENERGY as it goes; when the last round
lands the result is recorded through the same recorder an instant match uses. Under the score is the
last few rounds, each side's card shown as `OPS T2 P6` — kind, tier and power, because the catalogue
holds no name strings at all, and deriving them from the engine beats a second catalogue that drifts.
Your deck is a **choice of playstyle** — CRAFTER, TRADER, DUELIST, ENDGAME or DRIFTER — and the
sixteen cards are then built by the same function that builds a citizen's, from your record and the
current meta (so it answers the meta the way the population does). The live deck is counted by kind on
the page, and it cannot be swapped while a duel is playing.

Watching is scheduling, not a second game — `make test-deadweight` plays one challenge both ways and asserts the winner, the
round count, both hulls, the meta, every record and every re-crafted deck are identical. Citizens'
own matches still resolve instantly: nobody is watching those.

**Every member carries a RATING**, which is the number a leaderboard climbs and now the same number in
both worlds: `packages/simulation/dw_rating.c` is emitted from `PARENA/stdlib/deadweight/rating.prn`
— the file NOOBTOPIA emits to Luau — by `make regen-dw-engine`. Beating somebody 200 stronger pays 20,
beating somebody 200 weaker pays 12, a draw moves both by a tenth of the gap (clamped ±4), nothing
drops below 100, and `gain(w, l) == loss(l, w)` holds for every pair: it is zero-sum because
`rating-loss` takes its term from the WINNER's side. One delta is applied per match, in
`dw_ladder_record` — the single recorder an instant match and a watched duel both go through — so two
ways of playing one game cannot price it differently. The save carries it (format 2), and a format-1
file written before the rating existed still LOADS, with every member starting at 1000 rather than the
whole file being refused: a ladder from yesterday's binary is a real ladder. **The published
snapshot carries it too** (`dw_net` schema 2 adds `rating` to every record, straight off the
ladder rather than recalculated), so WOTAN's Citizens page ranks the same population by the
same number the game ranks it by — the tie-break is rating, then wins, then pid, and it lives
in the page's one client module instead of being shipped twice in the JSON.

Records survive a restart when a world names a file: `SHANKPIT_LADDER_FILE=var/deadweight/ladder.db`
makes every finished match autosave the members (pid, person-or-citizen, path, aggression, wins,
games), the meta tally, the results and the hero, and a boot loads them back. The **decks are not
saved** — a deck is a function of the record and the meta, so loading re-crafts every one, which both
restores it exactly and proves the function is deterministic. Off by default, like the published
snapshot.

The sequencer is the one piece still hand-written per world (NOOBTOPIA carries its own Luau port for
Roblox), so it is pinned by DATA: `PARENA/stdlib/deadweight/match_parity.txt` holds five whole matches
— seed, both seats' deck-crafting inputs, aggression, and every round's cards, hulls, energy, credits
and damage — and **both** `make test-dw-parity` here and NOOBTOPIA's
`lua tests/deadweight_match_test.lua` assert the same rows. Writing it found a real bug in this file:
the policy chose its card BEFORE the round dealt, so it read the previous hand, and on a fresh match
four zero-filled slots — round 1 played card 0, which neither seat held. A round is now BEGIN (clock,
economy, deal, DISABLE) and FINISH, with the policy choosing in between.

The **ladder** is pinned the same way, and its fixture carries the SCRIPT as well as the answers:
`PARENA/stdlib/deadweight/ladder_parity.txt` holds a sequence of ladder operations (challenge in all
four directions, accept, decline, tick, remove) plus what they left behind, and both
`make test-dw-ladder-parity` here and NOOBTOPIA's `lua tests/deadweight_ladder_test.lua` execute that
script out of the file. `accept`/`decline` address "the challenge opened most recently", so neither
side has to name an internal slot. On the Roblox side the ladder feeds a **per-server leaderboard**
ranked by `PARENA/stdlib/deadweight/rating.prn` — one number, defined once, that players and citizens
climb; it resets with the server, so SHANKPIT's own ladder stays the durable one.

Status, honestly: **the game plays headlessly, the citizens play it, and a match you accept is read
round by round on the phone's own scoreboard — but nobody has yet seen it happen on a screen.** There
is no card art (the board shows numbers, not cards), no wasm module is actually
attached (SHANKPIT has no interpreter in-tree; the seam is real, the module is not), records live in
a file only when `SHANKPIT_LADDER_FILE` names one (otherwise they are RAM-only), and decks come from
the game's core nine cards — a player picks a playstyle, not individual cards, which needs the
catalogue walk still blocked on the emitter's cross-module call typing. Every
next step, in order, is in `docs/DEADWEIGHT_IN_SHANKPIT_NEXT_STEPS.md` — including the previous
step's (the citizens' generated bodies) outstanding work. Run `make test-deadweight`,
`make test-dw-parity` and `make test-dw-ladder-parity` for the whole thing headless,
`make regen-dw-engine` after editing the PARENA rules, or `make regen-dw-parity` /
`make regen-dw-ladder-parity` after changing the sequencer / the ladder.

### The internet of SHANKPIT (the shim, 2026-11-03)

The ladder also has an outside world. `packages/simulation/dw_net.*` serialises it to one JSON file
(schema 1: population, the meta and its tallied share, every seat's record and the sixteen cards it
built for itself, open challenges, results by direction, a ticker of finished matches) with
write-then-rename, and `tools/shankpit_netd.c` is a dependency-free HTTP daemon that serves that file
for WOTAN's `/shankpit-citizens.html`. Neither knows anything about the other beyond the file, which
is why either can be restarted or tested alone, and why the game never opens a port.

```bash
make test-deadweight    # plays matches AND writes var/deadweight/net.json
make netd               # builds bin/shankpit_netd
make net-demo           # serves that snapshot on :8791 so the page has something real to read
SHANKPIT_NET_SNAPSHOT=var/deadweight/net.json ./bin/server   # a live world publishing itself
```

Publishing is **off unless `SHANKPIT_NET_SNAPSHOT` names a file**. Routes: `GET
/api/v1/shankpit-net/deadweight` and `/health`, with a real ETag/304 and CORS. Status, honestly: the
snapshot, the daemon and the WOTAN page are all real and tested end to end, but **the daemon is not
deployed** (WOTAN's nginx proxies `/api/v1/shankpit-net/` to `127.0.0.1:8791`, which is the box that
runs the world, not a cluster pod), nothing in the game draws the feed yet, and a finished match is
not yet reported to IDUNA as a rated match.
