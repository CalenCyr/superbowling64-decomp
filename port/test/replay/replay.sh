#!/bin/sh
# replay.sh <sb64> <rom.z64> <out-dir> [replay...]: runs scripted replays of the port headless and prints, for each,
# one result line: "<replay> frames <n> timing <sha1> wav <sha1> hashes <sha1>", the frames shown, the SHA-1 of its
# frame-hash file (SB64_FRAMEHASH) without the pixel hashes (each frame's number and retrace: when the game showed
# it), the SHA-1 of its sound (SB64_WAV) and the SHA-1 of the whole frame-hash file (rendered pixels).
# Replays (default: full and forest): full (title, menus, a one-player game to the results, no Controller Pak) and
# forest (the same with a Controller Pak whose save unlocks every lane, the forest lane picked; forest-save.sh writes
# that save into the run's folder just before it starts: no save file is kept in the repository). jp-full and
# jp-forest are the same scripts run by a JP build (SB64_VERSION=jp) with the JP ROM, the save named by JP's game code. Each runs with SB64_FAST (a
# retrace whenever the game's threads are idle, so the run does not depend on the host's speed), every setting at its
# default but SB64_SCALE=1 (320x240 targets: software renderers draw them quickly) and the quit key unbound, and its
# own save and settings folder in <out-dir>/<replay>/<run> (on Windows a relative <out-dir>, a path the game reads as
# it is).
# With REPLAY_RUNS=n each replay runs n times and every run must repeat the first: timing and WAV always, the pixel
# hashes too unless REPLAY_PIXELS_MAY_VARY=1 (a renderer known not to repeat itself: the differing frames are then
# only counted). Exit 1 if one does not. POSIX sh: Linux, macOS, MSYS2.
#
# replay.sh --check <expected.txt> <results.txt>: compares the result lines with expected.txt (docs/porting.md,
# "Replay check"): frames, timing and WAV must match; the pixel hashes are reported, and must be one of those listed
# only with FRAMES_MUST_MATCH=1. Exit 1 if a value that must match differs.
set -eu

# MSYS2: the Windows spelling of this folder (pwd -W), since MSYS2 does not convert SB64_PRESS's "@path" for the game
here=$(cd "$(dirname "$0")" && { pwd -W 2> /dev/null || pwd; })

sha1() {
    if command -v sha1sum > /dev/null 2>&1; then sha1sum < "$1" | cut -c1-40; else shasum -a 1 < "$1" | cut -c1-40; fi
}

result_lines='^[a-z-]+ frames [0-9]+ timing [0-9a-f]+ wav [0-9a-f]+ hashes [0-9a-f]+$'

if [ "${1:-}" = "--check" ]; then
    # expected.txt: "<replay> frames <n> timing <sha1> wav <sha1> hashes <sha1>..."
    expected=$2 results=$3
    status=0
    while read -r name _ frames _ timing _ wav _ hashes; do
        [ -n "$name" ] || continue
        line=$(grep "^$name " "$expected" || true)
        if [ -z "$line" ]; then
            echo "replay $name: no expected values"; status=1; continue
        fi
        set -- $line
        want_frames=$3 want_timing=$5 want_wav=$7
        shift 8
        verdict=ok
        [ "$frames" = "$want_frames" ] || { echo "replay $name: frames $frames, expected $want_frames"; verdict=FAIL; }
        [ "$timing" = "$want_timing" ] || { echo "replay $name: timing $timing, expected $want_timing"; verdict=FAIL; }
        [ "$wav" = "$want_wav" ] || { echo "replay $name: WAV $wav, expected $want_wav"; verdict=FAIL; }
        known=no
        for h in "$@"; do
            if [ "$h" = "$hashes" ]; then known=yes; fi
        done
        if [ $known = yes ]; then
            echo "replay $name: pixel hashes $hashes, a known renderer's"
        elif [ "${FRAMES_MUST_MATCH:-0}" = 1 ]; then
            echo "replay $name: pixel hashes $hashes differ from every known renderer's"; verdict=FAIL
        else
            echo "replay $name: pixel hashes $hashes differ from every known renderer's (renderer-dependent, not required)"
        fi
        echo "replay $name: frames, timing and WAV $verdict"
        [ $verdict = ok ] || status=1
    done << EOF
