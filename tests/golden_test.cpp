#include <catch2/catch_test_macros.hpp>

#include <array>
#include <fstream>
#include <sstream>
#include <string>

#include "tysiac/bot.hpp"
#include "tysiac/match.hpp"
#include "tysiac/record.hpp"

using namespace tysiac;

namespace {

struct Golden {
    const char* file;
    std::array<int, PLAYERS> scores;
};

constexpr Golden GOLDEN[] = {
    {"game_32.json", {50, 600, 1000}},
    {"game_167.json", {400, 1000, 210}},
    {"game_288.json", {0, 150, 1010}},
};

std::string read_file(const std::string& path) {
    std::ifstream file(path);
    std::stringstream text;
    text << file.rdbuf();
    return text.str();
}

} // namespace

TEST_CASE("stored games replay to their stored final scores") {
    for (const Golden& golden : GOLDEN) {
        INFO(golden.file);
        std::string text = read_file(std::string(TYSIAC_RECORDS_DIR) + "/" + golden.file);
        REQUIRE(!text.empty());
        GameState game = replay(record_from_json(text));
        CHECK(winner(game));
        CHECK(game.context.scores == golden.scores);
    }
}

// Greedy is the fixed point every rating is measured from, so its play must never change
TEST_CASE("three greedy bots play the stored greedy game again move for move") {
    std::string text = read_file(std::string(TYSIAC_RECORDS_DIR) + "/greedy_10.json");
    REQUIRE(!text.empty());
    GameRecord stored = record_from_json(text);
    GreedyBot greedy;
    PlayedGame played = play_game({&greedy, &greedy, &greedy}, stored.seed, 0);
    CHECK(winner(played.game));
    CHECK(played.record.actions == stored.actions);
}
