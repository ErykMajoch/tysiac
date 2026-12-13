# tysiac

Bots that learn to play Tysiąc (the Polish card game) by my home rules.

Work in progress. The rules are in [docs/rules.md](docs/rules.md).

## Building

You need CMake 3.25 or newer (4.2 or newer with Visual Studio 2026) and a C++23 compiler.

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

`tysiac-cli` plays a three-player game with you as player 0 against two bots, random ones unless you name others. Type the number of a choice, or `q` to quit. Pass a seed to get the same deal again.

```sh
# Windows after building the release configuration
build/windows/Release/tysiac-cli 42

# Against greedy as player 1 and random as player 2
build/windows/Release/tysiac-cli 42 greedy random

# Print a saved game with every hand open
build/windows/Release/tysiac-cli replay tests/records/game_32.json
```

On Linux the programs are in `build/linux/Release`.

## Bots

| Bot | Playstyle |
| --- | --- |
| `random` | Any legal move, at random |
| `greedy` | Never bids, gives its lowest cards, declares every meldunek, leads its highest card and follows with its lowest. On 880 it raises to 120 to win. |

`tysiac-match` plays games between three bots, writes every game's record to a file, one per line, and prints wins, first places, mean final score and points per hand for each seat. A game nobody has won after 200 hands stops there.

```sh
# 10,000 games of greedy against two random bots from seed 1
mkdir runs
build/windows/Release/tysiac-match greedy random random 10000 1 runs/greedy_random_random.jsonl
```

## Python

The `tysiac` package runs the same engine from Python. You need [uv](https://docs.astral.sh/uv/) as well as the C++ tools above. `uv sync` builds the module into `.venv` and builds it again whenever the C++ changes.

```sh
uv sync
uv run pytest

# Format and lint
uv run ruff format --check
uv run ruff check
```

```python
import tysiac

greedy, random = tysiac.GreedyBot(), tysiac.RandomBot()
played = tysiac.play_game([greedy, random, random], seed=1)
print(played.game.context.scores, tysiac.to_json(played.record))
```

## Checking the engine

```sh
# Plays random games and hands and checks that cards
build/windows/Release/tysiac-fuzz 1000000

# Random-play hands per second
build/windows/Release/tysiac-bench
```

`ctest` runs `tysiac-fuzz` on 1000 games and 1000 hands.
