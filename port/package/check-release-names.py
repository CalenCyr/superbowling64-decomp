#!/usr/bin/env python3
"""check-release-names.py -- the release file names follow the Decomp Buddy release naming guide

Decomp Buddy (https://decompbuddy.com/developers/naming) picks the download for a player's computer from the release
file names alone. Each package must be recognised as its platform and as no other, and the Mac packages must carry
the architecture the guide names (arm64, x64 or universal). The patterns are the ones the guide publishes as the
app's own; they are copied here so a rename that breaks the matching fails CI (docs/porting.md "Release file names").

    port/package/check-release-names.py                    checks the names package.sh makes (RELEASE below)
    port/package/check-release-names.py PLATFORM FILE...   checks files a job built, e.g. "windows dist/*.zip"

PLATFORM "none" checks a release file that is not a package (SHA256SUMS.txt): it must be read as no platform, so the
guide offers it to nobody.
"""

import os
import re
import sys

# the guide's patterns (JavaScript, case-insensitive); Python's re reads them unchanged
PATTERNS = {
    "windows": r"(?<!dar)win(dows|64|32)?[-_.]|\.exe$|\.msi$|-win\b|^(?!.*(linux|mac|osx|darwin|android|\.apk)).*[-_.]pc[-_.]",
    "macos": r"mac(os)?|darwin|\.dmg$|\.pkg$",
    "linux": r"^(?!.*(aarch64|arm64)).*(linux|\.appimage$|\.deb$|\.tar\.zst$)",
    "linux-arm": r"^(?=.*(aarch64|arm64)).*(linux|\.appimage$|\.deb$|\.tar\.zst$)",
    "android": r"^(?!.*(quest|oculus|openxr|pico|(^|[^a-z])vr([^a-z]|$))).*(android.*|\.apk)$",
    "quest": r"^(?!.*pico)(?=.*(quest|oculus|openxr|(^|[^a-z])vr([^a-z]|$))).*\.apk$",
    "pico": r"^(?=.*pico).*\.apk$",
}

# the guide's architecture words for separate Mac builds
MAC_ARCH = re.compile(r"[-_.](arm64|x64|universal)[-_.]", re.I)

# the release files package.sh makes, by platform (port/package/package.sh, .github/workflows/build.yml), and the
# files of a release that are not packages (port/package/release.sh, .github/workflows/release.yml)
RELEASE = [
    ("windows", "sb64-windows-x64.zip"),
    ("macos", "sb64-macos-arm64.zip"),
    ("macos", "sb64-macos-x64.zip"),
    ("macos", "sb64-macos-universal.zip"),
    ("linux", "sb64-linux-x86_64.AppImage"),
    ("none", "SHA256SUMS.txt"),
]


def platforms(name):
    return [p for p, rx in PATTERNS.items() if re.search(rx, name, re.I)]


def check(platform, name):
    """the problems with one file name, or an empty list"""
    found = platforms(name)
    problems = []
    if platform == "none":
        if found:
            problems.append("read as %s, not as no platform" % ", ".join(found))
    elif found != [platform]:
        problems.append("read as %s, not %s alone" % (", ".join(found) or "nothing", platform))
    if platform == "macos" and not MAC_ARCH.search(name):
        problems.append("no Mac architecture (arm64, x64 or universal)")
    return problems


def main(argv):
    if len(argv) == 1:
        items = RELEASE
    elif len(argv) >= 3 and (argv[1] in PATTERNS or argv[1] == "none"):
        items = [(argv[1], os.path.basename(f)) for f in argv[2:]]
    else:
        sys.stderr.write(__doc__)
        return 2
    bad = 0
    for platform, name in items:
        problems = check(platform, name)
        print("%-30s %s" % (name, "; ".join(problems) if problems else "ok (%s)" % platform))
        bad += bool(problems)
    if bad:
        print("check-release-names: %d name(s) break the release naming rule" % bad)
        return 1
    # the checker itself: names the guide's own examples read as another platform must fail
    for platform, name in (("macos", "sb64-macos-x86_64.zip"), ("windows", "sb64.zip"), ("linux", "sb64-linux-arm64.AppImage"),
                           ("none", "README-linux.txt")):
        if not check(platform, name):
            print("check-release-names: the checker accepts %s as %s" % (name, platform))
            return 1
    print("check-release-names: OK")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
