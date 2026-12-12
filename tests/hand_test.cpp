#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <initializer_list>
#include <utility>
#include <vector>

#include "tysiac/hand.hpp"

using namespace tysiac;
using enum Suit;
using enum Rank;

namespace {

CardSet cards(std::initializer_list<Card> list) {
    CardSet set;
    for (Card card : list) {
        set.insert(card);
    }
    return set;
}

ActionSet actions(std::initializer_list<Action> list) {
    ActionSet set;
    for (Action action : list) {
        set.insert(action);
    }
    return set;
}

/// The given cards in the given seats and the kupka, with the rest of the deck filling the
/// hands from seat 0 and then the kupka in index order
Deal rigged(const Rules& rules, std::initializer_list<std::pair<int, CardSet>> hands,
            CardSet kupka = {}) {
    Deal deal;
    deal.kupka = kupka;
    CardSet rest = FULL_DECK - kupka;
    for (auto [seat, hand] : hands) {
        deal.hands[seat] = hand;
        rest = rest - hand;
    }
    auto next = rest.begin();
    for (int seat = 0; seat < rules.players; ++seat) {
        while (deal.hands[seat].size() < rules.deal_size) {
            deal.hands[seat].insert(*next);
            ++next;
        }
    }
    while (deal.kupka.size() < rules.kupka_size) {
        deal.kupka.insert(*next);
        ++next;
    }
    return deal;
}

HandState start_rigged(const Rules& rules, const HandContext& context,
                       std::initializer_list<std::pair<int, CardSet>> hands, CardSet kupka = {}) {
    return start_hand(rules, context, rigged(rules, hands, kupka), Rng(1));
}

void decline_redeals(HandState& state) {
    while (state.stage == Stage::Redeal) {
        apply(state, NO_REDEAL);
    }
}

void everyone_passes(HandState& state) {
    while (state.stage == Stage::Licytacja) {
        apply(state, PAS);
    }
}

void give_lowest_cards(HandState& state) {
    while (state.stage == Stage::Give) {
        apply(state, give_action(*state.hands[state.declarer].begin()));
    }
}

/// A hand at the start of the licytacja
HandState bidding(const Rules& rules, const HandContext& context) {
    HandState state = start_hand(rules, context, Rng(1));
    decline_redeals(state);
    return state;
}

/// A hand where everyone passed so the dealer's left declares at 100
HandState declared(const Rules& rules, const HandContext& context) {
    HandState state = bidding(rules, context);
    everyone_passes(state);
    return state;
}

Action nth(const ActionSet& set, std::uint32_t n) {
    auto it = set.begin();
    for (; n > 0; --n) {
        ++it;
    }
    return *it;
}

} // namespace

TEST_CASE("a player whose dealt cards are worth 20 is offered a redeal") {
    CardSet hand =
        cards({Card(Clubs, Ten), Card(Clubs, King), Card(Spades, King), Card(Clubs, Jack),
               Card(Clubs, Nine), Card(Spades, Nine), Card(Hearts, Nine)});
    REQUIRE(redeal_total(hand) == 20);
    HandState state = start_rigged(THREE_PLAYER, {.dealer = 0}, {{1, hand}});
    CHECK(state.stage == Stage::Redeal);
    CHECK(current_player(state) == 1);
    CHECK(legal_actions(state) == actions({REDEAL, NO_REDEAL}));
}

TEST_CASE("a player whose dealt cards are worth 21 is not offered a redeal") {
    CardSet hand =
        cards({Card(Clubs, Ten), Card(Clubs, King), Card(Clubs, Queen), Card(Clubs, Jack),
               Card(Spades, Jack), Card(Clubs, Nine), Card(Spades, Nine)});
    REQUIRE(redeal_total(hand) == 21);
    HandState state = start_rigged(THREE_PLAYER, {.dealer = 0}, {{1, hand}});
    CHECK(state.stage == Stage::Licytacja);
}

