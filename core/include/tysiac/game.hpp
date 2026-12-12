#pragma once

#include <optional>

#include "tysiac/action.hpp"
#include "tysiac/hand.hpp"
#include "tysiac/rng.hpp"
#include "tysiac/rules.hpp"

namespace tysiac {

struct GameState {
    HandContext context;
    HandState hand;
    int hands_played = 0;
};

/// Seat 0 deals first
GameState start_game(const Rules& rules, Rng rng);

int current_player(const GameState& game);

/// Empty once the game is won
ActionSet legal_actions(const GameState& game);

/// Scores a hand as it ends and deals the next unless the game is won
void apply(GameState& game, Action action);

std::optional<int> winner(const GameState& game);

} // namespace tysiac
