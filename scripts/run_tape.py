#!/usr/bin/env python3
"""run_tape.py -- reads BIG_O's run tapes (packages/simulation/run_tape.h) as data.

    scripts/run_tape.py var/runs/*.tape                  what is in each
    scripts/run_tape.py run.tape --npz run.npz           numpy arrays, for training (needs numpy)
    scripts/run_tape.py run.tape --csv hero > hero.csv   one table as text

From Python:

    from run_tape import Tape
    for tick in Tape("run.tape"):            # one tick of the simulation, 16 ms
        tick.ms                              # since the tape began
        tick["hero"][0]["cam_yaw"]           # what you saw of yourself and what your hands did, every tick
        tick.world                           # True when this tick has a new sample of everything else
        tick["body"]                         # {slot: row} of what is there now: "body", "car", "ally", "run", ...
        tick.events                          # [("hit", {...}), ...]

What was done (the action): hero in_fwd, in_strafe, cam_yaw, cam_pitch, buttons (1 jump, 2 crouch, 4 fire, 8 reload, 16 use,
32 raise the horde, 64 second fire, 128 scent, 256 jets), current_weapon, take (1..3, the card taken), ult.
What came of it: run score, kills, xp, flow; hero health, shield.

The file says what is in it, so this reads tapes of any build. The rules are PARENA's (run_tape_rules.prn)."""
import argparse
import csv
import sys

END, TICK, WORLD, ROW, GONE, EVENT = 0, 1, 2, 16, 48, 80


def _signed(u):
    return u - (1 << 32) if u & 0x80000000 else u


class _Table:
    def __init__(self, name, slots, tick):
        self.name, self.slots, self.tick = name, slots, tick
        self.fields, self.scale, self.now = [], [], {}


class _Rows(dict):
    """{slot: {field: value}}, worked out when asked for"""


class _Tick:
    def __init__(self, tape, ms):
        self._tape, self.ms, self.world, self.events = tape, ms, False, []

    def __getitem__(self, name):
        return self._tape.rows(name)


class Tape:
    def __init__(self, path):
        self.path = str(path)
        with open(path, "rb") as f:
            self._b = f.read()
        self.head, self.tables, self.events, self.end = {}, [], [], {}
        at, first = 0, True
        while True:
            to = self._b.find(b"\n", at)
            if to < 0:
                raise ValueError(f"{path}: not a whole tape")
            w = self._b[at:to].decode("ascii", "replace").split()
            at = to + 1
            if first:
                if w[:3] != ["SHANKPIT", "RUN", "TAPE"] or int(w[3]) != 1:
                    raise ValueError(f"{path}: not a run tape this can read")
                first = False
            elif w == ["go"]:
                break
            elif w[0] == "table":
                self.tables.append(_Table(w[1], int(w[2]), w[3] == "tick"))
            elif w[0] == "f" and self.tables:
                self.tables[-1].fields.append(w[1])
                self.tables[-1].scale.append(0 if w[2] == "t" else int(w[2]))
            elif w[0] == "event":
                self.events.append((w[1], [(w[i], int(w[i + 1])) for i in range(2, len(w), 2)]))
            else:
                self.head[w[0]] = " ".join(w[1:])
        self._go = at
        self.zero = int(self.head.get("zero", 60000))
        self._by = {t.name: t for t in self.tables}
        tail = self._b.rfind(b"\nEND ")
        if tail > 0 and self._b.endswith(b"\n"):
            w = self._b[tail + 5:].decode("ascii", "replace").split()
            self.end = {w[i]: int(w[i + 1]) for i in range(0, len(w) - 1, 2)}

    def table(self, name):
        return self._by[name]

    def rows(self, name):
        """what is in a table now. Times come out as ms since the tape began; None = never"""
        t, out = self._by[name], _Rows()
        for slot, row in t.now.items():
            out[slot] = {f: (v / s if s > 1 else v) if s else (v - self.zero if v else None) for f, s, v in zip(t.fields, t.scale, row)}
        return out

    def __iter__(self):
        b, at, n = self._b, self._go, len(self._b)
        for t in self.tables:
            t.now = {}

        def num():
            nonlocal at
            u = shift = 0
            while True:
                c = b[at]
                at += 1
                u |= (c & 127) << shift
                if not c & 128:
                    return u & 0xFFFFFFFF
                shift += 7

        def diff():
            u = num()
            return (u >> 1) ^ -(u & 1)

        tick, ms = None, 0
        try:
            while at < n:
                rec = b[at]
                at += 1
                if rec == TICK:
                    if tick is not None:
                        yield tick
                    ms += num()
                    tick = _Tick(self, ms)
                elif rec == WORLD:
                    tick.world = True
                elif ROW <= rec < ROW + len(self.tables):
                    t = self.tables[rec - ROW]
                    slot, groups, masks = num(), num(), {}
                    for g in range(32):
                        if groups >> g & 1:
                            masks[g] = b[at]
                            at += 1
                    row = t.now.get(slot)
                    if row is None:
                        row = t.now[slot] = [0] * len(t.fields)
                    for g, m in masks.items():
                        for k in range(8):
                            if m >> k & 1:
                                row[g * 8 + k] = _signed((row[g * 8 + k] + diff()) & 0xFFFFFFFF)
                elif GONE <= rec < GONE + len(self.tables):
                    self.tables[rec - GONE].now.pop(num(), None)
                elif EVENT <= rec < EVENT + len(self.events):
                    name, args = self.events[rec - EVENT]
                    tick.events.append((name, {a: diff() / s if s > 1 else diff() for a, s in args}))
                else:
                    break
        except IndexError:
            return                      # it was cut off in the middle of this tick: what came before is good
        if tick is not None:
            yield tick