TEST_CASE("a refused redeal is offered to the next poor hand from the dealer's left, then "
          "bidding starts") {
    CardSet poor =
        cards({Card(Clubs, King), Card(Spades, King), Card(Clubs, Jack), Card(Spades, Jack),
               Card(Clubs, Nine), Card(Spades, Nine), Card(Hearts, Nine)});
    CardSet dealers =
        cards({Card(Clubs, Queen), Card(Spades, Queen), Card(Hearts, Queen), Card(Hearts, Jack),
               Card(Diamonds, Jack), Card(Diamonds, Nine), Card(Hearts, King)});
    HandState state = start_rigged(THREE_PLAYER, {.dealer = 1}, {{2, poor}, {1, dealers}});
    REQUIRE(redeal_total(state.hands[0]) >= 21);

    CHECK(state.stage == Stage::Redeal);
    CHECK(current_player(state) == 2);
    apply(state, NO_REDEAL);
    CHECK(state.stage == Stage::Redeal);
    CHECK(current_player(state) == 1);
    apply(state, NO_REDEAL);
    CHECK(state.stage == Stage::Licytacja);
    CHECK(state.hands[2] == poor);
}

TEST_CASE("taking a redeal deals again for the same dealer and runs the offers again") {
    CardSet hand =
        cards({Card(Clubs, Ten), Card(Clubs, King), Card(Spades, King), Card(Clubs, Jack),
               Card(Clubs, Nine), Card(Spades, Nine), Card(Hearts, Nine)});
    int offered_again = 0;
    for (std::uint64_t seed = 0; seed < 100; ++seed) {
        HandState state =
            start_hand(THREE_PLAYER, {.dealer = 2}, rigged(THREE_PLAYER, {{0, hand}}), Rng(seed));
        REQUIRE(current_player(state) == 0);
        apply(state, REDEAL);

        HandState fresh = start_hand(THREE_PLAYER, {.dealer = 2}, Rng(seed));
        CHECK(state.hands == fresh.hands);
        CHECK(state.kupka == fresh.kupka);
        CHECK(state.stage == fresh.stage);
        CHECK(current_player(state) == current_player(fresh));
        if (state.stage == Stage::Redeal) {
            ++offered_again;
        }
    }
    CHECK(offered_again > 0);
}

TEST_CASE("a four-player hand offers no redeal") {
    CardSet hand = cards({Card(Clubs, Nine), Card(Spades, Nine), Card(Hearts, Nine),
                          Card(Clubs, Jack), Card(Spades, Jack)});
    HandState state = start_rigged(FOUR_PLAYER_PAIRS, {.dealer = 0}, {{1, hand}});
    CHECK(state.stage == Stage::Licytacja);
}

TEST_CASE("the dealer's left holds 100 without choosing and the next player bids first") {
    for (const Rules& rules : {THREE_PLAYER, FOUR_PLAYER_PAIRS}) {
        HandState state = bidding(rules, {.dealer = rules.players - 1});
        CHECK(state.stage == Stage::Licytacja);
        CHECK(state.contract == 100);
        CHECK(state.declarer == 0);
        CHECK(current_player(state) == 1);
    }
}

TEST_CASE("when everyone else passes, the dealer's left plays at 100") {
    for (const Rules& rules : {THREE_PLAYER, FOUR_PLAYER_PAIRS}) {
        HandState state = bidding(rules, {.dealer = 0});
        int passes = 0;
        while (state.stage == Stage::Licytacja) {
            CHECK(current_player(state) != 1);
            apply(state, PAS);
            ++passes;
        }
        CHECK(passes == rules.players - 1);
        CHECK(state.declarer == 1);
        CHECK(state.contract == 100);
    }
}

