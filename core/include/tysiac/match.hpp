#pragma once

#include <array>
#include <cstdint>

#include "tysiac/bot.hpp"
#include "tysiac/game.hpp"
#include "tysiac/record.hpp"
#include "tysiac/rules.hpp"

namespace tysiac {

/// A game nobody has won by then stops there, and its places go by score
inline constexpr int MAX_HANDS = 200;

struct PlayedGame {
    GameRecord record;
    GameState game;
};

/// The bot in seat i draws from stream i + 1 of the seed, the deal from stream 0
PlayedGame play_game(const std::array<Bot*, PLAYERS>& bots, std::uint64_t seed, int budget);

} // namespace tysiac
