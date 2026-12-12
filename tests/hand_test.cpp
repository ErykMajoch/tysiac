#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstdint>
#include <initializer_list>
#include <optional>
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

ActionSet plays(std::initializer_list<Card> list) {
    ActionSet set;
    for (Card card : list) {
        set.insert(play_action(card));
    }
    return set;
}

/// A hand in play where each seat holds only the given cards and the leader is about to lead
HandState in_play(const Rules& rules, std::initializer_list<CardSet> hands, int leader = 0) {
    HandState state = start_hand(rules, {}, Rng(1));
    state.stage = Stage::Play;
    state.hands = {};
    int seat = 0;
    for (CardSet hand : hands) {
        state.hands[seat] = hand;
        ++seat;
    }
    state.to_act = leader;
    state.sztych.leader = leader;
    return state;
}

void play(HandState& state, Card card) { apply(state, play_action(card)); }

/// A three-player hand declared by seat 1 at the first lead. Seat 1 gave the nine and jack of
/// clubs away and holds the king and queen of hearts.
HandState first_sztych() {
    CardSet hand =
        cards({Card(Hearts, King), Card(Hearts, Queen), Card(Clubs, Ace), Card(Clubs, Ten),
               Card(Spades, Ace), Card(Spades, Ten), Card(Diamonds, Nine)});
    CardSet kupka = cards({Card(Clubs, Nine), Card(Spades, Nine), Card(Clubs, Jack)});
    HandState state = start_rigged(THREE_PLAYER, {.dealer = 0}, {{1, hand}}, kupka);
    decline_redeals(state);
    everyone_passes(state);
    give_lowest_cards(state);
    apply(state, NO_RAISE);
    REQUIRE(state.stage == Stage::Play);
    return state;
}

/// A finished hand where each side took the given card points, and one sztych if it took any
/// card
HandState finished(const Rules& rules, const HandContext& context, int declarer, int contract,
                   std::array<int, MAX_PLAYERS> card_points) {
    HandState state = start_hand(rules, context, Rng(1));
    state.stage = Stage::Finished;
    state.hands = {};
    state.declarer = declarer;
    state.contract = contract;
    for (Card card : FULL_DECK) {
        int side = side_of(rules, declarer);
        if (points(card.rank()) > 0) {
            side = 0;
            while (card_points[side] == 0) {
                ++side;
                REQUIRE(side < sides(rules));
            }
            card_points[side] -= points(card.rank());
        }
        state.won[side].insert(card);
    }
    for (int side = 0; side < sides(rules); ++side) {
        state.sztychy[side] = state.won[side].empty() ? 0 : 1;
    }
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

TEST_CASE("random legal actions always finish a hand with every card played exactly once") {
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
            while (state.stage != Stage::Finished) {
                ActionSet legal = legal_actions(state);
                REQUIRE(!legal.empty());
                apply(state, nth(legal, chooser.below(static_cast<std::uint32_t>(legal.size()))));
            }

            if (state.bombka) {
                ++bombki;
                CHECK(state.hands[state.declarer].size() == rules.deal_size + rules.kupka_size);
                continue;
            }
            ++played;
            CardSet taken;
            int cards_taken = 0;
            int sztychy = 0;
            for (int side = 0; side < MAX_PLAYERS; ++side) {
                taken = taken | state.won[side];
                cards_taken += state.won[side].size();
                sztychy += state.sztychy[side];
            }
            CHECK(taken == FULL_DECK);
            CHECK(cards_taken == DECK_SIZE);
            CHECK(sztychy == DECK_SIZE / rules.players);
            for (int seat = 0; seat < rules.players; ++seat) {
                CHECK(state.hands[seat].empty());
            }
        }
        CHECK(played > 0);
        CHECK((bombki > 0) == (rules.bombki_per_player > 0));
    }
}

TEST_CASE("a player holding the led suit must play it") {
    HandState state =
        in_play(THREE_PLAYER, {cards({Card(Hearts, Nine)}),
                               cards({Card(Hearts, Queen), Card(Hearts, Jack), Card(Clubs, Ace)})});
    play(state, Card(Hearts, Nine));
    CHECK(legal_actions(state) == plays({Card(Hearts, Queen), Card(Hearts, Jack)}));
}

