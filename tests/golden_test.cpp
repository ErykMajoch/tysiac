#include <catch2/catch_test_macros.hpp>

#include <array>
#include <fstream>
#include <sstream>
#include <string>

#include "tysiac/record.hpp"

using namespace tysiac;

namespace {

struct Golden {
    const char* file;
    std::array<int, MAX_PLAYERS> scores;
};

constexpr Golden GOLDEN[] = {
    {"three_player_32.json", {50, 600, 1000, 0}}, {"three_player_167.json", {400, 1000, 210, 0}},
    {"three_player_288.json", {0, 150, 1010, 0}}, {"four_player_148.json", {120, 1040, 0, 0}},
    {"four_player_349.json", {-20, 1050, 0, 0}},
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
