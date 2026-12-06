#!/usr/bin/env python3
"""Let decomp-permuter score candidates by one allocator decision of the register-allocation trace.

The permuter scores a candidate by diffing `objdump_command`'s output against the target's. This tool plugs in at
both ends of that, without touching the permuter:

    trace_score.py compile [probe options] <in.c> -o <out.o>
        (the work directory's compile.sh) compiles with the instrumented cc1 (tools/gcc_2.7.2_instr: objects
        identical to the official compiler's) plus the trace and the -dl RTL dump, finds the probe pseudo, and
        writes its verdict next to the object as <out.o>.tscore.
    trace_score.py objdump <objdump command...> <file.o>
        (the work directory's objdump_command) runs objdump, then appends one fake instruction per penalty line
        of <file.o>.tscore (and deletes it). The target object has no verdict, so each line is an unmatched
        insertion: +100 to the score. The diff score stays as it is underneath (the tiebreak), and an exact
        match has no penalty lines, so it still scores 0.
    trace_score.py setup <permdir> [probe options]
        rewrites a tools/permute.sh import's compile.sh and settings.toml to use the two modes above.
    trace_score.py eval <permdir> [file.c ...]
        scores files (default <permdir>/base.c) exactly as the permuter would, and prints each verdict.

The probe: the first `(set (reg N) (mem (plus (reg X) (const_int OFFSET))))` after the call to AFTER_CALL in the
function's RTL (the -dl dump), i.e. the first load of that field after that call. Its verdict, by the trace:
`want` (its final home is WANT_REG), `global` (a global-alloc allocno) or `local` (local-alloc's, or not found);
the penalty lines for each come from --penalty (default want=0, global=3, local=6).

GA_RunPlayer (src/gacode/3E350.c): the loop-1 load of pl->lane after GA_PhysicsStep, which retail holds in a0:
    --func GA_RunPlayer --after-call GA_PhysicsStep --load-offset 140 --want-reg 4
Diagnostic only: a candidate is a clue, never source.
"""
import argparse
import os
import re
import shlex
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "..", ".."))
sys.path.insert(0, HERE)
from trace_search import parse_trace  # noqa: E402

GCC = os.path.join(ROOT, "tools", "gcc_2.7.2_instr", "bin")
SUFFIX = ".tscore"


def flags(opt):
    return ["-c", "-G0", "-mips3", "-mgp32", "-mfp32", opt, "-nostdinc",
            "-I", os.path.join(ROOT, "include"), "-I", os.path.join(ROOT, "src"),
            "-I", os.path.join(ROOT, "lib", "ultralib", "include")]


def rtl_insns(dump, func):
    """The function's insns from a -dl dump, each as one whitespace-collapsed string."""
    text = open(dump).read()
    m = re.search(r"^;; Function %s\n(.*?)(?=^;; Function |\Z)" % re.escape(func), text, re.S | re.M)
    if not m:
        return []
    chunks = re.split(r"\n(?=\((?:insn|call_insn|jump_insn|code_label|note|barrier) )", m.group(1))
    return [" ".join(c.split()) for c in chunks]


def find_probe(insns, after_call, offset):
    seen = after_call is None
    load = re.compile(r"^\(insn \d+ \d+ \d+ \(set \(reg(?:/\w)*:SI (\d+)\) \(mem(?:/\w)*:SI \(plus:SI "
                      r"\(reg(?:/\w)*:SI \d+\) \(const_int %d\)\)\)\)" % offset)
    for ins in insns:
        if not seen:
            if ins.startswith("(call_insn") and '"%s"' % after_call in ins:
                seen = True
            continue
        m = load.match(ins)
        if m:
            return int(m.group(1))
    return None


def verdict(trace, dump, a):
    names, pinfo, local, gorder, homes = parse_trace(trace, a.func)
    reg = find_probe(rtl_insns(dump, a.func), a.after_call, a.load_offset)
    if reg is None:
        return "local", "probe not found"
    home = homes.get(reg, "?")
    alloc = "global" if any(reg in regs for regs, *_ in gorder) else "local"
    what = "r%d (%s) %s %s" % (reg, names.get(reg, "temp"), alloc, home)
    if home == "$%d" % a.want_reg:
        return "want", what
    return alloc, what


def penalties(spec):
    out = {"want": 0, "global": 3, "local": 6}
    for part in filter(None, spec.split(",")):
        k, v = part.split("=")
        out[k] = int(v)
    return out


def add_probe_args(ap):
    ap.add_argument("--func", required=True)
    ap.add_argument("--after-call")
    ap.add_argument("--load-offset", type=int, required=True)
    ap.add_argument("--want-reg", type=int, required=True)
    ap.add_argument("--penalty", default="", help="e.g. want=0,global=3,local=6 (lines of 100 each)")
    ap.add_argument("--opt", default="-O2")


