#!/bin/bash
# package.sh -- a ready-to-run package of a Release build of the port, for people who supply their own ROM
#
#   port/package/package.sh linux   <build-dir> <out-dir>               -> sb64-linux-x86_64.tar.gz
#   port/package/package.sh appimage <build-dir> <out-dir>              -> sb64-linux-x86_64/sb64-linux-x86_64.AppImage
#   port/package/package.sh windows <build-dir> <out-dir> [dll-dir]     -> sb64-windows-x64.zip
#   port/package/package.sh macos   <build-dir> <out-dir>               -> sb64-macos-<arch>.zip (SB64.app)
#   port/package/package.sh macos-universal <arm64.zip> <x64.zip> <out-dir> -> sb64-macos-universal.zip
#
# The build is a Release one configured with -DSB64_PACKAGE=ON (no ROM lookup in the source tree). Each package is
# a folder holding the game (the program and its two game libraries, sb64-us and sb64-jp: it runs either ROM), the
# libraries it needs that the system lacks, and README.txt (port/package/README-*.txt with the controls), archived. windows: the DLLs the executable and its DLLs import, other than Windows' own, are
# copied from the build directory or else dll-dir (default: the folder of the clang in PATH, MSYS2's bin); an import
# found in neither fails. appimage: an AppImage (appimagetool and its runtime pinned, downloaded and checked) holding
# the game and the SDL3 it was built against, leaving glibc and the GL driver to the host, with README.txt beside it.
# macos: SB64.app with SDL3 in Contents/Frameworks, every reference to it through @rpath,
# ad-hoc signed. Every package has a folder licenses/ (in the AppImage, usr/share/doc/sb64/licenses/): the project's
# LICENSE and NOTICE and the licences of the libraries it carries ("Licences" below). Nothing but the files named
# here is copied, and a package holding a ROM-like file (by extension or by the N64 header) fails: no ROM data ever
# ships.
set -euo pipefail

here=$(cd "$(dirname "$0")" && pwd)

die() {
    echo "package.sh: $*" >&2
    exit 1
}

# README.txt for platform into dir: the template, with the controls and the values given as KEY=value
readme() {
    local platform=$1 dir=$2 fullscreen=$3
    shift 3
    local line
    # the templates' line ends are LF whatever the checkout made of them (CRLF on Windows runners)
    while IFS= read -r line; do
        line=${line%$'\r'}
        if [ "$line" = "@KEYS@" ]; then
            tr -d '\r' < "$here/keys.txt" | sed "s/@FULLSCREEN@/$fullscreen/"
        else
            printf '%s\n' "$line"
        fi
    done < "$here/README-$platform.txt" > "$dir/README.txt"
    while [ $# -gt 0 ]; do
        sed -i.bak "s|@${1%%=*}@|${1#*=}|g" "$dir/README.txt"
        rm -f "$dir/README.txt.bak"
        shift
    done
    if grep -q '@[A-Z]*@' "$dir/README.txt"; then
        die "README.txt: unfilled $(grep -o '@[A-Z]*@' "$dir/README.txt" | head -1)"
    fi
}

# fails when the staged tree holds anything that looks like a ROM
no_rom() {
    local f
    if [ -n "$(find "$1" -type f \( -iname '*.z64' -o -iname '*.n64' -o -iname '*.v64' -o -iname '*.rom' \) | head -1)" ]; then
        die "a ROM-like file is in $1"
    fi
    while IFS= read -r f; do
        # the N64 header's first word, in each byte order (.z64, .v64, .n64)
        case $(head -c 4 "$f" | od -An -tx1 | tr -d ' \n') in
        80371240 | 37804012 | 40123780) die "$f looks like an N64 ROM" ;;
        esac
    done < <(find "$1" -type f)
}

stage() {
    rm -rf "$1"
    mkdir -p "$1"
}

# the game libraries of build (one per ROM version, docs/porting.md "Versions"), with the module suffix
game_libs() {
    local build=$1 suffix=$2 v
    for v in us jp; do
        [ -f "$build/sb64-$v$suffix" ] || die "no $build/sb64-$v$suffix"
        echo "$build/sb64-$v$suffix"
    done
}

# ===== Licences =====
# Each package has a folder licenses/: the project's LICENSE.txt (CC0 1.0) and NOTICE.txt, and
# THIRD-PARTY-NOTICES.txt naming each library the package carries, or links in statically with a notice to keep:
# its version, where its source is and where this copy came from, with its licence files copied from where its
# package installed them into licenses/<name>/. A licence file that isn't there fails the packaging, and so does a
# bundled library this script has no entry for.

root=$(cd "$here/../.." && pwd)

