#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <cstdint>
#include <format>
#include <functional>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>

#include "play.hpp"
#include "tysiac/bot.hpp"

using namespace tysiac;

namespace {

constexpr int HAND_LIMIT = 5000;

// What went wrong
using Problem = std::optional<std::string>;

// The kupka counts on its own only until the declarer picks it up
bool every_card_in_one_place(const HandState& hand) {
    CardSet seen;
    int count = 0;
    auto add = [&](CardSet cards) {
        seen = seen | cards;
        count += cards.size();
    };
    for (CardSet cards : hand.hands) {
        add(cards);
    }
    for (CardSet won : hand.won) {
        add(won);
    }
    for (Card card : std::span(hand.sztych.cards).first(hand.sztych.size)) {
        CardSet one;
        one.insert(card);
        add(one);
    }
    if (hand.stage == Stage::Redeal || hand.stage == Stage::Licytacja) {
        add(hand.kupka);
    }
    return seen == FULL_DECK && count == DECK_SIZE;
}

Problem check_finished_hand(const HandState& hand) {
    if (hand.bombka) {
        return std::nullopt;
    }
    int sztychy = std::ranges::fold_left(hand.sztychy, 0, std::plus{});
    if (sztychy != DECK_SIZE / PLAYERS) {
        return std::format("the hand ended after {} sztychy", sztychy);
    }
    int card_points = std::ranges::fold_left(hand_result(hand).card_points, 0, std::plus{});
    if (card_points != 120) {
        return std::format("the hand handed out {} card points", card_points);
    }
    return std::nullopt;
}

Problem check_scores(const std::array<int, PLAYERS>& scores) {
    auto locked_out =
        std::ranges::find_if(scores, [](int score) { return score > LOCK_SCORE && score < WINNING_SCORE; });
    if (locked_out != scores.end()) {
        return std::format("a score of {}", *locked_out);
    }
    return std::nullopt;
}

Problem check_game(std::uint64_t seed, long long& hands) {
    GameState game = start_game(Rng(seed));
    Rng chooser(seed, 1);
    std::array<int, PLAYERS> bombki{};
    while (!winner(game)) {
        if (game.hands_played >= HAND_LIMIT) {
            return "the game did not end";
        }
        if (legal_actions(game).empty()) {
            return "no legal action before the game ended";
        }
        Action action = cautious_action(game, chooser);
        HandState hand = game.hand;
        apply(hand, action);
        apply(game, action);
        if (!every_card_in_one_place(hand) || !every_card_in_one_place(game.hand)) {
            return "a card is missing or in two places";
        }
        if (auto problem = check_scores(game.context.scores)) {
            return problem;
        }
        if (hand.stage == Stage::Finished) {
            ++hands;
            if (auto problem = check_finished_hand(hand)) {
                return problem;
            }
            if (hand.bombka && ++bombki[hand.declarer] > BOMBKI_PER_PLAYER) {
                return std::format("player {} declared too many bombki", hand.declarer);
            }
        }
    }
    if (!legal_actions(game).empty()) {
        return "legal actions after the game ended";
    }
    auto winners = std::ranges::count_if(game.context.scores, [](int score) { return score >= WINNING_SCORE; });
    if (winners != 1) {
        return std::format("{} players on 1000 or more", winners);
    }
    return std::nullopt;
}

// Uniform random choices from a random game context, which reach the high bids and big losses that whole games played
// with cautious_action rarely do
Problem check_random_hand(std::uint64_t seed) {
    constexpr std::array SCORES{-500, 0, 300, 760, 840, 870, 880};
    Rng rng(seed, 2);
    HandContext context;
    context.dealer = rng.below(PLAYERS);
    for (int seat = 0; seat < PLAYERS; ++seat) {
        context.bombki_left[seat] = rng.below(BOMBKI_PER_PLAYER + 1);
        context.scores[seat] = SCORES[rng.below(SCORES.size())];
    }
    HandState hand = start_hand(context, Rng(seed, 3));
    while (hand.stage != Stage::Finished) {
        ActionSet legal = legal_actions(hand);
        if (legal.empty()) {
            return "no legal action before the hand ended";
        }
        apply(hand, random_action(legal, rng));
        if (!every_card_in_one_place(hand)) {
            return "a card is missing or in two places";
        }
    }
    if (hand.bombka && context.bombki_left[hand.declarer] == 0) {
        return "a bombka with none left";
    }
    if (auto problem = check_finished_hand(hand)) {
        return problem;
    }
    HandResult result = hand_result(hand);
    std::array<int, PLAYERS> scores = context.scores;
    for (int seat = 0; seat < PLAYERS; ++seat) {
        scores[seat] += result.change[seat];
        bool declaring = seat == hand.declarer;
        if (scores[seat] >= WINNING_SCORE && !(declaring && result.made)) {
            return "a player reached 1000 without making a contract";
        }
    }
    return check_scores(scores);
}

std::optional<long long> positive(std::string_view text) {
    long long value = 0;
    auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
    if (error != std::errc{} || end != text.data() + text.size() || value <= 0) {
        return std::nullopt;
    }
    return value;
}

} // namespace

int main(int argc, char** argv) {
    std::optional<long long> games = argc == 2 ? positive(argv[1]) : std::nullopt;
    if (!games) {
        std::println(stderr, "Usage: tysiac-fuzz <games>");
        return 2;
    }
    auto start = std::chrono::steady_clock::now();
    long long hands = 0;
    for (long long seed = 0; seed < *games; ++seed) {
        if (auto problem = check_game(seed, hands)) {
            std::println(stderr, "Seed {}: {}", seed, *problem);
            return 1;
        }
    }
    for (long long seed = 0; seed < *games; ++seed) {
        if (auto problem = check_random_hand(seed)) {
            std::println(stderr, "Random hand {}: {}", seed, *problem);
            return 1;
        }
    }
    std::chrono::duration<double> taken = std::chrono::steady_clock::now() - start;
    std::println("{} games, {} hands in them, {} random hands, {:.1f} s", *games, hands, *games, taken.count());
}
