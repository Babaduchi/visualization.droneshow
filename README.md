# Drone Show for Kodi

![Drone Show icon](visualization.droneshow/resources/icon.png)

`visualization.droneshow` is a native Kodi 21/22 music visualisation for Direct3D 11, OpenGL, and OpenGL ES platforms. A fleet of glowing points flies between Unicode text formations. It presents every title word, the complete title, every artist word, and the complete artist, then repeats. Formation changes land on detected half-beats.

## Behaviour

- A stable hash of title + artist selects a new three-colour palette for every song.
- PCM energy onsets estimate the beat interval; half-beat events drive each formation. The estimator falls back to 120 BPM until it has enough audio.
- Single words hold for two half-beats. Full title and artist formations hold for four.
- Drones follow curved, staggered paths during transitions. A frame-rate-independent audio envelope keeps glow and formation breathing smooth.
- The bundled GNU Unifont face and UTF-8 decoder support Chinese, Japanese, Korean, Latin, and thousands of other Unicode glyphs.
- Text can be aligned to the top, middle, or bottom of the screen in the add-on settings.
- Every formation change randomly rotates through zoom, glow-and-dim, fade, and pixelize animations without repeating the same effect twice in a row.

## Build

Install CMake, a C++17 compiler, GLM, and Kodi's binary add-on development package. Then point CMake at Kodi's add-on helpers:

```sh
cmake -S . -B build \
  -DADDONS_TO_BUILD=visualization.droneshow \
  -DADDON_SRC_PREFIX="$PWD" \
  -DCMAKE_BUILD_TYPE=Release \
  -DPACKAGE_ZIP=1
cmake --build build --config Release
```

The exact Kodi toolchain command varies by distribution. The standard and most reproducible route is to place this folder beside `kodi/cmake/addons` and use Kodi's binary add-on build system. See `docs/INSTALL.md`.

Windows x64 Direct3D 11 and Linux x86-64 OpenGL packages are built by the Babaduchi Kodi Repository. The source also contains an OpenGL ES path for platform-specific Android and appliance builds.
