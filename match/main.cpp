#include <algorithm>
#include <array>
#include <charconv>
#include <cstdint>
#include <fstream>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <vector>

#include "tysiac/bot.hpp"
#include "tysiac/match.hpp"
#include "tysiac/record.hpp"

using namespace tysiac;

namespace {

constexpr std::string_view BOTS = "random, greedy";

// The whole text as a number, or nothing
template <class Number> std::optional<Number> number(std::string_view text) {
    Number value = 0;
    auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
    if (text.empty() || error != std::errc{} || end != text.data() + text.size()) {
        return std::nullopt;
    }
    return value;
}

} // namespace

// Plays games between three bots, writes their records and prints how each seat did
int main(int argc, char** argv) {
    std::vector<std::string_view> args(argv + 1, argv + argc);
    std::optional<long long> games = args.size() == 6 ? number<long long>(args[3]) : std::nullopt;
    std::optional<std::uint64_t> seed = args.size() == 6 ? number<std::uint64_t>(args[4]) : std::nullopt;
    if (!games || *games <= 0 || !seed) {
        std::println(stderr, "Usage: tysiac-match <bot> <bot> <bot> <games> <seed> <records.jsonl>\nBots: {}", BOTS);
        return 2;
    }
    std::array<std::unique_ptr<Bot>, PLAYERS> owned;
    std::array<Bot*, PLAYERS> bots{};
    for (int seat = 0; seat < PLAYERS; ++seat) {
        owned[seat] = make_bot(args[seat]);
        if (!owned[seat]) {
            std::println(stderr, "No bot called \"{}\". Bots: {}", args[seat], BOTS);
            return 2;
        }
        bots[seat] = owned[seat].get();
    }
    std::string path(args[5]);
    // Binary, or Windows ends each line with \r\n and the same games give a different file there
    std::ofstream records(path, std::ios::binary);
    if (!records) {
        std::println(stderr, "Cannot write {}", path);
        return 1;
    }

    std::array<long long, PLAYERS> wins{};
    std::array<long long, PLAYERS> firsts{};
    std::array<long long, PLAYERS> points{};
    long long hands = 0;
    long long stopped = 0;
    for (long long i = 0; i < *games; ++i) {
        PlayedGame played = play_game(bots, *seed + static_cast<std::uint64_t>(i), 0);
        records << to_json(played.record);
        const GameState& game = played.game;
        hands += game.hands_played;
        if (std::optional<int> seat = winner(game)) {
            ++wins[*seat];
        } else {
            ++stopped;
        }
        // Shared first places count for each seat
        int best = std::ranges::max(game.context.scores);
        for (int seat = 0; seat < PLAYERS; ++seat) {
            points[seat] += game.context.scores[seat];
            firsts[seat] += game.context.scores[seat] == best;
        }
    }
    records.close();
    if (!records) {
        std::println(stderr, "Could not finish writing {}", path);
        return 1;
    }

    std::println("{} games, {} hands, {} stopped after {} hands", *games, hands, stopped, MAX_HANDS);
    std::println(
        "{:<6}{:<8}{:>8}{:>14}{:>12}{:>16}", "Seat", "Bot", "Wins", "First places", "Mean score", "Points a hand"
    );
    for (int seat = 0; seat < PLAYERS; ++seat) {
        double mean = static_cast<double>(points[seat]) / static_cast<double>(*games);
        double per_hand = static_cast<double>(points[seat]) / static_cast<double>(hands);
        std::println(
            "{:<6}{:<8}{:>8}{:>14}{:>12.1f}{:>16.2f}", seat, args[seat], wins[seat], firsts[seat], mean, per_hand
        );
    }
}
