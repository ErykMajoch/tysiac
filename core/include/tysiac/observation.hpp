#pragma once

#include <array>
#include <optional>

#include "tysiac/card.hpp"
#include "tysiac/game.hpp"
#include "tysiac/hand.hpp"
#include "tysiac/rules.hpp"

namespace tysiac {

/// What one seat knows of a hand
struct Observation {
    int seat = 0;
    Stage stage = Stage::Redeal;
    HandContext context{};
    CardSet hand{};
    CardSet kupka{};
    std::array<CardSet, PLAYERS> received{};
    int contract = OPENING_BID;
    int declarer = 0;
    std::optional<Suit> trumf{};
    Sztych sztych{};
    std::array<Turn, MAX_TURNS> turns{};
    int turn_count = 0;

    friend bool operator==(const Observation&, const Observation&) = default;
};

/// During the redeal offers only the seat being asked may observe, as nobody else knows an offer is being made
Observation observe(const HandState& state, int seat);

Observation observe(const GameState& game, int seat);

} // namespace tysiac
