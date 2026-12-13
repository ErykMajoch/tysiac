#pragma once

#include <array>
#include <cassert>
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
    std::array<int, PLAYERS> bombki_left{};
    std::array<int, PLAYERS> scores{};

    friend bool operator==(const HandContext&, const HandContext&) = default;
};

/// Cards in the order played, the first from the leader
struct Sztych {
    int leader = 0;
    int size = 0;
    std::array<Card, PLAYERS> cards{};

    friend bool operator==(const Sztych&, const Sztych&) = default;
};

/// A bid, pas, bombka decision, raise or card that everyone at the table saw
struct Turn {
    std::uint8_t seat = 0;
    std::uint8_t action = 0;

    constexpr Turn() = default;
    constexpr Turn(int by, Action taken)
        : seat(static_cast<std::uint8_t>(by)), action(static_cast<std::uint8_t>(taken)) {
        assert(by >= 0 && by < PLAYERS && taken >= 0 && taken < ACTION_COUNT);
    }

    friend constexpr bool operator==(Turn, Turn) = default;
};

/// Every bid, the two pas that end the bidding, the bombka and raise decisions and every card
inline constexpr int MAX_TURNS = BID_VALUES + (PLAYERS - 1) + 2 + DECK_SIZE;

/// Seats run clockwise so the dealer's left is the next seat up
struct HandState {
    HandContext context;
    Rng rng;
    Stage stage = Stage::Redeal;
    int to_act = 0;
    std::array<CardSet, PLAYERS> hands{};
    CardSet kupka{};
    std::array<CardSet, PLAYERS> received{};
    int contract = OPENING_BID;
    int declarer = 0;
    std::array<bool, PLAYERS> passed{};
    bool bombka = false;
    std::optional<Suit> trumf{};
    Sztych sztych{};
    std::array<CardSet, PLAYERS> won{};
    std::array<int, PLAYERS> sztychy{};
    std::array<int, PLAYERS> meldunki{};
    std::array<Turn, MAX_TURNS> turns{};
    int turn_count = 0;
};

struct HandResult {
    std::array<int, PLAYERS> card_points{};
    std::array<int, PLAYERS> meldunki{};
    bool made = false; // False after a bombka
    std::array<int, PLAYERS> change{};
};

/// Deals with rng which the hand keeps for any redeal
HandState start_hand(const HandContext& context, Rng rng);

HandState start_hand(const HandContext& context, const Deal& dealt, Rng rng);

int current_player(const HandState& state);

/// Who gets the declarer's next card
int next_recipient(const HandState& state);

ActionSet legal_actions(const HandState& state);

void apply(HandState& state, Action action);

/// Scored against the scores in the hand's context
HandResult hand_result(const HandState& state);

} // namespace tysiac
