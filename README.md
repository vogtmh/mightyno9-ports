# Mighty No. 9 — The Missing Ports

An unofficial, native recreation of **Mighty No. 9** for **PS Vita**, **Android**, **Apple Silicon Macs**, and **x86-64 Windows and Linux**. The port is free, but it doesn't include the original game data. The Asset Importer turns your own Steam installation into a playable package.

The ports run on the **Mighty Light Engine**, a lightweight native engine written in C for this project. It replaces the original's Unreal Engine 3 and plays the game data converted by the Asset Importer.

![Mighty No. 9 main menu on PS Vita and City stage gameplay on Retroid Pocket 6](docs/announcement-energy-800.jpg)

**[Buy Mighty No. 9 on Steam](https://store.steampowered.com/app/314710/Mighty_No_9).** If you're waiting for a sale, add it to your Steam wishlist. Already own it? You're ready to import.

## Install and play

1. Install Mighty No. 9 through Steam on a computer. The importer can use Linux (including SteamOS), Windows, or macOS **game files**. Install the optional RAY or Retro Hero DLC in Steam first if you want to include it.
2. Run the **Mighty No. 9 Asset Importer** on macOS, Windows x86-64, or Linux x86-64 (including Steam Deck in Desktop Mode). If it doesn't find the game automatically, point it at the installation folder.
   - **macOS:** The importer is not notarized by Apple, so macOS blocks it the first time. Try to open it once, then go to **System Settings → Privacy & Security** and click **Open Anyway**.
   - **Windows:** If SmartScreen shows a warning, click **More info**, then **Run anyway**.
3. Choose **PS Vita**, **Android**, **macOS (Apple Silicon)**, **Windows (x86-64)**, or **Linux (x86-64)**, select your text and audio languages, then create the package. On Android, start with **Standard**; **High Quality** renders at 1080p and uses more storage, memory and GPU time. Switching quality requires a fresh import. The macOS, Windows, and Linux games always use High Quality assets.
4. Install the result:
   - **PS Vita:** Install the `.vpk` with VitaShell on a Vita set up for homebrew. The shaders are included, so `libshacccg.suprx` isn't needed.
   - **Android:** Install the `.apk` on an arm64 device with Android 10 or later. Android may ask you to allow installs from the app opening the APK. When updating, use the same importer's signing key; uninstalling the old app deletes local saves unless you back them up first.
   - **macOS:** In the Finder folder the importer opens, drag **Mighty No. 9.app** onto **Applications**. The game is native on Apple Silicon. The build made with Homebrew SDL2 requires macOS 15 or later. Saves and settings stay in `~/Library/Application Support/Mighty No. 9/` when you replace the app.
   - **Windows and Linux:** Open the generated folder and start `mightyno9.exe` on Windows or `mightyno9` on Linux. Keep `data/` and `user/` with the executable; `user/` holds your saves and settings. On Steam Deck, add the executable as a non-Steam game in Desktop Mode if you want to launch it from Gaming Mode.

See the [Asset Importer guide](asset-importer/README.md) for the Steam download helper, command-line use, optional DLC, languages and platform-specific details.

### Desktop graphics settings

On macOS, Windows, and Linux, open **Game Options → Graphics** to change **Display mode** (**Fullscreen** or **Windowed**) and **Render resolution** without restarting. By default, macOS starts in borderless fullscreen at up to 1440p, and portable Windows and Linux start in a resizable window at up to 1080p.

The game renders in 16:9 without stretching. The active display’s pixel dimensions and GPU limits determine which presets fit: 360p, 540p, 720p, 900p, 1080p, 1440p, and 2160p. You can also choose the largest size that fits, shown only once if it matches a preset. Resizing the window scales the game image without changing the internal render resolution.

Menu changes are saved. The existing [launch environment overrides](DEVELOPMENT.md#desktop-graphics-settings) apply only to that session and don’t overwrite saved preferences. The `mac-clone` development build is unchanged.

## What's playable

- **Campaign:** City, all eight Mighty stages, Prison, Robot Factory and Battle Colosseum. The lab hub, story scenes, endings and credits use converted original artwork, animation and audio, drawn and played by the native game rather than bundled recordings.
- **Three playable characters:** Beck starts the campaign and earns eight weapon forms. Call can be chosen from Stage Select and uses her hover and barrier instead of weapon forms. Import the RAY DLC and clear **Vermilion Destroyer** to unlock Ray and start earning her variation codes. Retro Hero is an optional Beck cosmetic and sound set, not a fourth character.
- **EX Mode:** 23 solo challenge maps, 12 individual story-stage time attacks and a time attack chaining all 12 base stages. Clear Battle Colosseum to unlock **Boss Rush**. Records are local; co-op, online Race Battle and online Ranking are not included.

## What's different from the original

- **Fewer punishing restarts.** There's no stock of lives or campaign Game Over. Death still matters, but it returns you to a checkpoint. Most contact traps deal damage instead of killing instantly; the active hazards are marked in blue. Bottomless pits and some other hazards still kill. Highway has two extra checkpoints at its area transitions.
- **Health you can use immediately.** Blue Xels heal or build up bonus health instead of filling a stock you have to activate. Found 1-Ups refill health rather than granting an extra life. Optional cheats are separate from these normal gameplay changes.
- **A campaign you can put down.** Three manual save slots keep separate campaign progress, and one shared autosave tracks the latest checkpoint or clear. **Load / Save** is available in the pause menu during safe gameplay; it won't save in the middle of a boss fight or cinematic. **Load Game** resumes an in-stage save or returns a cleared save to the lab.
- **Call is playable throughout the campaign.** In the original campaign, Call was playable only in Prison. Here, you can choose her for any unlocked campaign stage, and you can play Prison as Beck or Ray too. Stage cards show a separate clear mark for each character and share best score and rank. Cleared stages sort first, and starting a stage no longer adds a confirmation prompt.
- **Controls and visuals adapted to handhelds.** Vita has remappable gameplay buttons and touch menus; Android has a virtual pad and physical controller support. Adjustable flame opacity helps keep the action visible. Fast loading and smooth 60 FPS frame pacing are targets, not promises: some effects, lighting and cameras differ from the original, and demanding scenes can still slow down.

On Vita, **L** cycles weapon forms (you can also tap the left/right side of the screen), **Triangle** applies the selected form or returns to the character's base form, and **R** is Action Shift. On Android, the Controls page shows the current touch or controller layout. Tap the build version on the title screen to show or hide the **Cheats** tab; hiding it does not switch off active cheats.

For the full rationale, see [Port design choices](docs/port-design-choices.md). For source builds and testing, see [Development](DEVELOPMENT.md).

## Credits

Thanks to the maintainers and contributors of the tools and libraries behind this port:

- **PS Vita:** [VitaSDK](https://vitasdk.org/) for the toolchain, [libvita2d](https://github.com/xerpi/libvita2d) for 2D rendering, and [VitaShell](https://github.com/TheOfficialFloW/VitaShell) for installing VPKs.
- **Android and desktop:** [SDL2](https://github.com/libsdl-org/SDL/tree/SDL2) for platform support, with [OpenGL and OpenGL ES](https://www.khronos.org/opengl/) for rendering.
- **Audio:** [stb_vorbis](https://github.com/nothings/stb/blob/master/stb_vorbis.c) for decoding Ogg Vorbis audio.
- **Video:** [PL_MPEG](https://github.com/phoboslab/pl_mpeg) for playing the engine intro.
- **Asset Importer:** [Rust and Cargo](https://www.rust-lang.org/tools/install), [egui/eframe](https://github.com/emilk/egui) for the graphical interface, [meshoptimizer](https://github.com/zeux/meshoptimizer) for mesh processing, and [Noto Sans CJK](https://github.com/notofonts/noto-cjk) for the [fallback font](asset-importer/README.md#languages).
- **Build tooling:** [CMake](https://cmake.org/) for the native game, with [Gradle](https://gradle.org/) and the [Android NDK](https://developer.android.com/ndk) for Android builds.