$(grep -E "$result_lines" "$results")
EOF
    if ! grep -qE "$result_lines" "$results"; then
        echo "replay: no results in $results"; status=1
    fi
    exit $status
fi

if [ $# -lt 3 ]; then
    echo "usage: $0 <sb64> <rom.z64> <out-dir> [full|forest|jp-full|jp-forest...]" >&2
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
    full)       script=full seconds=330 pak=none code=NBWE ;;
    forest)     script=forest seconds=240 pak=1 code=NBWE ;;
    jp-full)    script=full seconds=330 pak=none code=NBWJ ;;
    jp-forest)  script=forest seconds=240 pak=1 code=NBWJ ;;
    *)      echo "replay.sh: no replay $name" >&2; exit 2 ;;
    esac
    run=1
    while [ $run -le $runs ]; do
        d=$out/$name/$run
        rm -rf "$d"
        mkdir -p "$d/saves"
        if [ $script = forest ]; then
            sh "$here/forest-save.sh" "$d/saves/$code-port1.bin"
        fi
        # no quit key: the hidden window takes a gamepad's input in the background, and a replay runs to its end
        printf 'controller_pak = %s\nkeyboard.quit = none\ngamepad.quit = none\n' "$pak" > "$d/input.cfg"
        if ! env SB64_INPUT="$d/input.cfg" SB64_SETTINGS="$d/settings.cfg" SB64_SAVES="$d/saves" SB64_HIDDEN=1 \
                SB64_FAST=1 SB64_AUDIO=0 SB64_SCALE=1 SB64_SECONDS=$seconds SB64_PRESS="@$here/$script.txt" \
                SB64_FRAMEHASH="$d/hashes.txt" SB64_WAV="$d/out.wav" "$exe" "$rom" > "$d/log.txt" 2>&1; then
            echo "replay $name: the game failed"; cat "$d/log.txt"; exit 1
        fi
        cut -d' ' -f1,2 "$d/hashes.txt" > "$d/timing.txt"
        if [ $run = 1 ]; then
            grep -E "^r_gl:" "$d/log.txt" | sed "s/^/replay $name: /" >&2 || true
            echo "$name frames $(wc -l < "$d/hashes.txt" | tr -d ' ') timing $(sha1 "$d/timing.txt") wav $(sha1 "$d/out.wav") hashes $(sha1 "$d/hashes.txt")"
        else
            # REPLAY_RUNS=n: each run must repeat the first; the first frame that differs tells where
            first=$out/$name/1 same=yes
            if [ "$(sha1 "$first/timing.txt")" != "$(sha1 "$d/timing.txt")" ]; then
                echo "replay $name: run $run's frame timing differs from run 1's" >&2
                same=no
            fi
            if [ "$(sha1 "$first/out.wav")" != "$(sha1 "$d/out.wav")" ]; then
                echo "replay $name: run $run's WAV differs from run 1's" >&2
                same=no
            fi
            if [ "$(sha1 "$first/hashes.txt")" != "$(sha1 "$d/hashes.txt")" ]; then
                n=$(paste -d' ' "$first/hashes.txt" "$d/hashes.txt" | awk '$3 != $6 { n++ } END { print n + 0 }')
                echo "replay $name: run $run's pixel hashes differ from run 1's in $n frames, the first (run 1 / run $run):" >&2
                paste -d' ' "$first/hashes.txt" "$d/hashes.txt" 2> /dev/null | awk '$3 != $6 { print "  " $1 " " $2 " " $3 " / " $6; exit }' >&2
                if [ "${REPLAY_PIXELS_MAY_VARY:-0}" = 1 ]; then
                    echo "replay $name: (REPLAY_PIXELS_MAY_VARY: this renderer does not repeat its pixels; not required)" >&2
                else
                    same=no
                fi
            fi
            if [ $same = yes ]; then
                echo "replay $name: run $run repeats run 1" >&2
            else
                status=1
            fi
        fi
        run=$((run + 1))
    done
done
exit $status
