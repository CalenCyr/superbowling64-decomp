#!/usr/bin/env python3
"""Write objdiff.json: one unit per C file (base = build/, target = expected/), one per libultra archive member that
superbowling.yaml links (base = build/ultralib/, target = expected/), plus every asm-only code unit as target-only,
so progress counts the whole code image. `metadata.complete` (ByteMatch) marks units fully built from source; a unit
whose only assembly is functions listed `original-asm` in config/rules.txt (written in assembly in the original, so
the .s is their source) counts as complete too."""
import json, re
from pathlib import Path

ULTRALIB = Path("build/ultralib/K/libgultra_rom/src")
ULTRALIB_SRC = Path("lib/ultralib/src")
ORIGINAL_ASM = {ln[1] for ln in (l.split("#", 1)[0].split() for l in open("config/rules.txt"))
                if len(ln) == 2 and ln[0] == "original-asm"}


def complete(asm_funcs):
    """A unit is complete when each function it still takes from assembly was assembly in the original."""
    return all(f in ORIGINAL_ASM for f in asm_funcs)


units = []
for c in sorted(Path("src").rglob("*.c")):
    o = Path("build") / c.with_suffix(".o")
    units.append({
        "name": str(c.with_suffix("")),
        "base_path": str(o),
        "target_path": str(Path("expected") / o),
        "metadata": {
            "source_path": str(c),
            "complete": complete(re.findall(r"INCLUDE_ASM\([^,]*,\s*(\w+)\s*\)", c.read_text())),
            "progress_categories": ["libultra" if "libultra" in c.parts else "game"],
        },
    })
# splat `lib` subsegments name archive members by basename; gu/rotate.o and mgu/rotate.o assemble to identical bytes.
members = sorted(set(re.findall(r"\blib, libgultra_rom, (\w+)|\bobject: (\w+)", Path("superbowling.yaml").read_text())))
for name in sorted({a or b for a, b in members}):
    o = sorted(ULTRALIB.rglob(name + ".o"))[0]
    rel = o.relative_to(ULTRALIB).with_suffix("")
    src = next((p for p in (ULTRALIB_SRC / rel.with_suffix(ext) for ext in (".c", ".s")) if p.exists()), None)
    metadata = {"complete": True, "progress_categories": ["libultra"]}
    if src:
        metadata["source_path"] = str(src)
    units.append({
        "name": "libultra/" + str(rel),
        "base_path": str(o),
        "target_path": str(Path("expected") / o),
        "metadata": metadata,
    })
# `make split` never deletes asm files, so a unit converted to C (src/<seg>/<unit>.c) can leave its old whole-unit
# asm/<unit>.s behind; skip those, or the stale copy is counted a second time. Unit names are ROM offsets, so they
# are unique across segments.
c_units = {c.stem for c in Path("src").rglob("*.c")}
for s in sorted(Path("asm").rglob("*.s")):
    # asm/jp/ is the JP version's (AGENTS.md, "Versions"); this report is US's
    if "nonmatchings" in s.parts or "data" in s.parts or s.name in ("header.s",) or s.stem in c_units \
            or s.parts[1] == "jp":
        continue
    o = Path("build") / s.with_suffix(".o")
    units.append({
        "name": str(s.with_suffix("")),
        "target_path": str(Path("expected") / o),
        "metadata": {"complete": complete(re.findall(r"^glabel (\w+)", s.read_text(), re.M) or [None]),
                     "progress_categories": ["libultra" if "libultra" in s.parts else "game"]},
    })

config = {
    "$schema": "https://raw.githubusercontent.com/encounter/objdiff/main/config.schema.json",
    "custom_make": "make",
    "build_target": False,
    "watch_patterns": ["*.c", "*.h", "*.s"],
    "progress_categories": [{"id": "game", "name": "Game"}, {"id": "libultra", "name": "libultra"}],
    "units": units,
}
Path("objdiff.json").write_text(json.dumps(config, indent=2) + "\n")
print(f"objdiff.json: {len(units)} units")
