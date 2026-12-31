#!/usr/bin/env bash
# Build the app contents that the asset importer will populate and sign.
set -euo pipefail
export LC_ALL=C

fail() { printf 'macos-template: %s\n' "$*" >&2; exit 1; }
progress() { printf 'macos-template: %s\n' "$*"; }

(( $# == 0 )) || fail 'takes no arguments; export MN9_BUILD_ID before running'
[[ ${MN9_BUILD_ID:-} =~ ^v[0-9]{8}-[0-9]{4}$ ]] || fail 'MN9_BUILD_ID is required (vYYYYMMDD-HHMM)'
[[ $(uname -s) == Darwin ]] || fail 'requires macOS and the Xcode command-line tools'
parsed=$(TZ=Europe/Berlin date -jf 'v%Y%m%d-%H%M' "$MN9_BUILD_ID" '+v%Y%m%d-%H%M %s' 2>/dev/null) ||
    fail 'MN9_BUILD_ID is not a valid Europe/Berlin date and time'
read -r stamp epoch_seconds <<< "$parsed"
[[ $stamp == "$MN9_BUILD_ID" && $epoch_seconds -ge 60 ]] || fail 'MN9_BUILD_ID is not a valid build timestamp'
minutes=${MN9_VERSION_CODE:-$((epoch_seconds / 60))}
[[ $minutes =~ ^[1-9][0-9]{0,7}$ ]] || fail 'MN9_VERSION_CODE must contain epoch minutes'
bundle_version=$(printf '%d.%d.%d' "$((minutes / 10000))" "$((minutes / 100 % 100))" "$((minutes % 100))")
marketing_version=$(printf '%d.%d.%d' "${stamp:1:4}" "$((10#${stamp:5:2}))" "$((10#${stamp:7:2}))")

root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd -P)
build="$root/build/macos-template"
archive="$build/mightyno9-base-macos.zip"

# Homebrew's `brew --prefix sdl2` can resolve to sdl2-compat, which requires SDL3.
sdl_prefix=${SDL2_PREFIX:-}
if [[ -z $sdl_prefix ]] && command -v brew >/dev/null; then
    sdl_prefix=$(brew --prefix)/opt/sdl2
fi
[[ -n $sdl_prefix && -d $sdl_prefix ]] || fail 'set SDL2_PREFIX to a standalone SDL2 installation (not sdl2-compat)'
sdl_prefix=$(cd -- "$sdl_prefix" && pwd -P)
case "$sdl_prefix/" in */sdl2-compat/*) fail 'sdl2-compat requires SDL3; use standalone SDL2' ;; esac
sdl_dylib="$sdl_prefix/lib/libSDL2.dylib"
sdl_license="$sdl_prefix/LICENSE.txt"
[[ -f $sdl_dylib && -s $sdl_license ]] || fail "standalone SDL2 needs lib/libSDL2.dylib and LICENSE.txt in $sdl_prefix"
sdl_archs=$(lipo -archs "$sdl_dylib")
[[ " $sdl_archs " == *' arm64 '* ]] || fail "SDL2 has no arm64 slice ($sdl_archs)"
min_os=$(xcrun vtool -arch arm64 -show-build "$sdl_dylib" | awk '$1 == "minos" { print $2 }')
[[ $min_os =~ ^[0-9]+\.[0-9]+(\.[0-9]+)?$ ]] || fail 'could not determine the SDL2 deployment target'

progress "Building $MN9_BUILD_ID for arm64 (macOS $min_os or later)"
cmake -S "$root" -B "$build" -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES=arm64 \
    "-DCMAKE_OSX_DEPLOYMENT_TARGET=$min_os" -DVITA_BUILD=OFF -DBUILD_TESTING=OFF \
    -DMN9_MACOS_BUNDLE=ON "-DMN9_MACOS_SDL2_PREFIX=$sdl_prefix" "-DMN9_BUILD_ID=$MN9_BUILD_ID"
cmake --build "$build" --config Release --target mightyno9 --parallel

progress 'Staging app contents and rewriting SDL2 linkage'
stage=$(mktemp -d "$build/stage.XXXXXXXX")
trap 'rm -rf -- "$stage"' EXIT
contents="$stage/Contents"
exe="$contents/MacOS/mightyno9"
dylib="$contents/Frameworks/SDL2.dylib"
icon=mightyno9.icns
load_path='@executable_path/../Frameworks/SDL2.dylib'
mkdir -p "$contents/MacOS" "$contents/Frameworks" "$contents/Resources"
built_exe="$build/mightyno9"
if [[ ! -x $built_exe ]]; then built_exe="$build/Release/mightyno9"; fi
install -m 755 "$built_exe" "$exe"
if [[ $sdl_archs == arm64 ]]; then
    install -m 755 "$sdl_dylib" "$dylib"
else
    lipo -thin arm64 "$sdl_dylib" -output "$dylib"
    chmod 755 "$dylib"
fi
install -m 644 "$root/LICENSE" "$contents/Resources/LICENSE"
install -m 644 "$sdl_license" "$contents/Resources/SDL2-LICENSE.txt"

progress 'Generating the macOS app icon'
iconset="$stage/mightyno9.iconset"
mkdir -p "$iconset"
sips -s format png "$root/tools/macos-app-icon.svg" --out "$stage/icon.png" >/dev/null
for size in 16 32 128 256 512; do
    sips -Z "$size" "$stage/icon.png" --out "$iconset/icon_${size}x${size}.png" >/dev/null
    sips -Z "$((size * 2))" "$stage/icon.png" --out "$iconset/icon_${size}x${size}@2x.png" >/dev/null
done
iconutil --convert icns --output "$contents/Resources/$icon" "$iconset"

# Strip linker debug maps, which can retain absolute object and source paths.
strip -S "$exe" "$dylib"
old_id=$(otool -D "$dylib" | sed -n '2p')
[[ -n $old_id ]] || fail 'SDL2 has no dylib install name'
install_name_tool -change "$old_id" "$load_path" "$exe"
install_name_tool -id "$load_path" "$dylib"

cat > "$contents/Info.plist" <<EOF_PLIST
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
  <key>CFBundleExecutable</key><string>mightyno9</string>
  <key>CFBundleIdentifier</key><string>org.mn9port.mightyno9</string>
  <key>CFBundleName</key><string>Mighty No. 9</string>
  <key>CFBundleIconFile</key><string>$icon</string>
  <key>CFBundlePackageType</key><string>APPL</string>
  <key>CFBundleShortVersionString</key><string>$marketing_version</string>
  <key>CFBundleVersion</key><string>$bundle_version</string>
  <key>MN9BuildID</key><string>$MN9_BUILD_ID</string>
  <key>LSMinimumSystemVersion</key><string>$min_os</string>
  <key>NSHighResolutionCapable</key><true/>
  <key>SDL_FILESYSTEM_BASE_DIR_TYPE</key><string>resource</string>
</dict>
</plist>
EOF_PLIST

progress 'Verifying plist, arm64 binaries and bundled dependencies'
plutil -lint "$contents/Info.plist"
check_macho() {
    local file=$1 kind=$2
    [[ $(lipo -archs "$file") == arm64 ]] || fail "$kind is not arm64-only"
    otool -L "$file" | awk -v kind="$kind" -v bundled="$load_path" '
        NR == 1 { next }
        {
            sub(/^[[:space:]]+/, "")
            sub(/ \(compatibility version .*$/, "")
            if ($0 == bundled && (kind == "executable" || NR == 2)) ++matches
            else if ($0 !~ /^(\/usr\/lib\/|\/System\/Library\/)/) {
                print "Unexpected " kind " dependency: " $0 > "/dev/stderr"
                bad = 1
            }
        }
        END { exit (bad || matches != 1) }
    ' || fail "$kind does not use exclusively system libraries and bundled SDL2"
    otool -l "$file" | awk '$1 == "cmd" && $2 == "LC_RPATH" { found = 1 } END { exit found }' ||
        fail "$kind has an unexpected runtime search path"
    strings -a "$file" | awk -v root="$root/" 'index($0, root) { found = 1 } END { exit found }' ||
        fail "$kind embeds a checkout path"
}
check_macho "$exe" executable
check_macho "$dylib" dylib
strings -a "$exe" | awk -v id="$MN9_BUILD_ID" '$0 == id { found = 1 } END { exit !found }' ||
    fail 'executable does not contain MN9_BUILD_ID'

progress 'Writing data-free template ZIP (the importer will sign the finished app)'
entries=(
    Contents/Info.plist
    Contents/MacOS/mightyno9
    Contents/Frameworks/SDL2.dylib
    Contents/Resources/LICENSE
    Contents/Resources/SDL2-LICENSE.txt
    "Contents/Resources/$icon"
)
for entry in "${entries[@]}"; do
    [[ -f $stage/$entry && ! -L $stage/$entry ]] || fail "not a regular file: $entry"
done
(cd -- "$stage" && ZIPOPT='' zip -q -X -9 template.zip "${entries[@]}")
unzip -tq "$stage/template.zip"
[[ $(zipinfo -1 "$stage/template.zip") == "$(printf '%s\n' "${entries[@]}")" ]] || fail 'unexpected ZIP entries'
mv -f -- "$stage/template.zip" "$archive"
progress "Template: $archive"
