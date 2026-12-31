# BELOW THE VAULT: the lab under NEWELL UNIVERSITY

Founder 2026-12-30: "can we add a high security lab mission? maybe make one of the university areas (the lab) high security and you have to sneak in", "make a whole lab
facility underground", "there should be multiple underground floors".

## The floors

Under the vault of THE HELIX there are four more. Each is 40 x 32 cells like the rest of the tower, and its stair down is at the other end from the one you came by, so each has
to be crossed. They are there in every city that has a university, in ARCADE as in STORY, whether anybody has sent you or not.

| | what | where the next door's pass is |
| --- | --- | --- |
| the vault | the sealed door is in its south west corner | pass 1: a bench in LABORATORIES, the third floor of the tower |
| B2 SECURITY | a hall where they look at you, lockers, a glass office, a store of steel racks, records | the same pass |
| B3 WET LABORATORIES | rooms of glass with corridors between, a server room, an office | pass 2: the desk in the office |
| B4 THE VATS | a dark hall of tanks with somebody in most of them, a control room of glass in the middle | pass 3: a desk in the control room |
| B5 THE QUIET ROOM | a ring in a ring, open at opposite ends; the room in the middle is sealed as well | |

## Getting through

- **Doors.** Five are shut (steel, a band in the colour of their pass, a light on either side). They open for a pass, and for whoever works there as he walks through: go in behind
  him. A shut door says where its pass is. Nobody sees through one, and the dead do not get through one by themselves.
- **The eye** on the screen fills while a guard or a camera has you before it, says which of the two, and a mark round the crosshair says from where. Full: the alarm. They shoot, STORY's The Men hear of it (two
  wrenches), and they know what you have on. It empties again when nobody looks.
- **Clothes** (the phone's WARDROBE): in your own coat a guard 24 units off has you in one second. In a lab smock or overalls nobody on B2 and B3 minds unless you stand right before
  him; on B4 and B5 they look twice, and so do the cameras. Nobody who works there creeps: crouch in a smock and it is no use. After an alarm: out of sight, and into the other one.
- **Cover.** Behind a rack, a tank or a machine nobody sees you; behind a desk or a bench if you crouch. Glass stops their looks too.
- **Guards** turn round at their posts or walk from one to another and back, three to a floor. A blade or the hammer from behind: nobody hears it. A shot is heard by all of them.
- **Cameras**, eleven: what they see is red on the floor.

## The mission

STORY's, after THE BLACK CASE; BLACK DUCK comes last, because nobody tells you how that one is done and nothing should wait behind it (`job-order`). Hana waits near your house again: there is a box in the last
room, it is cold, bring it. From there: a pass, down through the vault, two more passes, the box, and up again. It is not cold. Some 45 seconds after you took it somebody looks into the room, if you are still down there. Once you are out
it is a case like the first: to the door with ARCHIVIST on it, unopened; $2,500. You die: the box is back in its place, you keep the passes. You look inside (Q, twice): no pay, They all come, and she is
back another morning. In ARCADE there is nobody to bring it to: it is worth 400, once a run.

Who keeps what down there, and why, nobody says. That is meant (founder's stance: there are many labs and many people doing odd things in them).

## How it is made

- The plans: `tools/campus_plans.py` in PARENA, storeys -2 to -5 of house 0. `CAMPUS_BELOW` in `packages/world/bigo_campus.h` is how far down a house may go; the ground is dug as deep as its lowest storey.
  From the ground floor up nothing under the vault is built.
- `stdlib/shankpit/lab_rules.prn`: the doors, passes, cameras, posts, and how fast one is noticed (`scripts/gen_lab_rules.sh`, `make check-lab-rules`). The words: `story_jobs.prn`, `words.prn` (thirteen languages).
- `packages/simulation/bigo_lab.{h,c}`: doors, cameras, the eye, passes, the box, what the mission is about just now. `bigo_campus_life.c`: rounds, who looks, a door in your way. `bigo_job.c`: before and after.
- `apps/lobby/src/campus_lab.h`: doors, cameras and what they see, passes, the box. `bigo_lab_draw_hud` in `bigo_campus_draw.c`: the eye.
- Saved: `lab n` (passes, and 8 when she has asked), `jobs n` (which missions are done, a bit each). A save from before there was an order gets the lab next, unless GUNN has said already what he wants.

## Checks

`make test-bigo-lab`: every pass, door, camera and guard stands where one can stand; the floors are manned at three in the morning as at one in the afternoon; each door both ways, with a pass and without; how
long until they know you in what you have on, behind what; and the whole mission on foot through the real level, from Hana to the ARCHIVIST. In a smock that raises no alarm; straight ahead in his own coat it
raises one a floor. `make test-bigo-campus` walks to all of them as well.

To look at things: `SHANKPIT_STORY_JOB=2` (it is the next one), with `SHANKPIT_STORY_PASSES=0..7` (she has asked already, and you have those); `SHANKPIT_CAMPUS_TOUR="306,106,-70,0"`.

## Not there

No lift down. The cameras cannot be shot out, a guard who finds another one lying there does nothing, and what the eye showed is not on a run's tape. Seen in the Linux client only.
