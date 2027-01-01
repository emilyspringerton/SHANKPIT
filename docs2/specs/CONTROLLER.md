# SP-UI-CONTROLLER: the whole game with a controller

2026-12-29. Founder: "can we work on making all the menues and the cards etc work with the controller? especially the D pad".

Until then a controller walked and shot, and stopped at the first menu.

## What each button does

On every screen the D-pad moves the light, **A** takes what it is on and **B** goes back. The left stick is a D-pad there too. Held down, both go on by
themselves. PlayStation controllers show their own signs.

| Where | D-pad | A | B | More |
|---|---|---|---|---|
| First page | STORY, the tiles, the languages, SETTINGS in its corner | go | | START goes too |
| SETTINGS, pause menu, race setup, lists | up, down, left, right (left and right change a value in the pause menu) | take | back | START closes |
| Cards | left, right; the middle one is lit when they come up | take it | nothing: there is no way round them | START: the pause menu |
| End of a run | A NEW CITY, WATCH IT, BACK | take | back | |
| Shop | the shelf, and down to LEAVE | buy | leave | |
| Lift | up, down | go there | (you can crouch) | the stick walks you out |
| SNUGPIT's menus | up, down; left, right turns the page | make, buy, use | close | X all of it; LB RB pages |
| Phone | the apps, the lines | open | back | BACK or START puts it away |
| RUNS | up, down; left, right the order | watch | back | X star, Y delete (twice), LB RB ARCADE and STORY |
| Watching a run | left, right five seconds; down to the buttons, up to the star and the way out | play, or the lit button | off the buttons, then out | LB RB chapters, Y the list of them, X over the quiet, BACK the HUD, the sticks pressed: sound, camera |
| Key bindings | the rows and columns | rebind | back | X clears, LB RB tabs |

While you play: **D-pad left and right** the last and the next gun (in STORY only those you have; in SNUGPIT, with X, the three things you could say to a neighbour), **up** the ultimate (in STORY the case, in SNUGPIT being kind),
**down** the scent (in SNUGPIT your bag), **BACK** the phone, **START** the menu, **right stick pressed** first or third person. **Y** does what the words on the
screen offer, and gets you into a car if they offer nothing; RB is E, and raises the dead (in SNUGPIT it is the skateboard, on and off; on it X pushes, and flips in the air). The rest is as it was: sticks, triggers, A jump, B crouch, X reload, LB
cover, left stick pressed to run.

Whatever was touched last decides what the words say: "E", "F DRIVE" and the numbers on the cards become the controller's buttons, in every language, and
turn back at the next key, click or finger. On a tablet the buttons on the glass go away while you hold a controller.

## Two things it holds to

- **A press in a menu is not a press in the game.** The A that took a card is no jump, not until it has been let go of.
- **What comes up in a fight is not taken by a thumb that was jumping.** Cards want 0.35 seconds before they can be taken, the end of a run 0.7. The
  stick you were running with does not move the light until it has been let go of.

## The parts

- `PARENA/stdlib/shankpit/pad_rules.prn` -> `packages/simulation/pad_rules.c` (`make regen-pad-rules`, `check-pad-rules`): which key a button is on which screen, how
  the D-pad repeats, when the stick is a push, where the light starts and goes, how long before it may take.
- `apps/lobby/src/pad_menu.{h,c}`: SDL's controller, the light, the keys it sends (as a keyboard would, so the screens did not have to change), and the buttons as
  letters (U+E000 and on, `pad_sign`), which every text on the screen can carry.
- `apps/lobby/src/pad_host.h`: which screen is in front. **A new screen that takes the arrows, Enter and Escape needs one line in `pad_host_screen()`.** One with
  numbers to press lists its keys in `bigo_client_choices()`.
- `android-og/native/og_pad.h`: a controller for the no-Java tablet build, which had none.
- SETTINGS has a page of its own look now (`lobby_set_draw`): all of it on the screen, and a light one can see from the sofa.
- `make test-pad-menu` (in CI): the plumbing with a controller made up in the test, both builds' halves.
- `SHANKPIT_AUTOPILOT` has a controller: `pad:a`, `pdown:dpdown`, `pup:dpdown`, `stick:0,1`. It is SDL's virtual joystick, so it goes the whole way a real one does.
  `SHANKPIT_PAD_SIGNS=2` shows PlayStation's signs.

## Not there yet

- **Nobody has held a real controller to it yet**, on a computer or on a tablet.
- Typing (chat, the phone's browser and terminal) wants a keyboard.
- BRAWLPIT has its own controls; SURVIVAL (Hamr World) has none for a controller.
- The katana's hints still say click and right mouse.
- The no-Java tablet build cannot tell when a controller is switched off, or whose it is: it shows an Xbox's letters.
