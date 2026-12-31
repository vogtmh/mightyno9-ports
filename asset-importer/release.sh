#!/usr/bin/env bash
# Packages the macOS, Linux and Windows importers after build.sh builds the data-free bases.
set -euo pipefail
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
root=$(dirname -- "$here")

if (( $# == 0 )); then
    exec "$root/build.sh" release
fi
if (( $# != 5 )) || [[ ! ${MN9_BUILD_ID:-} =~ ^v[0-9]{8}-[0-9]{4}$ || ! ${MN9_VERSION_CODE:-} =~ ^[1-9][0-9]{0,7}$ ]]; then
    printf 'Use ./build.sh release to build and stamp the five bases and the importers.\n' >&2
    exit 2
fi
export MN9_BASE_VPK=$1 MN9_BASE_APK=$2 MN9_BASE_MACOS=$3 MN9_BASE_WINDOWS=$4 MN9_BASE_LINUX=$5
ls -l "$MN9_BASE_VPK" "$MN9_BASE_APK" "$MN9_BASE_MACOS" "$MN9_BASE_WINDOWS" "$MN9_BASE_LINUX"

version=$MN9_BUILD_ID
# Apple's bundle fields must be numeric; keep the exact build ID in the app and archive name.
marketing_version=$(printf '%d.%d.%d' "${version:1:4}" "$((10#${version:5:2}))" "$((10#${version:7:2}))")
bundle_version=$(printf '%d.%d.%d' "$((MN9_VERSION_CODE / 10000))" "$((MN9_VERSION_CODE / 100 % 100))" "$((MN9_VERSION_CODE % 100))")
name=mn9-asset-importer
dist="$root/dist/importer-$version"
target="$here/target"
mkdir -p -- "$dist"
cd "$here"

cargo build --release --locked --target-dir "$target" --target aarch64-apple-darwin
cargo build --release --locked --target-dir "$target" --target x86_64-apple-darwin
cargo zigbuild --release --locked --target-dir "$target" --target x86_64-unknown-linux-gnu.2.28
CARGO_TARGET_X86_64_PC_WINDOWS_GNU_LINKER=x86_64-w64-mingw32-gcc \
CARGO_TARGET_X86_64_PC_WINDOWS_GNU_RUSTFLAGS='-C target-feature=+crt-static -C link-arg=-static' \
CXXSTDLIB_STATIC_x86_64_pc_windows_gnu=1 \
    cargo build --release --locked --target-dir "$target" --target x86_64-pc-windows-gnu
windows_exe="$target/x86_64-pc-windows-gnu/release/$name.exe"
x86_64-w64-mingw32-objdump -p "$windows_exe" | awk '
    /DLL Name:/ {
        dll = tolower($NF)
        if (dll ~ /^(sdl|libgcc|libstdc\+\+|libwinpthread|libssp|vcruntime)/) { print; bad = 1 }
    }
    END { exit bad }
' || { printf 'Windows importer requires an unbundled runtime DLL.\n' >&2; exit 1; }
stage=$(mktemp -d)
trap 'rm -rf -- "$stage"' EXIT
app="$stage/Mighty No. 9 Asset Importer.app"
mkdir -p "$app/Contents/MacOS" "$app/Contents/Resources"
cp "$root/LICENSE" "$here/src/menu_fallback-OFL.txt" "$app/Contents/Resources/"
lipo -create "$target/aarch64-apple-darwin/release/$name" "$target/x86_64-apple-darwin/release/$name" \
    -output "$app/Contents/MacOS/$name"
cat > "$app/Contents/Info.plist" <<EOF_PLIST
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
  <key>CFBundleExecutable</key><string>$name</string>
  <key>CFBundleIdentifier</key><string>org.mn9port.asset-importer</string>
  <key>CFBundleName</key><string>Mighty No. 9 Asset Importer</string>
  <key>CFBundlePackageType</key><string>APPL</string>
  <key>CFBundleShortVersionString</key><string>$marketing_version</string>
  <key>CFBundleVersion</key><string>$bundle_version</string>
  <key>LSMinimumSystemVersion</key><string>11.0</string>
  <key>NSHighResolutionCapable</key><true/>
</dict>
</plist>
EOF_PLIST
mac_archive="$name-$version-macos-universal.zip"
linux_archive="$name-$version-linux-x86_64.tar.gz"
windows_archive="$name-$version-windows-x86_64.zip"
codesign --force --sign - "$app"
ditto -c -k --keepParent "$app" "$dist/$mac_archive"

mkdir -p "$stage/linux" "$stage/windows"
cp "$target/x86_64-unknown-linux-gnu/release/$name" "$root/LICENSE" "$here/src/menu_fallback-OFL.txt" "$stage/linux/"
cp "$windows_exe" "$root/LICENSE" "$here/src/menu_fallback-OFL.txt" "$stage/windows/"
tar -czf "$dist/$linux_archive" -C "$stage/linux" "$name" LICENSE menu_fallback-OFL.txt
(cd "$stage/windows" && ZIPOPT='' zip -q -X -9 "$dist/$windows_archive" "$name.exe" LICENSE menu_fallback-OFL.txt)
unzip -tq "$dist/$windows_archive"

(cd "$dist" && shasum -a 256 "$mac_archive" "$linux_archive" "$windows_archive" > SHA256SUMS.txt)
ls -lh "$dist"
