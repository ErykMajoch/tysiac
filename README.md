# tysiac

Bots that learn to play Tysiąc (the Polish card game) by my home rules.

Work in progress.

## Building

You need CMake 3.25 or newer (4.2 or newer with Visual Studio 2026) and a C++20 compiler.

```sh
# Windows
cmake --preset windows
cmake --build --preset windows-debug
ctest --preset windows-debug

# Linux
cmake --preset linux
cmake --build --preset linux-debug
ctest --preset linux-debug
```

Swap `-debug` for `-release` for an optimised build.

Formatting follows `.clang-format`. To check it, with clang-format 23 on your `PATH`:

```sh
cmake -P cmake/check_format.cmake
```
