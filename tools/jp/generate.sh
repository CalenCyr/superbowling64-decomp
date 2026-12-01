#!/bin/sh
# tools/jp/generate.sh: regenerate the JP version's splat config from the two ROMs and the US build, into
# $JPGEN_OUT (default build/jp-gen/), then compare it with the committed config/jp/symbol_addrs.txt and
# superbowling.jp.yaml. Needs rom.z64, baserom.jp.z64, a US build (make) and JP's ultralib archives (make VERSION=jp).
# docs/building.md, "Regenerating the JP config", lists what the committed files add by hand.
set -eu
cd "$(dirname "$0")/../.."
JPGEN_OUT=${JPGEN_OUT:-build/jp-gen}
export JPGEN_OUT
mkdir -p "$JPGEN_OUT"
python3 tools/jp/fmap.py > "$JPGEN_OUT/fmap.txt"         # US functions -> JP ROM, by masked instruction match
python3 tools/jp/addrmap.py > /dev/null                   # US -> JP address intervals and referenced-address pairs
python3 tools/jp/members.py > "$JPGEN_OUT/members.txt"   # where each ultralib member's .text matches JP
python3 tools/jp/place.py > "$JPGEN_OUT/place.txt"       # the linked members, and their sections' JP bases
python3 tools/jp/gensyms.py 2> "$JPGEN_OUT/gensyms-unmapped.txt"
python3 tools/jp/genyaml.py
status=0
diff -u config/jp/symbol_addrs.txt "$JPGEN_OUT/symbol_addrs.txt" > "$JPGEN_OUT/symbol_addrs.diff" || status=1
diff -u superbowling.jp.yaml "$JPGEN_OUT/superbowling.jp.yaml" > "$JPGEN_OUT/superbowling.jp.yaml.diff" || status=1
wc -l "$JPGEN_OUT/symbol_addrs.diff" "$JPGEN_OUT/superbowling.jp.yaml.diff"
exit $status
