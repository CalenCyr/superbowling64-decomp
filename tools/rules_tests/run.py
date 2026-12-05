#!/usr/bin/env python3
"""Fixture tests for tools/rules.py. Each fixture marks the [match] findings it must produce with
`// expect: Rnn [Rnn...]` on the offending line, and a function charged through a type, global or macro
with `// expect-pending` in its body. Every other line must be free of [match] findings. A fixture that marks
advisory findings with `// expect-advisory: Rnn [Rnn...]` must produce exactly those advisories (by line and
rule), so a false positive and a lost genuine finding both fail it."""
import json
import re
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent.parent


def run(fixture):
    out = subprocess.run([sys.executable, str(ROOT / "tools" / "rules.py"), str(fixture), "--json", "-"],
                         capture_output=True, text=True, cwd=ROOT)
    data = json.loads(out.stdout)
    relp = str(fixture.relative_to(ROOT))
    lines = fixture.read_text().split("\n")
    want, pend = set(), set()
    for n, ln in enumerate(lines, 1):
        m = re.search(r"//\s*expect:\s*((?:R\d+\s*)+)", ln)
        if m:
            want |= {(n, r) for r in m.group(1).split()}
        if "expect-pending" in ln:
            for k in range(n, 0, -1):
                f = re.match(r"\w[\w\s\*]*?\b(\w+)\s*\(", lines[k - 1])
                if f and not lines[k - 1].startswith(" "):
                    pend.add(f.group(1))
                    break
    got = {(f["line"], f["rule"]) for f in data["findings"] if f["file"] == relp and f["tier"] == "match"}
    want_adv = set()
    for n, ln in enumerate(lines, 1):
        m = re.search(r"//\s*expect-advisory:\s*((?:R\d+\s*)+)", ln)
        if m:
            want_adv |= {(n, r) for r in m.group(1).split()}
    got_adv = {(f["line"], f["rule"]) for f in data["findings"] if f["file"] == relp and f["tier"] == "advisory"}
    failing = {r["function"] for r in data["failing"] if r["unit"] == str(Path(relp).with_suffix(""))}
    errors = []
    for line, rule in sorted(want - got):
        errors.append(f"missing {rule} at line {line}: {lines[line - 1].strip()}")
    for line, rule in sorted(got - want):
        errors.append(f"unexpected {rule} at line {line}: {lines[line - 1].strip()}")
    if want_adv:
        for line, rule in sorted(want_adv - got_adv):
            errors.append(f"missing advisory {rule} at line {line}: {lines[line - 1].strip()}")
        for line, rule in sorted(got_adv - want_adv):
            errors.append(f"unexpected advisory {rule} at line {line}: {lines[line - 1].strip()}")
    for fn in sorted(pend - failing):
        errors.append(f"{fn} should be failing a [match] rule (charged)")
    if not want and failing:
        errors.append(f"clean fixture has failing functions: {sorted(failing)}")
    exit_ok = (out.returncode == 1) == bool(want)
    if not exit_ok:
        errors.append(f"exit status {out.returncode}")
    return errors, len(want), len(pend)


def check_placeholders():
    """R7's placeholder pattern: argN parameters count, words that merely start with arg do not; address-like
    names count, an SDK name whose tail merely looks like hex (`GPACK_RGBA5551`) does not."""
    sys.path.insert(0, str(ROOT / "tools"))
    import rules
    errors = [f"placeholder({n!r}) should be {w}" for n, w in
              (("arg0", True), ("arg12", True), ("args", False), ("argument", False), ("argc", False),
               ("D_800E8078", True), ("func_80120DD0_gacode", True), ("lbl_80012345", True),
               ("sub_401000", True), ("unk_04", True), ("GPACK_RGBA5551", False), ("G_IM_SIZ_16b", False),
               ("gspF3DEX2_fifoTextStart", False))
              if rules.placeholder(n) != w]
    print(f"{'FAIL' if errors else 'ok':4} placeholder pattern: {len(errors)} wrong")
    for e in errors:
        print(f"     {e}")
    return bool(errors)


def check_sdk_names():
    """R8 leaves SDK-fixed identifiers alone: ultralib types, the C runtime's `main`."""
    sys.path.insert(0, str(ROOT / "tools"))
    import rules
    names = rules.Checker._sdk_names()
    errors = [f"{n!r} should be an SDK name" for n in ("main", "ALSynConfig", "ALHeap", "OSSched") if n not in names]
    errors += [f"{n!r} should not be an SDK name" for n in ("Synth_Init", "Obj_Free") if n in names]
    print(f"{'FAIL' if errors else 'ok':4} sdk names: {len(errors)} wrong")
    for e in errors:
        print(f"     {e}")
    return bool(errors)


def check_version_counts():
    """An INCLUDE_ASM in a `#if VERSION_JP` branch counts as JP-only, never as a parked US function; every function
    of a unit with preprocessor branches is counted."""
    fx = HERE / "version_jp.c"
    out = subprocess.run([sys.executable, str(ROOT / "tools" / "rules.py"), str(fx), "--json", "-"],
                         capture_output=True, text=True, cwd=ROOT)
    c = json.loads(out.stdout)["counts"]
    errors = [f"{k} is {c[k]}, should be {v}" for k, v in (("parked_include_asm", 0), ("jp_include_asm", 2),
                                                            ("c_functions", 3)) if c[k] != v]
    # preprocessor branches are read one view at a time: a duplicated opening line hides no function
    fx = HERE / "preproc_branches.c"
    out = subprocess.run([sys.executable, str(ROOT / "tools" / "rules.py"), str(fx), "--json", "-"],
                         capture_output=True, text=True, cwd=ROOT)
    c = json.loads(out.stdout)["counts"]
    errors += [f"{fx.name}: c_functions is {c['c_functions']}, should be 8"] if c["c_functions"] != 8 else []
    print(f"{'FAIL' if errors else 'ok':4} version counts: {len(errors)} wrong")
    for e in errors:
        print(f"     {e}")
    return bool(errors)


def main():
    bad = check_placeholders()
    bad += check_sdk_names()
    bad += check_version_counts()
    for fx in sorted(HERE.glob("*.c")):
        errors, nw, npend = run(fx)
        status = "FAIL" if errors else "ok"
        print(f"{status:4} {fx.name}: {nw} expected [match] findings, {npend} charged functions")
        for e in errors:
            print(f"     {e}")
        bad += bool(errors)
    print(f"rules_tests: {'FAILED' if bad else 'all passed'} ({bad} failing fixture(s))")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
