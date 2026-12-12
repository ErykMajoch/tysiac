#pragma once

#include "tysiac/card.hpp"

namespace tysiac {

enum class DeclarerReward { Contract, Total };

struct Rules {
    int players;
    int deal_size;
    int kupka_size;
    bool bid_cap;
    int bombki_per_player;
    bool siadanie;
    DeclarerReward declarer_reward;
    bool under_21_redeal;

    friend constexpr bool operator==(const Rules&, const Rules&) = default;
};

inline constexpr int MAX_PLAYERS = 4;

inline constexpr Rules THREE_PLAYER{
    .players = 3,
    .deal_size = 7,
    .kupka_size = 3,
    .bid_cap = true,
    .bombki_per_player = 3,
    .siadanie = false,
    .declarer_reward = DeclarerReward::Contract,
    .under_21_redeal = true,
};

inline constexpr Rules FOUR_PLAYER_PAIRS{
    .players = 4,
    .deal_size = 5,
    .kupka_size = 4,
    .bid_cap = false,
    .bombki_per_player = 0,
    .siadanie = true,
    .declarer_reward = DeclarerReward::Total,
    .under_21_redeal = false,
};

static_assert(THREE_PLAYER.players * THREE_PLAYER.deal_size + THREE_PLAYER.kupka_size == DECK_SIZE);
static_assert(FOUR_PLAYER_PAIRS.players * FOUR_PLAYER_PAIRS.deal_size +
                  FOUR_PLAYER_PAIRS.kupka_size ==
              DECK_SIZE);

} // namespace tysiac
