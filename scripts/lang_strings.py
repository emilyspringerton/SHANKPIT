#!/usr/bin/env python3
"""What BIG_O and its menus put on the screen, one line each, for `make lang-missing` (packages/ui/lang_test.c --missing).

Every string in capitals in the files below, with its gaps filled (a number for %d, a name the phrases know for %s), so that it is
looked up as the game would. It is a list to read, not a judge: a key's name or a file's is in it too."""
import os, re
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
FILES = """apps/lobby/src/bigo_client.c apps/lobby/src/run_tape_host.h apps/lobby/src/run_shelf.h apps/lobby/src/run_player.h apps/lobby/src/sword_client.h apps/lobby/src/game_hud.c
packages/simulation/bigo_run.c packages/simulation/bigo_horde.c packages/simulation/bigo_rivals.c packages/simulation/bigo_rig.c
packages/simulation/bigo_duck.c packages/simulation/bigo_throw.c packages/simulation/bigo_cars.c packages/world/bigo_city.c
apps/lobby/src/bigo_taxi_draw.c apps/lobby/src/bigo_story_draw.c packages/simulation/bigo_story.c apps/lobby/src/bigo_job_draw.c packages/simulation/story_jobs.c apps/lobby/src/bigo_counsel_draw.c packages/simulation/bigo_counsel.c""".split()
seen = {}
for f in FILES:
    src = open(os.path.join(ROOT, f), encoding="utf-8").read()
    src = re.sub(r"/\*.*?\*/", "", src, flags=re.S)
    src = re.sub(r"^\s*#\s*include.*$", "", src, flags=re.M)
    src = re.sub(r"getenv\(\"[^\"]*\"\)|SDL_Log\([^;]*;|\bprintf\([^;]*;|fprintf\([^;]*;", "", src)
    for s in re.findall(r'"((?:[^"\\\n]|\\.)*)"', src):
        if not re.search(r"[A-Z]{2,}", s):
            continue
        s = re.sub(r"%[-+0]?\d*(?:\.\d+)?[du]", "7", s)
        s = re.sub(r"%\.\d+f", "7.5", s)
        s = s.replace("%%", "%").replace("%s", "FROST").replace('\\"', '"')
        seen.setdefault(s)
print("\n".join(seen))