def arrays(tape):
    """{name: array}: hero is ticks x fields, every other table samples-of-rows x (ms, slot, fields). Names in <table>_fields"""
    import numpy as np
    got = {t.name: [] for t in tape.tables}
    for tick in tape:
        for t in tape.tables:
            if t.tick:
                got[t.name].append([tick.ms] + list(t.now.get(0, [0] * len(t.fields))))
            elif tick.world:
                got[t.name].extend([tick.ms, slot] + list(row) for slot, row in t.now.items())
    out = {}
    for t in tape.tables:
        lead = ["ms"] if t.tick else ["ms", "slot"]
        a = np.asarray(got[t.name], dtype=np.float64).reshape(-1, len(lead) + len(t.fields))
        for i, s in enumerate(t.scale):
            c = a[:, len(lead) + i]
            a[:, len(lead) + i] = c / s if s else np.where(c != 0, c - tape.zero, np.nan)
        out[t.name] = a.astype(np.float32)
        out[t.name + "_fields"] = np.asarray(lead + t.fields)
    return out


def main():
    p = argparse.ArgumentParser(description="BIG_O run tapes as data")
    p.add_argument("tape", nargs="+")
    p.add_argument("--npz", help="write one tape's tables as numpy arrays")
    p.add_argument("--csv", metavar="TABLE", help="print one table of one tape")
    a = p.parse_args()
    if a.npz:
        import numpy as np
        out = arrays(Tape(a.tape[0]))
        np.savez_compressed(a.npz, **out)
        print(f"{a.npz}: " + ", ".join(f"{k} {v.shape[0]}x{v.shape[1]}" for k, v in out.items() if v.ndim == 2 and len(v)))
        return
    if a.csv:
        t, w = Tape(a.tape[0]), csv.writer(sys.stdout)
        table = t.table(a.csv)
        w.writerow(["ms", "slot"] + table.fields)
        for tick in t:
            if table.tick or tick.world:
                for slot, row in tick[a.csv].items():
                    w.writerow([tick.ms, slot] + list(row.values()))
        return
    for path in a.tape:
        try:
            t = Tape(path)
        except (ValueError, OSError) as e:
            print(e)
            continue
        ticks = samples = things = most = last = 0
        for tick in t:
            ticks, last, things = ticks + 1, tick.ms, things + len(tick.events)
            if tick.world:
                samples += 1
                most = max(most, len(t.table("body").now))
        run = (t.rows("run").get(0) or {}) if "run" in t._by else {}
        how = {1: "died", 2: "left", 3: "disk full"}.get(t.end.get("why"), "cut short")
        print(f"{path}: {t.head.get('who', '?')}, city {t.head.get('seed')}, {last / 1000:.0f} s ({how}), {run.get('kills', 0)} kills, level {run.get('level', 0) + 1}, "
              f"score {run.get('score', 0)}; {ticks} ticks, {samples} looks at the world, {most} bodies at most, {things} events, {len(t._b) / 1024:.0f} KB")


if __name__ == "__main__":
    try:
        main()
    except BrokenPipeError:             # "| head"
        sys.stderr.close()
