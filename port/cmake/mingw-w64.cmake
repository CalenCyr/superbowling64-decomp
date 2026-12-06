# Cross build for 64-bit Windows from Linux with clang and lld (docs/porting.md, "Building"):
#   cmake -S port -B build-win -G Ninja -DCMAKE_TOOLCHAIN_FILE=port/cmake/mingw-w64.cmake -DCMAKE_BUILD_TYPE=Release
# SB64_MINGW_SYSROOT is the mingw-w64 tree holding the headers, the CRT, libgcc and SDL3 (default: Fedora's mingw64
# packages, /usr/x86_64-w64-mingw32/sys-root/mingw); SB64_MINGW_OBJCOPY the objcopy for PE objects.

set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR x86_64)
set(SB64_TRIPLE x86_64-w64-mingw32)

set(SB64_MINGW_SYSROOT /usr/${SB64_TRIPLE}/sys-root/mingw CACHE PATH "mingw-w64 sysroot (include, lib, bin)")
set(SB64_MINGW_OBJCOPY ${SB64_TRIPLE}-objcopy CACHE FILEPATH "objcopy for PE objects")
# the toolchain file runs again for try_compile projects: pass the settings on
list(APPEND CMAKE_TRY_COMPILE_PLATFORM_VARIABLES SB64_MINGW_SYSROOT SB64_MINGW_OBJCOPY)

set(CMAKE_C_COMPILER clang)
set(CMAKE_C_COMPILER_TARGET ${SB64_TRIPLE})
set(CMAKE_SYSROOT ${SB64_MINGW_SYSROOT})
set(CMAKE_EXE_LINKER_FLAGS_INIT "-fuse-ld=lld -L${SB64_MINGW_SYSROOT}/lib")
set(CMAKE_MODULE_LINKER_FLAGS_INIT "-fuse-ld=lld -L${SB64_MINGW_SYSROOT}/lib")    # the game libraries
set(CMAKE_RC_COMPILER ${SB64_TRIPLE}-windres)
find_program(CMAKE_OBJCOPY NAMES ${SB64_MINGW_OBJCOPY} llvm-objcopy REQUIRED)

set(CMAKE_FIND_ROOT_PATH ${SB64_MINGW_SYSROOT})
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)