TEST_CASE("bids rise in tens above the highest bid up to 400") {
    HandState state = bidding(FOUR_PLAYER_PAIRS, {.dealer = 0});
    apply(state, bid_action(150));

    ActionSet expected = actions({PAS});
    for (int value = 160; value <= 400; value += 10) {
        expected.insert(bid_action(value));
    }
    CHECK(legal_actions(state) == expected);

    apply(state, bid_action(400));
    CHECK(legal_actions(state) == actions({PAS}));
}

TEST_CASE("bidding goes clockwise and skips players who have passed") {
    HandState state = bidding(FOUR_PLAYER_PAIRS, {.dealer = 0});
    std::vector<int> asked;
    for (Action action : {PAS, bid_action(110), bid_action(120), bid_action(130), PAS, PAS}) {
        asked.push_back(current_player(state));
        apply(state, action);
    }
    CHECK(asked == std::vector<int>{2, 3, 0, 1, 3, 0});
    CHECK(state.stage != Stage::Licytacja);
    CHECK(state.declarer == 1);
    CHECK(state.contract == 130);
}

TEST_CASE("the last player left in the bidding declares at their highest bid") {
    HandState state = bidding(THREE_PLAYER, {.dealer = 0});
    apply(state, bid_action(110));
    apply(state, PAS);
    apply(state, PAS);
    CHECK(state.stage != Stage::Licytacja);
    CHECK(state.declarer == 2);
    CHECK(state.contract == 110);
}

TEST_CASE("the declarer takes the kupka into hand") {
    for (const Rules& rules : {THREE_PLAYER, FOUR_PLAYER_PAIRS}) {
        HandState state = bidding(rules, {.dealer = 0});
        CardSet dealt = state.hands[1];
        CardSet kupka = state.kupka;
        everyone_passes(state);
        CHECK(state.hands[1] == (dealt | kupka));
        CHECK(state.hands[1].size() == rules.deal_size + rules.kupka_size);
    }
}

TEST_CASE("in three-player a bid above 120 needs a king and queen of one suit in hand") {
    CardSet split =
        cards({Card(Hearts, King), Card(Diamonds, Queen), Card(Clubs, Ace), Card(Spades, Ace),
               Card(Hearts, Ace), Card(Diamonds, Ace), Card(Clubs, Ten)});
    HandState without = start_rigged(THREE_PLAYER, {.dealer = 0}, {{2, split}});
    decline_redeals(without);
    REQUIRE(current_player(without) == 2);
    CHECK(legal_actions(without).contains(bid_action(120)));
    CHECK(!legal_actions(without).contains(bid_action(130)));

    CardSet with =
        cards({Card(Hearts, King), Card(Hearts, Queen), Card(Clubs, Ace), Card(Spades, Ace),
               Card(Hearts, Ace), Card(Diamonds, Ace), Card(Clubs, Ten)});
    HandState state = start_rigged(THREE_PLAYER, {.dealer = 0}, {{2, with}});
    decline_redeals(state);
    REQUIRE(current_player(state) == 2);
    CHECK(legal_actions(state).contains(bid_action(130)));
    CHECK(legal_actions(state).contains(bid_action(400)));
}

TEST_CASE("in four-player a bid above 120 needs no king and queen") {
    CardSet hand = cards({Card(Clubs, Nine), Card(Spades, Nine), Card(Hearts, Jack),
                          Card(Diamonds, Jack), Card(Clubs, Ace)});
    HandState state = start_rigged(FOUR_PLAYER_PAIRS, {.dealer = 0}, {{2, hand}});
    REQUIRE(current_player(state) == 2);
    CHECK(legal_actions(state).contains(bid_action(130)));
    CHECK(legal_actions(state).contains(bid_action(400)));
}

TEST_CASE("a three-player declarer with a bombka left decides on it after taking the kupka") {
    HandState state = declared(THREE_PLAYER, {.dealer = 0, .bombki_left = {0, 1, 0}});
    CHECK(state.stage == Stage::Bombka);
    CHECK(current_player(state) == 1);
    CHECK(state.hands[1].size() == 10);
    CHECK(legal_actions(state) == actions({BOMBKA, NO_BOMBKA}));
}