# the licenses/ folder in dir, with the project's files and the notices' opening
licenses_begin() {
    local dir=$1/licenses
    mkdir -p "$dir"
    [ -f "$root/LICENSE" ] && [ -f "$root/NOTICE" ] || die "no LICENSE or NOTICE in $root"
    cp "$root/LICENSE" "$dir/LICENSE.txt"
    cp "$root/NOTICE" "$dir/NOTICE.txt"
    cat > "$dir/THIRD-PARTY-NOTICES.txt" <<'EOF'
Super Bowling 64 native port: third-party software
==================================================

LICENSE.txt (CC0 1.0) and NOTICE.txt are the project's. NOTICE.txt says what CC0 covers: not the game's
reconstructed code, which is compiled into the program, and not ultralib's gu functions compiled into it (below).

Below: each library this package carries or links in, with its version, licence and source. Its licence files are
in the folder named.
EOF
    ultralib_entry "$1"
}

# a library's entry: the given licence files (each must exist) into licenses/<sub>/, and its lines
license_entry() {
    local dir=$1/licenses sub=$2 text=$3 f
    shift 3
    for f in "$@"; do
        [ -e "$f" ] || die "licence file $f is missing"
        mkdir -p "$dir/$sub"
        cp -R "$f" "$dir/$sub/"
    done
    printf '\n%s\n' "$text" >> "$dir/THIRD-PARTY-NOTICES.txt"
    [ $# = 0 ] || echo "package.sh: licenses/$sub: $(cd "$dir/$sub" && find . -type f | sed 's|^\./||' | sort | paste -sd' ' -)"
}

# ultralib's entry: every package's program holds its gu functions. The commit is the submodule's pin.
ultralib_entry() {
    local commit
    commit=$(git -c safe.directory="$root" -C "$root" ls-tree HEAD lib/ultralib 2> /dev/null | awk '{ print $3 }')
    [ -n "$commit" ] || die "can't read lib/ultralib's pinned commit from the repository"
    license_entry "$1" ultralib "ultralib, decompals' libultra (https://github.com/decompals/ultralib), commit $commit:
  the gu (graphics utility) functions compiled into the program (coss, cosf, lookat, lookatref, mtxcatf,
  mtxcatl, mtxutil, normalize, ortho, perspective, position, random, rotate, rotaterpy, scale, sinf, sins,
  translate), and the headers it is built against. Credit to decompals and ultralib's contributors.
  licence: none; the repository has no licence file. The source files keep their own notices: the gu files carry
    Silicon Graphics, Inc. copyright notices from 1994 and 1995 (NOTICE.txt, section 3)
  source: https://github.com/decompals/ultralib/tree/$commit/src/gu"
}

# the package that installed a file, "name version-release" (pacman on MSYS2, rpm on Fedora), or nothing
owner() {
    local p
    if command -v pacman > /dev/null && p=$(pacman -Qqo "$1" 2> /dev/null); then
        pacman -Q "$p"
    elif command -v rpm > /dev/null && p=$(rpm -qf --qf '%{NAME} %{VERSION}-%{RELEASE}\n' "$1" 2> /dev/null); then
        echo "$p"
    fi
}

# where a library's copy came from, given a file its package installed
provenance() {
    local file=$1 pkg base
    case $file in
    */Cellar/*/*/*)
        echo "Homebrew's formula $(echo "$file" | sed -E 's|.*/Cellar/([^/]*)/([^/]*)/.*|\1 \2|')"
        return
        ;;
    esac
    pkg=$(owner "$file")
    if [ -n "$pkg" ] && command -v pacman > /dev/null; then
        # the package's base name drops the environment: mingw-w64-ucrt-x86_64-libiconv -> mingw-w64-libiconv
        base=$(echo "${pkg%% *}" | sed -E 's/^mingw-w64-(ucrt-x86_64|x86_64|clang-x86_64|clang-aarch64|i686)-/mingw-w64-/')
        echo "MSYS2's package $pkg, built from https://mirror.msys2.org/mingw/sources/$base-${pkg#* }.src.tar.zst"
        echo "    (recipe: https://github.com/msys2/MINGW-packages/tree/master/$base)"
    elif [ -n "$pkg" ]; then
        echo "Fedora's package $pkg, built from $(rpm -qf --qf '%{SOURCERPM}' "$file")"
    else
        echo "built from that source (not a system package)"
    fi
}

# a CMake cache entry of the build
cache_var() {
    sed -n "s|^$2:[A-Z]*=||p" "$1/CMakeCache.txt" 2> /dev/null | head -1
}

