#!/bin/sh
# replay.sh <sb64> <rom.z64> <out-dir> [replay...]: runs scripted replays of the port headless and prints, for each,
# the frames shown, the SHA-1 of its frame-hash file (SB64_FRAMEHASH) and the SHA-1 of its sound (SB64_WAV).
# Replays (default: all): full (title, menus, a one-player game to the results, no Controller Pak) and forest (the
# same with a Controller Pak whose save unlocks every lane, the forest lane picked). Each runs with SB64_FAST (a
# retrace whenever the game's threads are idle, so the run does not depend on the host's speed), every setting at its
# default but SB64_SCALE=1 (320x240 targets: software renderers draw them quickly), and its own save and settings
# folder in <out-dir>/<replay>/<run> (on Windows a relative <out-dir>, a path the game reads as it is). With
# REPLAY_RUNS=n each replay runs n times and every run must repeat the first exactly (exit 1 otherwise). POSIX sh:
# Linux, macOS, MSYS2.
#
# replay.sh --check <expected.txt> <results.txt>: compares the result lines with expected.txt (docs/porting.md,
# "Replay check") and exits 1 if a value that must match differs.
set -eu

# MSYS2: the Windows spelling of this folder (pwd -W), since MSYS2 does not convert SB64_PRESS's "@path" for the game
here=$(cd "$(dirname "$0")" && { pwd -W 2> /dev/null || pwd; })

sha1() {
    if command -v sha1sum > /dev/null 2>&1; then sha1sum < "$1" | cut -c1-40; else shasum -a 1 < "$1" | cut -c1-40; fi
}

if [ "${1:-}" = "--check" ]; then
    # expected.txt: "<replay> frames <n> wav <sha1> hashes <sha1>|- [<sha1>...]"; results: the lines printed below.
    # The frame count and the WAV must match; the frame hashes are checked by the caller's policy (FRAMES_MUST_MATCH=1:
    # they must be one of those listed, "-" listing none)
    expected=$2 results=$3
    status=0
    while read -r name _ frames _ hashes _ wav; do
        [ -n "$name" ] || continue
        line=$(grep "^$name " "$expected" || true)
        if [ -z "$line" ]; then
            echo "replay $name: no expected values"; status=1; continue
        fi
        set -- $line
        want_frames=$3 want_wav=$5
        shift 6
        verdict=ok
        [ "$frames" = "$want_frames" ] || { echo "replay $name: frames $frames, expected $want_frames"; verdict=FAIL; }
        [ "$wav" = "$want_wav" ] || { echo "replay $name: WAV $wav, expected $want_wav"; verdict=FAIL; }
        known=no
        for h in "$@"; do
            if [ "$h" = "$hashes" ]; then known=yes; fi
        done
        if [ $known = yes ]; then
            echo "replay $name: frame hashes $hashes, a known renderer's"
        elif [ "${FRAMES_MUST_MATCH:-0}" = 1 ]; then
            echo "replay $name: frame hashes $hashes differ from every known renderer's"; verdict=FAIL
        else
            echo "replay $name: frame hashes $hashes differ from every known renderer's (renderer-dependent, not required)"
        fi
        echo "replay $name: $verdict"
        [ $verdict = ok ] || status=1
    done << EOF
$(grep -E '^[a-z]+ frames [0-9]+ hashes ' "$results")
EOF
    if ! grep -qE '^[a-z]+ frames [0-9]+ hashes ' "$results"; then
        echo "replay: no results in $results"; status=1
    fi
    exit $status
fi

if [ $# -lt 3 ]; then
    echo "usage: $0 <sb64> <rom.z64> <out-dir> [full|forest...]" >&2
    echo "       $0 --check <expected.txt> <results.txt>" >&2
    exit 2
fi
exe=$1 rom=$2 out=$3
shift 3
[ $# -gt 0 ] || set -- full forest

runs=${REPLAY_RUNS:-1}
status=0
for name in "$@"; do
    case $name in
    full)   seconds=330 pak=none ;;
    forest) seconds=240 pak=1 ;;
    *)      echo "replay.sh: no replay $name" >&2; exit 2 ;;
    esac
    run=1
    while [ $run -le $runs ]; do
        d=$out/$name/$run
        rm -rf "$d"
        mkdir -p "$d/saves"
        if [ $name = forest ]; then
            cp "$here/forest-save.bin" "$d/saves/NBWE-port1.bin"
        fi
        printf 'controller_pak = %s\n' "$pak" > "$d/input.cfg"
        if ! env SB64_INPUT="$d/input.cfg" SB64_SETTINGS="$d/settings.cfg" SB64_SAVES="$d/saves" SB64_HIDDEN=1 \
                SB64_FAST=1 SB64_AUDIO=0 SB64_SCALE=1 SB64_SECONDS=$seconds SB64_PRESS="@$here/$name.txt" \
                SB64_FRAMEHASH="$d/hashes.txt" SB64_WAV="$d/out.wav" "$exe" "$rom" > "$d/log.txt" 2>&1; then
            echo "replay $name: the game failed"; cat "$d/log.txt"; exit 1
        fi
        if [ $run = 1 ]; then
            grep -E "^r_gl:" "$d/log.txt" | sed "s/^/replay $name: /" >&2 || true
            echo "$name frames $(wc -l < "$d/hashes.txt" | tr -d ' ') hashes $(sha1 "$d/hashes.txt") wav $(sha1 "$d/out.wav")"
        else
            # REPLAY_RUNS=n: each run must repeat the first exactly; the first frame that differs tells where
            first=$out/$name/1 same=yes
            if [ "$(sha1 "$first/hashes.txt")" != "$(sha1 "$d/hashes.txt")" ]; then
                echo "replay $name: run $run's frame hashes differ from run 1's, first at (run 1 | run $run):" >&2
                awk 'NR == FNR { a[FNR] = $0; next } a[FNR] != $0 { print FNR ": " a[FNR] " | " $0; exit }' \
                    "$first/hashes.txt" "$d/hashes.txt" >&2
                same=no
            fi
            if [ "$(sha1 "$first/out.wav")" != "$(sha1 "$d/out.wav")" ]; then
                echo "replay $name: run $run's WAV differs from run 1's" >&2
                same=no
            fi
            [ $same = yes ] || status=1
            [ $same = no ] || echo "replay $name: run $run repeats run 1 exactly" >&2
        fi
        run=$((run + 1))
    done
done
exit $status
