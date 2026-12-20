# BIG_O missions in the world

Founder, 2026-12-20: "we have a sandbox world but we don't have anything that's going on in it right now. We have
missions, but we need to wire them all up."

## The pattern (how the next mission gets built)

A mission is four pieces. Act I Mission 1 is the first instance of each.

1. **A rulebook**: deterministic, headless, every action returns ok or rejected with a reason
   (`packages/simulation/mission.c`). It does not know about positions, only witness zones and costumes.
2. **A level in PARENA**: boxes in the VIP material language, plus named points (where each action happens), witness
   zone rectangles, spawns and NPC waypoints (PARENA `tools/mission_maps_gen.py` -> `stdlib/shankpit/mission_maps.prn`,
   read by `mission_maps.h`).
3. **A director on the server**: turns places into rulebook calls (F near a point), position into witness zone,
   NPC schedules into rulebook events, and sight into who counts as a witness (`mission_director.h`). Numbers are in
   PARENA `stdlib/shankpit/mission_rules.prn`.
4. **A client**: draws the state packet (`PACKET_MISSION_STATE`) as a HUD and world markers (`mission_client.c`).

For the next mission: write its rulebook beside `mission.c` and add its level to `MAPS` in `mission_maps_gen.py`. Then
generalise the director's `mis_use` table and NPC kinds. Today they are written for Act I Mission 1.

## Act I, Mission 1: Clean Up Your Math

| Step | Where | Rulebook call | Gate |
|---|---|---|---|
| Up | basement elevator | none (teleport) | always |
| Smock | laundry chute, hallway (GENERATOR) | `mission_acquire_smock` | in the hallway |
| Sector-2 | walking into the LAB zone | `mission_enter_sector2` | wearing the smock |
| PIN | behind the supervisor, 16 units, his back 120 degrees, looking at the screen, hold F 2.5 s | `mission_surf` | he is logged in; any tech who can see you rolls |
| Drive in | Room 404 terminal | `mission_insert_drive` | PIN, he is on break |
| Swap | Room 404 terminal | `mission_swap_drive` | 100% |
| Mop | janitor's cart, hallway | `mission_grab_mop` | hallway or lab |
| Out | hallway elevator | `mission_exit` | data, janitor |
| Upload | basement centrifuge | `mission_upload` | escaped |

Fails (from `mission.c`): the supervisor sits down with a drive in his terminal; Decorum collapses (cancelled); a
silencing pack (hunted); 03:00.

The supervisor's shift (`mis-sup-on-duty`): desk 23:00-23:30, break to 00:05, desk to 01:00, break to 01:35, desk to
02:25, break to the end. One night minute is one real second.

## Open

- Bodies: the supervisor and techs look like players. A lab coat, a janitor's vest and your own smock would sell it.
- The brief's "Senior Peer" carding the player in the corridor ("delightful evening weather") is not modelled.
- Audio cues: the supervisor's chair, the copy finishing, a tech's "hey".
- The old phone-menu version in local story mode still exists; retire it once this is played.
