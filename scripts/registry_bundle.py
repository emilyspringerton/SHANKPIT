#!/usr/bin/env python3
"""registry_bundle.py -- every level this repo holds, as one restore bundle for IDUNA (BIG_O quest 35 "Bring the Maps
Home").

The live NOCK registry was replaced by a fresh one; the levels survive in two places here:
  * the baked table (packages/world/baked_levels_gen.h, scripts/bake_levels.py): 64 main-registry levels and the ZOMBIES
    default, each with its registry id, name, collection and flags (story start, queue default, zombie default) and its
    full export;
  * checked-in level files (LEVEL_FILES below): LAB, the ZOMBIES nextown, the loft and municipal building blocks, the
    TYLER levels, examples.
This script reads both and writes the bundle IDUNA embeds and applies on boot (IDUNA internal/shankpit/restore.go).
Names are unique in the registry, so a file whose name the baked table already has is left out (the registry copy is
the truth), except var/zombie/nextown_zombies.json, which is the ZOMBIES sandbox's own nextown: it is restored into
the zombies collection as "nextown_ZOMBIES" and becomes the sandbox's default again.

Old registry ids are kept (old_id) so IDUNA can repoint next_level_id and composed objects (ref_level_id) at the new
rows. Output is deterministic: same inputs, same bytes.

Usage: python3 scripts/registry_bundle.py [--out ../IDUNA/internal/shankpit/restore_bundle.json]
"""
from __future__ import annotations

import argparse
import json
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
BAKED = ROOT / "packages/world/baked_levels_gen.h"
ZOMBIES_NEXTOWN = "var/zombie/nextown_zombies.json"
ZOMBIES_NEXTOWN_NAME = "nextown_ZOMBIES"


def c_string(block: str) -> str:
    """The concatenated value of the C string literals in block (bake_levels.py escapes only \\ and \")."""
    parts = re.findall(r'"((?:[^"\\]|\\.)*)"', block)
    return "".join(p.replace('\\"', '"').replace("\\\\", "\\") for p in parts)


def baked_levels() -> tuple[list[dict], dict[int, dict]]:
    src = BAKED.read_text(encoding="utf-8")
    main = json.loads(c_string(src.split("BAKED_REGISTRY_MAIN[] =", 1)[1].split(";\n", 1)[0]))
    zom = json.loads(c_string(src.split("BAKED_REGISTRY_ZOMBIES[] =", 1)[1].split(";\n", 1)[0]))
    exports = {}
    table = src.split("BAKED_LEVEL_EXPORTS[] = {", 1)[1].split("\n};", 1)[0]
    for m in re.finditer(r"\{ (\d+),\n(.*?) \},\n", table + "\n", re.S):
        exports[int(m.group(1))] = json.loads(c_string(m.group(2)))
    return main + zom, exports


def level_files() -> list[str]:
    out = subprocess.run(["git", "ls-files", "*.json"], cwd=ROOT, capture_output=True, text=True, check=True).stdout
    files = []
    for f in sorted(out.split()):
        try:
            d = json.loads((ROOT / f).read_text(encoding="utf-8"))
        except (ValueError, UnicodeDecodeError):
            continue
        if isinstance(d, dict) and isinstance(d.get("walls"), list) and isinstance(d.get("name"), str):
            files.append(f)
    return files


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", default=str(ROOT.parent / "IDUNA/internal/shankpit/restore_bundle.json"))
    args = ap.parse_args()

    entries, exports = baked_levels()
    levels, names, old_ids = [], set(), set()
    for e in sorted(entries, key=lambda e: e["id"]):
        if e["id"] not in exports:
            print("skip baked %d %s: no export" % (e["id"], e["name"]), file=sys.stderr)
            continue
        levels.append({
            "old_id": e["id"], "name": e["name"], "collection": e.get("collection") or "levels",
            "story_start": bool(e.get("is_story_start")), "default_queue": bool(e.get("is_default_queue")),
            "zombie_default": False,  # the ZOMBIES default is nextown again (below), not the old bridge snapshot
            "source": "baked:%d" % e["id"], "export": exports[e["id"]],
        })
        names.add(e["name"])
        old_ids.add(e["id"])

    skipped = []
    for f in level_files():
        d = json.loads((ROOT / f).read_text(encoding="utf-8"))
        name, collection, zdef = d["name"], "levels", False
        if f == ZOMBIES_NEXTOWN:
            name, collection, zdef = ZOMBIES_NEXTOWN_NAME, "zombies", True
        if name in names:
            skipped.append("%s (%s: already baked)" % (f, name))
            continue
        old = d.get("id") if isinstance(d.get("id"), int) and d.get("id") not in old_ids else 0
        doc = {k: v for k, v in d.items() if k != "id"}
        doc["name"] = name
        levels.append({
            "old_id": old, "name": name, "collection": collection, "story_start": False, "default_queue": False,
            "zombie_default": zdef, "source": "file:" + f, "export": doc,
        })
        names.add(name)
        if old:
            old_ids.add(old)

    # a composed object (ref_level_id) can only be restored if the level it places is in the bundle too
    for lv in levels:
        for o in lv["export"].get("objects") or []:
            ref = o.get("ref_level_id")
            if ref and ref not in old_ids:
                print("warning: %s places level %d, which is not in the bundle" % (lv["name"], ref), file=sys.stderr)

    bundle = {"version": 1, "generated_from": "SHANKPIT scripts/registry_bundle.py", "levels": levels}
    Path(args.out).write_text(json.dumps(bundle, separators=(",", ":"), sort_keys=True) + "\n", encoding="utf-8")
    zs = [l["name"] for l in levels if l["collection"] == "zombies"]
    print("bundle: %d levels (%d baked, %d files), zombies %s -> %s" % (
        len(levels), sum(l["source"].startswith("baked") for l in levels),
        sum(l["source"].startswith("file") for l in levels), zs, args.out))
    for s in skipped:
        print("  left out " + s)
    return 0


if __name__ == "__main__":
    sys.exit(main())
