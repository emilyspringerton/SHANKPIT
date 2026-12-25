# SP-ARCH-BLACK-DUCK: STORY's second mission

**This file says how it is done. The game does not, and is not to.** 2026-12-25. Founder: "one of the lawyer pirates recruits you ... have him take you to eat
noodle shop you should have to drive him there and he tells you that he needs you to bring him black duck eggshells ... dont tell them that they need to do
that make it somewhat mysterious like the ffxi quests".

## Who

GUNN, of counsel: the guard at the front door of **PLANK LEGAL**, the office over the crossing from your own block. "Figure out who is the one that is always
shooting at the zombies and sometimes the crew": three days of the office were run and counted. He fires four shots in five, and every shot that goes by a
colleague is his. (`office-cast` 1.)

**The way he shoots stays.** Founder: "YOU MUST NOT FIX THE PART WHERE HE LOOKS LIKE HE IS RANDOMLY FIRING AT HIS CREW OR AT THE PLAYER ITS META NEXT
LEVEL". One in four of his shots goes three units wide, past whoever stands there. That is `bigo_office_fires` (`packages/simulation/bigo_office.c`); it was
moved into a function of its own and not changed, and he takes it with him to the kerb, into your car and to the counter. `make test-bigo-counsel` fails if he
fires less, stops missing, or stops firing past his own people. His first words to you are "THOSE WERE NOT AIMED AT YOU."

## What happens

| | what is on the screen | what is going on |
|---|---|---|
| 0 | PLANK LEGAL WANTS A WORD | the day after THE BLACK CASE. He is in the lobby day and night until you come; the night guard takes the other door |
| 1-3 | GET A CAR. HE WILL BE OUT FRONT | he walks to the kerb and waits. Stop any car in the white ring |
| 4 | DRIVE HIM TO THE NOODLE SHOP | 440 m, about half a minute: the way is on the map. No clock. He talks, and shoots out of the window |
| 5-6 | GO IN AND SIT WITH HIM | he takes a stool. Stand by him: he has ordered for you (health back) |
| 7 | BRING HIM A BLACK DUCK EGGSHELL | no mark on the map |
| 8 | TAKE IT TO THE DOOR | the shell is in CARGO on your phone (P). The door is THE BLACK CASE's, with ARCHIVIST on it |
| 9 | FIGURE IT OUT | "NO." "YOU HAVE TO FIGURE IT OUT." |
| | BLACK DUCK. ROCKET LAUNCHER: 0 | sleep in your own bed. The shell is gone, the launcher is under 0 and loaded, and he has written to you |

## What nobody says

- **THE DUCK** comes when your horde is six strong (in ARCADE it takes all twelve). If he has been and gone and you have no shell, he can come again two and a
  half minutes later. Die, and he is not waiting for you at home.
- **Two in seven of his eggs are black**, in ARCADE too.
- **Break a black one with the HAMMER, and the next black one with the KATANA.** Anything else in between, on a black one, and it begins again. Other eggs do not
  matter. PARENA `shell-rite`.
- **Sleep in your own bed**, after the door has said no. Before that it does nothing.

What a player can notice: "AN EGG KNOWS HOW THE LAST ONE WENT", "THE OTHER BLACK ONES HEARD THAT" after the hammer, "THEY HAVE FORGOTTEN IT" when it is lost, and in CARGO,
of the shell: "WARM. IT HUMS WHEN YOU ARE TIRED." The test reads every line for the words hammer, katana, slice, bed and sleep.

You have a launcher already: he pays what one costs instead.

## The parts

- `PARENA/stdlib/shankpit/story_jobs.prn` (`gunn-*`, `shell-*`, the lines) and `bigo_duck_rules.prn` (`duck-egg-black`): every word and number.
- `packages/simulation/bigo_counsel.{h,c}`: the mission. `bigo_job.c` has the door and who is speaking; `bigo_office.c` lends him and takes him back.
- `apps/lobby/src/bigo_counsel_draw.{h,c}`: him, his bowl, his marks (eggshell white). The phone: `packages/common/phone.h` (`phone_key_items`: things in CARGO that are not
  food), `main.c`. **On a tablet the phone opens from its icon** beside E and G, and a finger works it.
- Saved as `gunn 7`, `8` or `9` beside `job 1`. Before the noodle shop nothing is: he is at his door again.
- `make test-bigo-counsel` (in CI) plays all of it with real legs and wheels. Debug views: `SHANKPIT_BIGO_DUCK=100 SHANKPIT_BIGO_DUCK_WATCH=5` puts you before black eggs.

## Not there

- He is not in ARCADE, and not on the game server.
- He cannot be shot while he is out with you.
- Nobody else drives with a passenger who talks. The next one can: `bigo_counsel.c` keeps the car, the kerb and the walk in from the street apart from what is said.
