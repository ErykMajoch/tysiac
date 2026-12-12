#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <initializer_list>
#include <utility>

#include "tysiac/deal.hpp"

using namespace tysiac;

namespace {

CardSet nines() {
    CardSet set;
    for (int suit = 0; suit < SUITS; ++suit) {
        set.insert(Card(static_cast<Suit>(suit), Rank::Nine));
    }
    return set;
}

/// The ordered deck with the given cards swapped into the given positions
Deck deck_with(std::initializer_list<std::pair<int, Card>> placements) {
    Deck deck = ordered_deck();
    for (auto [position, card] : placements) {
        for (Card& other : deck) {
            if (other == card) {
                std::swap(other, deck[position]);
                break;
            }
        }
    }
    return deck;
}

void check_every_card_placed_once(const Rules& rules, const Deal& deal) {
    CardSet seen = deal.kupka;
    int total = deal.kupka.size();
    for (int seat = 0; seat < rules.players; ++seat) {
        seen = seen | deal.hands[seat];
        total += deal.hands[seat].size();
    }
    CHECK(seen == FULL_DECK);
    CHECK(total == DECK_SIZE);
}

} // namespace

TEST_CASE("three players get 7 cards each and the kupka 3") {
    Rng rng(5);
    Deal deal = tysiac::deal(THREE_PLAYER, rng);
    CHECK(deal.hands[0].size() == 7);
    CHECK(deal.hands[1].size() == 7);
    CHECK(deal.hands[2].size() == 7);
    CHECK(deal.hands[3].empty());
    CHECK(deal.kupka.size() == 3);
}

TEST_CASE("four players get 5 cards each and the kupka 4") {
    Rng rng(5);
    Deal deal = tysiac::deal(FOUR_PLAYER_PAIRS, rng);
    for (int seat = 0; seat < 4; ++seat) {
        CHECK(deal.hands[seat].size() == 5);
    }
    CHECK(deal.kupka.size() == 4);
}

TEST_CASE("every deal places each card exactly once") {
    for (const Rules& rules : {THREE_PLAYER, FOUR_PLAYER_PAIRS}) {
        for (std::uint64_t seed = 0; seed < 1000; ++seed) {
            Rng rng(seed);
            check_every_card_placed_once(rules, deal(rules, rng));
        }
    }
}

TEST_CASE("four nines dealt to one player call for a redeal") {
    Deck deck = deck_with({{7, Card(Suit::Clubs, Rank::Nine)},
                           {8, Card(Suit::Spades, Rank::Nine)},
                           {9, Card(Suit::Hearts, Rank::Nine)},
                           {10, Card(Suit::Diamonds, Rank::Nine)}});
    Deal deal = split_deck(THREE_PLAYER, deck);
    REQUIRE((deal.hands[1] & nines()) == nines());
    CHECK(four_nines_in_a_hand(THREE_PLAYER, deal));
}

TEST_CASE("four nines in the last seat's hand call for a redeal in either mode") {
    for (const Rules& rules : {THREE_PLAYER, FOUR_PLAYER_PAIRS}) {
        int last = rules.players - 1;
        int first_card = last * rules.deal_size;
        Deck deck = deck_with({{first_card, Card(Suit::Clubs, Rank::Nine)},
                               {first_card + 1, Card(Suit::Spades, Rank::Nine)},
                               {first_card + 2, Card(Suit::Hearts, Rank::Nine)},
                               {first_card + 3, Card(Suit::Diamonds, Rank::Nine)}});
        Deal deal = split_deck(rules, deck);
        REQUIRE((deal.hands[last] & nines()) == nines());
        CHECK(four_nines_in_a_hand(rules, deal));
    }
}

TEST_CASE("three nines in a hand and the fourth in the kupka do not call for a redeal") {
    Deck deck = deck_with({{0, Card(Suit::Clubs, Rank::Nine)},
                           {1, Card(Suit::Spades, Rank::Nine)},
                           {2, Card(Suit::Hearts, Rank::Nine)},
                           {23, Card(Suit::Diamonds, Rank::Nine)}});
    Deal deal = split_deck(THREE_PLAYER, deck);
    REQUIRE((deal.hands[0] & nines()).size() == 3);
    REQUIRE(deal.kupka.contains(Card(Suit::Diamonds, Rank::Nine)));
    CHECK(!four_nines_in_a_hand(THREE_PLAYER, deal));
}

TEST_CASE("the deal repeats until no hand holds four nines") {
    for (const Rules& rules : {THREE_PLAYER, FOUR_PLAYER_PAIRS}) {
        int redealt = 0;
        for (std::uint64_t seed = 0; seed < 10000; ++seed) {
            Rng rng(seed);
            Deal deal = tysiac::deal(rules, rng);
            CHECK(!four_nines_in_a_hand(rules, deal));
            if (deal.redeals > 0) {
                ++redealt;
                Rng replay(seed);
                Deck first = ordered_deck();
                shuffle(first, replay);
                CHECK(four_nines_in_a_hand(rules, split_deck(rules, first)));
            }
        }
        CHECK(redealt > 0);
    }
}