def cmd_compile(argv):
    ap = argparse.ArgumentParser(prog="trace_score.py compile")
    add_probe_args(ap)
    ap.add_argument("src")
    ap.add_argument("-o", dest="out", required=True)
    a = ap.parse_args(argv)
    src, out = os.path.abspath(a.src), os.path.abspath(a.out)
    env = dict(os.environ, COMPILER_PATH=GCC)
    env.pop("GCC_ALLOC_GLOBAL_ORDER", None)
    if os.environ.get("TRACE_SCORE_KEEP_KNOBS") != "1":
        env.pop("GCC_ALLOC_FORCE_GLOBAL", None)
    with tempfile.TemporaryDirectory(prefix="tscore") as tmp:
        trace = os.path.join(tmp, "t.trace")
        env["GCC_ALLOC_TRACE"] = trace
        res = subprocess.run([os.path.join(GCC, "gcc"), "-B" + GCC + "/"] + flags(a.opt) + ["-dl", src, "-o", out],
                             env=env, cwd=tmp, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE, text=True)
        if res.returncode != 0:
            sys.stderr.write(res.stderr)
            return res.returncode
        dump = os.path.join(tmp, os.path.basename(src) + ".lreg")
        tier, what = verdict(trace, dump, a)
    with open(out + SUFFIX, "w") as f:
        f.write("%s %d %s\n" % (tier, penalties(a.penalty)[tier], what))
    return 0


def function_relative(text):
    """Make a whole-unit object's listing read like the one-function target's: branch and jump targets relative to
    the function's start, and a call to a function of the same unit (a .text relocation) named like an external
    call. Without this a candidate that matches still scores the branches and local calls (13 for GA_RunPlayer)."""
    m = re.search(r"^([0-9a-f]+) <[^>]+>:$", text, re.M)
    if not m:
        return text
    base = int(m.group(1), 16)
    out, callee = [], None
    for ln in text.splitlines():
        if callee is not None:
            ln = re.sub(r"(R_MIPS_26\s+)\.text$", r"\g<1>" + callee, ln)
            callee = None
        m = re.match(r"^(\s*[0-9a-f]+:\t[0-9a-f]+ \tjal\t)[0-9a-f]+ <([^>+]+)>$", ln)
        if m:
            callee = m.group(2)
            ln = m.group(1) + "0"
        else:
            ln = re.sub(r"\b([0-9a-f]+)( <[^>]+>)$", lambda t: "%x%s" % (int(t.group(1), 16) - base, t.group(2)), ln)
        out.append(ln)
    return "\n".join(out) + "\n"


def cmd_objdump(argv):
    obj = argv[-1]
    sys.stdout.write(function_relative(subprocess.run(argv, check=True, capture_output=True, text=True).stdout))
    side = obj + SUFFIX
    if os.path.exists(side):
        tier, n = open(side).read().split()[:2]
        os.unlink(side)
        for k in range(int(n)):
            # an objdump instruction row (address, raw word, mnemonic, operand) that no target row can equal
            sys.stdout.write("%8x:\t00000000 \ttrace_%s\t%d\n" % (0xfff00 + 4 * k, tier, k))
    return 0


def cmd_setup(argv):
    ap = argparse.ArgumentParser(prog="trace_score.py setup")
    ap.add_argument("permdir")
    add_probe_args(ap)
    a = ap.parse_args(argv)
    me = os.path.abspath(__file__)
    probe = ["--func", a.func, "--load-offset", str(a.load_offset), "--want-reg", str(a.want_reg), "--opt=" + a.opt]
    if a.after_call:
        probe += ["--after-call", a.after_call]
    if a.penalty:
        probe += ["--penalty", a.penalty]
    compile_sh = os.path.join(a.permdir, "compile.sh")
    with open(compile_sh, "w") as f:
        f.write('#!/usr/bin/env bash\nexec python3 %s compile %s "$1" -o "$3"\n'
                % (shlex.quote(me), " ".join(shlex.quote(p) for p in probe)))
    os.chmod(compile_sh, 0o755)
    settings = os.path.join(a.permdir, "settings.toml")
    text = open(settings).read()
    text = re.sub(r'^objdump_command = "(?:python3 \S+ objdump )?', 'objdump_command = "python3 %s objdump ' % me,
                  text, flags=re.M)
    open(settings, "w").write(text)
    print("set up %s (%s)" % (a.permdir, " ".join(probe)))
    return 0


def cmd_eval(argv):
    ap = argparse.ArgumentParser(prog="trace_score.py eval")
    ap.add_argument("permdir")
    ap.add_argument("files", nargs="*")
    a = ap.parse_args(argv)
    sys.path.insert(0, os.path.join(ROOT, "tools", "decomp-permuter"))
    import toml
    from src.compiler import Compiler
    from src.scorer import Scorer
    settings = toml.load(os.path.join(a.permdir, "settings.toml"))
    scorer = Scorer(os.path.join(a.permdir, "target.o"), stack_differences=False, algorithm="difflib",
                    debug_mode=False, ign_branch_targets=True, objdump_command=settings.get("objdump_command"))
    compiler = Compiler(os.path.join(a.permdir, "compile.sh"), show_errors=True, debug_mode=False)
    for path in a.files or [os.path.join(a.permdir, "base.c")]:
        obj = compiler.compile(open(path).read())
        if not obj:
            print("%s: compile error" % path)
            continue
        side = open(obj + SUFFIX).read().strip()
        score, _ = scorer.score(obj)
        tier, n, what = side.split(" ", 2)
        print("%s: score=%d (diff %d + %s %d00) probe %s" % (path, score, score - int(n) * 100, tier, int(n), what))
        os.unlink(obj)
    return 0


def main():
    if len(sys.argv) < 2 or sys.argv[1] not in ("compile", "objdump", "setup", "eval"):
        sys.exit(__doc__)
    return {"compile": cmd_compile, "objdump": cmd_objdump, "setup": cmd_setup,
            "eval": cmd_eval}[sys.argv[1]](sys.argv[2:])


if __name__ == "__main__":
    sys.exit(main())
