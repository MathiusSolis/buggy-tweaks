# buggy-tweaks

> **Made with AI.** All the technical work in this repository was done by Claude, Anthropic's AI assistant: the
> reverse engineering, the code and the documentation. We worked on the live game together: I tested every step and
> decided how it had to turn out, and the result is what I was after. I did not review the code in detail; I am a
> programmer, but not a specialist in low-level/x86 or game modding. That is why I left everything needed to check,
> rebuild or improve the work here, in case someone with that experience wants to review it or take it further.

**English** · [Español](README.es.md)

**buggy-tweaks** improves **Buggy** (PC, 1998, Gremlin Interactive): at the right speed, without the PlayStation-style
trembling and swimming textures, smooth at high frame rates and on wide screens.

> [!IMPORTANT]
> buggy-tweaks does not make the game run on current systems: [dgVoodoo 2](https://github.com/dege-diosg/dgVoodoo2)
> does that, handling the game's 3dfx (Glide) renderer. buggy-tweaks works on top of it. Without dgVoodoo, the game
> starts on Windows XP but with graphical errors, and from Windows 7 on it does not even start. With dgVoodoo and
> buggy-tweaks it has only been tested on Linux (Wine/Proton), not on Windows yet.

## What it does

Almost everything below needs the game's **3dfx renderer**, which on a current machine runs through dgVoodoo2 (see
[Installation](#installation)).

### Game speed

The original frame limiter dropped the time left over from each frame, so the real speed changed with the frame rate
and the monitor. The mod runs the logic at exactly 60 steps per second, which feels like the PlayStation version at
full speed.

The game's own frames can be 30, 35 or 60 per second, **always at the same game speed**.

### 3D without the PlayStation artefacts

The game draws its 3D as the PlayStation did: whole-number coordinates, textures without perspective and no depth
buffer. The mod fixes this, much like PGXP does on emulators:

| Problem | With buggy-tweaks |
|---|---|
| Polygons that tremble and snap | Vertices placed 8 times more finely (subpixel precision) |
| Textures that warp or "swim" | Perspective-correct texturing |
| Walls and ground that bend beside and behind the car | Near clipping: close polygons are cut and projected exactly |
| Seams, cracks and jumping patches on near ground | Exact subdivision, on the same triangles as the whole polygon |
| Things showing through walls | Depth buffer |
| Camera and cars shimmer, even at rest | Steady camera and cars (drawing only; physics unchanged) |
| Wheels that seem to deform as they turn | Cars drawn at their exact positions |

### Smooth motion (interpolation)

With 60 native frames, the mod can draw extra frames between steps, with the camera and the cars in between
(interpolation). The game plays the same, but looks smoother.

- No interpolation, or 75, 90, 100, 120, 144, 165, 180, 240 or 360 frames per second. The fixes do not depend on the
  frame rate.
- It works while driving. Menus, pause, split screen, network games and camera cuts keep the game's own frames. The
  vehicle selection screen is not interpolated yet.
- The rest of the scene and the HUD look as in each logic step.

### Wide screens

The game has no wide-screen support: the 4:3 picture is stretched.

- The 3D view keeps the original height and shows more to the sides (Hor+).
- The HUD and menus keep their 4:3 shape.
- The **field of view** is adjustable. By default it is the one that matches your screen (90° on 4:3, 106° on 16:9,
  139° on 32:9).

Tested on a 32:9 monitor (3840x1080). The picture shape is read from `dgVoodoo.conf` (see
[Picture shape](#picture-shape)).

### Performance and other fixes

- **Render thread:** Glide calls move to a second thread, so the game's thread does not carry dgVoodoo2's work.
- Less work for dgVoodoo2: polygons are grouped by texture and repeated calls are skipped.
- The game set the CD volume over and over, which stalled it; the repeats are left out.
- The 3dfx renderer can be used with a 32-bit desktop (the game demanded 16).
- The music can come from files, to [play without the CD](#play-without-the-cd), and it can be paused in the pause menu.
- No more hangs on start-up under Wine (it happened about one time in six) or on quitting.

### Pause menu

The pause menu gets **BUGGYTWEAKS**, with the mod's options in the game's language (English, French, German, Spanish,
Italian and Portuguese).

| Option (in the menu) | `.ini` key | What it does |
|---|---|---|
| FPS | `NativeFPS` | The game's own frames: 30, 35 or 60. |
| INTERPOLATION | `FrameRate` | Off, or 75 to 360. Only with FPS at 60. |
| STEADY CAMERA | `SteadyCamera` | Removes the camera's shimmer. |
| STEADY CARS | `SteadyCars` | Removes the cars' shimmer. |
| DEPTH BUFFER | `DepthBuffer` | Nearer surfaces hide what is behind them. |
| SORT TEXTURES | `SortByTexture` | Optimisation: same picture, less work. |
| FIELD OF VIEW | `FieldOfView` | 60° to 170°, in steps of 5. |
| PAUSE MUSIC | `PauseMusic` | Pauses the music in the pause menu, as on PlayStation. Off by default, as on PC. |

Left and right change the value, and "(DEFAULT)" marks the default. **Every change applies at once and is saved to the
`.ini`**, and if you change these options in the `.ini` while the game is running, they apply within a second.

Also, in a race or level the pause menu gets, below the quit line, **QUIT GAME** (the words the game itself uses in the
hub world), which closes the game straight to the desktop. In the hub world, the game's own option already does that.

## Supported version

buggy-tweaks is made for the PC CD version, European release ("Buggy (Europe) (En,Fr,De,Es,It,Pt)"):

| | |
|---|---|
| File | `bug.exe`, 841,728 bytes |
| SHA-256 | `6cbd9d3857e47ade3045e0bf1835536bda0c4662c622eedbfe15e7fcbb2a5300` |
| Build date | 1998-09-22 |

It has not been tried with other editions. The fixes check the game's code before touching it, and are not applied
when it does not match; the log says what could not be applied.

## Installation

Download `BuggyTweaks-1.0.zip` from [Releases](https://github.com/MathiusSolis/buggy-tweaks/releases/latest) and unzip it. It holds `BuggyTweaks.asi`,
`BuggyTweaks.ini`, `README.md`, `README.es.md`, `LICENSE` and `tools/extract-music.sh`. If you prefer, you can
[build it from source](#building-from-source).

Requirements:
- The game, installed, with its CD in while playing (a mounted image is fine; the music is CD audio, so the image must
  include the audio tracks). You can also [play without the CD](#play-without-the-cd).
- An ASI loader: [Ultimate ASI Loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader/releases/latest), the 32-bit
  build ([direct download](https://github.com/ThirteenAG/Ultimate-ASI-Loader/releases/latest/download/Ultimate-ASI-Loader.zip)).
  Rename its `dinput8.dll` to **`winmm.dll`**.
- [dgVoodoo 2](https://github.com/dege-diosg/dgVoodoo2/releases) **version 2.79.3**, for the 3dfx renderer. Later
  versions crash under Proton.

Steps:
1. Copy `winmm.dll`, `BuggyTweaks.asi` and `BuggyTweaks.ini` into the game folder, next to `bug.exe`.
2. From the dgVoodoo 2.79.3 zip, copy `3Dfx/x86/Glide2x.dll` and `dgVoodooCpl.exe` into the same folder. Do not copy
   its DirectDraw/Direct3D DLLs: the game hung with them under Wine.
3. Open `dgVoodooCpl.exe`, select the game folder (so `dgVoodoo.conf` is created there) and set:
   - **General → Scaling mode:** `Stretched` (the picture fills the screen).
   - **Glide → Resolution:** `Desktop` (the 3D is drawn at your screen's resolution).
   - **Glide → Force vertical sync:** off, which is how it was tested.
4. **Linux (Wine, Proton, Lutris):** add these environment variables (in Lutris: System options, Environment
   variables):
   - `WINEDLLOVERRIDES` = `winmm=n,b`, so Wine uses the `winmm.dll` in the folder.
   - `PROTON_USE_XALIA` = `0`, because Xalia hung the creation of the window.
5. Start the game and, in the main menu, go to the display options and choose **3DFX** as the display device. Quit and
   start the game again.
6. Check `BuggyTweaks.log`, which appears next to the `.asi`, for example:
   ```
   BuggyTweaks 1.0
   Game speed: 60 logic steps per second, one frame per step
   3dfx renderer: 32-bit desktop accepted
   Picture shape 3.556 (desktop 3840x1080): dgVoodoo.conf, ScalingMode stretched: the desktop's shape
   Subpixel precision: 3D screen coordinates x8 (H 480 for x, 1280 for y), near points drawn from z 80, 2617 patches
   Perspective correction: depth recorded at 164 projections
   Pause menu: BUGGYTWEAKS item added; INI changes are picked up while running
   Music: the CD's own audio
   ```

To uninstall the mod, delete `BuggyTweaks.asi`.

Tested only on **Linux** (CachyOS, Lutris with GE-Proton), on a 32:9 monitor (3840x1080). Windows has not been tested
yet.

The game has not been played from start to finish with the mod yet; I will keep testing it. If you find a problem, see
[Bugs and contributing](#bugs-and-contributing).

### Picture shape

With `Aspect = auto`, the mod reads from `dgVoodoo.conf` what dgVoodoo is going to present. To play **narrower than the
screen** (for example, 21:9 on a 32:9 monitor), set dgVoodoo's Scaling mode to `centered_ar` or `stretched_ar` with a
fixed Glide resolution (for example, 2560x1080). You can also force a shape with `Aspect` in the `.ini`; that changes
the 3D view and the HUD, not what dgVoodoo presents.

### Installing the game on Linux

The CD's installer is old. This is what worked with GE-Proton:

1. Mount the CD or its image (a BIN/CUE image with audio tracks can be mounted with `cdemu`).
2. Create a 64-bit prefix and set the Windows version to Windows 98 (key `HKEY_CURRENT_USER\Software\Wine`, value
   `Version` = `win98`).
3. Run the CD's `setup.exe` and choose the **Maximum** installation.

## Play without the CD

The game has no copy protection: from the disc it only needs two videos and the music. With your own disc (or an image
of it) you can move all of it to the hard drive:

1. **Videos:** copy `Avi\e_avi\Buggy.avi` and `Avi\e_avi\Outro.avi` from the CD to `Avi\e_avi`, inside the game
   folder.
2. **`Config.ini`** (in the game folder): change `SourcePath` so that it points to the game folder, for example
   `SourcePath=C:\Program Files\Gremlin Interactive\Buggy`.
3. **Registry:** in the key `HKEY_LOCAL_MACHINE\SOFTWARE\Gremlin Interactive\Buggy\1.0` (on 64-bit Windows and on
   Wine it is `SOFTWARE\Wow6432Node\Gremlin Interactive\Buggy\1.0`), set the value `Src` to that same folder. Edit it
   with `regedit` (on Wine, the one of the game's prefix).
4. **Music:** with a cue/bin image of the disc and ffmpeg installed, run this from the folder where you unzipped the
   release:
   ```sh
   sh tools/extract-music.sh <image.cue> "<game folder>/Music"
   ```
   It creates `Track02.ogg` to `Track11.ogg` in the game's `Music` folder.

After that you can take the CD out. With the ten files, the music and its volume come from them (with
`MusicFiles = auto`) and the log says `Music: from the files in Music`; without them, the game uses the CD audio as
usual. Tested on Linux: the game runs without the disc, with its sound effects and music.

## Known issues and pending work

- The frame rate dips for a moment when loading a level or crossing into another section of the hub world.
- Quitting with the game's own option can show an error message. The quit the mod adds does not.
- The vehicle selection screen is not interpolated yet.
- Switching windows or workspaces while the game is running has not been tested.
- Sometimes, on start-up, the game goes into Options from the main menu by itself. It is not known yet whether this
  happens only on Linux (Wine/Proton) or on Windows too.
- In the second section of the hub world, a car that looks parked creeps forward and its wheels turn. That is the
  original game (it also happens on PlayStation) and was kept on purpose.

## Settings (`BuggyTweaks.ini`)

Every option is explained in the file itself. The main ones:

```ini
[BuggyTweaks]
NativeFPS = 60
FrameRate = 120
Aspect = auto
FieldOfView = auto
```

| Key | Meaning |
|---|---|
| `NativeFPS` | The game's own frames: 30, 35 or 60. |
| `FrameRate` | Interpolation: `off`, or 61 to 360. Only with `NativeFPS = 60`. |
| `Aspect` | `auto` (from `dgVoodoo.conf`), `width:height` (such as `21:9`) or a number (such as `2.37`). |
| `FieldOfView` | `auto`, or horizontal degrees from 60 to 170. |
| `SteadyCamera`, `SteadyCars`, `DepthBuffer`, `SortByTexture` | `on` or `off`. |
| `PauseMusic` | `off` (default) or `on`: pauses the music in the pause menu. |

Advanced options, not in the menu:

| Key | Meaning |
|---|---|
| `LogicRate` | Game speed in logic steps per second (30 to 120). Leave it at 60. |
| `Subpixel`, `PerspectiveCorrect` | Subpixel precision and perspective correction. |
| `NearPlane`, `NearClip` | The depth from which close polygons are drawn and clipped. |
| `UVShrink` | Texture inset, so lines of the neighbouring image do not show. |
| `FineCamera`, `FineSubdivision`, `PlanarSubdivision`, `BothHalves`, `ExactCars` | Each 3D fix on its own. |
| `DepthSkip` | Depth buffer optimisation. |
| `RenderThread` | `2` = render thread; `0` = as the original. |
| `MusicFiles` | `auto` = music from the files in `Music`, if they are there; `off` = always the CD audio. |

`LogicRate`, `NativeFPS`, `FrameRate`, `FieldOfView`, `SteadyCamera`, `SteadyCars`, `DepthBuffer`, `DepthSkip`,
`SortByTexture` and `PauseMusic` apply while the game is running; the others, the next time it starts.

## Building from source

On Arch / CachyOS:

```sh
sudo pacman -S mingw-w64-gcc
make          # builds BuggyTweaks.asi
```

While building, `make` also checks that GCC has not left code out (`__builtin_unreachable` or `__builtin_trap`); if it
has, the build fails. On other systems any i686 MinGW-w64 toolchain works. All of buggy-tweaks is in
`src/buggytweaks.c`.

## How it works (short version)

- **Speed:** the frame limiter's wait (0x404760) is replaced with exact steps of 1/60 s.
- **Precision and textures:** the game's projections work at 8 times the resolution, and each vertex's depth is kept to
  correct the perspective and fill a Z buffer in the 3dfx renderer (`r_3dfx2.dll`).
- **Interpolation:** for each intermediate frame the scene is built again with the camera and the cars between the last
  two steps, and then the game's data is put back as it was.
- **Wide screens:** the horizontal projection distance is changed, the camera's culling is widened and the 2D is
  narrowed towards the centre.

The details of each fix are in the comment at the top of `src/buggytweaks.c`.

## Bugs and contributing

If you find a bug, something that does not work well or a new problem, open an
[issue](https://github.com/MathiusSolis/buggy-tweaks/issues) in this repository. It helps a lot to say:
- where in the game it happens, and when;
- your resolution and frame rate, and whether you play on Windows or Linux;
- whether it also happens without the mod;
- the mod's log file (`BuggyTweaks.log`).

If you want to fix it yourself, pull requests are welcome. The idea is to gather the improvements here, so that they
are useful to everyone.

## Related

Patches for other games: [pc-game-tweaks](https://github.com/MathiusSolis/pc-game-tweaks).

## Credits

- [Ultimate ASI Loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader) by ThirteenAG.
- [dgVoodoo 2](https://github.com/dege-diosg/dgVoodoo2) by Dege.
- [stb_vorbis](https://github.com/nothings/stb) by Sean Barrett (public domain or MIT), which plays the music.
- Tools: Ghidra, GNU binutils / MinGW-w64.

## License

GPL-3.0-only, see [LICENSE](LICENSE). Buggy and the game belong to their respective owners. This repository contains
no game files.
