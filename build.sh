#!/usr/bin/env bash
set -euo pipefail

root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
cd "$root"

usage() {
    cat <<'EOF'
Usage: ./build.sh                                  Interactive menu
       ./build.sh dev <android|vita|importer|mac-clone|macos|macos-template|windows-template|linux-template> [options]
       ./build.sh dev-set <android|vita|all|mac-clone|macos> [options]
       ./build.sh release

  dev       Stamp only the selected component.
  dev-set   Stamp the selected game build(s) and the importer together.
  release   Build the five data-free bases and all public importers together (macOS).

Android and Vita builds are data-free by default. --with-data adds a private
playable package from an existing export; dev reuses the existing importer.
Use --assets DIR with --with-data or to select an export for a Mac build.
Assets default to MN9_ASSET_DIR or build/assets (build/assets-hq for macos).
dev importer embeds all cached, supported bases without rebuilding them.
dev {macos,windows,linux}-template builds a data-free game template without game assets.
mac is an alias for macos. dev-set macos also embeds the app template in the importer.
dev-set all builds Vita and Android, not macOS.
EOF
}

fail() { printf 'build.sh: %s\n' "$*" >&2; exit 1; }
usage_error() { printf 'build.sh: %s\n\n' "$*" >&2; usage >&2; exit 2; }

mode=
target=
with_data=false
assets_default() {
    if [[ -n ${MN9_ASSET_DIR:-} ]]; then printf '%s\n' "$MN9_ASSET_DIR"
    elif [[ $target == macos ]]; then printf 'build/assets-hq\n'
    else printf 'build/assets\n'; fi
}

interactive() {
    local choice
    while :; do
        printf '\nBuild mode\n  1) One development component\n  2) Matched game + importer\n  3) Public release (all game platforms + importer)\n  q) Quit\n'
        printf 'Choice: '
        IFS= read -r choice || return 1
        case $choice in
            1) mode=dev; break ;;
            2) mode=dev-set; break ;;
            3) mode=release; return 0 ;;
            q|Q) return 1 ;;
            *) printf 'Choose 1, 2, 3 or q.\n' ;;
        esac
    done
    while :; do
        printf '\nTarget\n  1) Android\n  2) PS Vita\n'
        if [[ $mode == dev ]]; then printf '  3) Importer (with cached bases)\n'; else printf '  3) Android + PS Vita\n'; fi
        printf '  4) mac-clone (Vita reference)\n  5) macOS (fullscreen HQ)\n'
        if [[ $mode == dev ]]; then printf '  6) macOS app template (data-free)\n  7) Windows portable template (data-free)\n  8) Linux portable template (data-free)\n'; fi
        printf '  q) Quit\nChoice: '
        IFS= read -r choice || return 1
        case $choice in
            1) target=android; break ;;
            2) target=vita; break ;;
            3) if [[ $mode == dev ]]; then target=importer; return 0; else target=all; break; fi ;;
            4) target=mac-clone; break ;;
            5) target=macos; break ;;
            6) if [[ $mode == dev ]]; then target=macos-template; return 0; fi; printf 'Choose 1–5 or q.\n' ;;
            7) if [[ $mode == dev ]]; then target=windows-template; return 0; fi; printf 'Choose 1–5 or q.\n' ;;
            8) if [[ $mode == dev ]]; then target=linux-template; return 0; fi; printf 'Choose 1–5 or q.\n' ;;
            q|Q) return 1 ;;
            *) printf 'Choose a listed target or q.\n' ;;
        esac
    done
    assets=$(assets_default)
    if [[ $target != mac-clone && $target != macos ]]; then
        while :; do
            printf '\nOutput\n  1) Data-free base only [default]\n  2) Base and private playable package\n  q) Quit\nChoice: '
            IFS= read -r choice || return 1
            case $choice in
                1|'') return 0 ;;
                2) with_data=true; break ;;
                q|Q) return 1 ;;
                *) printf 'Choose 1, 2 or q.\n' ;;
            esac
        done
    fi
    printf 'Exported assets directory [%s]: ' "$assets"
    IFS= read -r choice || return 1
    assets=${choice:-$assets}
}

