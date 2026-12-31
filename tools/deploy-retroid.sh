#!/usr/bin/env bash
set -euo pipefail

root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd -P)
assets="$root/build/assets-hq"
apk="$root/android/app/build/outputs/mn9/mightyno9-debug.apk"
marker=MN9HQ001
serial=

usage() {
    printf '%s\n' 'Usage: tools/deploy-retroid.sh [--serial SERIAL] [--assets HQ_DIR]' \
        'Build and install an HQ debug APK on a Retroid (default assets: build/assets-hq).'
}

fail() { printf 'deploy-retroid.sh: %s\n' "$*" >&2; exit 1; }

while (( $# )); do
    case $1 in
        --serial|--assets)
            (( $# >= 2 )) && [[ -n $2 && $2 != --* ]] || fail "$1 needs a value"
            if [[ $1 == --serial ]]; then serial=$2; else assets=$2; fi
            shift 2 ;;
        -h|--help) usage; exit 0 ;;
        *) usage >&2; fail "Unknown option: $1" ;;
    esac
done

cmp -s "$assets/quality.bin" <(printf '%s' "$marker") ||
    fail "No HQ export at '$assets'. Export with --high-quality or pass --assets HQ_DIR."
assets=$(cd -- "$assets" && pwd -P)
command -v adb >/dev/null || fail 'ADB is not on PATH. Install Android SDK Platform-Tools.'
command -v unzip >/dev/null || fail 'unzip is required to verify the APK quality marker.'

retroids=$(adb devices -l | awk '$2 == "device" && $0 ~ /[[:space:]]model:Retroid(_|[[:space:]]|$)/ { print $1 }')
if [[ -z $serial ]]; then
    [[ -n $retroids ]] || fail 'No authorized Retroid found by ADB.'
    [[ $retroids != *$'\n'* ]] || fail 'Multiple Retroids found. Select one with --serial SERIAL.'
    serial=$retroids
else
    grep -Fxq -- "$serial" <<< "$retroids" || fail "ADB does not list '$serial' as an authorized Retroid."
fi

"$root/build.sh" dev android --with-data --assets "$assets"
unzip -p "$apk" assets/data/quality.bin | cmp -s - <(printf '%s' "$marker") ||
    fail 'The APK does not contain the HQ quality marker; nothing installed.'

printf 'Installing HQ APK on Retroid %s (keeping app data)\n' "$serial"
adb -s "$serial" install -r "$apk"
