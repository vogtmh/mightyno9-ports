# Development

Use this guide to build the game and importer from source. To play without building from source, see [README.md](README.md). Run commands from the repository root unless noted otherwise.

## Build menu

Run `./build.sh` with no arguments to choose the build mode, target, and whether to package existing game data. For scripted builds, use the same modes directly:

| Command | What it builds |
| --- | --- |
| `./build.sh dev android` | One data-free Android debug APK. Use `./build.sh dev vita` for the data-free Vita VPK. |
| `./build.sh dev importer` | A runnable importer with all cached bases supported by the host. Does not rebuild or restamp the bases. |
| `./build.sh dev macos-template` | A data-free Apple Silicon app template, with no HQ export needed. |
| `./build.sh dev windows-template` / `./build.sh dev linux-template` | A data-free portable Windows or Linux x86-64 template, built on macOS. |
| `./build.sh dev mac-clone` | The Vita-style desktop reference build with Standard assets by default. Launch it with `./run.sh`. |
| `./build.sh dev macos` | The macOS development executable with HQ assets and live desktop graphics settings. Launch it with `./run.sh macos`. |
| `./build.sh dev-set android` | A standalone importer and the selected game(s), stamped together. Choose `vita`, `mac-clone`, or `all` (Vita and Android) as needed. |
| `./build.sh dev-set macos` | The macOS development executable and the importer with a data-free Apple Silicon app template, stamped together. |
| `./build.sh release` | All five data-free bases and the three public importer archives, stamped together. Requires macOS and the [release toolchain](#release-packaging). |

Add `--with-data` to a Vita or Android development build to also make a **private** playable package from an existing export. Use `--assets DIR` to select a different export; only Android supports HQ when packaging. A `dev` package reuses the existing standalone importer without rebuilding it; use `dev-set` when the importer needs to change too. Neither mode re-exports assets. The Vita base and private VPK are in `build/vita-base/`; Android puts the base under `android/app/build/outputs/apk/` and the private APK under `android/app/build/outputs/mn9/`.

For a full local importer, first run `./build.sh dev vita` and `./build.sh dev android` if their data-free bases are missing. On Apple Silicon also run `./build.sh dev macos-template` if needed. Run `./build.sh dev windows-template` and `./build.sh dev linux-template` to add those optional local bases. Then run `./build.sh dev importer` and launch `asset-importer/target/release/mn9-asset-importer`. It prefers the Vita base in `build/vita-base/` and the Android debug base; it can also reuse the documented `build/vita-bundled/mightyno9-base.vpk.out` or the Android release base. It reports all missing bases before compiling. Use plain `cargo build --release --locked --manifest-path asset-importer/Cargo.toml` if you only need the exporter and don't have bases yet.

Each invocation generates one Europe/Berlin timestamp (`vYYYYMMDD-HHMM`, CET/CEST), used by the game and/or importer it builds. The importer displays it in the window title and with `--version`. Android uses the stamp as `versionName` and UTC epoch minutes as `versionCode`; use the scripted APK builds consistently when testing upgrades. Vita shows the stamp in-game and retains `00.65` for the system package version (`APP_VER`). The manual build commands below remain available.

## Prerequisites and game assets

- A C toolchain, Git and CMake 3.20 or newer. On macOS, install the Xcode command-line tools. The desktop game also needs SDL2, `pkg-config` and OpenGL (`brew install cmake pkgconf sdl2` on macOS).
- A current stable Rust toolchain with Cargo for the importer. On Linux, its GUI requires a working X11 or Wayland session and the file-picker portal; SteamOS users can work in Desktop Mode.
- Your own Steam installation of Mighty No. 9 (Linux, Windows or macOS data). Install optional DLC in Steam before exporting if you want it in the test build. Do not commit or distribute proprietary game files, converted data, or packages containing that data.

Build the importer, then export a complete Standard asset set. Replace the source path with your installation:

```sh
cargo build --release --locked --manifest-path asset-importer/Cargo.toml
asset-importer/target/release/mn9-asset-importer export --source '/path/to/Mighty No. 9' --out build/assets
```

`build/assets` uses the in-game `data/` layout. CMake reads it through `MN9_ASSET_DIR`; Gradle uses `mn9AssetDir`. `export --list` lists jobs; `--only JOB` can refresh one when iterating. Use a fresh full export for release testing: keep Standard and HQ (`--high-quality`) in separate folders, and use `--dlc none` with a separate export to test without DLC. See the [importer guide](asset-importer/README.md) for options and supported source layouts. The old Python/JS exporters and standalone desktop viewer are no longer part of the build.

## macOS builds

Both builds use the SDL2/OpenGL shim and the shared game loop. Arrows move; Z/X/C/V map to Cross/Circle/Square/Triangle, A/S to L/R, Enter to Start and Backspace to Select. Controller rumble is available in both builds.

**Vita reference (`mac-clone`):** `./build.sh dev mac-clone` builds `build/mac-clone/mightyno9`; `./run.sh` launches it without rebuilding. This build compiles `src/main.c` without function inlining to keep rebuilds short; the `macos`, Android and Vita builds still use inlining. Use the default Standard `build/assets` export for the 960×544 Vita reference. A separate HQ export can still be selected with `--assets` for Android-focused comparisons. If migrating an older checkout, move or copy `build/mac/user/` to `build/mac-clone/user/` to carry over saves and settings. Don't move the old CMake cache.

**Trinity beam (Convergence Radiation):** `MN9_BS13_PREVIEW=1 ./run.sh mac-clone` starts in the arena just before the sweep (mac-clone only). `MN9_BS13_PREVIEW` also takes `rush`, `spray`, `defeat` and `finale` to start at those moments of the worm fight. `ray` starts Ray's finisher. **Options → Graphics → Radiation beam** switches between Cubes and Squares while playing. `MN9_PERF_BEAM=1 ./run.sh mac-clone`, or **Performance tests → Trinity beam comparison** on Android and Vita, replays the same sweep without the beam, with Cubes, Squares, and 50% and 25% of the squares, then again in reverse order so a warming device doesn't favour the first modes. `perf/*-trinity-beam/` gets the usual `T` and `L` rows, two screenshots per replay, and an `R` row with whole-frame GPU time, beam CPU time, upload size and triangles. The simulation advances one fixed 60 Hz tick per frame, so the attack runs faster than normal above 60 fps. GPU times depend on the clock the device chose, so compare them only within a run. Vita has no GPU timer: its test runs without VSync (expect tearing), so compare the `T` and `L` frame times. It measures Cubes once, at the very end, because they may exceed the parameter buffer. Use a disposable `MN9_USER_DIR` for test runs on the Mac. Exports without the beam meshes fall back to sprites, and older exports lack the worm's wall and ground bubbles and the petal material of her two flowers: refresh `stages/colo/effects.bin`, `bs13bud.bin` and `bs13wbud.bin` with `MN9_STAGES=colo` and the importer's `export --only stages`.

**Player-facing (`macos`):** export HQ assets separately, then build and launch:

```sh
asset-importer/target/release/mn9-asset-importer export --source '/path/to/Mighty No. 9' --out build/assets-hq --high-quality
./build.sh dev macos
./run.sh macos
```

This produces `build/macos/mightyno9`. The development executable reads HQ assets from disk and uses the same [desktop graphics settings](#desktop-graphics-settings) as the packaged macOS game.

Each development build keeps separate logs, saves, and `autopilot.txt` in its `user/` directory. Reconfigure after exporting fresh assets: CMake enables asset-backed tests only when their input files are present at configure time. Desktop tests and captures don't establish Vita rendering or performance.

**Test the drag-to-install flow (Apple Silicon):** `./build.sh dev-set macos` builds the development executable using an existing HQ export and embeds the separate data-free `build/macos-template/mightyno9-base-macos.zip` in the native importer. Run `asset-importer/target/release/mn9-asset-importer` and select **macOS (Apple Silicon)**, or use the [macOS CLI command](asset-importer/README.md#create-the-macos-app). The importer runs a fresh HQ export inside the `.app`; it does not reuse the development assets. The packaged game uses `~/Library/Application Support/Mighty No. 9/`, not the development `user/` directory. Set `MN9_USER_DIR` when doing automated launch tests to isolate that data.

The macOS game icon is generated from `tools/macos-app-icon.svg`. After editing it, run `./build.sh dev macos-template` and then `./build.sh dev importer` to refresh the embedded template.

## Portable Windows and Linux

Build the templates on macOS. Both use the same SDL2 2.32.8 source tree as Android; see [Android setup](#android) for where to unpack it. Install the Windows cross-toolchain with `brew install cmake ninja mingw-w64`. For Linux, install the CLI tools with `brew install cmake ninja zig llvm pkgconf`. If LLVM tools aren’t on `PATH` or in Homebrew’s standard locations, set `MN9_LLVM_BIN_DIR` to the LLVM `bin` directory. The Linux build uses Zig directly and downloads and verifies a pinned Debian x86-64 SDK (19 MB) once, under `build/linux-sdk/`. No Docker, VM, or CI runner is needed.

```sh
./build.sh dev windows-template
./build.sh dev linux-template
./build.sh dev importer
```

The first two commands write `build/windows-template/mightyno9-base-windows.zip` and `build/linux-template/mightyno9-base-linux.zip`. They need no game export. SDL2 is statically linked; Windows needs Windows 10 or later. Linux targets glibc 2.31 or later and uses the system’s X11/GLX (including XWayland) and ALSA or PulseAudio-compatible audio. Both need an OpenGL 3.3 core driver and use the [desktop graphics settings](#desktop-graphics-settings) below.

Use the importer’s **Windows (x86-64)** or **Linux (x86-64)** target to turn a template into a [portable HQ installation](asset-importer/README.md#create-a-portable-windows-or-linux-folder). Copy the whole folder to a writable location on the target machine. USB filesystems may not preserve the Linux executable bit; if necessary, run `chmod +x mightyno9` after copying it onto the Linux machine. Quick regressions still use `build/mac-clone`; verify Windows and SteamOS behavior on the target systems before release.

## Desktop graphics settings

In the player-facing macOS, portable Windows, and portable Linux games, **Game Options → Graphics** applies **Render resolution** and **Display mode** changes live. **Fullscreen** is borderless; **Windowed** is resizable. With no saved settings or launch overrides, macOS starts in borderless fullscreen at up to 2560×1440 internally, and Windows and Linux start windowed at up to 1920×1080 internally. These options do not change the Vita reference behavior of `mac-clone`.

The internal render size fits a 16:9 image within both the active display’s pixel dimensions and the GPU’s render-target limits. The selector offers the 360p, 540p, 720p, 900p, 1080p, 1440p, and 2160p presets that fit, plus the largest supported 16:9 size. If that maximum matches a preset, it appears only once. Moving the window to a smaller display can cap the actual render size without changing the saved selection. Resizing the window on the same display changes presentation, not the internal render resolution; the image stays centered and unstretched.

Menu selections are saved in `settings.txt`. The existing command-line environment overrides take precedence at launch for that session only, without overwriting the saved preferences. Resolution overrides are still subject to the same display and GPU limits.

| Target | Render resolution override | Display mode override |
| --- | --- | --- |
| macOS | `MN9_MACOS_RESOLUTION=1080p` | `MN9_MACOS_WINDOWED=1` for Windowed, `0` for Fullscreen |
| Portable Windows and Linux | `MN9_DESKTOP_RESOLUTION=1440p` | `MN9_DESKTOP_FULLSCREEN=1` for Fullscreen, `0` for Windowed |

Resolution overrides also accept `native` for the display maximum. Set these variables in the game’s launch environment. For example, on macOS run `MN9_MACOS_RESOLUTION=1080p MN9_MACOS_WINDOWED=1 ./run.sh macos` from the repository root.

## PS Vita

Install [VitaSDK](https://vitasdk.org/) with its default packages (including `vita2d`). Set `VITASDK` to its install directory and add its `bin` to `PATH`. Logo preparation uses macOS `sips` or ImageMagick's `magick`.

```sh
cmake -S . -B build/vita-bundled -DVITA_BUILD=ON -DMN9_BUNDLE_LEVEL=ON
cmake --build build/vita-bundled --parallel
```

This configuration needs `build/assets` (or `-DMN9_ASSET_DIR=...`). It makes `build/vita-bundled/mightyno9-base.vpk.out` via the `mightyno9-base.vpk-vpk` target and then uses the importer to produce the **private** test package `build/vita-bundled/mightyno9.vpk`. With `-DMN9_BUNDLE_LEVEL=OFF` in a separate build directory, `mightyno9.vpk` is instead a **data-free** package.

All Vita builds, including releases, compile `src/main.c` with the same settings: code generation runs on all CPU cores (LTO limited to that file), and `main()` skips one slow instruction scheduling pass.

Install the private test package with VitaShell. The VPK includes the compiled shaders from `vita-ui/shaders/`; their file names contain a hash of the source. After changing a shader in `src/shaders_vita.c`, the game compiles that one on the Vita, which needs `libshacccg.suprx` in `ur0:data/`, `ur0:data/external/` or `ux0:data/mn9vita/`. Before a release, copy the new file from `ux0:data/mn9vita/shaders/` to `vita-ui/shaders/` and delete the old one. Check `log.txt` for shader fallbacks; they are logged even with the diagnostic log off. External data in `ux0:data/mn9vita/` can override packaged files: check for stale loose assets when validating a bundled build. Back up saves before replacing or clearing anything. The game stores saves, settings, `log.txt`, and its `perf/` and `stuck/` diagnostics in that directory.

## Android

1. Install JDK 17 and set `JAVA_HOME`. Install the Android SDK (Android Studio or the command-line tools) and run:

   ```sh
   sdkmanager 'platforms;android-35' 'build-tools;36.0.0' 'ndk;28.2.13676358' 'cmake;3.22.1' 'platform-tools'
   ```

2. Unpack SDL2 2.32.8 into the gitignored `third_party/SDL2-2.32.8` directory (Gradle uses both its native sources and Java glue):

   ```sh
   curl -fL https://github.com/libsdl-org/SDL/releases/download/release-2.32.8/SDL2-2.32.8.tar.gz | tar -xz -C third_party
   ```

3. Set `sdk.dir=/absolute/path/to/Android/sdk` in the gitignored `android/local.properties`. Add `mn9.cargo=/absolute/path/to/cargo` if Cargo is not on Gradle's `PATH`. The Gradle wrapper downloads its Gradle version on the first build.

```sh
cd android
./gradlew assembleDebug
./gradlew packDebugWithData
adb install -r app/build/outputs/mn9/mightyno9-debug.apk
```

`assembleDebug` builds the APK without game data. `packDebugWithData` imports from `build/assets` via `android/gradle.properties`; pass `-Pmn9AssetDir=/absolute/path/to/another/export` to use another set, such as a separate HQ export. Arm64 and API 29+ are the release target. `-Pmn9Abis=armeabi-v7a` is for testing only.

Gradle's base APK and the importer's playable APK are signed with different keys. Keep using the same importer key for updates. If Android rejects an update due to a signature mismatch, back up the existing app files **before** uninstalling it. Game saves, `settings.txt`, `log.txt` and `autopilot.txt` are in `/sdcard/Android/data/org.mn9port.mightyno9/files/`; live logs are available via `adb logcat -s mn9`.

### Retroid development deployment

From the repository root, run:

```sh
./tools/deploy-retroid.sh
```

This builds a private debug APK from `build/assets-hq` and installs it on the sole authorized Retroid reported by `adb devices -l`. Pass `--serial SERIAL` to choose between multiple Retroids or `--assets HQ_DIR` to use a different HQ export. The script checks the HQ marker in both the export and the packaged APK, and uses `adb install -r` to retain app data. General Android, Vita, and Mac build defaults are unchanged.

The script uses the existing export and standalone release importer; it does not refresh either. After importer or asset changes, rebuild the importer and refresh the HQ export with `--high-quality` before deploying. The Trinity beam needs an updated `stages/colo/effects.bin`; older exports keep the sprite effect.

## Release packaging

On macOS, set up VitaSDK, Android (including JDK 17), and the [portable desktop toolchains](#portable-windows-and-linux) as above, plus `zig`, `cargo-zigbuild`, a standalone SDL2 with an `arm64` slice, and the Rust targets below. Set `SDL2_PREFIX` if SDL2 isn't in Homebrew's standard `opt/sdl2` location. The bundled game's minimum macOS version is set by the SDL2 dylib; with the current Homebrew SDL2 build it is macOS 15.0. `build.sh` builds all five data-free bases without requiring a game asset export or the `build/vita-bundled` configuration:

```sh
rustup target add aarch64-apple-darwin x86_64-apple-darwin x86_64-unknown-linux-gnu x86_64-pc-windows-gnu
./build.sh release
```

[`asset-importer/release.sh`](asset-importer/release.sh) embeds the Vita, Android, Windows, and Linux bases in all three importer archives, plus the macOS game template in the Apple Silicon slice only. Output under `dist/importer-<build-id>/` includes the universal macOS app archive, the Linux x86-64 importer archive (glibc 2.28+), the Windows x86-64 importer ZIP, and `SHA256SUMS.txt`. Publish the importer archives and checksums, **not** any locally generated game packages containing converted data. An importer without embedded bases can take `--base` or use a matching template beside its executable. Record the shared build ID from the game title screen or importer in QA reports.

## Validation and technical reference

```sh
cmake --build build/mac-clone --parallel
ctest --test-dir build/mac-clone --output-on-failure
cargo test --locked --manifest-path asset-importer/Cargo.toml
node tools/check_translations.js --self-test
node tools/check_translations.js build/assets --all-available --include-assets
```

Run `--include-assets` against a fresh Standard export: the checker can't read HQ frontend metadata. The report flags missing catalogue keys, not confirmed translation defects or layout issues.

On devices, tap the title's build ID to expose **Options → Cheats → Performance tests**. **Overall game** contains cross-stage suites, including **Whole-game performance test** (a route through every stage, see below) and **Full performance sweep** (campaign hotspots, animated lab/stage-select, then baseline boss cards). **Stages** contains the whole-stage routes (Ray and Colosseum), the Colosseum effects test and the hotspot tests, which sample the known heavy spots of City, Radio Tower, Oil Refinery, Power Plant, Mine, Water Works, Highway and Military Base. **Stage-specific** contains folders for tests of a single situation, boss or comparison (Power Plant, Prison, Robot Factory, Ray and Colosseum). Use default graphics settings for comparable runs. Start/Circle aborts; the sweep explicitly skips absent Ray DLC. Its `perf/*-sweep/` folder contains the stage/menu trace (including `D` load-to-ready times) and `boss-cards.tsv`.

**Stage loading time test** (**Overall game**): Loads every stage twice from the stage select, one after the other, and measures from the selection until the first frame is drawn. The report in `perf/*-stage-times/` holds, in ms:

- `T`: a load's total, split by kind of work: finding and opening files, card reads, LZ4 unpacking, textures (including swizzling), GPU memory, sound decoding, writing `log.txt`, and `other_cpu` (parsing, geometry, shaders, freeing), plus the file count, sizes and read speed.
- `P`: the same split for each phase, such as `level`, `effects` or `setup`.
- `F`: each file read whole, with its size on the card and unpacked and its read and unpack times.

The kinds of a row add up to its total, and a stage's phases add up to its `T` row. A run is complete when it ends in `# Result: done`; the summary above it averages all loads. The first load of a session can include one-time work, so compare both rounds. The loading spinner's own thread is not booked separately. Mac-clone: `MN9_STAGE_TIME_TEST=1`; it shows that the test works, but its times say nothing about the Vita. The **Stage load stress test** next to it watches memory over 78 loads (72 without the Ray DLC) and records only a total time.

**Ray sewer water comparison:** Use this for reflection or compositing changes, not for attack timing. The dedicated test goes straight to the second encounter, running `ray_mb2_ripple` and `ray_mb2_reflection` from the same trigger and skipping the intro. Only the ripple pass runs without Ray reflection assets (missing from Standard exports made with `--no-ray-reflection`). The sewer-dog sample runs only in the full performance sweep. Each pass takes a screenshot one second into the fight. The reflection pass also saves `*_ray_mb2_capture.bmp` (the raw offscreen target) and `*_ray_mb2_receiver.bmp` (the stock receiver drawn with white instead of the capture on Vita). The two primary passes sample eight seconds of combat. Vita then runs two two-second comparisons: `ray_mb2_stock_copy` uses the undistorted stock texture draw, and `ray_mb2_stock_no_depth` repeats it without depth testing on the receiver. Neither comparison changes gameplay. Image readback, file writes and probe frames are excluded from timing. Compare the BMPs, the `L` frame-interval rows, and the `W` draw counts in `perf/*-ray/`: ripple should have zero reflection draws, and the default reflection pass should draw on every measured frame. Draw counts alone do not prove the water is visible.

**Ray whole-stage performance test:** This separate entry runs Beck through 20 live samples (~5 minutes), covering the opening, both warehouse states and the unskipped drop, each streamed section from `Lv00` to `Lv13`, all three fights, the ladder, and Mission Clear. It places Beck at traversal landmarks and runs the normal scene transitions; the test advances the battles at the end of their windows instead of waiting for a player clear. It runs with reflections on, requires the reflection assets, and does not update progress or saves. Use default graphics settings. Start/Circle aborts. Check the `T` results, `L` frame-interval percentiles and `W` reflection-frame counts in `perf/*-ray-route/`. Long or uncapped runs that exceed the interval buffer mark the capped `L` samples. Scripted transitions may extend their windows; a missing event is reported as `event_not_seen`, and a failed transition stops the run instead of timing a later encounter in the wrong state. On mac-clone, run `MN9_PERF_RAY_ROUTE=1 ./run.sh mac-clone` with refreshed assets for a functional check, not a Vita timing comparison.

Every test writes into its own folder, `perf/<date>-<time>-<test>/`, even if it has a single report. The report is named after the build and the start time.

**Engine intro:** the video between the loading screen and the title. Any button, key or tap skips it. Runs with an `autopilot.txt` leave it out, as do performance and loading tests; `MN9_ENGINE_INTRO=1` or `0` overrides that. The importer contains the three versions from `vita-ui/engine-intro/` and adds one to each package: 960×544 H.264 for the Vita's hardware decoder (`engine-intro.mp4`), and MPEG-1 for the others, 1080p60 with HQ data (`engine-intro-hq.mpg`) or 960×544 at 30 fps (`engine-intro.mpg`). The data-free bases don't have it. Rebuild the importer after replacing the three videos. The master is `vita-ui/light-engine-master.mp4`. The three Mighty Light Engine videos were encoded directly from the uncompressed 16-bit RGB render, not from the MP4. The 30 fps versions use a 960×540 image with two black rows above and below. `tools/encode-engine-intro.sh [MASTER] [OUTPUT_DIR]` converts a master to all three formats in `build/engine-intro/`; it doesn't touch the current versions unless you pass their folder.

**Diagnostic log** (**Options → General**, off by default; `diagnostic_log=1` in `settings.txt`): Off, `log.txt` holds only the version, the start time, and errors and fallbacks (`elog`), and the performance overlay only displays. On, `log.txt` gets everything (`vlog`), which adds about 1.2 s per stage load on Vita, and every overlay mode but Off writes a trace to `perf/`. The overlay's **Log** mode is only offered with the log on. Performance tests write their reports either way and switch the full log on while they run; earlier lines are missing from their `log.txt` if the option was off. The stage loading time test follows the option, so it measures what players get.

Performance tests run as if the performance overlay were set to Off, including its background sampling and logging. The setting itself is kept and applies again afterwards.

**Whole-game performance test:** The Colosseum's kind of test for every stage in order, then the lab and stage select. The Colosseum and Ray run their own routes. Every other stage gets up to 16 traversal landmarks, its scripted hotspots (City's road collapses, the ice column in Water Works, the Mine's drills, the Military Base conveyors, Radio Tower's carrier and crash, and the Power Plant generator), then its boss without skipping anything: intro, encounter card, fight, fight at half health, finisher and Mission Clear. `PERF_GAME_SPACING` in [`src/perf_game.h`](src/perf_game.h) sets the stretch each landmark stands for; the game picks its busiest standing spot from the enemy placements, restart points and collision, so a landmark's name is its position (`mine_y14272_z6528`). Beck walks to and fro there without attacking, and the test ends the fights itself: a landmark covers its surroundings, not every jump between two of them.

It uses the base renderer with your current graphics settings, takes no screenshots, and doesn't change progress or saves. A stage that fails to load or loses a boss phase is marked and the next one starts. Ray is skipped without the DLC. Start/Circle aborts. Allow about 45 minutes, plus loading on slower devices. Read `perf/*-whole-game/`:

- `SUM` summarizes each stage, then `whole_game`: zones, frames, p50/p95/p99 and maximum intervals, the share over 17.5 ms, and the zone with the worst p95. Start here.
- `<stage>_between` (and `whole_game_between`) is the same summary for the frames outside the samples: placement, settling and the approach to a scene. Slow frames there can come from the test moving Beck, so check them in normal play. `U` has them per zone, named after the zone that follows.
- City's third road collapse and Pyrogen's defeat scene are measured again without bloom, effects and dynamic lights, and at a quarter of the pixels. Their `T` rows name the variant, their `L` rows end in it (`oilrefinery_boss_defeat_no_fx`), and `SUM` leaves them out.
- `L` has the same percentiles for each zone, `T` the frame phases and workload, `N`/`Y` the effect pools, and `D` a stage's load time in ms.
- `# whole game: done` at the end means every sample arrived. After `finished with failures`, look for `event_not_seen`, `timeout` or `# FAIL`.

On mac-clone, run `SDL_AUDIODRIVER=dummy MN9_PERF_GAME=1 ./run.sh mac-clone` with a disposable `MN9_USER_DIR`. `MN9_PERF_GAME=mine` (a stage's folder name as in the `D` rows) runs one stage. This checks the test and the stages; use the Vita for timings. The full performance sweep remains the shorter check of the known hotspots.

**Colosseum whole-stage performance test:** This runs Beck from aerial insertion through Mission Clear. It samples the opening battle, several moving-block landmarks, the live lift descent and both stops, three wind gaps, and the upper approach. Trinity's intro, encounter card, Cloud, handoff, Wurm, radiation, finisher, and reveal are separate samples. The test places Beck at traversal landmarks and scripts boss progression between windows; it does not play every jump or update progress or saves. The three `colo_arena_*` passes use the same camera before triggering Trinity, with Full, Simple, and Off bloom. The other passes use your current graphics settings and leave VSync unchanged. Use default settings for Vita comparisons; Start/Circle aborts.

Read `perf/*-colo-route/`: `T` gives frame-phase costs and workload, `L` gives p50/p95/p99 intervals and the share over 17.5 ms, and `V` gives the last sampled frame's scene dimensions, scene-target and bloom paths, and how many frames used the encounter policy. Use only a run ending in `T done`; a missing or lost phase stops the run and logs its position and state. No screenshots are taken. Uncapped or high-refresh runs may cap the `L` interval buffer; `T` still covers the full window.

**Colosseum effects test:** Use this for missing effects, not for timings. Beck follows the whole-stage route and attacks in the opening battle, at the landmarks (including Y49298/Z768), on the lift, in the empty arena and against Trinity. He cycles through Pyro's blast, Aviator's held and thrown propeller and the other forms except Seismic. `fx_retry_49298` records a checkpoint during the attacks and returns to it. Fixed-length attack zones end with three quiet seconds. The test uses unlimited ammo and all forms, and doesn't save. Read `perf/*-colo-effects/`:

- `M` compares blasts and holds with those that got a slot (`spawned`) and those that were drawn, and gives the blade's top speed.
- `N` gives the peak slots of the three pools, dropped and replaced spawns, and peak effect vertices.
- `Y` names the zone's first spawn that found a full pool (`gameplay`, `ambient`, `scripted`) or undrawn blast or wind (`vertices`), and what used the slots or vertices at that moment.
- `O` lists the gameplay effects still alive at the end of the zone and their distance from Beck. `owned` 0 with an age of 10 s or more counts as a leak. A lost handle can go unnoticed if an equal number happens to be stored elsewhere.

`T done` only means that the route finished; the verdict is in `# Effects result`. Mac-clone: `SDL_AUDIODRIVER=dummy MN9_PERF_COLO_EFFECTS=1 ./run.sh mac-clone` with a disposable `MN9_USER_DIR`. Slots and vertex budgets match the Vita, so the Mac run is valid for finding causes.

Every stage performance test writes `N` rows, and a `Y` row when a spawn finds its pool full. In normal play, including Release builds, a full pool writes an `effect pool full` line to `log.txt` at most once a minute, if the diagnostic log is on.

Vita gameplay renders Trinity's encounter with color grading and simple bloom, from the boss-card zoom until the final reveal/finisher sequence. Everything runs at native resolution. During the card, the room is a picture drawn from the resting camera while Trinity poses, with the pulsing lights as separate layers. Without memory or shaders for it, the card's scene falls back to 720×408; `V` shows which one ran. Bloom Off in Graphics still turns it off. The lift shaft and the updrafts (Y 31385 to 46000, `colosseum_simple_bloom`) also use simple bloom in place of Full. The rest of the traversal, the ending, and the standalone A/B tests keep their existing render settings. For a functional check of the Vita gameplay policy, run `SDL_AUDIODRIVER=dummy MN9_TRINITY_VITA_RENDER=1 MN9_PERF_COLO_ROUTE=1 ./run.sh mac-clone` with a disposable `MN9_USER_DIR`. Use Vita, not the Mac clone, for timings.

**Trinity card comparison:** Replays Beck's encounter card at native resolution with Full (`base`), Off (`no_bloom`), and Simple bloom (`simple_bloom`), and at 720×408 with Full (`reduced_scene`), Simple (`reduced_simple`), and Off (`reduced_no_bloom`). Two native Simple passes isolate her materials: `no_boss` omits Trinity and `old_material` draws her with the general program and the old draw order; compare both with `simple_bloom`. `still_room` is the Vita gameplay card: native Simple bloom with the room as a picture. The native `no_movie` and `no_room` passes retain Full bloom and are diagnostic only. The runner requires foreground Cloud draws (none in `no_boss`) and verifies the bloom and target path; bloom Off retains grading. In `perf/*-trinity-card/`, compare `C` rows by `movie_tick` and use `B` for whole-card interval summaries. Require `# result: done`. This does not replace the baseline-only Colosseum card in the campaign sweep. Mac-clone: `SDL_AUDIODRIVER=dummy MN9_PERF_TRINITY_CARD=1 ./run.sh mac-clone`; add `MN9_PERF_TRINITY_CARD_SHOTS=1` for up to four captures per pass at about the same movie ticks (visual comparison only).

**Colosseum arena comparison:** Four six-second windows at the same camera before Trinity triggers, with bloom Off: grading target, direct rendering without grading/composite, grading target with per-batch instead of per-pixel backdrop fog, then the original grading target again to check repeatability. The probe leaves geometry and the separate glowing wall material in place. In `perf/*-colo-arena/`, compare `L` interval summaries and check `V` for the active scene target and backdrop draw counts. Require `T done`. Use the whole-stage route to track Cloud and handoff once a change shows a gain here; the empty-arena pass doesn't establish combat gains. Mac-clone: `MN9_PERF_COLO_ARENA=1 ./run.sh mac-clone`. Both diagnostics preserve VSync and saves; Start/Circle aborts. Use a disposable `MN9_USER_DIR` for Mac runs and Vita for timings.

**Trinity fight comparison:** Starts at Cloud's combat-ready pose, measures 720 Cloud frames, then runs the full Cloud-to-Wurm handoff. Replays that sequence with the native grading target and Full, Simple, and Off bloom, then at 720×408 with bloom Off, and finally native Simple again with the general Trinity material, CPU-expanded Xels and effect meshes, separate glow overlays and the general wall program (`simple_old`). Compare `simple` with `simple_old` for the combined gain. These passes bypass the Vita gameplay policy. Simulation advances one 60 Hz tick per frame, but the reported intervals are real. In `perf/*-trinity-fight/`, compare `L` within each phase; `V` gives the active grading target, bloom, and scene dimensions. Check that the sample counts match across modes and require `T done`. Keep VSync on; no captures or saves are written and Start/Circle aborts. Mac-clone: `SDL_AUDIODRIVER=dummy MN9_PERF_TRINITY_FIGHT=1 ./run.sh mac-clone` with a disposable `MN9_USER_DIR`. For a visual comparison only, add `MN9_PERF_TRINITY_FIGHT_SHOTS=1` to capture matching Cloud and handoff ticks in the native Full and 720×408 Off passes.

**Trinity workload comparison** (**Stage-specific → Colosseum**): Fifteen 720-tick combat replays at a locked arena camera, 960×544 with color grading and simple bloom. Compare Cloud's baseline with each scenery group removed in turn, then compare body, boss FX, and the room's squared bubbles (`bs13_back`) against a separate baseline for each form. Scenery omissions leave the bubbles on. The body probe keeps pose and skin preparation, sockets and collision. The boss FX and bubble probes keep simulation and unrelated effects: draw-only omissions still build and upload the tagged vertices; build omissions skip those vertices before the render builder. The Wurm samples start at its combat-ready pose at full health; use the separate beam test for radiation.

Scenery groups use the Standard export's geometry: the background is sky, the two known far backdrops and static batches wholly behind the play plane; the foreground is static geometry wholly on its camera side; the playground is the seven named moving floor blocks. Mixed-depth scenery stays in `other`. These are conservative groups, not authored layers. `perf/*-trinity-parts/` records `L` frame intervals, `V` render flags, and `G` totals (visible batches after filtering, omitted batches, boss model submissions, boss and bubble vertices built and kept, and frames with the bubble emitter alive). Require `T done`; use changes in `L` as marginal costs, not additive per-pass GPU timings. No screenshots or saves are written. Mac-clone: `SDL_AUDIODRIVER=dummy MN9_PERF_TRINITY_PARTS=1 ./run.sh mac-clone` with a disposable `MN9_USER_DIR`.

**Trinity Cloud FX profile** (**Stage-specific → Colosseum**): Two 720-tick Cloud replays with the same locked camera and render settings as the workload comparison. Xel meshes are instanced, as in gameplay. No effects are hidden or changed. The first replay only times the whole scene FX build and the CPU upload work (`memcpy` and buffer dirty/flush); the second additionally times Cloud's visited emitters. `U` rows give summed CPU microseconds and scene FX vertex counts for on-time/slow frames (slow means over 17.5 ms) and windows of 60 ticks. `E` ranks each named system's mesh and sprite/ribbon work by total build time on slow frames, with all-frame totals included. Vertex limits are estimates for visited emitters that ran out of vertex space, not a count of all culled or dropped work. Emitter times exclude shared work like culling, and the upload timer is not a GPU transfer or draw timer.

Use the first replay's `L` and `U` as the coarse baseline; emitter timers add overhead to the second pass. `I` should show zero replay count mismatches and matching profiled/counted boss vertices. If counts diverge, don't use the replays to estimate profiling overhead. In `perf/*-trinity-cloud-fx/`, also check `V` and `T done`. Keep VSync on; Start/Circle aborts. No screenshots or saves are written. Mac-clone: `SDL_AUDIODRIVER=dummy MN9_PERF_TRINITY_CLOUD_FX=1 ./run.sh mac-clone` with a disposable `MN9_USER_DIR`.

**Trinity Cloud instancing comparison** (**Stage-specific → Colosseum**): Two matching 720-tick Cloud replays at 960×544 with grading and simple bloom: `bs13_piece`, `bs13_emission` and `bs13_piece_omen` meshes expanded on the CPU, then instanced as in gameplay. Instancing retains the original mesh indices, material, draw order, and virtual vertex budget, and leaves the stock camera-facing specks and sprite emitters unchanged. Only the instanced mesh data changes: static geometry stays resident and one transform/color record is copied per particle. Without the shaders or memory, gameplay keeps the CPU expansion. `Z` checks ordered logical FX draw counts, successfully submitted instance draws and indices, and physical FX upload bytes. Require zero mismatches and bad submission frames, identical `target_indices` in both passes, full instanced coverage on the second pass, and `T done`. `U` timing sums cover CPU build and upload; its vertex counts remain logical.

Vita: keep VSync on and collect `perf/*-trinity-cloud-instancing/`. Mac-clone visual check: `SDL_AUDIODRIVER=dummy MN9_PERF_TRINITY_CLOUD_INSTANCING=1 MN9_PERF_TRINITY_INSTANCING_SHOTS=1 ./run.sh mac-clone` with a disposable `MN9_USER_DIR`. The optional screenshots capture both replays at measured ticks 240, 360, and 450. Omit the shots flag for timing runs. Start/Circle aborts; neither replay saves progress.

**Trinity worm bubble comparison** (**Stage-specific → Colosseum**): Four identical 720-tick Wurm replays at 960×544 with grading and simple bloom. The bubbles at her base and at her shots' impacts (`bs13_root`, `bs13_permeate`) are drawn as cubes (`full`), as squares (`reduced`), not at all (`none`), and as cubes again (`repeat`). Everything else is the same, including particle simulation, building and upload. `none` shows the most that a cheaper way of drawing them could save; the difference between `full` and `repeat` is the noise. Vita runs without VSync during this test, so compare `mean_ms` and `gpu_wait` in `T` and the intervals in `L`, not the frame rate of normal play. `Z` counts the instances drawn as cubes, as squares, and left out. Require `T done`. Normal play uses the squares on Vita and the cubes elsewhere; with the game closed, `trinity_bubbles=0` or `1` in `settings.txt` changes that. The other Trinity replays always use the cubes, but the whole-stage and effects tests follow the setting. Mac-clone: `SDL_AUDIODRIVER=dummy MN9_PERF_TRINITY_BUBBLES=1 ./run.sh mac-clone` with a disposable `MN9_USER_DIR`; add `MN9_PERF_TRINITY_BUBBLES_SHOTS=1` for captures every 40 ticks (visual comparison only).

**Ray floor laser comparison:** Use this for the downward `AirRay` shot in the sewer and final arenas. Standard gameplay renders the wave and downward impact meshes at half resolution by default, using the same particle shader but evaluating level and actor depth at the reduced resolution. Compositing can soften edges. The warning/firing beam, sewer splash, and other effects stay at full resolution. With the game closed, set `ray_wave_divisor=1` (full), `2` (half), or `4` (quarter) in `settings.txt` (`ux0:data/mn9vita/settings.txt` on Vita) to change gameplay without reinstalling. The device comparison runs every pass at quarter resolution regardless of this setting.

The sewer (`ray_laser_mb2`) runs baseline, shell only, reflection reuse only, and both (`_base`, `_shell`, `_reflection`, `_both`). Final EX (`ray_laser_final`) runs baseline and shell only; there are no reflections there. Shell mode keeps one authored mesh per wave without changing its sprites, splash, or hitboxes. Normal play on Vita and mac-clone uses shell mode only in the sewer; standalone macOS and Android retain the original meshes. The comparison overrides the gameplay policy to preserve the stock baselines. Reflection reuse remains test-only: it captures on alternating measured ticks, reprojects the previous capture on the intervening ticks, and still draws the rippling water every tick. The runner scripts the attack setup and measures 156 ticks from launch at a fixed 60 Hz simulation step in every pass.

In `perf/*-ray-laser/`, `A` reports real frame timing, built beam/impact and wave vertex counts, wave mesh vertices submitted at reduced resolution, and shell/reuse/capture/receiver flags per tick. `L` summarizes frame intervals. `W` counts water receiver frames and `K` counts fresh captures: expect `W=156` in all four sewer passes and `K=156/156/78/78` in order, and zero for both in Final EX. Reject samples with an invalid-test marker or a missing `T done`. Use default graphics settings and an export with Ray reflection data. `MN9_PERF_RAY_LASER=1 ./run.sh mac-clone` is for functional checks only; measure performance on Vita. This test does not update saves. Start/Circle aborts.

For Mac workload profiling, run `MN9_PERF_RAY_WORK=1 MN9_PERF_RAY_LASER=1 ./run.sh mac-clone`. The `J` rows report successful draw submissions and triangles for the wave and impact meshes, reduced-target clear/depth, composite, and reflection capture (not the water receiver). `active_ticks` counts ticks with draws in that pass. Counts are totals over the window; `peak_*` gives the highest per-tick value. Wave and impact samples come from `GL_SAMPLES_PASSED`, so overlapping draws can count the same sample repeatedly and transparent pixels can still count. These are not shader invocations, GPU time, or unique visible pixels. `-` means no complete set of sample queries for that pass. `gpu_ms` is the summed desktop GL elapsed-query time for its scopes, when supported; it is not Vita GPU time. Results are collected after each window; don't compare the instrumented run's frame timings with Vita timings.

On Mac, add `MN9_PERF_RAY_RESOLUTION=1` to `MN9_PERF_RAY_LASER=1` to run the legacy full/half/quarter suite in both arenas. Setting `MN9_PERF_RAY_PROBE` to `base`, `shell`, `material`, `tails`, or `reflection` also selects that suite and enables `J` logging. `shell` keeps one authored shell per wave with the original shader; `material` keeps the original meshes and samples an atlas that combines the lamp and electrical field; `tails` keeps the newest wave stock and gives older waves one shell and the atlas. `reflection` uses the same alternating capture and reprojection as the device comparison. These probes do not affect normal play or Vita.

**Ray Final EX stock test:** Use this for the transformation and general EX combat, not the floor laser A/B. The stock test and whole-stage route inject the half-health absorb contact and let the normal damage reaction enter EX. In `perf/*-ray-ex/`, the `_transform` rows time the transformation, and the other rows time the following 900 combat frames. `L` gives frame intervals, `T` gives mean GPU wait, and `X` gives interval FPS and screen/dash batch counts. The older monitor/dash comparison is no longer a Vita menu entry; on mac-clone, `MN9_PERF_RAY_EX=compare ./run.sh mac-clone` still runs all four diagnostic passes, and `MN9_PERF_RAY_EX=1` runs stock. These tests do not update saves.

Vita gameplay and the reflection test use one 256×256 GXM capture per frame across both the foreground water and the water under the bridge. On Vita the capture runs in its own GXM context and finishes before the display context can sample the texture. Two targets alternate so capture cannot overwrite the one still being sampled by the previous frame. Normal play enables reflections when the level contains reflection data; the general performance sweep uses animated ripple. The projected receiver uses the stock texture programs and world-space waves to distort its sampling UVs; it draws after the other blended level layers, with depth testing and no depth writes. It does not use the HQ scene color/depth shader. If the wave mesh does not fit the draw pool it uses the undistorted stock copy; if capture or submission fails it falls back to animated ripple. Standard mac-clone uses the same stock path by default when the Ray level includes reflection data; older exports still use animated ripple. To exercise the four stock test passes on mac-clone, run with refreshed Standard reflection assets and `MN9_TMP_PERF=12`. This checks projection, sampling and composition through the GL shim, not native GXM behavior or Vita frame pacing.

**Vita Ray checkpoint diagnostic:** Enable the Debug overlay, leave `TRI blend:-`, and use **Next checkpoint** before the first fight. The default is `Reflection`. Once in the sewer, hold **L + Select** and tap **Up** to cycle `Reflection → Ripple → Capture only → Receiver only → Copy → Reflection`. Capture only renders the offscreen view but leaves ripples on the water. Receiver only projects the wave mesh with a white texture, without an offscreen pass. Copy samples the capture without wave distortion. The mode resets when leaving Ray, does not change saves, and does not affect the MB2 performance test. `Ray diagnostic` lines in `log.txt` record the requested mode, submissions and fragment completion for its first frame.

**Power Plant bloom test** is the short generator comparison. It runs `generator_70700` and `fire_70700` with `base` (normal gameplay; no traversal bloom on Vita), `target_only` (offscreen scene target, no bloom), `full_bloom`, and `simple_bloom` (four-tap extract, no blur). These overrides do not change the saved Bloom setting. Each `T` row is followed by its `L` frame-interval summary and `V` renderer flags; the BMPs in `perf/*-powerplant-bloom/` show the visual differences. On the mac-clone, launch it with `MN9_PERF_POWER_PLANT_BLOOM=1 ./run.sh`.

Capture the build ID, device, import settings and logs alongside any benchmark. The sweep does not replace a playthrough or manual title, pause, or visual checks.

The other live hotspots (including the Military Base conveyors and Battalion's main gun) use the base renderer only and do not freeze or take a screenshot. Their `L` rows report frame intervals measured at the end of successive presents, with p95/p99, maximum, and the share over 17.5 ms. `event_not_seen` means the intended action did not run in the measurement window, not a performance pass. Compare `conveyors_63760` with `conveyors_overlay_63760` to measure the Performance overlay at identical placement and duration without changing the saved overlay setting. The Military Base `checkpoint_restart` scenario captures an in-memory checkpoint, moves Beck away, then reports restart request to first controllable presentation in a `Q` row. It does not write a save or include the pause-menu navigation in the measurement.

- [Android and desktop internals](docs/android-port.md): shim contracts, renderer and lifecycle.
- [Port design choices](docs/port-design-choices.md): deliberate changes versus fidelity gaps.
- [Stage notes](docs/stage-notes.md), [campaign cinematics](docs/campaign-cinematics.md) and [EX Mode](docs/ex-challenge-research.md): source and behavior notes.
- `tools/inspect_package.js`, `tools/disasm_script.js` and `tools/extract_material_shaders.js` are research tools, not part of the export/build pipeline.