if (( $# == 0 )); then
    interactive || exit 0
else
    mode=$1; shift
    case $mode in
        -h|--help) usage; exit 0 ;;
        release) (( $# == 0 )) || usage_error 'release takes no arguments' ;;
        dev|dev-set)
            (( $# > 0 )) || usage_error 'choose a target'
            target=$1; shift
            if [[ $target == mac ]]; then target=macos; fi
            assets=$(assets_default)
            assets_arg=false
            while (( $# > 0 )); do
                case $1 in
                    --with-data) with_data=true; shift ;;
                    --assets)
                        (( $# >= 2 )) && [[ -n $2 && $2 != --* ]] || usage_error '--assets needs a directory'
                        assets=$2; assets_arg=true; shift 2 ;;
                    *) usage_error "unknown option: $1" ;;
                esac
            done
            if $assets_arg && ! $with_data && [[ $target != mac-clone && $target != macos ]]; then
                usage_error '--assets requires --with-data for Android and Vita builds'
            fi
            ;;
        *) usage_error "unknown mode: $mode" ;;
    esac
fi

case "$mode:$target" in
    dev:android|dev:vita|dev-set:android|dev-set:vita|dev-set:all|release:) ;;
    dev:mac-clone|dev:macos|dev-set:mac-clone|dev-set:macos)
        if $with_data; then usage_error 'Mac builds read assets from disk; use --assets without --with-data'; fi
        [[ $(uname -s) == Darwin ]] || fail 'The Mac targets require macOS.'
        if [[ $target == macos ]]; then
            [[ -f $assets/quality.bin && $(< "$assets/quality.bin") == MN9HQ001 ]] ||
                fail "No HQ export at '$assets'. Export with --high-quality or set --assets to an existing HQ export."
        fi
        # A clone can compile before an export exists; use an absolute cache path either way.
        if [[ $assets != /* ]]; then assets="$root/$assets"; fi
        ;;
    dev:importer|dev:macos-template|dev:windows-template|dev:linux-template)
        if $with_data; then usage_error "$target does not use --with-data"; fi
        ;;
    *) usage_error "invalid target for $mode: $target" ;;
esac

importer_dir="$root/asset-importer"
importer="$importer_dir/target/release/mn9-asset-importer"
vita_build="$root/build/vita-base"
vita_base="$vita_build/mightyno9.vpk"
macos_base="$root/build/macos-template/mightyno9-base-macos.zip"
windows_base="$root/build/windows-template/mightyno9-base-windows.zip"
linux_base="$root/build/linux-template/mightyno9-base-linux.zip"
android_apk_dir="$root/android/app/build/outputs/apk"
if [[ $mode == release ]]; then
    [[ $(uname -s) == Darwin ]] || fail 'Public release packaging requires macOS.'
    android_variant=release
    gradle_task=assembleRelease
else
    android_variant=debug
    gradle_task=assembleDebug
fi
android_base="$android_apk_dir/$android_variant/app-$android_variant.apk"

if [[ $mode == release || $target == vita || $target == all ]]; then
    [[ -n ${VITASDK:-} && -f $VITASDK/share/vita.toolchain.cmake ]] || fail 'Set VITASDK to your VitaSDK installation.'
    export PATH="$VITASDK/bin:$PATH"
fi
if $with_data; then
    [[ -d $assets ]] || fail "No exported assets at '$assets'. Export them with the importer first."
    assets=$(cd -- "$assets" && pwd -P)
    if [[ $mode == dev && ! -x $importer ]]; then
        fail "No standalone importer at '$importer'. Run './build.sh dev importer' or use 'dev-set'."
    fi
fi

read -r MN9_BUILD_ID epoch_seconds <<< "$(TZ=Europe/Berlin date '+v%Y%m%d-%H%M %s')"
MN9_VERSION_CODE=$((epoch_seconds / 60))
export MN9_BUILD_ID MN9_VERSION_CODE
printf '\nBuild ID: %s (Europe/Berlin)\n' "$MN9_BUILD_ID"

has_base() { [[ -f $1 && -s $1 ]]; }

build_importer() (
    unset MN9_BASE_VPK MN9_BASE_APK MN9_BASE_MACOS MN9_BASE_WINDOWS MN9_BASE_LINUX
    if has_base "$windows_base"; then
        export MN9_BASE_WINDOWS=$windows_base
        printf 'Embedding Windows template: %s\n' "$MN9_BASE_WINDOWS"
    fi
    if has_base "$linux_base"; then
        export MN9_BASE_LINUX=$linux_base
        printf 'Embedding Linux template: %s\n' "$MN9_BASE_LINUX"
    fi
    if [[ $mode == dev ]]; then
        local cached_vita="$vita_base" cached_android="$android_base" rust_host missing=0
        local vita_fallback="$root/build/vita-bundled/mightyno9-base.vpk.out"
        local android_fallback="$android_apk_dir/release/app-release.apk"
        rust_host=$(rustc -vV | sed -n 's/^host: //p')
        if ! has_base "$cached_vita" && has_base "$vita_fallback"; then cached_vita=$vita_fallback; fi
        if ! has_base "$cached_android" && has_base "$android_fallback"; then cached_android=$android_fallback; fi
        if ! has_base "$cached_vita"; then
            printf 'Missing Vita base: %s\n  Build it with ./build.sh dev vita (requires VITASDK).\n' "$vita_base" >&2
            missing=1
        fi
        if ! has_base "$cached_android"; then
            printf 'Missing Android base: %s\n  Build it with ./build.sh dev android.\n' "$android_base" >&2
            missing=1
        fi
        if [[ $rust_host == aarch64-apple-darwin ]]; then
            if has_base "$macos_base"; then export MN9_BASE_MACOS=$macos_base
            else
                printf 'Missing macOS template: %s\n  Build it with ./build.sh dev macos-template.\n' "$macos_base" >&2
                missing=1
            fi
        fi
        if (( missing )); then fail 'Build the missing bases and rerun ./build.sh dev importer.'; fi
        export MN9_BASE_VPK=$cached_vita MN9_BASE_APK=$cached_android
        printf 'Embedding Vita base: %s\nEmbedding Android base: %s\n' "$MN9_BASE_VPK" "$MN9_BASE_APK"
        if [[ -n ${MN9_BASE_MACOS:-} ]]; then printf 'Embedding macOS template: %s\n' "$MN9_BASE_MACOS"; fi
    elif (( $# )); then
        export MN9_BASE_MACOS=$1
    fi
    cargo build --release --locked --manifest-path "$importer_dir/Cargo.toml" --target-dir "$importer_dir/target"
    "$importer" --version
)

build_android() {
    if [[ -z ${JAVA_HOME:-} && $(uname -s) == Darwin ]]; then
        local jdk
        if jdk=$(/usr/libexec/java_home -v 17 2>/dev/null); then
            export JAVA_HOME="$jdk"
        else
            for jdk in /opt/homebrew/opt/openjdk@17 /usr/local/opt/openjdk@17; do
                if [[ -x $jdk/bin/java ]]; then export JAVA_HOME="$jdk"; break; fi
            done
        fi
    fi
    (cd "$root/android" && ./gradlew "$gradle_task" "-Pmn9BuildId=$MN9_BUILD_ID" "-Pmn9VersionCode=$MN9_VERSION_CODE")
    printf 'Android base: %s\n' "$android_base"
    if $with_data; then
        local output="$root/android/app/build/outputs/mn9/mightyno9-$android_variant.apk"
        mkdir -p -- "$(dirname -- "$output")"
        "$importer" apk --base "$android_base" --assets "$assets" --out "$output"
        printf 'Private playable APK: %s\n' "$output"
    fi
}

build_vita() {
    # Without NDEBUG the periodic diagnostics write to the memory card during play: a 30-50 ms hitch every 5 seconds.
    cmake -S "$root" -B "$vita_build" -DVITA_BUILD=ON -DCMAKE_BUILD_TYPE=Release -DMN9_BUNDLE_LEVEL=OFF \
        "-DMN9_BUILD_ID=$MN9_BUILD_ID"
    cmake --build "$vita_build" --parallel
    printf 'Vita base: %s\n' "$vita_base"
    if $with_data; then
        local output="$vita_build/mightyno9-playable.vpk"
        "$importer" vpk --base "$vita_base" --assets "$assets" --out "$output"
        printf 'Private playable VPK: %s\n' "$output"
    fi
}

build_mac() {
    local variant=OFF
    if [[ $target == macos ]]; then variant=ON; fi
    local out="$root/build/$target"
    cmake -S "$root" -B "$out" -DVITA_BUILD=OFF -DBUILD_TESTING=ON "-DMN9_MACOS_GAME=$variant" \
        "-DMN9_BUILD_ID=$MN9_BUILD_ID" "-DMN9_ASSET_DIR=$assets"
    cmake --build "$out" --target mightyno9 --parallel
    printf 'Mac executable: %s\n' "$out/mightyno9"
}

if [[ $mode == release ]]; then
    bash "$root/tools/desktop-template.sh" linux
    bash "$root/tools/desktop-template.sh" windows
    "$root/tools/macos-template.sh"
    build_vita
    build_android
    "$importer_dir/release.sh" "$vita_base" "$android_base" "$macos_base" "$windows_base" "$linux_base"
else
    if [[ $mode == dev-set && $target == macos ]]; then
        "$root/tools/macos-template.sh"
        build_importer "$macos_base"
    elif [[ $mode == dev-set || $target == importer ]]; then
        build_importer
    fi
    case $target in
        android) build_android ;;
        vita) build_vita ;;
        mac-clone|macos) build_mac ;;
        macos-template) "$root/tools/macos-template.sh" ;;
        windows-template|linux-template) bash "$root/tools/desktop-template.sh" "${target%-template}" ;;
        all) build_vita; build_android ;;
    esac
fi
