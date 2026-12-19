#!/usr/bin/env bash
# race_bot_pool.sh -- a field of BEDROCK RACERS bots against a race server: N bin/shank_racebot processes, each a real
# UDP client (apps/racebot). The race-mode counterpart of the QUEUE bot pool: the server never knows they are bots.
#
#   scripts/race_bot_pool.sh [N=5] [HOST=127.0.0.1] [PORT=6969]
#   (Ctrl-C stops the field; each bot sends DISCONNECT so its car leaves the grid at once)
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
n="${1:-5}"; host="${2:-127.0.0.1}"; port="${3:-6969}"
bin="$root/bin/shank_racebot"
[ -x "$bin" ] || make -C "$root" racebot >/dev/null
pids=()
trap 'kill "${pids[@]}" 2>/dev/null || true; wait' INT TERM EXIT
for ((k = 0; k < n; k++)); do
    "$bin" --host "$host" --port "$port" --slot "$k" --quiet &
    pids+=($!)
done
echo "race_bot_pool: $n bots -> $host:$port (pids ${pids[*]})"
wait