TEST_CASE("a player following suit must beat the best card of the led suit if able") {
    HandState state =
        in_play(THREE_PLAYER, {cards({Card(Hearts, Nine)}), cards({Card(Hearts, King)}),
                               cards({Card(Hearts, Ace), Card(Hearts, Jack), Card(Clubs, Nine)})});
    play(state, Card(Hearts, Nine));
    play(state, Card(Hearts, King));
    CHECK(legal_actions(state) == plays({Card(Hearts, Ace)}));
}

TEST_CASE("a player who must beat may choose any card that beats") {
    HandState state =
        in_play(THREE_PLAYER, {cards({Card(Hearts, Nine)}), cards({Card(Hearts, King)}),
                               cards({Card(Hearts, Ten), Card(Hearts, Ace), Card(Hearts, Jack)})});
    play(state, Card(Hearts, Nine));
    play(state, Card(Hearts, King));
    CHECK(legal_actions(state) == plays({Card(Hearts, Ten), Card(Hearts, Ace)}));
}

TEST_CASE("a player who cannot beat the led suit may play any card of it") {
    HandState state =
        in_play(THREE_PLAYER, {cards({Card(Hearts, Ace)}),
                               cards({Card(Hearts, King), Card(Hearts, Nine), Card(Clubs, Ace)})});
    play(state, Card(Hearts, Ace));
    CHECK(legal_actions(state) == plays({Card(Hearts, King), Card(Hearts, Nine)}));
}

TEST_CASE("a player who can follow must still beat the led suit after the sztych is trumped") {
    HandState state = in_play(
        THREE_PLAYER, {cards({Card(Hearts, Jack)}), cards({Card(Clubs, Nine), Card(Spades, Ace)}),
                       cards({Card(Hearts, Queen), Card(Hearts, Nine), Card(Clubs, Ace)})});
    state.trumf = Clubs;
    play(state, Card(Hearts, Jack));
    play(state, Card(Clubs, Nine));
    CHECK(legal_actions(state) == plays({Card(Hearts, Queen)}));
}

TEST_CASE("a player who cannot follow must beat a trumf already in the sztych if able") {
    HandState state = in_play(
        THREE_PLAYER, {cards({Card(Clubs, Ace)}), cards({Card(Spades, Queen)}),
                       cards({Card(Spades, King), Card(Spades, Nine), Card(Diamonds, Ace)})});
    state.trumf = Spades;
    play(state, Card(Clubs, Ace));
    play(state, Card(Spades, Queen));
    CHECK(legal_actions(state) == plays({Card(Spades, King)}));
}

TEST_CASE("a player who cannot follow or beat the trumf in the sztych must play a lower trumf") {
    HandState state =
        in_play(THREE_PLAYER, {cards({Card(Clubs, Ace)}), cards({Card(Spades, Queen)}),
                               cards({Card(Spades, Nine), Card(Diamonds, Ace)})});
    state.trumf = Spades;
    play(state, Card(Clubs, Ace));
    play(state, Card(Spades, Queen));
    CHECK(legal_actions(state) == plays({Card(Spades, Nine)}));
}

TEST_CASE("a player who cannot follow may play any trumf and nothing else when none is in the "
          "sztych") {
    HandState state = in_play(
        THREE_PLAYER, {cards({Card(Clubs, Ace)}),
                       cards({Card(Spades, Nine), Card(Spades, King), Card(Diamonds, Ace)})});
    state.trumf = Spades;
    play(state, Card(Clubs, Ace));
    CHECK(legal_actions(state) == plays({Card(Spades, Nine), Card(Spades, King)}));
}

TEST_CASE("a player with neither the led suit nor a trumf may play any card") {
    HandState state = in_play(THREE_PLAYER, {cards({Card(Clubs, Ace)}),
                                             cards({Card(Hearts, Ace), Card(Diamonds, Nine)})});
    state.trumf = Spades;
    play(state, Card(Clubs, Ace));
    CHECK(legal_actions(state) == plays({Card(Hearts, Ace), Card(Diamonds, Nine)}));
}

TEST_CASE("before the first meldunek a player who cannot follow may play any card") {
    HandState state =
        in_play(THREE_PLAYER, {cards({Card(Clubs, Ace)}),
                               cards({Card(Spades, King), Card(Spades, Nine), Card(Hearts, Ace)})});
    REQUIRE(state.trumf == std::nullopt);
    play(state, Card(Clubs, Ace));
    CHECK(legal_actions(state) ==
          plays({Card(Spades, King), Card(Spades, Nine), Card(Hearts, Ace)}));
}

