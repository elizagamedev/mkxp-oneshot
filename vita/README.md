# OneShot for PS Vita

This is a PS Vita port of the **mkxp-oneshot engine**, the open-source runtime
that OneShot (Steam) runs on. The VPK contains **only the engine**. You supply the
game data from your own copy of OneShot. No game assets are included.

> **Status:** runs on a real PS Vita (version 01.15): the game starts and plays,
> the in-game menus, the Journal, the message boxes, saving and loading all work,
> and the first outdoor areas are playable. Only part of the game has been
> played so far, so expect rough edges. See [Known limitations](#known-limitations).

## What you need on the Vita

1. A Vita or PSTV running HENkaku/Enso (any firmware supported by VitaShell).
2. **`libshacccg.suprx`**, installed with
   [ShaRKBR33D](https://github.com/Rinnegatamante/ShaRKBR33D). The renderer
   (vitaGL) compiles the game's shaders on the device and needs this module. If
   it is missing, the game shows a black screen or crashes at boot.
3. Your own copy of OneShot from Steam (the Windows build is fine).
4. About 400 MB of free space on `ux0:`.

## Installing

1. **Install `libshacccg.suprx`** if you haven't already. Without it the game
   shows only a black screen. Download the
   [ShaRKBR33D](https://github.com/Rinnegatamante/ShaRKBR33D/releases) VPK,
   install it with VitaShell, open it once, and it extracts the file for you.
2. Install `oneshot.vpk` with VitaShell.
3. Create `ux0:data/oneshot/` and copy these folders **from your Steam
   install folder** (Steam → OneShot → Manage → Browse local files) into it:

   ```
   ux0:data/oneshot/
     Audio/
     Data/           (must contain xScripts.rxdata)
     Fonts/
     Graphics/
     Languages/
     Wallpaper/
   ```

   You don't need the `.exe`/`.dll` files, `_______.exe` or `steam_api*`.

4. Copy the Journal images from this repository's `journal/unix/images/`
   to `ux0:data/oneshot/Journal/`, keeping the language subfolders:

   ```
   ux0:data/oneshot/Journal/
     default.png  save.png  c1.png ... niko1.png niko2.png niko3.png
     ES/  FR/  JA/  KO/  PT_BR/  ZH_CN/
   ```

   On PC the Journal is a separate program with these pictures built in. On the
   Vita it is a page of the in-game Desktop (see below), and these files are what
   it shows. Several puzzles can't be solved without them.

5. Launch **OneShot** from LiveArea.

You can create `ux0:data/oneshot/` yourself in VitaShell. Or launch OneShot
once without the game files: it creates the folder, says it can't find
`Data/xScripts.rxdata`, and closes. Then copy the files in.

The engine creates these folders on first run:

| Path | Purpose |
|---|---|
| `ux0:data/oneshot/save/` | Save files and settings (the PC `%APPDATA%\Oneshot`) |
| `ux0:data/oneshot/Documents/` | The "Documents folder" the game writes notes into |

Delete `save/` to start a completely new game. OneShot treats that as a real
reset, the same as on PC.

## Controls

| Vita | Game |
|---|---|
| D-pad / left stick | Move |
| Cross | Action / confirm |
| Circle | Cancel |
| Square or R | Run (hold) |
| Triangle | Items |
| START | Menu |
| SELECT | Deactivate |
| L / R | L / R (R also runs) |

These are the PC version's gamepad bindings. The Vita has no keyboard, so the
engine's F1 key-binding screen can't be opened.

The game draws at 640×480, centred 1:1 with black bars on the 960×544 screen.

## The Desktop (meta puzzles)

On PC, OneShot uses your real computer for some puzzles: it writes files to your
Documents folder, changes your wallpaper, opens a separate Journal window, moves
its own window, and closes itself. The Vita has none of these. This port adds an
in-game **Desktop** screen that stands in for them.

**Opening it:** touch one of the black side bars on the front screen,
double-tap the rear touchpad, or **hold L and R together for one second**. On
PSTV, use L1+R1. Every page of the Desktop works with buttons alone, so PSTV
can solve every puzzle.

| Tab | Stands in for |
|---|---|
| **Files** | Your PC file browser. You start in `Documents/`. Cross opens text and images. Triangle picks up a file or folder, Square drops it into the current folder. One puzzle needs this. |
| **Journal** | The Journal program. Shows the page the game currently points it to. |
| **Wallpaper** | Your desktop background, as the game has set it. |
| **Window** | Moving the game window. Drag it, or use the D-pad or stick. Cross recentres it. |
| **Close game** | Closing the window. The game reacts to this the way it does on PC. |

Change tabs with L/R or by touch. START, Circle or "Back to game" returns to the game.

## Building from source

You only need this if you want to rebuild the VPK yourself. Tested on x86-64
Linux with VitaSDK (gcc 15).

1. Install [VitaSDK](https://vitasdk.org/), then these packages with `vdpm`:
   `sdl2_vitagl sdl2_image sdl2_ttf vitaGL vitaShaRK SceShaccCgExt
   libmathneon taihen openal-soft physfs pixman libsigc++-2.0 boost libvorbis
   libogg flac mpg123 opus freetype harfbuzz libpng libjpeg-turbo libwebp zlib
   bzip2`. Use `sdl2_vitagl`, not the plain `sdl2` package: the engine
   renders with OpenGL.
2. **SDL_sound 2.0.x** (not in vdpm). Build it static with the Vita toolchain
   and install it into `$VITASDK/arm-vita-eabi`:
   ```bash
   cmake -S SDL_sound -B sdlsound-vita -DCMAKE_TOOLCHAIN_FILE=$VITASDK/share/vita.toolchain.cmake \
     -DCMAKE_INSTALL_PREFIX=$VITASDK/arm-vita-eabi -DSDLSOUND_BUILD_SHARED=OFF -DSDLSOUND_BUILD_TEST=OFF
   ```
   ```bash
   cmake --build sdlsound-vita --target install
   ```
3. **vitaGL with shared render targets.** Run `vita/vitagl/build-vitagl.sh`.
   It rebuilds the vdpm package's vitaGL commit with `SHARED_RENDERTARGETS=2`
   plus a small patch, and installs it over the vdpm copy. The stock build
   gives every framebuffer its own render target. The GPU allows only 48, so
   the game crashes once it has drawn into too many windows (opening the menu
   was the first place this showed up).
4. **Ruby 2.5.9**, cross-compiled. The scripts are in `vita/ruby/`:
   - A native Ruby 2.5 on the build host, used as `BASERUBY`.
   - Bison **3.4**. Bison 3.8 can't build Ruby 2.5's `parse.y`.
   - Autoconf **2.69**, to regenerate `configure`.
   - Check out `v2_5_9` and apply `vita/ruby/ruby-2.5.9-vita.patch`. It fixes three
     places where Ruby 2.5 fails to compile once `fork`, signals and `poll` are
     configured out. `build-ruby.sh` configures them out because the Vita has
     no processes or signals, and its `poll` only works on sockets.
   - Run `RUBY_SRC=/path/to/ruby BASERUBY=/path/to/ruby25 vita/ruby/build-ruby.sh`.
     This builds `libvitacompat.a` and installs `libruby-static.a` and
     `libruby-enc.a` into the SDK.
5. Build the engine:
   ```bash
   cmake -S mkxp-oneshot -B build -DVITA=ON -DCMAKE_TOOLCHAIN_FILE=$VITASDK/share/vita.toolchain.cmake -DCMAKE_BUILD_TYPE=Release
   ```
   ```bash
   cmake --build build -j4
   ```
   The result is `build/oneshot.vpk`.

`vita/make-livearea.py` regenerates the icon and LiveArea art in `vita/sce_sys/`.
The art is original placeholder artwork, not taken from the game.

## Known limitations

- **Tested on hardware up to the first outdoor areas.** Menus, the Journal,
  message boxes, saving and loading work on a real Vita; later chapters
  haven't been tried there yet. The CPU is set to 444 MHz. If it crashes
  (error C2-12828-1), the crash dump in `ux0:data/` (`psp2core-*.psp2dmp`)
  shows where.
- **Busy maps can drop below 60 fps.** The first outdoor area (lots of water
  and animated events) is the heaviest, mostly because of the game's own
  scripts; the screen is still redrawn at least every third frame. The port writes a small
  timing log to `ux0:data/oneshot/perf.txt` every 2 seconds; create an empty
  file `ux0:data/oneshot/perf-detail` for a per-script breakdown. These logs
  help when reporting slowdowns.
- **Steam features are off:** achievements, cloud saves and the Steam username.
  The game uses your PSN online ID as the player's name.
- **Razer Chroma** effects are ignored.
- The Desktop screen's own text is **English only**. The game itself, the
  Journal pages and the documents follow the game's language setting.
- The game's Yes/No message boxes use the system dialog. Its buttons are labelled
  by the system language, not the game's.
- Text entry (naming, passwords) uses the system keyboard.
