# packages/d2 -- D2's core, vendored

The core of D2 (DEADWEIGHT_2, `github.com/emilyspringerton/DEADWEIGHT_2`): the 6x6 grid, the 24-item catalog, the
power/combat tick (`dw2_ship_tick`) and the LO-compiled cannon decision. BIG_O's backpack runs on it unchanged
(`packages/simulation/bigo_run.c`): every second the run calls D2's own tick on the player's pack and turns each shot D2
fires into a shot at a zombie.

Source: `DEADWEIGHT_2/core/{grid.h,items.h,items.c,combat.h,combat.c,cannon.h,cannon.c}` and
`DEADWEIGHT_2/cannon/cannon_decision_gen.c` (PARENA-generated from LO; links against SHANKPIT's own
`packages/world/parena_runtime`).
Source commit: 8b1890a917377c58ca69da728913f47fde4ba9c8

Do not edit these files here: change D2 and run `scripts/sync_d2_core.sh` (`make sync-d2`). Licensing of D2 is
deliberately unresolved by the founder (DEADWEIGHT_2/CLAUDE.md); both repos are the founder's own.