TEST_CASE("following a trumf lead is following suit") {
    HandState state =
        in_play(THREE_PLAYER, {cards({Card(Hearts, Jack)}),
                               cards({Card(Hearts, Queen), Card(Hearts, Nine), Card(Clubs, Ace)})});
    state.trumf = Hearts;
    play(state, Card(Hearts, Jack));
    CHECK(legal_actions(state) == plays({Card(Hearts, Queen)}));
}

TEST_CASE("a player must beat their partner's winning card if able") {
    HandState state =
        in_play(FOUR_PLAYER_PAIRS, {cards({Card(Hearts, King)}), cards({Card(Hearts, Nine)}),
                                    cards({Card(Hearts, Ace), Card(Hearts, Jack)})});
    play(state, Card(Hearts, King));
    play(state, Card(Hearts, Nine));
    CHECK(legal_actions(state) == plays({Card(Hearts, Ace)}));
}

TEST_CASE("without a trumf in the sztych the best card of the led suit takes it and leads next") {
    HandState state = in_play(THREE_PLAYER, {cards({Card(Hearts, King), Card(Clubs, Nine)}),
                                             cards({Card(Hearts, Ten), Card(Spades, Nine)}),
                                             cards({Card(Clubs, Ace), Card(Diamonds, Nine)})});
    play(state, Card(Hearts, King));
    play(state, Card(Hearts, Ten));
    play(state, Card(Clubs, Ace));
    CHECK(state.stage == Stage::Play);
    CHECK(current_player(state) == 1);
    CHECK(state.sztych.size == 0);
    CHECK(state.won[1] == cards({Card(Hearts, King), Card(Hearts, Ten), Card(Clubs, Ace)}));
    CHECK(state.sztychy == std::array<int, MAX_PLAYERS>{0, 1, 0, 0});
}

TEST_CASE("the highest trumf in the sztych takes it") {
    HandState state = in_play(THREE_PLAYER, {cards({Card(Hearts, Ace), Card(Clubs, Nine)}),
                                             cards({Card(Spades, Nine), Card(Clubs, Jack)}),
                                             cards({Card(Spades, Queen), Card(Clubs, Queen)})});
    state.trumf = Spades;
    play(state, Card(Hearts, Ace));
    play(state, Card(Spades, Nine));
    play(state, Card(Spades, Queen));
    CHECK(current_player(state) == 2);
    CHECK(state.sztychy == std::array<int, MAX_PLAYERS>{0, 0, 1, 0});
}

TEST_CASE("a sztych taken by either partner counts for the pair and the hand ends when the cards "
          "run out") {
    HandState state = in_play(FOUR_PLAYER_PAIRS, {cards({Card(Hearts, Nine), Card(Clubs, Ace)}),
                                                  cards({Card(Hearts, Jack), Card(Clubs, King)}),
                                                  cards({Card(Hearts, Ace), Card(Clubs, Nine)}),
                                                  cards({Card(Hearts, Queen), Card(Clubs, Jack)})});
    for (Card card :
         {Card(Hearts, Nine), Card(Hearts, Jack), Card(Hearts, Ace), Card(Hearts, Queen)}) {
        play(state, card);
    }
    CHECK(current_player(state) == 2);
    for (Card card : {Card(Clubs, Nine), Card(Clubs, Jack), Card(Clubs, Ace), Card(Clubs, King)}) {
        play(state, card);
    }
    CHECK(state.sztychy[0] == 2);
    CHECK(state.sztychy[1] == 0);
    CHECK(state.won[0].size() == 8);
    CHECK(state.stage == Stage::Finished);
    CHECK(legal_actions(state).empty());
}

TEST_CASE("the declarer leads the first sztych and may lead a queen with or without declaring") {
    HandState state = first_sztych();
    CHECK(current_player(state) == 1);
    ActionSet expected =
        plays({Card(Hearts, King), Card(Hearts, Queen), Card(Clubs, Ace), Card(Clubs, Ten),
               Card(Spades, Ace), Card(Spades, Ten), Card(Diamonds, Nine), Card(Spades, Nine)});
    expected.insert(meldunek_action(Hearts));
    CHECK(legal_actions(state) == expected);
}

