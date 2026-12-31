#!/usr/bin/env bash
# Build and verify a data-free portable executable from a Mac checkout.
set -euo pipefail
export LC_ALL=C

fail() { printf 'desktop-template: %s\n' "$*" >&2; exit 1; }
(( $# == 1 )) && [[ $1 == windows || $1 == linux ]] || fail 'usage: bash tools/desktop-template.sh windows|linux'
[[ $(uname -s) == Darwin ]] || fail 'the desktop release driver runs on macOS'
[[ ${MN9_BUILD_ID:-} =~ ^v[0-9]{8}-[0-9]{4}$ ]] || fail 'MN9_BUILD_ID is required (vYYYYMMDD-HHMM)'
root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd -P)
target=$1
build="$root/build/$target-template"
sdl="$root/third_party/SDL2-2.32.8"
[[ -f $sdl/CMakeLists.txt && -s $sdl/LICENSE.txt ]] || fail 'unpack SDL2 2.32.8 into third_party/ (see DEVELOPMENT.md)'
for tool in zip unzip zipinfo; do command -v "$tool" >/dev/null || fail "$tool is required"; done

if [[ $target == windows ]]; then
    for tool in cmake ninja x86_64-w64-mingw32-{gcc,g++,windres,strip,objdump}; do
        command -v "$tool" >/dev/null || fail 'install the Windows build tools with brew install cmake ninja mingw-w64'
    done
    exe=mightyno9.exe
    cmake -S "$root" -B "$build" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_SYSTEM_NAME=Windows \
        -DCMAKE_C_COMPILER=x86_64-w64-mingw32-gcc -DCMAKE_CXX_COMPILER=x86_64-w64-mingw32-g++ \
        -DCMAKE_RC_COMPILER=x86_64-w64-mingw32-windres -DVITA_BUILD=OFF \
        -DMN9_PORTABLE_DESKTOP=ON "-DMN9_BUILD_ID=$MN9_BUILD_ID"
    cmake --build "$build" --target mightyno9 --parallel
else
    exe=mightyno9
    for tool in cmake ninja zig pkg-config curl shasum; do
        command -v "$tool" >/dev/null || fail "Linux cross-build needs $tool (see DEVELOPMENT.md)"
    done
    llvm_bin=${MN9_LLVM_BIN_DIR:-}
    if [[ -z $llvm_bin ]] && command -v llvm-readelf >/dev/null; then
        llvm_bin=$(dirname -- "$(command -v llvm-readelf)")
    elif [[ -z $llvm_bin ]] && command -v brew >/dev/null; then
        for formula in llvm llvm@22; do
            if prefix=$(brew --prefix "$formula" 2>/dev/null) && [[ -x $prefix/bin/llvm-readelf ]]; then
                llvm_bin="$prefix/bin"
                break
            fi
        done
    fi
    for tool in llvm-ar llvm-ranlib llvm-strip llvm-readelf; do
        [[ -n $llvm_bin && -x $llvm_bin/$tool ]] || fail 'install Homebrew llvm or set MN9_LLVM_BIN_DIR to its bin directory'
    done

    # Chromium's published Debian Bullseye AMD64 sysroot. Zig supplies libc and the compiler runtime.
    digest=f851add76bdae472fb6c94b4f920bc4a132d85ac607951391297f636af7e934e
    cache="$root/build/linux-sdk"
    sdk="$cache/$digest"
    if [[ ! -f $sdk/.ready ]]; then
        mkdir -p "$cache"
        (
            incoming=$(mktemp -d "$cache/download.XXXXXXXX")
            trap 'rm -rf -- "$incoming"' EXIT
            printf 'Fetching the pinned Linux desktop SDK (19 MB)\n'
            curl --fail --location --silent --show-error --retry 2 --connect-timeout 15 --max-time 180 \
                "https://commondatastorage.googleapis.com/chrome-linux-sysroot/$digest" -o "$incoming/sdk.tar.xz"
            printf '%s  %s\n' "$digest" "$incoming/sdk.tar.xz" | shasum -a 256 -c -
            install="$incoming/install"
            mkdir -p "$install/sysroot" "$install/usr/include" "$install/usr/lib"
            tar -xf "$incoming/sdk.tar.xz" -C "$install/sysroot"
            # Expose only desktop API headers so SDL's dependency probes do not see a second libc.
            for entry in X11 GL EGL KHR xcb alsa pulse libudev.h; do
                [[ -e $install/sysroot/usr/include/$entry ]] || fail "missing $entry in the Linux desktop SDK"
                ln -s "../../sysroot/usr/include/$entry" "$install/usr/include/$entry"
            done
            ln -s ../../sysroot/usr/lib/x86_64-linux-gnu "$install/usr/lib/x86_64-linux-gnu"
            touch "$install/.ready"
            if [[ ! -f $sdk/.ready ]]; then mv -- "$install" "$sdk"; fi
        )
    fi

    zig=$(command -v zig)
    triple=x86_64-linux-gnu.2.31
    export PKG_CONFIG_PATH='' PKG_CONFIG_LIBDIR="$sdk/sysroot/usr/lib/pkgconfig:$sdk/sysroot/usr/share/pkgconfig"
    export PKG_CONFIG_SYSROOT_DIR="$sdk"
    cmake -S "$root" -B "$build" -G Ninja -DCMAKE_BUILD_TYPE=Release -DVITA_BUILD=OFF \
        -DCMAKE_SYSTEM_NAME=Linux -DCMAKE_SYSTEM_PROCESSOR=x86_64 \
        "-DCMAKE_C_COMPILER=$zig;cc;-target;$triple" "-DCMAKE_CXX_COMPILER=$zig;c++;-target;$triple" \
        "-DCMAKE_AR=$llvm_bin/llvm-ar" "-DCMAKE_RANLIB=$llvm_bin/llvm-ranlib" \
        "-DCMAKE_FIND_ROOT_PATH=$sdk" -DCMAKE_FIND_ROOT_PATH_MODE_PROGRAM=NEVER \
        -DCMAKE_FIND_ROOT_PATH_MODE_LIBRARY=ONLY -DCMAKE_FIND_ROOT_PATH_MODE_INCLUDE=ONLY \
        -DCMAKE_FIND_ROOT_PATH_MODE_PACKAGE=ONLY \
        "-DCMAKE_LIBRARY_PATH=$sdk/usr/lib/x86_64-linux-gnu;$sdk/sysroot/lib/x86_64-linux-gnu" \
        "-DCMAKE_C_FLAGS=-isystem \"$sdk/usr/include\"" \
        -DSDL_X11=ON -DSDL_X11_SHARED=ON -DSDL_ALSA=ON -DSDL_ALSA_SHARED=ON \
        -DSDL_PULSEAUDIO=ON -DSDL_PULSEAUDIO_SHARED=ON \
        -DSDL_WAYLAND=OFF -DSDL_KMSDRM=OFF -DSDL_PIPEWIRE=OFF -DSDL_DBUS=OFF -DSDL_IBUS=OFF \
        -DMN9_PORTABLE_DESKTOP=ON "-DMN9_BUILD_ID=$MN9_BUILD_ID"
    config="$build/SDL2/SDL_config.h.intermediate"
    for backend in SDL_VIDEO_DRIVER_X11_DYNAMIC SDL_AUDIO_DRIVER_ALSA_DYNAMIC SDL_AUDIO_DRIVER_PULSEAUDIO_DYNAMIC; do
        grep -q "^#define $backend " "$config" || fail "SDL2 did not enable $backend"
    done
    cmake --build "$build" --target mightyno9 --parallel
fi

stage=$(mktemp -d "$build/stage.XXXXXXXX")
trap 'rm -rf -- "$stage"' EXIT
if [[ $target == windows ]]; then
    x86_64-w64-mingw32-strip --strip-unneeded -o "$stage/$exe" "$build/$exe"
    x86_64-w64-mingw32-objdump -f "$stage/$exe" | grep 'file format pei-x86-64'
    x86_64-w64-mingw32-objdump -p "$stage/$exe" | awk '
        /DLL Name:/ {
            print
            dll = tolower($NF)
            if (dll !~ /^(advapi32|avrt|bcrypt|cfgmgr32|combase|dinput8|dwmapi|gdi32|hid|imm32|kernel32|msvcrt|ntdll|ole32|oleaut32|opengl32|setupapi|shell32|shlwapi|ucrtbase|user32|uxtheme|version|winmm|ws2_32)\.dll$/ &&
                            dll !~ /^api-ms-win-crt-[a-z]+-l[0-9-]+\.dll$/) bad = 1
        }
        END { exit bad }
    ' || fail 'the Windows game links to an unexpected non-system DLL'
else
    "$llvm_bin/llvm-strip" --strip-unneeded -o "$stage/$exe" "$build/$exe"
    "$llvm_bin/llvm-readelf" --file-header "$stage/$exe" | grep 'Machine:.*X86-64'
    "$llvm_bin/llvm-readelf" --dynamic-table --version-info "$stage/$exe" | awk '
        /NEEDED/ {
            print
            if ($0 !~ /\[(lib(c|m|dl|pthread|rt)\.so\.[0-9]+|ld-linux-x86-64\.so\.2)\]/) bad = 1
        }
        /\((RPATH|RUNPATH)\)/ { print; bad = 1 }
        /Name: GLIBC_/ {
            for (i = 1; i <= NF; ++i) if ($i ~ /^GLIBC_/) {
                split(substr($i, 7), ver, ".")
                if ($i !~ /^GLIBC_[0-9]+\.[0-9]+(\.[0-9]+)?$/ || ver[1] > 2 || (ver[1] == 2 && ver[2] > 31)) {
                    print "Unexpected glibc version:", $i
                    bad = 1
                }
            }
        }
        END { exit bad }
    ' || fail 'the Linux game has an unexpected ELF dependency, search path, or glibc version'
fi
strings -a "$stage/$exe" | awk -v id="$MN9_BUILD_ID" '$0 == id { found = 1 } END { exit !found }' ||
    fail 'the game executable does not contain the build ID'

mkdir -p "$stage/data/ui"
install -m 644 "$root/LICENSE" "$stage/LICENSE"
install -m 644 "$sdl/LICENSE.txt" "$stage/SDL2-LICENSE.txt"
install -m 644 "$root/vita-ui/controls.png" "$stage/data/ui/controls.png"
install -m 644 "$root/vita-ui/controller-outline-menu.png" "$stage/data/ui/controller-outline-menu.png"
install -m 644 "$root/vita-ui/anniversary/D1-blade-dash-2048.png" "$stage/data/ui/startup-anniversary.png"
entries=("$exe" LICENSE SDL2-LICENSE.txt data/ui/controls.png data/ui/controller-outline-menu.png data/ui/startup-anniversary.png)
if [[ $target == linux ]]; then
    sips -s format png -Z 512 "$root/tools/macos-app-icon.svg" --out "$stage/mightyno9.png" >/dev/null
    entries+=(mightyno9.png)
fi
(cd -- "$stage" && ZIPOPT='' zip -q -X -9 template.zip "${entries[@]}")
unzip -tq "$stage/template.zip"
[[ $(zipinfo -1 "$stage/template.zip") == "$(printf '%s\n' "${entries[@]}")" ]] || fail 'unexpected game template ZIP entries'
archive="$build/mightyno9-base-$target.zip"
mv -f -- "$stage/template.zip" "$archive"
printf 'Desktop template: %s\n' "$archive"
