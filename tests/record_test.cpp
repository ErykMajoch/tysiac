#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include <stdexcept>
#include <string>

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

std::string message_from_reading(const std::string& text) {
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
    CHECK_THAT(message_from_reading(R"({"version": 1, "rules": "two-player", "seed": 1,
                                        "actions": []})"),
               ContainsSubstring("unknown rule set \"two-player\""));
    CHECK_THAT(message_from_reading(R"({"version": 2, "rules": "three-player", "seed": 1,
                                        "actions": []})"),
               ContainsSubstring("record version 2 is not supported"));
    CHECK_THAT(message_from_reading(R"({"version": 1, "rules": "three-player", "actions": []})"),
               ContainsSubstring("not a game record"));
    CHECK_THAT(message_from_reading("{\"version\": 1,"), ContainsSubstring("not a game record"));
    CHECK_THAT(message_from_reading(R"({"version": 1, "rules": "three-player", "seed": -1,
                                        "actions": []})"),
               ContainsSubstring("\"seed\" must be a whole number of zero or more"));
    CHECK_THAT(message_from_reading(R"({"version": 1, "rules": "three-player", "seed": 1,
                                        "actions": [0, 1.5]})"),
               ContainsSubstring("every action must be a whole number"));
}

TEST_CASE("replaying an action that is not legal fails and names the action") {
    GameRecord record = play_to_the_end(THREE_PLAYER, 1).record;
    Action ace = play_action(Card(Suit::Hearts, Rank::Ace));
    record.actions[0] = ace;
    CHECK_THROWS_WITH(replay(record), ContainsSubstring("action 0 (" + std::to_string(ace) + ")"));

    GameRecord extra = play_to_the_end(THREE_PLAYER, 1).record;
    extra.actions.push_back(PAS);
    CHECK_THROWS_WITH(replay(extra),
                      ContainsSubstring("action " + std::to_string(extra.actions.size() - 1)));
}
