#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstdint>
#include <ranges>
#include <span>
#include <utility>
#include <vector>

#include "tysiac/bot.hpp"
#include "tysiac/observation.hpp"

using namespace tysiac;

namespace {

CardSet played_cards(const HandState& state) {
    CardSet played;
    for (CardSet won : state.won) {
        played = played | won;
    }
    for (int i = 0; i < state.sztych.size; ++i) {
        played.insert(state.sztych.cards[i]);
    }
    return played;
}

// Worked out from the rules of the table
CardSet known_cards(const HandState& state, int seat) {
    CardSet known = state.hands[seat] | played_cards(state) | state.received[seat];
    bool bidding = state.stage == Stage::Redeal || state.stage == Stage::Licytacja;
    if (seat == state.declarer && !bidding) {
        for (CardSet given : state.received) {
            known = known | given;
        }
    }
    return known;
}

/// The state with the cards the seat cannot know swapped around at random so every hand keeps its size
HandState shuffle_unknown(const HandState& state, int seat, Rng& rng) {
    std::vector<Card> unknown;
    for (Card card : FULL_DECK - known_cards(state, seat)) {
        unknown.push_back(card);
    }
    std::vector<Card> moved = unknown;
    for (int i = static_cast<int>(moved.size()) - 1; i > 0; --i) {
        std::swap(moved[i], moved[rng.below(i + 1)]);
    }
    std::array<Card, DECK_SIZE> image{};
    for (Card card : FULL_DECK) {
        image[card.index()] = card;
    }
    for (std::size_t i = 0; i < unknown.size(); ++i) {
        image[unknown[i].index()] = moved[i];
    }
    auto map = [&](CardSet cards) {
        CardSet mapped;
        for (Card card : cards) {
            mapped.insert(image[card.index()]);
        }
        return mapped;
    };
    HandState shuffled = state;
    for (int other = 0; other < PLAYERS; ++other) {
        shuffled.hands[other] = map(state.hands[other]);
        shuffled.received[other] = map(state.received[other]);
    }
    shuffled.kupka = map(state.kupka);
    return shuffled;
}

std::vector<Turn> turns(const Observation& seen) {
    return std::span(seen.turns).first(seen.turn_count) | std::ranges::to<std::vector>();
}

/// Seat 1 opens with dealer 0 and plays at 100 once the others pass
HandState declared_by_seat_1() {
    HandState state = start_hand({.dealer = 0}, Rng(3));
    while (state.stage == Stage::Redeal) {
        apply(state, NO_REDEAL);
    }
    apply(state, PAS);
    apply(state, PAS);
    REQUIRE(state.stage == Stage::Give);
    REQUIRE(state.declarer == 1);
    return state;
}

} // namespace

TEST_CASE("an observation does not change when the cards its seat cannot see are swapped around") {
    int changed = 0;
    for (std::uint64_t seed = 0; seed < 400; ++seed) {
        Rng rng(seed, 1);
        HandContext context{.dealer = static_cast<int>(seed % PLAYERS)};
        context.bombki_left.fill(static_cast<int>(seed % 2));
        HandState state = start_hand(context, Rng(seed));
        while (true) {
            for (int seat = 0; seat < PLAYERS; ++seat) {
                if (state.stage == Stage::Redeal && seat != state.to_act) {
                    continue;
                }
                HandState shuffled = shuffle_unknown(state, seat, rng);
                changed += shuffled.hands != state.hands;
                REQUIRE(observe(shuffled, seat) == observe(state, seat));
            }
            if (state.stage == Stage::Finished) {
                break;
            }
            apply(state, random_action(legal_actions(state), rng));
        }
    }
    CHECK(changed > 10000);
}

TEST_CASE("a seat sees its own hand") {
    HandState state = start_hand({}, Rng(5));
    while (state.stage == Stage::Redeal) {
        apply(state, NO_REDEAL);
    }
    for (int seat = 0; seat < PLAYERS; ++seat) {
        CHECK(observe(state, seat).hand == state.hands[seat]);
    }
}

TEST_CASE("the declarer sees the kupka once the bidding is over and nobody else does") {
    HandState state = start_hand({.dealer = 0}, Rng(3));
    while (state.stage == Stage::Redeal) {
        apply(state, NO_REDEAL);
    }
    CHECK(observe(state, state.declarer).kupka.empty());

    state = declared_by_seat_1();
    CHECK(observe(state, 1).kupka == state.kupka);
    CHECK(observe(state, 0).kupka.empty());
    CHECK(observe(state, 2).kupka.empty());
}

TEST_CASE("a player sees the card given to it and the declarer sees every card it gave") {
    HandState state = declared_by_seat_1();
    Card to_seat_2 = *state.hands[1].begin();
    apply(state, give_action(to_seat_2));
    Card to_seat_0 = *state.hands[1].begin();
    apply(state, give_action(to_seat_0));

    Observation declarer = observe(state, 1);
    CHECK(declarer.received[2].contains(to_seat_2));
    CHECK(declarer.received[0].contains(to_seat_0));
    Observation seat_2 = observe(state, 2);
    CHECK(seat_2.received[2].contains(to_seat_2));
    CHECK(seat_2.received[0].empty());
    Observation seat_0 = observe(state, 0);
    CHECK(seat_0.received[0].contains(to_seat_0));
    CHECK(seat_0.received[2].empty());
}

TEST_CASE("the history holds each bid, pas, raise and card with its seat but no redeal answer or given card") {
    std::uint64_t seed = 0;
    while (start_hand({.dealer = 0}, Rng(seed)).stage != Stage::Redeal) {
        ++seed;
    }
    HandState state = start_hand({.dealer = 0}, Rng(seed));
    while (state.stage == Stage::Redeal) {
        apply(state, NO_REDEAL);
    }
    apply(state, bid_action(110));
    apply(state, PAS);
    apply(state, PAS);
    REQUIRE(state.declarer == 2);
    while (state.stage == Stage::Give) {
        apply(state, give_action(*state.hands[2].begin()));
    }
    apply(state, NO_RAISE);
    Card led = *state.hands[2].begin();
    apply(state, play_action(led));
    Card followed = played_card(*legal_actions(state).begin());
    apply(state, play_action(followed));

    std::vector<Turn> expected{
        {2, bid_action(110)}, {0, PAS}, {1, PAS}, {2, NO_RAISE}, {2, play_action(led)}, {0, play_action(followed)},
    };
    for (int seat = 0; seat < PLAYERS; ++seat) {
        CHECK(turns(observe(state, seat)) == expected);
    }
}