# the install prefix of the SDL3 the build used: through SDL3's CMake package (<prefix>/lib/cmake/SDL3), or
# pkg-config's (SDL3_PREFIX)
sdl3_prefix() {
    local d
    d=$(cache_var "$1" SDL3_DIR)
    if [ -n "$d" ] && [ -d "$d" ]; then
        d=$(cd "$d" && pwd -P)
        echo "${d%/lib*/cmake/SDL3}"
        return
    fi
    d=$(cache_var "$1" SDL3_PREFIX)
    [ -n "$d" ] && [ -d "$d" ] || die "$1's CMake cache names neither SDL3_DIR nor SDL3_PREFIX"
    echo "$d"
}

# SDL3's entry, for the copy under prefix: the version from its sdl3.pc, the licence from SDL's own install
# (share/licenses/SDL3), Fedora's mingw licence folder or the Homebrew keg's top
sdl3_license() {
    local out=$1 prefix=$2 what=$3 pc version lic f places
    pc=$(ls "$prefix"/lib*/pkgconfig/sdl3.pc 2> /dev/null | head -1)
    [ -n "$pc" ] || die "no sdl3.pc under $prefix: can't tell SDL3's version"
    version=$(sed -n 's/^Version: *//p' "$pc")
    [ -n "$version" ] || die "$pc names no version"
    places=("$prefix/share/licenses/SDL3/LICENSE.txt")
    case $prefix in
    */x86_64-w64-mingw32/sys-root/mingw) places+=(/usr/share/licenses/mingw64-SDL3/LICENSE.txt) ;;   # Fedora's mingw64
    */Cellar/*) places+=("$prefix/LICENSE.txt") ;;
    esac
    lic=
    for f in "${places[@]}"; do
        [ -f "$f" ] && lic=$f && break
    done
    [ -n "$lic" ] || die "SDL3's LICENSE.txt is not in ${places[*]}"
    license_entry "$out" SDL3 "SDL3 $version (Simple DirectMedia Layer, https://libsdl.org/): $what
  licence: zlib licence, in SDL3/LICENSE.txt
  source: https://github.com/libsdl-org/SDL/releases/tag/release-$version
  this copy: $(provenance "$pc")" "$lic"
}

# the upstream version of a package's "name version-release" (no release, no pacman epoch)
upstream_version() {
    local v=${1#* }
    v=${v%-*}
    echo "${v#*:}"
}

# libiconv's entry (Windows: MSYS2's SDL3.dll imports libiconv-2.dll): the version and the licence files from the
# package that installed the DLL
libiconv_license() {
    local out=$1 dll=$2 pkg version licdir
    pkg=$(owner "$dll")
    [ -n "$pkg" ] || die "no package database knows $dll: can't tell libiconv's version and source"
    version=$(upstream_version "$pkg")
    licdir=$(dirname "$(dirname "$dll")")/share/licenses/libiconv
    [ -f "$licdir/COPYING.LIB" ] || die "no $licdir/COPYING.LIB (libiconv's LGPL)"
    license_entry "$out" libiconv "GNU libiconv $version (https://www.gnu.org/software/libiconv/): libiconv-2.dll, which SDL3.dll imports
  licence: GNU Lesser General Public License 2.1 or later, in libiconv/COPYING.LIB (libiconv/ holds the rest of
    the package's licence files; COPYING, the GPL 3, covers libiconv's programs, which this package does not carry)
  source: https://ftp.gnu.org/gnu/libiconv/libiconv-$version.tar.gz
  this copy: $(provenance "$dll")
  libiconv-2.dll is a separate library: you may replace it with your own build of libiconv." "$licdir"/*
}

# the mingw-w64 runtime's entry (Windows): its start-up code and C runtime helpers are linked into sb64.exe. Its
# licence files are in MSYS2's crt package (<prefix>/share/licenses/crt) or Fedora's mingw64-crt.
mingw_runtime_license() {
    local out=$1 dlldir=$2 d licdir= pkg
    for d in ${MINGW_PREFIX:+"$MINGW_PREFIX/share/licenses/crt"} ${dlldir:+"$(dirname "$dlldir")/share/licenses/crt"} \
        /usr/share/licenses/mingw64-crt; do
        [ -f "$d/COPYING" ] && licdir=$d && break
    done
    [ -n "$licdir" ] || die "the mingw-w64 runtime's licence (share/licenses/crt/COPYING) is not found"
    pkg=$(owner "$licdir/COPYING")
    [ -n "$pkg" ] || die "no package database knows $licdir/COPYING: can't tell the mingw-w64 runtime's version"
    license_entry "$out" mingw-w64 "mingw-w64 runtime $(upstream_version "$pkg") (https://www.mingw-w64.org/): start-up code and C runtime helpers linked into sb64.exe
  licence: Zope Public License 2.1, with the parts marked public domain, BSD or LGPL, in mingw-w64/
  source: https://github.com/mingw-w64/mingw-w64
  this copy: $(provenance "$licdir/COPYING")" "$licdir"/*
}

# ===== Linux =====

package_linux() {
    local build=$1 out=$2 name=sb64-linux-x86_64 glibc
    [ -x "$build/sb64" ] || die "no $build/sb64"
    stage "$out/$name"
    cp "$build/sb64" $(game_libs "$build" .so) "$out/$name/"
    strip "$out/$name/sb64" 2>/dev/null || true
    strip --strip-unneeded "$out/$name"/sb64-*.so 2>/dev/null || true
    glibc=$(objdump -T "$out/$name/sb64" "$out/$name"/sb64-*.so | grep -o 'GLIBC_[0-9.]*' | sed 's/GLIBC_//' | sort -t. -k1,1n -k2,2n | tail -1)
    readme linux "$out/$name" "Alt+Return" "GLIBC=$glibc"
    licenses_begin "$out/$name"
    printf '\nNo library is bundled: SDL3, OpenGL and the C library are the system'"'"'s.\n' >> "$out/$name/licenses/THIRD-PARTY-NOTICES.txt"
    no_rom "$out/$name"
    tar -C "$out" -czf "$out/$name.tar.gz" "$name"
    echo "package.sh: $out/$name.tar.gz"
}

# ===== Linux AppImage =====

# the AppImage tools, pinned and checked by SHA-256: appimagetool and the type-2 runtime it puts in front of the image
APPIMAGETOOL_URL=https://github.com/AppImage/appimagetool/releases/download/1.9.1/appimagetool-x86_64.AppImage
APPIMAGETOOL_SHA256=ed4ce84f0d9caff66f50bcca6ff6f35aae54ce8135408b3fa33abfc3cb384eb0
APPIMAGE_RUNTIME_URL=https://github.com/AppImage/type2-runtime/releases/download/20251108/runtime-x86_64
APPIMAGE_RUNTIME_SHA256=2fca8b443c92510f1483a883f60061ad09b46b978b2631c807cd873a47ec260d

# url into file unless file is there with the checksum
fetch() {
    local url=$1 sum=$2 file=$3
    if [ ! -f "$file" ] || ! echo "$sum  $file" | sha256sum -c --status; then
        curl -fsSL --retry 5 --retry-all-errors -o "$file.part" "$url" || die "can't download $url"
        echo "$sum  $file.part" | sha256sum -c --status || die "$url: wrong SHA-256"
        mv "$file.part" "$file"
    fi
}

# the shared libraries an ELF file needs (DT_NEEDED)
elf_needed() {
    readelf -d "$1" | sed -n 's/.*(NEEDED).*\[\(.*\)\]/\1/p'
}

# what an AppImage leaves to the host: glibc's libraries and the GL driver's (the graphics stack must be the host's)
is_host_lib() {
    case $1 in
    libc.so.* | libm.so.* | libdl.so.* | libpthread.so.* | librt.so.* | ld-linux*.so.* | libGL.so.* | libEGL.so.* | \
        libOpenGL.so.* | libGLX.so.*)
        return 0
        ;;
    esac
    return 1
}

# the latest glibc version ELF files ask for
elf_glibc() {
    objdump -T "$@" | grep -o 'GLIBC_[0-9.]*' | sed 's/GLIBC_//' | sort -u -t. -k1,1n -k2,2n | tail -1
}

package_appimage() {
    local build=$1 out=$2 name=sb64-linux-x86_64 tools appdir sdldir lib needed glibc rp f
    [ -x "$build/sb64" ] || die "no $build/sb64"
    tools=${SB64_APPIMAGE_TOOLS:-$out/.appimage-tools}
    mkdir -p "$tools"
    fetch "$APPIMAGETOOL_URL" "$APPIMAGETOOL_SHA256" "$tools/appimagetool-x86_64.AppImage"
    fetch "$APPIMAGE_RUNTIME_URL" "$APPIMAGE_RUNTIME_SHA256" "$tools/runtime-x86_64"
    # appimagetool is itself an AppImage: extracted, it runs without FUSE (containers)
    if [ ! -x "$tools/squashfs-root/AppRun" ]; then
        chmod +x "$tools/appimagetool-x86_64.AppImage"
        (cd "$tools" && ./appimagetool-x86_64.AppImage --appimage-extract > /dev/null)
    fi
    rp=$(readelf -d "$build/sb64" | sed -n -E 's/.*\((RUNPATH|RPATH)\).*\[(.*)\]/\2/p')
    [ "$rp" = '$ORIGIN/../lib' ] || die "$build/sb64's run path is '$rp', not \$ORIGIN/../lib (a Linux SB64_PACKAGE build sets it)"
    appdir=$out/$name.AppDir
    stage "$appdir"
    mkdir -p "$appdir/usr/bin" "$appdir/usr/lib" "$appdir/usr/share/applications" \
        "$appdir/usr/share/icons/hicolor/scalable/apps" "$appdir/usr/share/doc/sb64"
    cp "$build/sb64" "$appdir/usr/bin/"
    strip "$appdir/usr/bin/sb64"
    # the game libraries in usr/lib, where the game looks for them beside usr/bin (hal_game.c)
    cp $(game_libs "$build" .so) "$appdir/usr/lib/"
    strip --strip-unneeded "$appdir/usr/lib"/sb64-*.so
    # SDL3, the one pkg-config gave the build, under the name sb64 asks for; at run time it loads X11 or Wayland, the
    # audio server's library and the GL driver from the host
    sdldir=$(pkg-config --variable=libdir sdl3) || die "pkg-config finds no sdl3"
    lib=$(elf_needed "$appdir/usr/bin/sb64" | grep '^libSDL3\.so' || true)
    [ -n "$lib" ] && [ -f "$sdldir/$lib" ] || die "sb64 needs '$lib', not in $sdldir"
    cp -L "$sdldir/$lib" "$appdir/usr/lib/$lib"
    chmod u+w "$appdir/usr/lib/$lib"
    strip --strip-unneeded "$appdir/usr/lib/$lib"
    for f in "$appdir/usr/bin/sb64" "$appdir/usr/lib/$lib" "$appdir/usr/lib"/sb64-*.so; do
        for needed in $(elf_needed "$f"); do
            [ -f "$appdir/usr/lib/$needed" ] || is_host_lib "$needed" ||
                die "$(basename "$f") needs $needed, which is neither bundled nor the host's"
        done
        echo "package.sh: $(basename "$f") needs $(elf_needed "$f" | paste -sd' ' -)"
    done
    glibc=$(elf_glibc "$appdir/usr/bin/sb64" "$appdir/usr/lib/$lib" "$appdir/usr/lib"/sb64-*.so)
    ln -s usr/bin/sb64 "$appdir/AppRun"
    cat > "$appdir/usr/share/applications/sb64.desktop" <<EOF
[Desktop Entry]
Type=Application
Name=Super Bowling 64
Comment=Native PC port of Super Bowling 64 (your own ROM required)
Exec=sb64
Icon=sb64
Terminal=false
Categories=Game;SportsGame;
EOF
    ln -s usr/share/applications/sb64.desktop "$appdir/sb64.desktop"
    cp "$here/sb64.svg" "$appdir/usr/share/icons/hicolor/scalable/apps/sb64.svg"
    ln -s usr/share/icons/hicolor/scalable/apps/sb64.svg "$appdir/sb64.svg"
    readme appimage "$appdir/usr/share/doc/sb64" "Alt+Return" "GLIBC=$glibc"
    licenses_begin "$appdir/usr/share/doc/sb64"
    sdl3_license "$appdir/usr/share/doc/sb64" "$(sdl3_prefix "$build")" "usr/lib/$lib in the AppImage"
    no_rom "$appdir"
    stage "$out/$name"
    ARCH=x86_64 "$tools/squashfs-root/AppRun" --no-appstream --runtime-file "$tools/runtime-x86_64" "$appdir" \
        "$out/$name/$name.AppImage"
    cp "$appdir/usr/share/doc/sb64/README.txt" "$out/$name/README.txt"
    no_rom "$out/$name"
    echo "package.sh: $out/$name/$name.AppImage and README.txt (glibc $glibc or later)"
}

# ===== Windows =====

# Windows' own DLLs (and the API sets of the Universal CRT), which a package never carries
is_system_dll() {
    case $(echo "$1" | tr 'A-Z' 'a-z') in
    api-ms-win-* | ext-ms-win-*) return 0 ;;
    advapi32.dll | bcrypt.dll | cfgmgr32.dll | combase.dll | comdlg32.dll | crypt32.dll | d3d11.dll | d3d12.dll | \
        dinput8.dll | dwmapi.dll | dxgi.dll | gdi32.dll | hid.dll | imm32.dll | kernel32.dll | kernelbase.dll | \
        msvcrt.dll | ntdll.dll | ole32.dll | oleaut32.dll | opengl32.dll | setupapi.dll | shcore.dll | shell32.dll | \
        shlwapi.dll | ucrtbase.dll | user32.dll | userenv.dll | uxtheme.dll | version.dll | winmm.dll | ws2_32.dll | \
        xinput1_4.dll)
        return 0
        ;;
    esac
    return 1
}

pe_imports() {
    objdump -p "$1" | sed -n 's/^[[:space:]]*DLL Name: //p' | tr -d '\r'
}

package_windows() {
    local build=$1 out=$2 dlldir=${3:-} name=sb64-windows-x64 dir pe dll found changed bundled=()
    [ -f "$build/sb64.exe" ] || die "no $build/sb64.exe"
    if [ -z "$dlldir" ] && command -v clang > /dev/null; then
        dlldir=$(dirname "$(command -v clang)")
    fi
    dir=$out/$name
    stage "$dir"
    # the game libraries import sb64.exe itself (the HAL), which is in the package
    cp "$build/sb64.exe" $(game_libs "$build" .dll) "$dir/"
    # the DLLs every PE in the package imports, until none is missing
    changed=1
    while [ $changed = 1 ]; do
        changed=0
        for pe in "$dir"/*.exe "$dir"/*.dll; do
            [ -f "$pe" ] || continue
            for dll in $(pe_imports "$pe"); do
                if is_system_dll "$dll" || [ -n "$(find "$dir" -maxdepth 1 -iname "$dll" | head -1)" ]; then
                    continue
                fi
                found=$(find "$build" -maxdepth 1 -iname "$dll" | head -1)
                if [ -z "$found" ] && [ -n "$dlldir" ]; then
                    found=$(find "$dlldir" -maxdepth 1 -iname "$dll" | head -1)
                fi
                [ -n "$found" ] || die "$(basename "$pe") imports $dll, which is neither Windows' nor found"
                cp "$found" "$dir/"
                bundled+=("$found")
                echo "package.sh: bundled $(basename "$found") (imported by $(basename "$pe"))"
                changed=1
            done
        done
    done
    readme windows "$dir" "Alt+Enter"
    sed -i.bak 's/$/\r/' "$dir/README.txt" && rm -f "$dir/README.txt.bak"   # Notepad's line ends
    licenses_begin "$dir"
    for dll in "${bundled[@]}"; do
        case $(basename "$dll" | tr 'A-Z' 'a-z') in
        sdl3.dll) sdl3_license "$dir" "$(sdl3_prefix "$build")" "SDL3.dll" ;;
        libiconv-2.dll) libiconv_license "$dir" "$dll" ;;
        *) die "$(basename "$dll") is bundled, but package.sh has no licence entry for it (see \"Licences\")" ;;
        esac
    done
    mingw_runtime_license "$dir" "$dlldir"
    no_rom "$dir"
    for pe in "$dir"/*.exe "$dir"/*.dll; do
        echo "package.sh: $(basename "$pe") imports $(pe_imports "$pe" | sort -u | paste -sd' ' -)"
    done
    rm -f "$out/$name.zip"
    (cd "$out" && cmake -E tar cf "$name.zip" --format=zip "$name")
    echo "package.sh: $out/$name.zip"
}

# ===== macOS =====

# the lowest macOS version a Mach-O file runs on (LC_BUILD_VERSION's minos, or LC_VERSION_MIN_MACOSX's version)
macho_minos() {
    otool -l "$1" | awk '/LC_BUILD_VERSION|LC_VERSION_MIN_MACOSX/ { want = 1 } want && ($1 == "minos" || $1 == "version") { print $2; exit }'
}

# the later of two versions
version_max() {
    printf '%s\n%s\n' "$1" "$2" | sort -t. -k1,1n -k2,2n -k3,3n | tail -1
}

info_plist() {
    local minos=$1 build
    build=$(git -C "$here" rev-list --count HEAD 2>/dev/null || echo 1)
    cat <<EOF
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
    <key>CFBundleDevelopmentRegion</key>
    <string>en</string>
    <key>CFBundleDisplayName</key>
    <string>Super Bowling 64</string>
    <key>CFBundleExecutable</key>
    <string>sb64</string>
    <key>CFBundleIdentifier</key>
    <string>io.github.sb64port.sb64</string>
    <key>CFBundleInfoDictionaryVersion</key>
    <string>6.0</string>
    <key>CFBundleName</key>
    <string>SB64</string>
    <key>CFBundlePackageType</key>
    <string>APPL</string>
    <key>CFBundleShortVersionString</key>
    <string>1.0</string>
    <key>CFBundleVersion</key>
    <string>$build</string>
    <key>LSApplicationCategoryType</key>
    <string>public.app-category.sports-games</string>
    <key>LSMinimumSystemVersion</key>
    <string>$minos</string>
    <key>NSHighResolutionCapable</key>
    <true/>
</dict>
</plist>
EOF
}

# fails when a Mach-O file in the app refers to a library outside the system and the app (otool -L: the libraries
# indented, under a line per file or per architecture)
check_macho_refs() {
    local f bad
    for f in "$1/Contents/MacOS/sb64" "$1"/Contents/Frameworks/*.dylib "$1"/Contents/Frameworks/sb64-*.so; do
        bad=$(otool -L "$f" | awk '/^\t/ { print $1 }' | sort -u |
            grep -v -E '^(/System/Library/|/usr/lib/|@rpath/|@executable_path/|@loader_path/)' || true)
        [ -z "$bad" ] || die "$(basename "$f") refers to $bad"
        echo "package.sh: $(basename "$f"): $(otool -L "$f" | awk '/^\t/ { print $1 }' | sort -u | paste -sd' ' -)"
    done
}

sign_app() {
    local dylib
    for dylib in "$1"/Contents/Frameworks/*.dylib "$1"/Contents/Frameworks/sb64-*.so; do
        codesign --force --sign - "$dylib"
    done
    codesign --force --sign - "$1"
    codesign --verify --strict --verbose=2 "$1"
}

package_macos() {
    local build=$1 out=$2 arch name dir app sdl sdlname rp minos
    [ -x "$build/sb64" ] || die "no $build/sb64"
    arch=$(lipo -archs "$build/sb64")
    # release names follow docs/porting.md "Release file names": Intel is x64
    [ "$arch" = x86_64 ] && arch=x64
    name=sb64-macos-$arch
    dir=$out/$name
    app=$dir/SB64.app
    stage "$dir"
    mkdir -p "$app/Contents/MacOS" "$app/Contents/Frameworks" "$app/Contents/Resources"
    cp "$build/sb64" "$app/Contents/MacOS/sb64"
    chmod u+w "$app/Contents/MacOS/sb64"
    # SDL3 into Frameworks, under its install name's file name, found through @rpath
    sdl=$(otool -L "$app/Contents/MacOS/sb64" | awk '/libSDL3/ { print $1; exit }')
    [ -n "$sdl" ] || die "sb64 does not link SDL3"
    sdlname=$(basename "$sdl")
    case $sdl in
    @rpath/*)
        local found=""
        for rp in $(otool -l "$build/sb64" | awk '$1 == "path" { print $2 }'); do
            [ -f "$rp/$sdlname" ] && found=$rp/$sdlname && break
        done
        [ -n "$found" ] || die "$sdl is in none of sb64's rpaths"
        cp -L "$found" "$app/Contents/Frameworks/$sdlname"
        ;;
    *) cp -L "$sdl" "$app/Contents/Frameworks/$sdlname" ;;
    esac
    chmod u+w "$app/Contents/Frameworks/$sdlname"
    install_name_tool -id "@rpath/$sdlname" "$app/Contents/Frameworks/$sdlname"
    install_name_tool -change "$sdl" "@rpath/$sdlname" "$app/Contents/MacOS/sb64"
    for rp in $(otool -l "$app/Contents/MacOS/sb64" | awk '$1 == "path" { print $2 }'); do
        install_name_tool -delete_rpath "$rp" "$app/Contents/MacOS/sb64"
    done
    install_name_tool -add_rpath "@executable_path/../Frameworks" "$app/Contents/MacOS/sb64"
    strip -x "$app/Contents/MacOS/sb64" 2>/dev/null || true
    # the game libraries (bundles, linked against sb64) in Frameworks, where the game looks for them (hal_game.c)
    cp $(game_libs "$build" .so) "$app/Contents/Frameworks/"
    chmod u+w "$app/Contents/Frameworks"/sb64-*.so
    strip -x "$app/Contents/Frameworks"/sb64-*.so 2>/dev/null || true
    check_macho_refs "$app"
    minos=$(version_max "$(macho_minos "$app/Contents/MacOS/sb64")" "$(macho_minos "$app/Contents/Frameworks/$sdlname")")
    info_plist "$minos" > "$app/Contents/Info.plist"
    plutil -lint "$app/Contents/Info.plist"
    sign_app "$app"
    readme macos "$dir" "Option+Return" "ARCH=$arch" "MINOS=$minos"
    licenses_begin "$dir"
    sdl3_license "$dir" "$(sdl3_prefix "$build")" "SB64.app/Contents/Frameworks/$sdlname"
    no_rom "$dir"
    rm -f "$out/$name.zip"
    ditto -c -k --keepParent "$dir" "$out/$name.zip"
    echo "package.sh: $out/$name.zip (macOS $minos or later)"
}

# a package's SDL3 entry in its THIRD-PARTY-NOTICES.txt: from the line that starts it to the next blank line
sdl3_entry() {
    awk '/^SDL3 / { p = 1 } p && /^$/ { exit } p' "$1/THIRD-PARTY-NOTICES.txt"
}

# the universal package's SDL3 entry from the arm64 and x64 packages' licenses/ folders
sdl3_universal_license() {
    local out=$1 arm=$2 intel=$3 a b
    a=$(sdl3_entry "$arm")
    b=$(sdl3_entry "$intel")
    [ -n "$a" ] && [ -n "$b" ] || die "a macOS package's THIRD-PARTY-NOTICES.txt has no SDL3 entry"
    if [ "$a" = "$b" ] && cmp -s "$arm/SDL3/LICENSE.txt" "$intel/SDL3/LICENSE.txt"; then
        license_entry "$out" SDL3 "$a" "$arm/SDL3/LICENSE.txt"
    else
        license_entry "$out" SDL3/arm64 "$(echo "$a" | sed -e '1s/$/ (the arm64 part)/' -e 's|in SDL3/LICENSE.txt|in SDL3/arm64/LICENSE.txt|')" "$arm/SDL3/LICENSE.txt"
        license_entry "$out" SDL3/x64 "$(echo "$b" | sed -e '1s/$/ (the x64 part)/' -e 's|in SDL3/LICENSE.txt|in SDL3/x64/LICENSE.txt|')" "$intel/SDL3/LICENSE.txt"
    fi
}

# one app holding both architectures, from the two per-architecture packages
package_macos_universal() {
    local arm=$1 intel=$2 out=$3 name=sb64-macos-universal tmp dir app a b f minos sdlname
    tmp=$(mktemp -d)
    ditto -x -k "$arm" "$tmp/arm64"
    ditto -x -k "$intel" "$tmp/x86_64"
    a=$tmp/arm64/sb64-macos-arm64/SB64.app
    b=$tmp/x86_64/sb64-macos-x64/SB64.app
    [ -d "$a" ] && [ -d "$b" ] || die "the packages hold no SB64.app"
    dir=$out/$name
    app=$dir/SB64.app
    stage "$dir"
    ditto "$a" "$app"
    for f in Contents/MacOS/sb64 $(cd "$a" && ls Contents/Frameworks/*.dylib Contents/Frameworks/sb64-*.so); do
        [ -f "$b/$f" ] || die "$f is only in the arm64 app"
        lipo -create "$a/$f" "$b/$f" -output "$app/$f"
    done
    sdlname=$(cd "$app/Contents/Frameworks" && ls *.dylib | head -1)
    minos=$(version_max "$(/usr/libexec/PlistBuddy -c 'Print :LSMinimumSystemVersion' "$a/Contents/Info.plist")" \
        "$(/usr/libexec/PlistBuddy -c 'Print :LSMinimumSystemVersion' "$b/Contents/Info.plist")")
    /usr/libexec/PlistBuddy -c "Set :LSMinimumSystemVersion $minos" "$app/Contents/Info.plist"
    check_macho_refs "$app"
    sign_app "$app"
    readme macos "$dir" "Option+Return" "ARCH=Apple silicon and Intel" "MINOS=$minos"
    # the licences: the two packages' SDL3 entries, one when they agree, else one per architecture (the two runners'
    # Homebrew may have different SDL3 versions, which lipo joins)
    licenses_begin "$dir"
    sdl3_universal_license "$dir" "$tmp/arm64/sb64-macos-arm64/licenses" "$tmp/x86_64/sb64-macos-x64/licenses"
    no_rom "$dir"
    rm -rf "$tmp"
    rm -f "$out/$name.zip"
    ditto -c -k --keepParent "$dir" "$out/$name.zip"
    echo "package.sh: $out/$name.zip ($(lipo -archs "$app/Contents/MacOS/sb64"), macOS $minos or later; SDL: $sdlname)"
}

[ $# -ge 3 ] || die "usage: package.sh linux|appimage|windows|macos <build-dir> <out-dir> [dll-dir]; macos-universal <arm64.zip> <x64.zip> <out-dir>"
platform=$1
shift
case $platform in
macos-universal)
    mkdir -p "$3"
    out=$(cd "$3" && pwd)
    package_macos_universal "$(cd "$(dirname "$1")" && pwd)/$(basename "$1")" "$(cd "$(dirname "$2")" && pwd)/$(basename "$2")" "$out"
    ;;
linux | appimage | windows | macos)
    mkdir -p "$2"
    out=$(cd "$2" && pwd)
    [ "$(cd "$1" && pwd)" != "$out" ] || die "the output folder is the build folder"
    grep -q 'SB64_PACKAGE:BOOL=ON' "$1/CMakeCache.txt" 2>/dev/null ||
        echo "package.sh: warning: $1 is not configured with -DSB64_PACKAGE=ON (it looks for the source tree's ROM)" >&2
    grep -q 'CMAKE_BUILD_TYPE:STRING=Release' "$1/CMakeCache.txt" 2>/dev/null ||
        echo "package.sh: warning: $1 is not a Release build" >&2
    "package_$platform" "$1" "$out" "${3:-}"
    ;;
*) die "unknown platform $platform" ;;
esac
