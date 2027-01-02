#!/usr/bin/env bash
# gen_cozy_music.sh -- regenerate packages/audio/cozy_music_rules.c from PARENA: COZYTOWN's seven scores, its band and the arithmetic of their sound
# (stdlib/shankpit/cozy_music.prn on media/acoustic.prn, media/synth.prn and MIXFORGE's mixer and sampler). packages/audio/cozy_music.c is plumbing.
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"; p="${PARENA_DIR:-$root/../PARENA}"; bin="$p/.parena-bootstrap"
[ -x "$bin" ] || bin="$p/parena"; [ -x "$bin" ] || { (cd "$p" && make .parena-bootstrap >/dev/null); bin="$p/.parena-bootstrap"; }
out="${1:-$root/packages/audio/cozy_music_rules.c}"; s="$p/stdlib"
"$bin" build "$s/mixforge/mixer.prn" "$s/mixforge/sampler.prn" "$s/media/synth.prn" "$s/media/acoustic.prn" "$s/shankpit/cozy_music.prn" -o "$out" >/dev/null
echo "regenerated ${out#"$root"/}"
