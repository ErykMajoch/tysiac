# tysiac

Bots that learn to play Tysiąc (the Polish card game) by my home rules.

Work in progress. The rules are in [docs/rules.md](docs/rules.md).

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

## Playing in the terminal

`tysiac-cli` plays a three-player game with you as player 0 against two players that pick random legal moves. Type the number of a choice, or `q` to quit. Pass a seed to get the same deal again.

```sh
# Windows after building the release configuration
build/windows/Release/tysiac-cli 42

# Print a saved game with every hand open
build/windows/Release/tysiac-cli replay tests/records/three_player_32.json
```

On Linux the programs are in `build/linux/Release`.

## Checking the engine

```sh
# Plays random games and hands in both rule sets and checks that cards, points and scores stay consistent
build/windows/Release/tysiac-fuzz 1000000

# Random-play hands per second
build/windows/Release/tysiac-bench
```

`ctest` runs `tysiac-fuzz` on 1000 games and 1000 hands per rule set.
