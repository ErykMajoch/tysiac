#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "tysiac/action.hpp"
#include "tysiac/game.hpp"
#include "tysiac/rules.hpp"

namespace tysiac {

/// Enough to play a game again anywhere
struct GameRecord {
    Rules rules;
    std::uint64_t seed = 0;
    std::vector<Action> actions{};
};

/// Throws std::runtime_error on an action that isn't legal
GameState replay(const GameRecord& record);

std::string to_json(const GameRecord& record);

/// Throws std::runtime_error on text that is not a record
GameRecord record_from_json(std::string_view text);

} // namespace tysiac
