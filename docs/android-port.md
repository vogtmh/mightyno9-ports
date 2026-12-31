# Android Port Internals

See [Android build and install](../DEVELOPMENT.md#android) and [release packaging](../DEVELOPMENT.md#release-packaging). The [importer README](../asset-importer/README.md#build-the-apk) covers turning a base APK into an installable package.

## Shared game loop and platform shim

Android builds the Vita game loop (`src/main.c`) as `libmain.so`; the [macOS builds](../DEVELOPMENT.md#macos-builds) use the same loop and shim. `src/port/` implements the subset of GXM, vita2d, kernel, controller and audio APIs the game uses, on OpenGL ES and SDL2 (desktop uses OpenGL). `mn9_port_target()` in `CMakeLists.txt` force-includes `src/port/include/mn9_port.h` to define `MN9_PORT` and redirect `fopen` to `mn9_fopen`.

| Vita path | Android | Desktop twin |
| --- | --- | --- |
| `app0:data/` | APK `assets/data/`, read-only through `AAssetManager` | `MN9_ASSET_DIR` |
| `ux0:data/mn9vita/` | `Android/data/org.mn9port.mightyno9/files/` | `<build>/user/` or `MN9_USER_DIR` |

Use those virtual paths in shared code. New `sceIo*` or other Vita SDK calls need a declaration in `src/port/include/` and an implementation in the shim. Android also sends `vlog` to logcat under `mn9`.

## Rendering and loading invariants

- **Keep shaders paired.** Match Cg programs in `src/shaders_vita.c` to GLSL programs in `src/shaders_gl.c`, including uniform names. The GL shim binds `tN` to texture unit N. Its vertex prelude's `FINISH` converts GXM depth from `[0,w]` to `[-w,w]` with `2z - w`; `uFlipY` flips offscreen targets. Programs link lazily, and named uniform values are applied at draw time.
- **Mark CPU writes to mapped GPU memory.** After modifying a mapped block (e.g. skinning or effect vertices), call `sceGxmShimDirty(ptr, bytes)`. The GL mirror uploads the full block at first use, then only marked ranges; a missing mark can leave stale geometry on GL while working on Vita. The shim handles vita2d's own pool and textures separately.
- **Stream dynamic vertices through the shim.** `gxm_gl.c` uses a 12 MiB persistent ring with three fenced regions when `GL_EXT_buffer_storage` is available; otherwise it orphans the buffer and uses `glBufferSubData`. Per-draw `glMapBufferRange(GL_MAP_UNSYNCHRONIZED_BIT)` stalled on Adreno 610.
- **Keep GL textures linear.** The port skips the Vita swizzle and decodes DXT1/DXT5 to RGBA8 if S3TC is unavailable. HQ's non-power-of-two DXT textures, including monitor pictures, are valid linear base-level textures; do not apply the Vita-only swizzled upload restriction. Loader threads may construct texture data; GL uploads are deferred to the render thread.
- **Distinguish logical from render size.** The reference build and Android render Standard at 960×544 and HQ at 1920×1080. The player-facing Mac build selects 1920×1080 or 2560×1440 independently of asset quality. All keep 960×544 logical coordinates. The shim scales scissor and offscreen targets (including colour grading), and uses the presentation letterbox when mapping mouse/finger coordinates. HQ is not an upscale of a Vita-sized framebuffer. The [importer README](../asset-importer/README.md#android-high-quality-optional) describes the quality marker and export rules.
- **Use `loading_start` / `loading_stop` for long loads.** The spinner only draws through vita2d. On Android the window is lent to a second, shared GL context while the main context stays current without a surface. SDL treats `SDL_GL_MakeCurrent(NULL, ctx)` as releasing the context, so the shim uses `eglMakeCurrent` and resets SDL's cached binding before reclaiming the window. Without `EGL_KHR_surfaceless_context`, and on desktop, it presents a still frame instead.

## Input and display

- **Menu input is fixed**, separate from the gameplay bindings. Android also uses fixed gameplay defaults, even if `controls.txt` contains remaps. **Swap A/B + X/Y** applies to a physical controller, including menu confirm/back, but never to system Back or the touch overlay.
- **Touch overlay** (`src/touch_controls.h`): floating stick in gameplay, fixed D-pad in menus. It turns off when a controller is connected. Focus loss, resizing and screen changes release all virtual input. While it is visible, menus can't be tapped directly, except the version info on the title screen.
- **Bindings** (`src/input_bindings.h`) are independent of SDL and Vita. `InputRaw` takes physical buttons and scancodes, not synthesized menu events. Saved pad bindings are stored as ID+1; zero means unbound.
- **`input_gate_block`** suppresses input until everything is back to neutral. Keep advancing it while paused and when leaving menus or the binding capture.
- **`control_menu_step`** (`src/control_menu.h`): a nonzero result means the editor used the input; `2` also asks to save.
- **Rumble** uses SDL on the active controller. Android can fall back to that controller's own vibrator, never the phone's.
- **FPS caps:** Android offers 30, 60, 90 and 120 if they divide the current refresh rate evenly, plus Uncapped, which keeps VSync. An unsupported saved cap falls back to 60, then the lowest available cap, then Uncapped.
- **RAM readout:** On Android, `RSS used/total MB` is the memory of the process against the device's physical RAM, not an app limit or GPU memory.

### Controls artwork

Regenerate the controller image used by the APK after editing `vita-ui/controller_outline.png`:

```sh
ffmpeg -i vita-ui/controller_outline.png -vf scale=440:-1:flags=lanczos -frames:v 1 -update 1 -y vita-ui/controller-outline-menu.png
```

`vita-ui/controls-android.svg` and its PNG are reference artwork, not the live overlay.

## Debugging with the desktop twin

Use `MN9_ASSET_DIR` to point the desktop twin at either preset and `MN9_USER_DIR` to isolate test settings and saves. The shim reads `autopilot.txt` in the user folder, one step per line: `hold FROM TO BUTTON` (Vita button names such as `cross` or `start`), `key FROM TO SCANCODE`, `tap FRAME X Y` (logical coordinates), `shot FRAME` (writes `shot_FRAME.ppm`), or `quit FRAME`. Frame numbers count presentations, not wall-clock menu animation gates. Use disposable saves or back up device saves, and remove the script when done; it runs again at the next launch.
