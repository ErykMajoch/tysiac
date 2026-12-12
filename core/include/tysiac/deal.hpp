#pragma once

#include <array>

#include "tysiac/card.hpp"
#include "tysiac/rng.hpp"
#include "tysiac/rules.hpp"

namespace tysiac {

using Deck = std::array<Card, DECK_SIZE>;

struct Deal {
    /// Indexed by seat
    std::array<CardSet, MAX_PLAYERS> hands;
    CardSet kupka;
    int redeals = 0;
};

/// Cards in index order
Deck ordered_deck();

/// Fisher-Yates
void shuffle(Deck& deck, Rng& rng);

/// Seat 0 takes the first cards of the deck, then seat 1 and so on
Deal split_deck(const Rules& rules, const Deck& deck);

bool four_nines_in_a_hand(const Rules& rules, const Deal& deal);

/// Shuffles and splits until no hand holds all four nines
Deal deal(const Rules& rules, Rng& rng);

} // namespace tysiac
