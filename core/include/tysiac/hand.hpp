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

/// No score may sit above this and below the winning score
inline constexpr int LOCK_SCORE = 880;
inline constexpr int WINNING_SCORE = 1000;

/// What a hand needs from the game around it
struct HandContext {
    int dealer = 0;
    std::array<int, MAX_PLAYERS> bombki_left{};
    std::array<int, MAX_PLAYERS> scores{};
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

struct HandResult {
    std::array<int, MAX_PLAYERS> card_points{};
    std::array<int, MAX_PLAYERS> meldunki{};
    bool made = false; // False after a bombka
    std::array<int, MAX_PLAYERS> change{};
};

/// Each player is a side in three-player, partners sit opposite in four-player
int side_of(const Rules& rules, int seat);

int sides(const Rules& rules);

/// Deals with rng which the hand keeps for any redeal
HandState start_hand(const Rules& rules, const HandContext& context, Rng rng);

HandState start_hand(const Rules& rules, const HandContext& context, const Deal& dealt, Rng rng);

int current_player(const HandState& state);

/// Who gets the declarer's next card
int next_recipient(const HandState& state);

ActionSet legal_actions(const HandState& state);

void apply(HandState& state, Action action);

/// Scored against the scores in the hand's context
HandResult hand_result(const HandState& state);

} // namespace tysiac
