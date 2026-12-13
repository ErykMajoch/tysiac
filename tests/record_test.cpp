#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include <format>
#include <stdexcept>
#include <string>
#include <string_view>

#include "play.hpp"
#include "tysiac/record.hpp"

using namespace tysiac;
using Catch::Matchers::ContainsSubstring;

namespace {

struct Played {
    GameRecord record;
    GameState game;
};

Played play_to_the_end(const Rules& rules, std::uint64_t seed) {
    GameRecord record{.rules = rules, .seed = seed};
    GameState game = start_game(rules, Rng(seed));
    Rng chooser(seed, 1);
    while (!winner(game)) {
        record.actions.push_back(cautious_action(game, chooser));
        apply(game, record.actions.back());
    }
    return {record, game};
}

std::string message_from_reading(std::string_view text) {
    try {
        record_from_json(text);
    } catch (const std::runtime_error& error) {
        return error.what();
    }
    return "";
}

} // namespace

TEST_CASE("a record written, read and replayed gives the same game") {
    for (const Rules& rules : {THREE_PLAYER, FOUR_PLAYER_PAIRS}) {
        for (std::uint64_t seed : {1u, 2u, 3u}) {
            auto [record, played] = play_to_the_end(rules, seed);
            GameRecord read = record_from_json(to_json(record));
            CHECK(read.rules == rules);
            CHECK(read.seed == seed);
            CHECK(read.actions == record.actions);

            GameState replayed = replay(read);
            CHECK(replayed.context.scores == played.context.scores);
            CHECK(replayed.hands_played == played.hands_played);
            CHECK(winner(replayed) == winner(played));
        }
    }
}

TEST_CASE("a seed above two to the 53rd survives the round trip") {
    GameRecord record{.rules = THREE_PLAYER, .seed = 18446744073709551557u};
    CHECK(record_from_json(to_json(record)).seed == record.seed);
}

TEST_CASE("reading refuses text that is not a record, and says why") {
    struct Refusal {
        std::string_view text;
        std::string_view why;
    };
    constexpr Refusal REFUSALS[] = {
        {R"({"version": 1, "rules": "two-player", "seed": 1, "actions": []})", R"(unknown rule set "two-player")"},
        {R"({"version": 2, "rules": "three-player", "seed": 1, "actions": []})", "record version 2 is not supported"},
        {R"({"version": 1, "rules": "three-player", "actions": []})", "not a game record"},
        {R"({"version": 1,)", "not a game record"},
        {R"({"version": 1, "rules": "three-player", "seed": -1, "actions": []})",
         "must be a whole number of zero or more"},
        {R"({"version": 1, "rules": "three-player", "seed": 1, "actions": [0, 1.5]})",
         "every action must be a whole number"},
    };
    for (auto [text, why] : REFUSALS) {
        INFO(text);
        CHECK_THAT(message_from_reading(text), ContainsSubstring(std::string(why)));
    }
}

TEST_CASE("replaying an action that is not legal fails and names the action") {
    GameRecord record = play_to_the_end(THREE_PLAYER, 1).record;
    Action ace = play_action(Card(Suit::Hearts, Rank::Ace));
    record.actions[0] = ace;
    CHECK_THROWS_WITH(replay(record), ContainsSubstring(std::format("action 0 ({})", ace)));

    GameRecord extra = play_to_the_end(THREE_PLAYER, 1).record;
    extra.actions.push_back(PAS);
    CHECK_THROWS_WITH(replay(extra), ContainsSubstring(std::format("action {}", extra.actions.size() - 1)));
}
