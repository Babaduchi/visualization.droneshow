# Build and install

## Linux development build

Install the distro packages providing `kodi-addon-dev`, OpenGL, GLM, CMake, and a C++ compiler. From this directory:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DAPP_RENDER_SYSTEM=gl
cmake --build build -j2
cd build && cpack
```

For Android or an OpenGL ES appliance, use Kodi's platform toolchain and `-DAPP_RENDER_SYSTEM=gles`. On Windows, Kodi's binary add-on build system automatically selects the Direct3D 11 source and compiles the included HLSL shaders with `fxc`.

Install the generated ZIP in Kodi with **Add-ons → Install from zip file**. Then choose **Settings → Player → Music → Visualisation → Drone Show**. Enable “show visualisation in full screen” if desired.

## Metadata

Kodi calls `UpdateTrack()` with title and artist tags. Files or streams without tags show `UNKNOWN TITLE` / `UNKNOWN ARTIST`. Correct tags produce the intended word sequence immediately when the track changes.
