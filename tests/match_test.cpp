#include <catch2/catch_test_macros.hpp>

#include "tysiac/bot.hpp"
#include "tysiac/match.hpp"
#include "tysiac/record.hpp"

using namespace tysiac;

TEST_CASE("the same seed and seats give the same game") {
    GreedyBot greedy;
    RandomBot random;
    PlayedGame first = play_game({&greedy, &random, &random}, 5, 0);
    PlayedGame second = play_game({&greedy, &random, &random}, 5, 0);
    CHECK(first.record.actions == second.record.actions);
    CHECK(replay(first.record).context == first.game.context);
}

TEST_CASE("a game nobody has won stops after the hand limit") {
    RandomBot random;
    PlayedGame played = play_game({&random, &random, &random}, 1, 0);
    CHECK(!winner(played.game));
    CHECK(played.game.hands_played == MAX_HANDS);
}
