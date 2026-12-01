#!/bin/bash
# release.sh -- assemble a release from CI's packages: the assets, their SHA256SUMS.txt and the release notes
#
#   port/package/release.sh <tag> <commit> <run-url> <windows-dir> <linux-dir> <out-dir>
#
# tag is the version, vMAJOR.MINOR.PATCH. windows-dir holds build.yml's artifact sb64-windows-x64 unpacked
# (sb64-windows-x64.zip), linux-dir its artifact sb64-linux-x86_64.AppImage unpacked (the AppImage and README.txt).
# Writes out-dir/assets/ (sb64-windows-x64.zip, sb64-linux-x86_64.AppImage, SHA256SUMS.txt) and
# out-dir/release-notes.md (port/package/release-notes.md filled in). Nothing is rebuilt: the packages are the ones CI
# tested. Fails on a bad tag, a package that isn't what build.yml makes (licences included), anything ROM-like, or
# a file name that check-release-names.py rejects. .github/workflows/release.yml runs it; docs/porting.md, "Releases".
set -euo pipefail

here=$(cd "$(dirname "$0")" && pwd)

die() {
    echo "release.sh: $*" >&2
    exit 1
}

[ $# -eq 6 ] || die "usage: release.sh <tag> <commit> <run-url> <windows-dir> <linux-dir> <out-dir>"
tag=$1 commit=$2 run_url=$3 windir=$4 linuxdir=$5 out=$6

[[ $tag =~ ^v(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)$ ]] || die "tag $tag is not vMAJOR.MINOR.PATCH"
[[ $commit =~ ^[0-9a-f]{40}$ ]] || die "commit $commit is not a full SHA-1"

win=$windir/sb64-windows-x64.zip
appimage=$linuxdir/sb64-linux-x86_64.AppImage
[ -f "$win" ] || die "no sb64-windows-x64.zip in $windir"
[ -f "$appimage" ] || die "no sb64-linux-x86_64.AppImage in $linuxdir"
[ -f "$linuxdir/README.txt" ] || die "no README.txt in $linuxdir"

# true when a file starts with the N64 header's first word, in any byte order (.z64, .v64, .n64)
rom_header() {
    case $(head -c 4 "$1" | od -An -tx1 | tr -d ' \n') in
        80371240 | 37804012 | 40123780) return 0 ;;
    esac
    return 1
}

# the licences a package's folder licenses/ must hold (package.sh, "Licences"): the project's LICENSE and NOTICE,
# the third-party notices, and a licence folder for each library named
licenses_check() {
    local what=$1 dir=$2 f
    shift 2
    for f in LICENSE.txt NOTICE.txt THIRD-PARTY-NOTICES.txt "$@"; do
        [ -s "$dir/$f" ] || die "$what has no licenses/$f"
    done
    # (the Windows runner's checkout may have given it CRLF line ends)
    [ "$(tr -d '\r' < "$dir/LICENSE.txt")" = "$(tr -d '\r' < "$here/../../LICENSE")" ] ||
        die "$what's licenses/LICENSE.txt is not the repository's LICENSE"
}

# the Windows zip: one folder sb64-windows-x64/ with sb64.exe, README.txt and licenses/, nothing ROM-like
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
unzip -q "$win" -d "$tmp/win"
[ "$(ls "$tmp/win")" = sb64-windows-x64 ] || die "sb64-windows-x64.zip does not hold just the folder sb64-windows-x64/"
for f in sb64.exe README.txt SDL3.dll; do
    [ -f "$tmp/win/sb64-windows-x64/$f" ] || die "sb64-windows-x64.zip has no $f"
done
[ "$(head -c 2 "$tmp/win/sb64-windows-x64/sb64.exe")" = MZ ] || die "sb64.exe is not a Windows executable"
winlic=(SDL3/LICENSE.txt mingw-w64/COPYING)
[ -f "$tmp/win/sb64-windows-x64/libiconv-2.dll" ] && winlic+=(libiconv/COPYING.LIB)
licenses_check sb64-windows-x64.zip "$tmp/win/sb64-windows-x64/licenses" "${winlic[@]}"

# the AppImage: an ELF file with the type-2 AppImage magic ("AI" 2 at offset 8), with its licences inside (the
# runtime extracts them without FUSE)
[ "$(od -An -tx1 -N 12 "$appimage" | tr -d ' \n')" = 7f454c460201010041490200 ] ||
    die "sb64-linux-x86_64.AppImage is not a type-2 AppImage"
mkdir -p "$tmp/appimage"
cp "$appimage" "$tmp/appimage/a.AppImage"
chmod +x "$tmp/appimage/a.AppImage"
(cd "$tmp/appimage" && ./a.AppImage --appimage-extract 'usr/share/doc/sb64/licenses/*' > /dev/null) ||
    die "can't extract the AppImage's licences"
licenses_check sb64-linux-x86_64.AppImage "$tmp/appimage/squashfs-root/usr/share/doc/sb64/licenses" SDL3/LICENSE.txt

# nothing ROM-like anywhere: not by extension, not by the N64 header
if [ -n "$(find "$tmp/win" "$windir" "$linuxdir" -type f \( -iname '*.z64' -o -iname '*.n64' -o -iname '*.v64' -o -iname '*.rom' \) | head -1)" ]; then
    die "a ROM-like file is among the packages"
fi
while IFS= read -r -d '' f; do
    if rom_header "$f"; then
        die "$f starts with an N64 ROM header"
    fi
done < <(find "$tmp/win" "$windir" "$linuxdir" -type f -print0)

# the glibc the AppImage asks for, as package.sh wrote it into its README
glibc=$(sed -n 's/.*with glibc \([0-9][0-9.]*\) or later.*/\1/p' "$linuxdir/README.txt" | head -1)
[ -n "$glibc" ] || die "README.txt names no glibc version"

# the assets
rm -rf "$out"
mkdir -p "$out/assets"
cp "$win" "$appimage" "$out/assets/"
(cd "$out/assets" && sha256sum sb64-windows-x64.zip sb64-linux-x86_64.AppImage > SHA256SUMS.txt)
python3 "$here/check-release-names.py" windows "$out/assets/sb64-windows-x64.zip"
python3 "$here/check-release-names.py" linux "$out/assets/sb64-linux-x86_64.AppImage"
python3 "$here/check-release-names.py" none "$out/assets/SHA256SUMS.txt"
[ "$(ls "$out/assets" | wc -l)" -eq 3 ] || die "the assets are not exactly the three release files"

# the notes: the template with the controls, the checksums and the values filled in (the template keeps each
# paragraph and list item on one line: GitHub shows a line break in a release's notes as a break)
while IFS= read -r line; do
    case $line in
        @KEYS@) sed 's/@FULLSCREEN@/Alt+Return/' "$here/keys.txt" ;;
        @SHA256SUMS@) cat "$out/assets/SHA256SUMS.txt" ;;
        *) printf '%s\n' "$line" ;;
    esac
done < "$here/release-notes.md" |
    sed -e "s|@VERSION@|$tag|g" -e "s|@COMMIT@|$commit|g" -e "s|@RUN_URL@|$run_url|g" -e "s|@GLIBC@|$glibc|g" \
        > "$out/release-notes.md"
if grep -q '@[A-Z0-9]*@' "$out/release-notes.md"; then
    die "release-notes.md: unfilled $(grep -o '@[A-Z0-9]*@' "$out/release-notes.md" | head -1)"
fi
echo "release.sh: $tag ($commit) assembled in $out"
ls -l "$out/assets"
