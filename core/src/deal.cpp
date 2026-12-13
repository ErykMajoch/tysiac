#include "tysiac/deal.hpp"

#include <algorithm>
#include <utility>

namespace tysiac {

Deck ordered_deck() {
    Deck deck;
    for (int i = 0; i < DECK_SIZE; ++i) {
        deck[i] = Card(i);
    }
    return deck;
}

void shuffle(Deck& deck, Rng& rng) {
    for (int i = DECK_SIZE - 1; i > 0; --i) {
        std::swap(deck[i], deck[rng.below(i + 1)]);
    }
}

Deal split_deck(const Deck& deck) {
    Deal deal;
    int next = 0;
    for (CardSet& hand : deal.hands) {
        for (int i = 0; i < DEAL_SIZE; ++i) {
            hand.insert(deck[next++]);
        }
    }
    for (int i = 0; i < KUPKA_SIZE; ++i) {
        deal.kupka.insert(deck[next++]);
    }
    return deal;
}

bool four_nines_in_a_hand(const Deal& deal) {
    CardSet nines;
    for (Suit suit : ALL_SUITS) {
        nines.insert(Card(suit, Rank::Nine));
    }
    return std::ranges::any_of(deal.hands, [&](CardSet hand) { return (hand & nines) == nines; });
}

Deal deal(Rng& rng) {
    int redeals = 0;
    while (true) {
        Deck deck = ordered_deck();
        shuffle(deck, rng);
        Deal result = split_deck(deck);
        if (!four_nines_in_a_hand(result)) {
            result.redeals = redeals;
            return result;
        }
        ++redeals;
    }
}

} // namespace tysiac