TEST_CASE("the winner of the first sztych leads the next") {
    HandState state = first_sztych();
    REQUIRE(state.hands[2].contains(Card(Clubs, Nine)));
    REQUIRE(state.hands[0].contains(Card(Spades, King)));
    play(state, Card(Spades, Nine));
    play(state, Card(Clubs, Nine));
    play(state, Card(Spades, King));
    CHECK(current_player(state) == 0);
    CHECK(state.sztychy == std::array<int, MAX_PLAYERS>{1, 0, 0, 0});
}

TEST_CASE("a leader holding a queen without its king is offered no meldunek") {
    HandState state = in_play(THREE_PLAYER, {cards({Card(Hearts, Queen), Card(Diamonds, King)})});
    CHECK(legal_actions(state) == plays({Card(Hearts, Queen), Card(Diamonds, King)}));
}

TEST_CASE("only the player leading a sztych may declare a meldunek") {
    HandState state = in_play(
        THREE_PLAYER, {cards({Card(Clubs, Nine)}),
                       cards({Card(Spades, King), Card(Spades, Queen), Card(Hearts, Ace)})});
    play(state, Card(Clubs, Nine));
    CHECK(legal_actions(state) ==
          plays({Card(Spades, King), Card(Spades, Queen), Card(Hearts, Ace)}));
}

TEST_CASE("leading the king never declares a meldunek") {
    HandState state = in_play(THREE_PLAYER, {cards({Card(Hearts, King), Card(Hearts, Queen)})});
    play(state, Card(Hearts, King));
    CHECK(state.trumf == std::nullopt);
    CHECK(state.meldunki == std::array<int, MAX_PLAYERS>{});
}

TEST_CASE("declaring a meldunek leads the queen, makes its suit trumf for that sztych and the old "
          "trumf plain") {
    HandState state = in_play(THREE_PLAYER, {cards({Card(Hearts, Queen), Card(Hearts, King)}),
                                             cards({Card(Clubs, Ace), Card(Diamonds, Nine)}),
                                             cards({Card(Spades, Nine), Card(Spades, Jack)})});
    state.trumf = Clubs;
    apply(state, meldunek_action(Hearts));
    CHECK(state.sztych.cards[0] == Card(Hearts, Queen));
    CHECK(state.hands[0] == cards({Card(Hearts, King)}));
    CHECK(state.trumf == Hearts);
    CHECK(legal_actions(state) == plays({Card(Clubs, Ace), Card(Diamonds, Nine)}));
    play(state, Card(Clubs, Ace));
    play(state, Card(Spades, Nine));
    CHECK(current_player(state) == 0);
    CHECK(state.won[0].contains(Card(Clubs, Ace)));
}

TEST_CASE("leading the queen without declaring keeps the trumf and scores nothing") {
    HandState state = in_play(THREE_PLAYER, {cards({Card(Hearts, Queen), Card(Hearts, King)}),
                                             cards({Card(Clubs, Ace), Card(Diamonds, Nine)})});
    state.trumf = Clubs;
    play(state, Card(Hearts, Queen));
    CHECK(state.trumf == Clubs);
    CHECK(state.meldunki == std::array<int, MAX_PLAYERS>{});
    CHECK(legal_actions(state) == plays({Card(Clubs, Ace)}));
}

TEST_CASE("a meldunek is recorded for the side that declared it, with or without a sztych") {
    HandState state =
        in_play(THREE_PLAYER,
                {cards({Card(Hearts, Ace), Card(Clubs, Queen), Card(Clubs, King)}),
                 cards({Card(Hearts, Queen), Card(Hearts, King), Card(Spades, Nine)}),
                 cards({Card(Hearts, Nine), Card(Clubs, Jack), Card(Diamonds, Nine)})},
                1);
    apply(state, meldunek_action(Hearts));
    play(state, Card(Hearts, Nine));
    play(state, Card(Hearts, Ace));
    REQUIRE(current_player(state) == 0);
    apply(state, meldunek_action(Clubs));
    play(state, Card(Spades, Nine));
    play(state, Card(Clubs, Jack));

    CHECK(state.trumf == Clubs);
    CHECK(state.meldunki == std::array<int, MAX_PLAYERS>{100, 60, 0, 0});
    CHECK(state.sztychy[1] == 0);
}