TEST_CASE("a bombka ends the hand before any card is given") {
    HandState state = declared(THREE_PLAYER, {.dealer = 0, .bombki_left = {3, 3, 3}});
    apply(state, BOMBKA);
    CHECK(state.stage == Stage::Finished);
    CHECK(state.bombka);
    CHECK(legal_actions(state).empty());
    CHECK(state.hands[1].size() == 10);
    CHECK(state.received[0].empty());
    CHECK(state.received[2].empty());
}

TEST_CASE("declining the bombka moves on to giving cards") {
    HandState state = declared(THREE_PLAYER, {.dealer = 0, .bombki_left = {3, 3, 3}});
    apply(state, NO_BOMBKA);
    CHECK(state.stage == Stage::Give);
    CHECK(!state.bombka);
    CHECK(current_player(state) == 1);
}

TEST_CASE("a declarer with no bombki left is not offered one") {
    HandState state = declared(THREE_PLAYER, {.dealer = 0, .bombki_left = {3, 0, 3}});
    CHECK(state.stage == Stage::Give);
}

TEST_CASE("a four-player hand never offers a bombka") {
    HandState state = declared(FOUR_PLAYER_PAIRS, {.dealer = 0, .bombki_left = {3, 3, 3, 3}});
    CHECK(state.stage == Stage::Give);
}

TEST_CASE("the declarer gives one card to each other player clockwise from their left") {
    for (const Rules& rules : {THREE_PLAYER, FOUR_PLAYER_PAIRS}) {
        HandState state = declared(rules, {.dealer = 0});
        for (int recipient : {2, 3, 0}) {
            if (recipient >= rules.players) {
                continue;
            }
            REQUIRE(state.stage == Stage::Give);
            CHECK(current_player(state) == 1);
            Card card = *state.hands[1].begin();
            apply(state, give_action(card));
            CHECK(state.received[recipient] == cards({card}));
            CHECK(state.hands[recipient].contains(card));
            CHECK(!state.hands[1].contains(card));
        }
        CHECK(state.stage == Stage::Raise);
        for (int seat = 0; seat < rules.players; ++seat) {
            CHECK(state.hands[seat].size() == DECK_SIZE / rules.players);
        }
    }
}

TEST_CASE("the declarer may give any card in hand kupka cards included") {
    for (const Rules& rules : {THREE_PLAYER, FOUR_PLAYER_PAIRS}) {
        HandState state = declared(rules, {.dealer = 0});
        ActionSet expected;
        for (Card card : state.hands[1]) {
            expected.insert(give_action(card));
        }
        for (Card card : state.kupka) {
            CHECK(expected.contains(give_action(card)));
        }
        CHECK(legal_actions(state) == expected);
    }
}

TEST_CASE("after giving, the declarer may keep the contract or raise it in tens up to 400") {
    HandState state = bidding(FOUR_PLAYER_PAIRS, {.dealer = 0});
    apply(state, bid_action(150));
    everyone_passes(state);
    give_lowest_cards(state);
    REQUIRE(state.stage == Stage::Raise);

    ActionSet expected = actions({NO_RAISE});
    for (int value = 160; value <= 400; value += 10) {
        expected.insert(raise_action(value));
    }
    CHECK(legal_actions(state) == expected);

    SECTION("keeping the contract") {
        apply(state, NO_RAISE);
        CHECK(state.contract == 150);
    }
    SECTION("raising it") {
        apply(state, raise_action(250));
        CHECK(state.contract == 250);
    }
    CHECK(state.stage == Stage::Play);
    CHECK(current_player(state) == 2);
}

