#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <initializer_list>
#include <optional>

#include "tysiac/bot.hpp"
#include "tysiac/observation.hpp"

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

Action greedy(const HandState& state) {
    GreedyBot bot;
    Rng rng(0);
    int seat = current_player(state);
    return bot.choose(observe(state, seat), legal_actions(state), 0, rng);
}

/// A hand in play where each seat holds only the given cards and seat 0 is about to lead
HandState in_play(std::initializer_list<CardSet> hands, std::optional<Suit> trumf = std::nullopt) {
    HandState state = start_hand({}, Rng(1));
    state.stage = Stage::Play;
    state.hands = {};
    int seat = 0;
    for (CardSet hand : hands) {
        state.hands[seat] = hand;
        ++seat;
    }
    state.to_act = 0;
    state.sztych.leader = 0;
    state.trumf = trumf;
    return state;
}

void play(HandState& state, Card card) { apply(state, play_action(card)); }

} // namespace

TEST_CASE("greedy never asks for a redeal, bids, declares a bombka or raises") {
    int redeals_offered = 0;
    for (std::uint64_t seed = 0; seed < 200; ++seed) {
        HandContext context{.dealer = static_cast<int>(seed % PLAYERS)};
        context.bombki_left.fill(BOMBKI_PER_PLAYER);
        HandState state = start_hand(context, Rng(seed));
        while (state.stage != Stage::Play) {
            Action action = greedy(state);
            switch (state.stage) {
            case Stage::Redeal:
                ++redeals_offered;
                CHECK(action == NO_REDEAL);
                break;
            case Stage::Licytacja:
                CHECK(action == PAS);
                break;
            case Stage::Bombka:
                CHECK(action == NO_BOMBKA);
                break;
            case Stage::Raise:
                CHECK(action == NO_RAISE);
                break;
            default:
                break;
            }
            apply(state, action);
        }
        CHECK(state.contract == OPENING_BID);
    }
    CHECK(redeals_offered > 0);
}

TEST_CASE("greedy raises to 120 when it is the declarer on 880 and not when someone else is") {
    for (int on_880 : {1, 2}) {
        HandContext context{.dealer = 0};
        context.scores[on_880] = LOCK_SCORE;
        HandState state = start_hand(context, Rng(3));
        while (state.stage != Stage::Raise) {
            apply(state, greedy(state));
        }
        REQUIRE(state.declarer == 1);
        CHECK(greedy(state) == (on_880 == 1 ? raise_action(120) : NO_RAISE));
    }
}

TEST_CASE("greedy gives away its lowest cards by rank and then by suit") {
    CardSet hand = cards(
        {Card(Hearts, Nine), Card(Spades, Nine), Card(Clubs, Jack), Card(Clubs, Ace), Card(Diamonds, Ten),
         Card(Hearts, King), Card(Hearts, Queen), Card(Spades, Ace), Card(Diamonds, Ace), Card(Spades, Ten)}
    );
    Observation seen{.seat = 1, .stage = Stage::Give, .hand = hand, .declarer = 1};
    ActionSet legal;
    for (Card card : hand) {
        legal.insert(give_action(card));
    }
    GreedyBot bot;
    Rng rng(0);
    CHECK(bot.choose(seen, legal, 0, rng) == give_action(Card(Spades, Nine)));
    seen.hand.erase(Card(Spades, Nine));
    CHECK(bot.choose(seen, legal, 0, rng) == give_action(Card(Hearts, Nine)));
}

TEST_CASE("greedy leads its most valuable meldunek when it has one") {
    HandState state = in_play(
        {cards({Card(Hearts, King), Card(Hearts, Queen), Card(Spades, King), Card(Spades, Queen), Card(Clubs, Ace)})}
    );
    CHECK(greedy(state) == meldunek_action(Spades));
}

TEST_CASE("greedy leads its highest card by rank and then by suit when it has no meldunek") {
    HandState state = in_play(
        {cards({Card(Clubs, Ace), Card(Hearts, Ace), Card(Diamonds, Ten), Card(Spades, Queen), Card(Diamonds, King)})}
    );
    CHECK(greedy(state) == play_action(Card(Hearts, Ace)));
}

TEST_CASE("greedy follows with the cheapest card that takes the sztych") {
    HandState state = in_play(
        {cards({Card(Clubs, Ace)}), cards({Card(Hearts, King), Card(Hearts, Nine), Card(Diamonds, Ace)}),
         cards({Card(Clubs, Nine)})},
        Hearts
    );
    play(state, Card(Clubs, Ace));
    CHECK(greedy(state) == play_action(Card(Hearts, Nine)));
}

TEST_CASE("greedy follows with its lowest card when none can take the sztych") {
    HandState state = in_play(
        {cards({Card(Clubs, Nine)}), cards({Card(Hearts, Nine)}),
         cards({Card(Clubs, Ace), Card(Clubs, Jack), Card(Spades, Nine)})},
        Hearts
    );
    play(state, Card(Clubs, Nine));
    play(state, Card(Hearts, Nine));
    CHECK(greedy(state) == play_action(Card(Clubs, Jack)));
}