TEST_CASE("a king played straight on an opponent's queen scores its meldunek for the pair") {
    HandState state = in_play(FOUR_PLAYER_PAIRS, {cards({Card(Hearts, Queen)}),
                                                  cards({Card(Hearts, King), Card(Spades, Nine)})});
    play(state, Card(Hearts, Queen));
    play(state, Card(Hearts, King));
    CHECK(state.trumf == Hearts);
    CHECK(state.meldunki == std::array<int, MAX_PLAYERS>{0, 60, 0, 0});
}

TEST_CASE("a king does not sit on a queen of another suit") {
    HandState state = in_play(FOUR_PLAYER_PAIRS, {cards({Card(Hearts, Queen)}),
                                                  cards({Card(Spades, King), Card(Clubs, Nine)})});
    play(state, Card(Hearts, Queen));
    play(state, Card(Spades, King));
    CHECK(state.trumf == std::nullopt);
    CHECK(state.meldunki == std::array<int, MAX_PLAYERS>{});
}

TEST_CASE("a king does not sit on a queen when other cards came between them") {
    HandState state =
        in_play(FOUR_PLAYER_PAIRS, {cards({Card(Hearts, Queen)}), cards({Card(Hearts, Nine)}),
                                    cards({Card(Hearts, Jack)}), cards({Card(Hearts, King)})});
    for (Card card :
         {Card(Hearts, Queen), Card(Hearts, Nine), Card(Hearts, Jack), Card(Hearts, King)}) {
        play(state, card);
    }
    CHECK(state.trumf == std::nullopt);
    CHECK(state.meldunki == std::array<int, MAX_PLAYERS>{});
}

TEST_CASE("siadanie works on a queen that was not led and scores without taking the sztych") {
    HandState state =
        in_play(FOUR_PLAYER_PAIRS, {cards({Card(Hearts, Nine)}), cards({Card(Hearts, Queen)}),
                                    cards({Card(Hearts, King)}), cards({Card(Hearts, Ace)})});
    for (Card card :
         {Card(Hearts, Nine), Card(Hearts, Queen), Card(Hearts, King), Card(Hearts, Ace)}) {
        play(state, card);
    }
    CHECK(state.meldunki == std::array<int, MAX_PLAYERS>{60, 0, 0, 0});
    CHECK(state.sztychy[0] == 0);
    CHECK(state.sztychy[1] == 1);
}

TEST_CASE("siadanie makes the suit trumf at once and changes who takes the sztych") {
    HandState state =
        in_play(FOUR_PLAYER_PAIRS, {cards({Card(Spades, Ace)}), cards({Card(Spades, Nine)}),
                                    cards({Card(Hearts, Queen)}), cards({Card(Hearts, King)})});
    for (Card card :
         {Card(Spades, Ace), Card(Spades, Nine), Card(Hearts, Queen), Card(Hearts, King)}) {
        play(state, card);
    }
    CHECK(state.trumf == Hearts);
    CHECK(state.sztychy[0] == 0);
    CHECK(state.sztychy[1] == 1);
    CHECK(current_player(state) == 3);
}

TEST_CASE("after siadanie a player who cannot follow must beat the new trumf if able") {
    HandState state = in_play(
        FOUR_PLAYER_PAIRS,
        {cards({Card(Spades, Ace)}), cards({Card(Hearts, Queen)}), cards({Card(Hearts, King)}),
         cards({Card(Hearts, Ace), Card(Hearts, Nine), Card(Diamonds, Nine)})});
    play(state, Card(Spades, Ace));
    play(state, Card(Hearts, Queen));
    play(state, Card(Hearts, King));
    CHECK(legal_actions(state) == plays({Card(Hearts, Ace)}));
}

TEST_CASE("cards of the siadanie suit played earlier in the sztych count as trumf too") {
    HandState state =
        in_play(FOUR_PLAYER_PAIRS, {cards({Card(Spades, Nine)}), cards({Card(Hearts, Ace)}),
                                    cards({Card(Hearts, Queen)}), cards({Card(Hearts, King)})});
    for (Card card :
         {Card(Spades, Nine), Card(Hearts, Ace), Card(Hearts, Queen), Card(Hearts, King)}) {
        play(state, card);
    }
    CHECK(state.trumf == Hearts);
    CHECK(current_player(state) == 1);
}

