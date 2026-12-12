#include "tysiac/deal.hpp"

#include <cstdint>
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
    for (std::uint32_t i = DECK_SIZE - 1; i > 0; --i) {
        std::swap(deck[i], deck[rng.below(i + 1)]);
    }
}

Deal split_deck(const Rules& rules, const Deck& deck) {
    Deal deal;
    int next = 0;
    for (int seat = 0; seat < rules.players; ++seat) {
        for (int i = 0; i < rules.deal_size; ++i) {
            deal.hands[seat].insert(deck[next++]);
        }
    }
    for (int i = 0; i < rules.kupka_size; ++i) {
        deal.kupka.insert(deck[next++]);
    }
    return deal;
}

bool four_nines_in_a_hand(const Rules& rules, const Deal& deal) {
    CardSet nines;
    for (int suit = 0; suit < SUITS; ++suit) {
        nines.insert(Card(static_cast<Suit>(suit), Rank::Nine));
    }
    for (int seat = 0; seat < rules.players; ++seat) {
        if ((deal.hands[seat] & nines) == nines) {
            return true;
        }
    }
    return false;
}

Deal deal(const Rules& rules, Rng& rng) {
    int redeals = 0;
    while (true) {
        Deck deck = ordered_deck();
        shuffle(deck, rng);
        Deal result = split_deck(rules, deck);
        if (!four_nines_in_a_hand(rules, result)) {
            result.redeals = redeals;
            return result;
        }
        ++redeals;
    }
}

} // namespace tysiac
