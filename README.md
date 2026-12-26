# Longboard 3D

A downhill longboard game for Windows and Android, written in C++ with [raylib](https://www.raylib.com). You ride 3 km down a mountain road at up to 100 km/h, with traffic coming the other way.

![Riding towards the valley, with hot air balloons in the sky](balloons.png)

Both versions are built from the same source code. The Windows one is keyboard or gamepad, the Android one is touch.

## Download

Get the latest version from the [Releases page](../../releases/latest).

- **Windows:** download `Longboard-Windows.zip`, unzip it and run `Longboard.exe`. Keep the `data` folder next to it.
- **Android:** download `Longboard.apk` and open it on your phone. You'll need to allow installs from outside the Play Store.

Windows may warn about an unknown publisher because the game isn't code-signed. Choose "More info", then "Run anyway".

## The game

- One road, 3 km from start to finish. Your best time is saved.
- Tuck to go faster, but slow down for the bends or you'll drift into the wrong lane.
- 15 different vehicles, from small hatchbacks to a box truck.
- Some cars carry friends who slow down and cheer. Each group shouts its own lines, and all three wait at the finish.
- Your whole body counts in a collision, not only the board. Crashes use ragdoll physics.
- A breeze sometimes pushes against you and blows leaves across the road.
- Hot air balloons float over the valley, and a plane pulls a banner past once per ride.

![Friends cheering from a pickup at 100 km/h](cheering_pickup.png)

## Tech stack

| Part | Used |
|---|---|
| Language | C++17, a little Java for Android |
| Library | raylib |
| Graphics | OpenGL 3.3 on Windows, OpenGL ES 3 on Android, custom GLSL shaders |
| Builds | Bash scripts, mingw-w64, Android NDK |
| Asset tools | Python, Blender and C++ |

The renderer uses physically based materials, light from a real sky photo, shadows, parallax mapping on the road, light mist with sunbeams, and motion blur. The mountains are shaped with simulated erosion. The phone version uses lighter settings.

## Controls

**Windows**

| Key | Action |
|---|---|
| A / D or left / right | Steer |
| W or up | Tuck, go faster |
| S or down | Brake |
| R | Start again |
| Esc | Menu |
| F11 | Full screen |
| M | Sound on/off |
| Q | High or low quality |

A gamepad works too.

**Android**

Four big buttons: left and right under your left thumb, brake and tuck under your right. There's a pause button at the top. The game plays in portrait and landscape; just turn the phone.

## Performance

About 75 FPS at 1280 x 720 on a laptop-class Intel UHD GPU, and 60 FPS on the Android phone used for testing. If a device can't keep up, the game lowers its render resolution on its own.

Android needs version 7.0 or newer and OpenGL ES 3.

## Building

The build scripts run on Linux or WSL.

**Windows** (needs `mingw-w64`; raylib is already in `lib/`):

```bash
bash windows/build.sh
```

This creates `windows/Longboard.exe`. Keep it next to the `data` folder, because it loads everything from there.

**Android** (needs g++, NDK r27c, the Android 15 SDK and build tools, JDK 17 and the raylib source):

```bash
export ANDROID_TOOLS=/path/to/android-tools
export RAYLIB_SRC=/path/to/raylib/src
bash android/build.sh
```

The app is signed with your own key. Put a password in `KEYSTORE_PASS` or in `android/signing.pass`, and the script makes a key on the first build.

The script expects a certain folder layout inside `ANDROID_TOOLS`. The paths are at the top of `android/build.sh` if yours is different.

## Project structure

```
longboard/
├── src/
│   ├── main.cpp              start, main loop, drawing order
│   ├── gfx.h, fx.h           renderer, shaders, screen effects
│   ├── road.h, cliff.h       road, land, trees, cliffs
│   ├── ride.h                riding, traffic, collisions
│   ├── rider.h, body.h       rider poses and crash physics
│   ├── people.h              friends in the cars
│   ├── sound.h               wind, wheels, engines, cheering
│   └── ...                   balloons, plane, breeze, menu, touch
├── windows/
│   ├── build.sh              Windows build
│   └── data/                 models, textures, sounds
├── android/
│   ├── build.sh              Android build
│   ├── AndroidManifest.xml
│   ├── fit_window.c          lets the screen rotate while the game runs
│   ├── java/                 Android activity
│   └── res/                  app icon
├── lib/                      raylib headers and Windows library
├── tools/                    scripts that prepare models, textures and sounds
└── CREDITS.txt               asset sources and licences
```

## Credits

Models, textures and recorded sounds come from other artists, including Poly Haven, ambientCG, MakeHuman and Craig Smith. The shouted lines are computer voices.

- 14 cars by [Daniel Zhabotinsky](https://sketchfab.com/DanielZhabotinsky), [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/) (converted, some repainted)
- "Jeep Wrangler (free)" by [Dfuxxc](https://sketchfab.com/3d-models/4528c95e2c0c425585fc3a3f49f6bad9), [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/) (converted and repainted)
- "Bicycle Hat" by Sirapop.Satemrn, [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/) (resized)
- "Tennis shoes" by punkduck, [CC BY 3.0](https://creativecommons.org/licenses/by/3.0/) (smaller texture)

The full list with licences is in [CREDITS.txt](CREDITS.txt).

## Contact

Ali Naveed. Message me here on GitHub if you'd like something similar built.