TEST_CASE("a king leading a new sztych does not sit on the queen that ended the last one") {
    HandState state =
        in_play(FOUR_PLAYER_PAIRS, {cards({Card(Spades, Ace), Card(Hearts, King)}),
                                    cards({Card(Spades, Nine), Card(Clubs, Nine)}),
                                    cards({Card(Spades, Jack), Card(Clubs, Jack)}),
                                    cards({Card(Hearts, Queen), Card(Diamonds, Nine)})});
    for (Card card :
         {Card(Spades, Ace), Card(Spades, Nine), Card(Spades, Jack), Card(Hearts, Queen)}) {
        play(state, card);
    }
    REQUIRE(current_player(state) == 0);
    play(state, Card(Hearts, King));
    CHECK(state.trumf == std::nullopt);
    CHECK(state.meldunki == std::array<int, MAX_PLAYERS>{});
}

TEST_CASE("a king on an opponent's queen does nothing in three-player") {
    HandState state =
        in_play(THREE_PLAYER, {cards({Card(Spades, Ace)}), cards({Card(Hearts, Queen)}),
                               cards({Card(Hearts, King)})});
    for (Card card : {Card(Spades, Ace), Card(Hearts, Queen), Card(Hearts, King)}) {
        play(state, card);
    }
    CHECK(state.trumf == std::nullopt);
    CHECK(state.meldunki == std::array<int, MAX_PLAYERS>{});
    CHECK(state.sztychy[0] == 1);
}

TEST_CASE("a three-player declarer whose card and meldunek points reach the contract scores "
          "exactly the contract") {
    HandState state = finished(THREE_PLAYER, {}, 0, 120, {90, 20, 10});
    state.meldunki[0] = 40;
    HandResult result = hand_result(state);
    CHECK(result.card_points[0] == 90);
    CHECK(result.meldunki[0] == 40);
    CHECK(result.made);
    CHECK(result.change[0] == 120);
}

TEST_CASE("a declarer short of the contract loses the contract") {
    HandState state = finished(THREE_PLAYER, {.scores = {50, 0, 0}}, 0, 120, {110, 10, 0});
    HandResult result = hand_result(state);
    CHECK(!result.made);
    CHECK(result.change[0] == -120);
}

TEST_CASE("each three-player defender scores its own card and meldunek points") {
    HandState state = finished(THREE_PLAYER, {}, 0, 100, {60, 40, 20});
    state.meldunki = {0, 80, 60, 0};
    CHECK(hand_result(state).change == std::array<int, MAX_PLAYERS>{-100, 120, 80, 0});
}

TEST_CASE("meldunek points count only for a side that took a sztych") {
    HandState state = finished(THREE_PLAYER, {}, 0, 100, {100, 20, 0});
    state.meldunki[2] = 60;
    REQUIRE(state.sztychy[2] == 0);
    CHECK(hand_result(state).meldunki[2] == 0);
    CHECK(hand_result(state).change[2] == 0);

    state.sztychy[2] = 1;
    CHECK(hand_result(state).meldunki[2] == 60);
    CHECK(hand_result(state).change[2] == 60);
}

TEST_CASE("a four-player pair that makes its contract scores its whole total and the other pair "
          "its own points") {
    HandState state = finished(FOUR_PLAYER_PAIRS, {}, 1, 100, {30, 90});
    state.meldunki = {60, 40, 0, 0};
    HandResult result = hand_result(state);
    CHECK(result.made);
    CHECK(result.change == std::array<int, MAX_PLAYERS>{90, 130, 0, 0});
}

TEST_CASE("siadanie scores nothing for a pair that takes no sztych in the hand") {
    HandState state =
        in_play(FOUR_PLAYER_PAIRS, {cards({Card(Hearts, Nine)}), cards({Card(Hearts, Queen)}),
                                    cards({Card(Hearts, King)}), cards({Card(Hearts, Ace)})});
    for (Card card :
         {Card(Hearts, Nine), Card(Hearts, Queen), Card(Hearts, King), Card(Hearts, Ace)}) {
        play(state, card);
    }
    REQUIRE(state.stage == Stage::Finished);
    REQUIRE(state.meldunki[0] == 60);
    CHECK(hand_result(state).meldunki[0] == 0);
}

