# Mighty No. 9 Asset Importer

The importer converts files from your own Steam installation and adds them to a data-free Vita VPK, Android APK, Apple Silicon macOS app, or portable Windows or Linux game. Linux, macOS and Windows game files are accepted. It does not modify the source game files or the base package.

- **Bundled release importer:** the universal macOS app, Linux x86-64 archive and Windows x86-64 ZIP embed the data-free Vita, Android, Windows and Linux bases. The Apple Silicon slice of the importer also embeds the macOS game template. Players create playable packages locally from their original game files. See [release packaging](../DEVELOPMENT.md#release-packaging) to build the distribution.
- **Local importer with bases:** run `./build.sh dev importer` from the repository root. It embeds the existing Vita and Android bases, plus the macOS app template on Apple Silicon and the portable Windows and Linux templates if they have been built. It reports any missing bases and how to build them, without rebuilding existing ones.
- **Standalone importer:** a normal `cargo build --release` embeds no bases. Asset-only export still works; to package the game, put `mightyno9-base.vpk`, `mightyno9-base.apk`, `mightyno9-base-macos.zip`, `mightyno9-base-windows.zip`, or `mightyno9-base-linux.zip` beside the executable, or pass `--base` to the corresponding command. Rust 1.89 or newer is needed to build, not to run. Linux builds use system display/OpenGL libraries (Wayland/X11) and the XDG folder-picker portal; they are not static binaries.

See [DEVELOPMENT.md](../DEVELOPMENT.md) for game builds and [Android setup](../DEVELOPMENT.md#android). The commands here operate on already-built bases.

## Usage

Run `./mn9-asset-importer` to open the GUI (on SteamOS, in Desktop Mode). It searches common Steam locations, shows the detected game platform and DLC, and lets you pick a different folder. If multiple bases are available, **Build for** selects the target. Otherwise the importer uses the available base. The guided CLI offers the same package choices.

```sh
./mn9-asset-importer --cli
./mn9-asset-importer --cli --command
./mn9-asset-importer --cli --download
./mn9-asset-importer --source "/path/to/Mighty No. 9"
./mn9-asset-importer --steam-root "/path/to/Steam"
```

`--cli --command` prints download instructions; `--cli --source PATH` checks a folder without contacting Steam. GUI `--source PATH` opens and checks that folder. Paths entered at interactive prompts are literal, without shell quotes or `~` expansion. Success exits 0; errors or cancellation exit 1.

### Steam sources

Discovery checks native/Flatpak and `XDG_DATA_HOME` Steam roots, and `~/Library/Application Support/Steam` on macOS, for `steamapps/common/Mighty No. 9` and depot `app_314710/depot_314717` under `steamapps/content` (including the Linux `ubuntu12_32` path). On Windows it checks Steam’s registry location, common install paths, and configured Steam libraries. Use Browse or `--source` if it doesn’t find your library. A folder containing both Linux and Windows packages uses Linux. For macOS, the root, `MN9Game.app`, or a folder inside it down to `CookedMac` is accepted; DLC lives beside the app. Windows source differences can affect title music, tip text, collision and baked L1/R1 vs LB/RB art.

The download guide requests the Console tab in an already running Steam client (native or Flatpak). Paste the printed command yourself and confirm only after Steam reports completion. It downloads a pinned Linux **base-game** depot alongside the installed game, not over it, and does not add DLC. Steam handles login and ownership; the importer never starts, restarts or shuts it down.

Validation checks anchor packages, nonempty texture caches, English tip localization for Linux/macOS, and readable UE3 version-869/licensee-0 headers of base UPKs found. It is not a full manifest or payload check; missing non-anchor packages or damaged data may still pass. DLC registration detection alone does not establish that the DLC is complete.

## Create the macOS app

On an Apple Silicon Mac, choose **macOS (Apple Silicon)**, select your languages, and click **Create**. The importer exports High Quality assets into a **Mighty No. 9 - Install** folder in Downloads and opens it in Finder. Drag **Mighty No. 9.app** onto the **Applications** shortcut. If an install folder already exists, the importer uses a numbered name rather than replacing it. After copying the app to Applications, you can delete the install folder in Downloads.

The app includes SDL2 and doesn't require Homebrew or Xcode. The importer uses the system `codesign` to ad-hoc sign SDL2 and the finished app, then verifies the signature. This is for local installation, not notarized redistribution. Replacing the app in Applications keeps your local data in `~/Library/Application Support/Mighty No. 9/`. A typical HQ app with DLC takes about 4 GB: the port stores converted runtime data, including large uncompressed character textures and UI images, instead of the original compressed packages. Leave room for both the app and the copy Finder makes during installation.

The equivalent command creates the folder without opening Finder. The output's parent must exist and `--out` must name a new folder:

```sh
./mn9-asset-importer macos --source "/path/to/Mighty No. 9" --out "Mighty No. 9 - Install"
```

Use `--base mightyno9-base-macos.zip` if the template isn't bundled or next to the executable. The macOS game has no Intel build; running the universal importer with its Intel slice still supports Vita and Android.

## Create a portable Windows or Linux folder

Choose **Windows (x86-64)** or **Linux (x86-64)**, select your languages, and click **Create**. Either folder can be generated from any supported importer host. Run `mightyno9.exe` on Windows or `mightyno9` on Linux. On Steam Deck, add `mightyno9` as a non-Steam game from Desktop Mode to launch it from Gaming Mode. Use the included `mightyno9.png` as the shortcut icon in Steam’s properties. If the Linux executable was created on Windows or copied without its executable bit, run `chmod +x mightyno9` before launching.

If the selected Steam game files include the original Windows `MN9Game.exe`, the importer copies its icon into `mightyno9.exe` without changing the source or template. Imports without the original icon keep the template’s default appearance.

The output contains the executable, `data/` with a fresh High Quality export, and `user/` for saves, settings, and logs. Move the whole folder together and keep it writable. A re-import creates a new folder instead of overwriting an existing one. To carry over progress, close the game and copy the old `user/` contents into the new `user/`. Keep the old folder until you’ve checked your saves in the new one.

```sh
./mn9-asset-importer windows --source '/path/to/Mighty No. 9' --out 'Mighty No. 9 - Windows'
./mn9-asset-importer linux --source '/path/to/Mighty No. 9' --out 'Mighty No. 9 - Linux'
```

On Windows, run `mn9-asset-importer.exe` instead. `--out` must name a new folder under an existing parent. Use `--base` if the corresponding template isn’t embedded or next to the importer. The game does not need the importer or a separate SDL2 installation to run; it needs the system’s OpenGL 3.3 core driver. Linux additionally needs glibc 2.31 or later, X11/GLX (including XWayland), and ALSA or PulseAudio-compatible audio.

## Build the VPK

```sh
./mn9-asset-importer vpk --base mightyno9-base.vpk --out mightyno9.vpk --source "/path/to/Mighty No. 9"
./mn9-asset-importer export --source "/path/to/Mighty No. 9" --out assets
./mn9-asset-importer vpk --base mightyno9-base.vpk --out mightyno9.vpk --assets assets
```

Omit `--base` if a default is available. `--source` converts into a temporary directory next to the output, then packages and removes it. `--assets` packages a previously exported tree. Supply neither an already-populated base nor the base path as the output.

`export --list` lists jobs; `export --only JOB,JOB` refreshes selected jobs. For partial stage exports, use the same source, language and quality options as the existing tree. See [campaign cinematics](../docs/campaign-cinematics.md#sources-and-import) for jobs that must be refreshed together.

Standard exports include the water reflection inputs of Ray's level. To add them to an older export, refresh only that level:

```sh
MN9_STAGES=ray ./mn9-asset-importer export --source "/path/to/Mighty No. 9" --out assets --only stage-levels
```

Use a source with Ray DLC installed. The level gets the same authored reflection inputs as HQ and keeps the Standard animated ripple as fallback. `--no-ray-reflection` leaves them out for a ripple-only level; it is `export`-only and cannot be combined with `--high-quality`.

The VPK stores game data in one entry, `data/data.pak` (`src/vpk.rs`), so VitaShell does not have to rescan the archive for hundreds of loose entries. Large banks use LZ4 frames with a content size, which the Vita loader requires. Install the output with VitaShell.

### DLC and character assets

DLC is automatic when present; `--dlc none` exports without it. Retro Hero exports `dlc/retrohero/{beck,lab-beck,audio}.bin`: the 8-bit standard form shares Beck's skeleton, clips and sockets, with separate sound overrides. Mic and weapon forms are unchanged. Retro BGM is base-game data: music includes `<name>_8bit` from `MN9SoundNode8BitMixer` independently of DLC.

Call's `call.bin` and `call-audio.bin` are base-game exports. Ray's DLC resolver supplies her stage, models, form-tagged arm pairs, animations and audio, plus alternate enemy layouts (`stages/<name>/enemies_ray.bin`) for the eight Mighty stages, Factory and Colosseum. Ray and Retro Hero jobs remove their optional outputs when the relevant DLC is absent; packaging includes optional file groups only when complete. See [campaign cinematics](../docs/campaign-cinematics.md#sources-and-import) for Ray's separate picture-story files.

### Languages

Text defaults to English, French, Spanish, Italian, German and Portuguese; audio defaults to English. English is always retained as fallback. The GUI selects text and audio independently; the equivalent flags for `export` and the package commands with `--source` include:

```sh
--text-languages en,fr,es,it,de,pt --audio-languages en,fr,ja
```

Other supported text packs are Russian (`ru`), Japanese (`ja`), Korean (`ko`), Simplified Chinese (`zh-Hans`) and Traditional Chinese (`zh-Hant`). French/Japanese voices reuse the existing music/SFX banks. In-game text and audio choices save independently; voice changes take effect on the next queued cue and missing waves fall back to English.

Partial exports merge existing UTF-8 catalogues (`languages/<code>/text.bin`). The catalogue index controls which languages are packaged; stale unselected files on disk are not packaged. `--assets` preserves this inventory and rejects language-selection flags. The [menu translation patch](src/menu_translations.tsv) fills missing labels without overwriting official translations.

Unicode atlases use original glyphs first. Missing characters from the fallback patch are supplied by the bundled [Noto CJK subset](src/menu_fallback.ttf) ([OFL license](src/menu_fallback-OFL.txt)), derived from [NotoSansCJKkr-VF.ttf](https://github.com/notofonts/noto-cjk/blob/main/Sans/Variable/TTF/NotoSansCJKkr-VF.ttf) at weight 400. Source SHA-256: `7715af52f5fe77153ce5678546258993982d2da61abea8d25fb89eb5aaec5ca6`. Keep the license when redistributing the font or importer. This fallback requires neither system fonts nor a network connection.

## Build the APK

```sh
./mn9-asset-importer apk --base mightyno9-base.apk --out mightyno9.apk --source "/path/to/Mighty No. 9"
./mn9-asset-importer apk --base mightyno9-base.apk --out mightyno9.apk --assets assets
```

Omit `--base` if a default is available. The importer validates the base (`AndroidManifest.xml`, `classes.dex`, no game data), replaces placeholder launcher icons and adds `assets/data/` using the same file lists and bank packing as for Vita. `src/apk.rs` strips old JAR signature entries, preserves base entry compression and aligns uncompressed entries to 4 bytes (16 KiB for native libraries). It signs the output with APK Signature Scheme v2; converting and signing require neither the Android SDK nor Java. To install the APK, see [Install and play](../README.md#install-and-play).

`--key FILE` selects a signing key. By default the importer creates a persistent, owner-only `mn9-asset-importer/apk-signing.key` in `~/Library/Application Support` on macOS or under `XDG_CONFIG_HOME` (default `~/.config`) on Linux, or under AppData on Windows. Keep and reuse the same key for app updates, including switching between Standard and HQ. A different signing key requires uninstalling the previous app, which deletes its app data; back up saves first. If you have Android SDK tools, check the package with `apksigner verify -v mightyno9.apk` and `zipalign -c -P 16 4 mightyno9.apk`.

### Android High Quality (optional)

Standard is the default. Android's **High Quality** option (`--high-quality` for `apk --source` or `export`) keeps native 3D texture resolution where available and rasterizes artwork at 2× scale. Small sampling/procedural textures stay unchanged. Non-power-of-two 3D textures retain only the native base level; compressed edge blocks are padded. For scale, a full DLC export can use about 3.9 GiB raw versus 1.7 GiB Standard, plus space for the finished package and several GiB of RAM for APK compression and signing.

Use separate export directories for the presets. Even full exports refuse to change the preset in a populated folder; repeat `--high-quality` for partial HQ updates. HQ contains `quality.bin` with exactly `MN9HQ001`; Standard has no marker. Do not mix banks or remove the marker to bypass checks. `apk --assets` detects the preset; `--high-quality` with `--assets` asserts the export is already HQ, not that it should be upgraded. Vita packaging rejects HQ.

## Launcher artwork

The Vita and Android bases carry placeholders that the importer can replace with custom artwork or the SteamGridDB images below (game 5145). For macOS, the importer first tries the icon from the selected Steam macOS app. Otherwise it converts the same SteamGridDB icon used by Android to `.icns`. If none is available, each platform keeps its placeholder. The download cache is `~/Library/Caches/mn9-asset-importer` on macOS or `mn9-asset-importer` under `XDG_CACHE_HOME` (default `~/.cache`) on Linux.

| Image | Use | Uploader |
| --- | --- | --- |
| [Icon 58330](https://www.steamgriddb.com/icon/58330) | Vita bubble, Android launcher icon, macOS when no original icon is available | TheWaslijn |
| [Hero 34614](https://www.steamgriddb.com/hero/34614) | Vita LiveArea background, 840×500 from the left edge | flamepanther |
| [Logo 1876](https://www.steamgriddb.com/logo/1876) | Vita LiveArea start button | AmethystViper |

Vita artwork is written as palette PNG. In the GUI, each slot accepts PNG, JPEG or WebP, with controls for Vita background crop and start button placement. `vpk` accepts `--bubble`, `--background`, `--startup` (file or HTTPS URL), `--button centre|right` and `--bg-position 0..1`; `apk` accepts `--bubble`.