TEST_CASE("in three-player a raise above 120 needs a king and queen in hand after giving") {
    SECTION("the queen given away") {
        CardSet hand =
            cards({Card(Hearts, King), Card(Hearts, Queen), Card(Clubs, Ace), Card(Spades, Ace),
                   Card(Hearts, Ace), Card(Diamonds, Ace), Card(Clubs, Ten)});
        CardSet kupka = cards({Card(Clubs, Nine), Card(Spades, Nine), Card(Hearts, Nine)});
        HandState state = start_rigged(THREE_PLAYER, {.dealer = 0}, {{1, hand}}, kupka);
        decline_redeals(state);
        everyone_passes(state);
        apply(state, give_action(Card(Hearts, Queen)));
        apply(state, give_action(Card(Clubs, Nine)));
        REQUIRE(state.stage == Stage::Raise);
        CHECK(legal_actions(state).contains(raise_action(120)));
        CHECK(!legal_actions(state).contains(raise_action(130)));
    }
    SECTION("the queen found in the kupka") {
        CardSet hand =
            cards({Card(Spades, King), Card(Clubs, Ace), Card(Spades, Ace), Card(Hearts, Ace),
                   Card(Diamonds, Ace), Card(Clubs, Ten), Card(Spades, Ten)});
        CardSet kupka = cards({Card(Spades, Queen), Card(Clubs, Nine), Card(Spades, Nine)});
        HandState state = start_rigged(THREE_PLAYER, {.dealer = 0}, {{1, hand}}, kupka);
        decline_redeals(state);
        everyone_passes(state);
        apply(state, give_action(Card(Clubs, Nine)));
        apply(state, give_action(Card(Spades, Nine)));
        REQUIRE(state.stage == Stage::Raise);
        CHECK(legal_actions(state).contains(raise_action(130)));
    }
}

TEST_CASE("in four-player a raise above 120 needs no king and queen") {
    CardSet hand = cards({Card(Clubs, Nine), Card(Spades, Nine), Card(Hearts, Nine),
                          Card(Clubs, Jack), Card(Spades, Jack)});
    CardSet kupka =
        cards({Card(Hearts, Jack), Card(Diamonds, Jack), Card(Clubs, Ace), Card(Spades, Ace)});
    HandState state = start_rigged(FOUR_PLAYER_PAIRS, {.dealer = 0}, {{1, hand}}, kupka);
    everyone_passes(state);
    give_lowest_cards(state);
    REQUIRE(state.stage == Stage::Raise);
    CHECK(legal_actions(state).contains(raise_action(400)));
}

TEST_CASE("random legal actions always take a hand from the deal to play or a bombka") {
    for (const Rules& rules : {THREE_PLAYER, FOUR_PLAYER_PAIRS}) {
        int played = 0;
        int bombki = 0;
        for (std::uint64_t seed = 0; seed < 2000; ++seed) {
            Rng chooser(seed, 1);
            HandContext context{.dealer = static_cast<int>(seed % rules.players)};
            for (int& left : context.bombki_left) {
                left = static_cast<int>(chooser.below(4));
            }
            HandState state = start_hand(rules, context, Rng(seed));
            while (state.stage != Stage::Play && state.stage != Stage::Finished) {
                ActionSet legal = legal_actions(state);
                REQUIRE(!legal.empty());
                apply(state, nth(legal, chooser.below(static_cast<std::uint32_t>(legal.size()))));
            }

            CardSet seen;
            int total = 0;
            for (int seat = 0; seat < rules.players; ++seat) {
                seen = seen | state.hands[seat];
                total += state.hands[seat].size();
            }
            CHECK(seen == FULL_DECK);
            CHECK(total == DECK_SIZE);
            if (state.stage == Stage::Play) {
                ++played;
                for (int seat = 0; seat < rules.players; ++seat) {
                    CHECK(state.hands[seat].size() == DECK_SIZE / rules.players);
                }
            } else {
                ++bombki;
                CHECK(state.bombka);
                CHECK(state.hands[state.declarer].size() == rules.deal_size + rules.kupka_size);
            }
        }
        CHECK(played > 0);
        CHECK((bombki > 0) == (rules.bombki_per_player > 0));
    }
}
