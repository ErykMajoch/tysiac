#include <catch2/catch_test_macros.hpp>

#include "tysiac/action.hpp"

using namespace tysiac;

namespace {

ActionSet every_action() {
    ActionSet all;
    all.insert(PAS);
    all.insert(BOMBKA);
    all.insert(NO_BOMBKA);
    all.insert(REDEAL);
    all.insert(NO_REDEAL);
    all.insert(NO_RAISE);
    for (int value = 110; value <= 400; value += 10) {
        all.insert(bid_action(value));
        all.insert(raise_action(value));
    }
    for (int index = 0; index < DECK_SIZE; ++index) {
        all.insert(give_action(Card(index)));
        all.insert(play_action(Card(index)));
    }
    for (int suit = 0; suit < SUITS; ++suit) {
        all.insert(meldunek_action(static_cast<Suit>(suit)));
    }
    return all;
}

} // namespace

TEST_CASE("action indices stay where saved records and trained networks expect them") {
    CHECK(PAS == 0);
    CHECK(bid_action(110) == 1);
    CHECK(bid_action(400) == 30);
    CHECK(BOMBKA == 31);
    CHECK(NO_BOMBKA == 32);
    CHECK(REDEAL == 33);
    CHECK(NO_REDEAL == 34);
    CHECK(give_action(Card(Suit::Clubs, Rank::Nine)) == 35);
    CHECK(give_action(Card(Suit::Diamonds, Rank::Ace)) == 58);
    CHECK(play_action(Card(Suit::Clubs, Rank::Nine)) == 59);
    CHECK(play_action(Card(Suit::Diamonds, Rank::Ace)) == 82);
    CHECK(meldunek_action(Suit::Clubs) == 83);
    CHECK(meldunek_action(Suit::Diamonds) == 86);
    CHECK(raise_action(110) == 87);
    CHECK(raise_action(400) == 116);
    CHECK(NO_RAISE == 117);
    CHECK(ACTION_COUNT == 118);
}

TEST_CASE("bids, raises, cards and meldunki read back as the values they were made from") {
    for (int value = 110; value <= 400; value += 10) {
        CHECK(bid_value(bid_action(value)) == value);
        CHECK(raise_value(raise_action(value)) == value);
    }
    for (int index = 0; index < DECK_SIZE; ++index) {
        CHECK(given_card(give_action(Card(index))) == Card(index));
        CHECK(played_card(play_action(Card(index))) == Card(index));
    }
    for (int suit = 0; suit < SUITS; ++suit) {
        CHECK(meldunek_suit(meldunek_action(static_cast<Suit>(suit))) == static_cast<Suit>(suit));
    }
}

TEST_CASE("every index belongs to one action and they're listed in order") {
    Action expected = 0;
    for (Action action : every_action()) {
        CHECK(action == expected);
        ++expected;
    }
    CHECK(expected == ACTION_COUNT);
}
