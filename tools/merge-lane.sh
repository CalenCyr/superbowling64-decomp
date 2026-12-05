#!/usr/bin/env bash
# Merge a worker lane into main after the project's checks, and print one summary line.
#
#   tools/merge-lane.sh <worktree> <branch>
#
# In the worktree: refuse a dirty tree, rebase the branch onto main, regenerate asm, run the gate, the signature
# scanner's ROM check, the rule checker and the tool tests, and scan the diff for SDK copyright text. Then
# fast-forward main (this repository), regenerate asm, gate again, refresh expected/ and print the report headline. It does not push and does not
# touch README.md; the worktree is left detached at main and the branch deleted.
# The JP version (AGENTS.md, "Versions") is gated too, in the worktree and on main, when baserom.jp.z64 is in this
# repository (a worktree without one gets a symlink to it), and the worktree passes make filemap-check and make
# jp-gen-check; without it, a one-line note says the JP gate is skipped.
set -uo pipefail
[ $# -eq 2 ] || { echo "usage: $0 <worktree> <branch>" >&2; exit 2; }
wt=$1; br=$2
main=$(cd "$(dirname "$0")/.." && pwd)
fail() { echo "MERGE FAILED ($br): $*"; exit 1; }
step() { "$@" >/dev/null 2>&1 || fail "$*"; }
jp=0
if [ -f "$main/baserom.jp.z64" ]; then jp=1; else echo "note: no $main/baserom.jp.z64: JP gate skipped"; fi
gate_jp() {   # $1: where
    [ "$jp" = 1 ] || return 0
    [ -e baserom.jp.z64 ] || ln -s "$main/baserom.jp.z64" baserom.jp.z64
    rm -rf ver/jp
    step make split VERSION=jp
    make gate VERSION=jp 2>&1 | grep -q '^GATE OK' || fail "JP gate red $1"
}
check_jp() {  # the JP checks that need both ROMs and the US build (docs/building.md, "The JP version's tools")
    [ "$jp" = 1 ] || return 0
    make filemap-check 2>&1 | grep -q '^FILEMAP OK' || fail "filemap-check"
    make jp-gen-check 2>&1 | grep -q '^JPGEN OK' || fail "jp-gen-check"
}

cd "$wt" || fail "no worktree $wt"
[ -z "$(git status --porcelain)" ] || fail "dirty tree in $wt"
git rebase -q main >/dev/null 2>&1 || { git rebase --abort >/dev/null 2>&1; fail "rebase conflict"; }
rm -rf asm
step make split
make gate 2>&1 | grep -q '^GATE OK' || fail "gate red in $wt"
gate_jp "in $wt"
check_jp
# the signature databases against this build and the ROM (rom.z64, which make split needs too), before main moves
sig=$(make sigscan-check 2>&1) || fail "sigscan-check: $(echo "$sig" | grep -m1 -E '^(FAIL|stale|sigscan-check: .* is missing)' \
    || echo "$sig" | tail -1)"
step make rules
step make rules-test
step make rename-test
step make n64crc-test
step make sigscan-test
# added lines only, outside this script, and not the project's own rule about keeping copyright notices
if git diff main -- . ':!tools/merge-lane.sh' | grep '^+' | grep -iv 'copyright notice' \
        | grep -iqE 'silicon graphics|nintendo co|copyright'; then fail "SDK/copyright text in diff"; fi
files=$(git diff --stat main | tail -1)

cd "$main" || fail "no main repo"
git merge -q --ff-only "$br" >/dev/null 2>&1 || fail "ff merge"
rm -rf asm
step make split
make gate 2>&1 | grep -q '^GATE OK' || fail "gate red on main after merge"
gate_jp "on main after merge"
step make expected
head=$(make report 2>&1 | grep -E '^all +matched' | sed 's/  */ /g')
git -C "$wt" checkout -q --detach main && git branch -q -d "$br"
echo "MERGED $br at $(git rev-parse --short HEAD): $files | $head"
