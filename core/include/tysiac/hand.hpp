#pragma once

#include <array>
#include <cstdint>
#include <optional>

#include "tysiac/action.hpp"
#include "tysiac/card.hpp"
#include "tysiac/deal.hpp"
#include "tysiac/rng.hpp"
#include "tysiac/rules.hpp"

namespace tysiac {

enum class Stage : std::uint8_t { Redeal, Licytacja, Bombka, Give, Raise, Play, Finished };

/// What a hand needs from the game around it
struct HandContext {
    int dealer = 0;
    std::array<int, MAX_PLAYERS> bombki_left{};
};

/// Cards in the order played, the first from the leader
struct Sztych {
    int leader = 0;
    int size = 0;
    std::array<Card, MAX_PLAYERS> cards{};
};

/// Seats run clockwise so the dealer's left is the next seat up
struct HandState {
    Rules rules;
    HandContext context;
    Rng rng;
    Stage stage = Stage::Redeal;
    int to_act = 0;
    std::array<CardSet, MAX_PLAYERS> hands{};
    CardSet kupka{};
    std::array<CardSet, MAX_PLAYERS> received{};
    int contract = OPENING_BID;
    int declarer = 0;
    std::array<bool, MAX_PLAYERS> passed{};
    bool bombka = false;
    std::optional<Suit> trumf{};
    Sztych sztych{};
    std::array<CardSet, MAX_PLAYERS> won{};
    std::array<int, MAX_PLAYERS> sztychy{};
    std::array<int, MAX_PLAYERS> meldunki{};
};

/// Each player is a side in three-player; partners sit opposite in four-player
int side_of(const Rules& rules, int seat);

/// Deals with rng which the hand keeps for any redeal
HandState start_hand(const Rules& rules, const HandContext& context, Rng rng);

HandState start_hand(const Rules& rules, const HandContext& context, const Deal& dealt, Rng rng);

int current_player(const HandState& state);

ActionSet legal_actions(const HandState& state);

void apply(HandState& state, Action action);

} // namespace tysiac
