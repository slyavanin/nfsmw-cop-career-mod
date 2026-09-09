# JetBrains Rider (Linux)

Use Rider 2026.1 or newer with CMake support enabled. JetBrains introduced
[CMake support in Rider 2026.1 (Beta)](https://blog.jetbrains.com/dotnet/2026/03/20/rider-2026-1-release-candidate/).
This project uses CMake directly; no `.sln` or MSBuild wrapper is needed.

## Tools

Install CMake 3.21+, Ninja and the i686 MinGW C++ compiler. On Fedora:

```sh
sudo dnf install cmake ninja-build mingw32-gcc-c++
```

The existing `toolchain-mingw-i686.cmake` selects the Windows x86 compiler
(`i686-w64-mingw32-g++`) and resource compiler from `PATH`. It also supports
the existing `MINGW_PORTABLE_ROOT` environment override. The IDE's host
toolchain should be **System / Default** on Linux; the CMake toolchain file
handles cross-compilation. Do not override the compiler with native GCC/Clang
in CMake options.

## Open and build

1. Open the repository's root `CMakeLists.txt` as a project in Rider.
2. Reload the CMake project after adding/changing `CMakePresets.json`.
   If presets are not imported automatically, use **Load CMake Presets**
   from **Find Action** (`Ctrl+Shift+A`).
3. Enable/select `mingw-debug` or `mingw-release` in
   **Settings → Build, Execution, Deployment → CMake**.
4. Select the `CopPlayerAlly` target and use **Build**. Select
   `CopPlayerFngEditor` to build the resource editor, or `all` for both.

If the Rider version does not import presets, create a CMake profile manually:
use Ninja, the desired Debug/Release build type, build directory
`build/mingw-debug` or `build/mingw-release`, and CMake options
`-DCMAKE_TOOLCHAIN_FILE=toolchain-mingw-i686.cmake -DCMAKE_EXPORT_COMPILE_COMMANDS=ON`.

Both profiles produce `CopPlayerAlly.asi`, `CopPlayerFngEditor.exe` and
`compile_commands.json` inside their own build directory. Debug retains debug
information; Release uses the project's existing optimization and strip step.
Local profile overrides belong in the ignored `CMakeUserPresets.json`.

The exact same configuration can be built from Rider's terminal:

```sh
cmake --preset mingw-debug
cmake --build --preset mingw-debug
cmake --preset mingw-release
cmake --build --preset mingw-release
```

The output is a 32-bit Windows DLL with an `.asi` extension. **Build** compiles
it; **Run** cannot launch this DLL as a standalone Linux program. Loading it
requires the game's ASI loader under Windows/Wine. Game deployment remains the
manual process described in the root README. These profiles do not configure
debugger attachment to the game.