TEST_CASE("a declarer's gain that would end between 880 and 1000 stops at 880") {
    HandState state = finished(THREE_PLAYER, {.scores = {800, 0, 0}}, 0, 150, {120, 0, 0});
    state.meldunki[0] = 40;
    CHECK(hand_result(state).change[0] == 80);
}

TEST_CASE("a defender's gain stops at 880") {
    HandState state = finished(THREE_PLAYER, {.scores = {0, 850, 0}}, 0, 100, {80, 40, 0});
    CHECK(hand_result(state).change[1] == 30);
}

TEST_CASE("a defender on 870 who takes 130 stops at 880 and does not win") {
    HandState state = finished(THREE_PLAYER, {.scores = {0, 870, 0}}, 0, 100, {80, 30, 10});
    state.meldunki[1] = 100;
    CHECK(hand_result(state).change[1] == 10);
}

TEST_CASE("a side on 880 scores nothing as a defender whatever it takes") {
    HandState state = finished(THREE_PLAYER, {.scores = {0, 880, 0}}, 0, 100, {80, 40, 0});
    state.meldunki[1] = 60;
    HandResult result = hand_result(state);
    REQUIRE(result.card_points[1] + result.meldunki[1] == 100);
    CHECK(result.change[1] == 0);
}

TEST_CASE("a declarer who makes a contract that takes the side to 1000 passes 880") {
    HandState on_880 = finished(THREE_PLAYER, {.scores = {880, 0, 0}}, 0, 120, {120, 0, 0});
    CHECK(hand_result(on_880).change[0] == 120);

    HandState on_870 = finished(THREE_PLAYER, {.scores = {870, 0, 0}}, 0, 130, {90, 30, 0});
    on_870.meldunki[0] = 40;
    CHECK(hand_result(on_870).change[0] == 130);
}

TEST_CASE("a three-player declarer on 880 who makes a contract of 110 stays on 880") {
    HandState state = finished(THREE_PLAYER, {.scores = {880, 0, 0}}, 0, 110, {120, 0, 0});
    HandResult result = hand_result(state);
    CHECK(result.made);
    CHECK(result.change[0] == 0);
}

TEST_CASE("a side on 880 that fails a contract of 120 drops to 760") {
    HandState state = finished(THREE_PLAYER, {.scores = {880, 0, 0}}, 0, 120, {100, 20, 0});
    CHECK(hand_result(state).change[0] == -120);
}

TEST_CASE("a four-player pair on 880 scores only as the declaring pair") {
    HandState wins = finished(FOUR_PLAYER_PAIRS, {.scores = {880, 880}}, 2, 100, {100, 20});
    wins.meldunki[0] = 40;
    CHECK(hand_result(wins).change == std::array<int, MAX_PLAYERS>{140, 0, 0, 0});

    HandState short_of_1000 = finished(FOUR_PLAYER_PAIRS, {.scores = {880, 0}}, 0, 100, {110, 10});
    CHECK(hand_result(short_of_1000).change == std::array<int, MAX_PLAYERS>{0, 10, 0, 0});
}

TEST_CASE("after a bombka the declarer scores nothing and each opponent 60") {
    HandState state =
        declared(THREE_PLAYER, {.dealer = 0, .bombki_left = {3, 3, 3}, .scores = {100, 200, 300}});
    apply(state, BOMBKA);
    HandResult result = hand_result(state);
    CHECK(!result.made);
    CHECK(result.card_points == std::array<int, MAX_PLAYERS>{});
    CHECK(result.change == std::array<int, MAX_PLAYERS>{60, 0, 60, 0});
}

TEST_CASE("a bombka takes an opponent on 850 only to 880 and gives one on 880 nothing") {
    HandState state =
        declared(THREE_PLAYER, {.dealer = 0, .bombki_left = {3, 3, 3}, .scores = {850, 0, 880}});
    apply(state, BOMBKA);
    CHECK(hand_result(state).change == std::array<int, MAX_PLAYERS>{30, 0, 0, 0});
}

TEST_CASE("a declarer on 880 may still declare a bombka") {
    HandState state =
        declared(THREE_PLAYER, {.dealer = 0, .bombki_left = {3, 3, 3}, .scores = {0, 880, 0}});
    REQUIRE(state.stage == Stage::Bombka);
    apply(state, BOMBKA);
    CHECK(hand_result(state).change == std::array<int, MAX_PLAYERS>{60, 0, 60, 0});
}
