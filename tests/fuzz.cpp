#include <array>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <iterator>
#include <optional>
#include <string>

#include "play.hpp"

using namespace tysiac;

namespace {

constexpr int HAND_LIMIT = 5000;

// The kupka counts on its own only until the declarer picks it up
bool every_card_in_one_place(const HandState& hand) {
    CardSet seen;
    int count = 0;
    auto add = [&](CardSet cards) {
        seen = seen | cards;
        count += cards.size();
    };
    for (int seat = 0; seat < hand.rules.players; ++seat) {
        add(hand.hands[seat]);
    }
    for (CardSet won : hand.won) {
        add(won);
    }
    for (int i = 0; i < hand.sztych.size; ++i) {
        CardSet card;
        card.insert(hand.sztych.cards[i]);
        add(card);
    }
    if (hand.stage == Stage::Redeal || hand.stage == Stage::Licytacja) {
        add(hand.kupka);
    }
    return seen == FULL_DECK && count == DECK_SIZE;
}

std::optional<std::string> check_finished_hand(const HandState& hand) {
    if (hand.bombka) {
        return std::nullopt;
    }
    int sztychy = 0;
    for (int count : hand.sztychy) {
        sztychy += count;
    }
    if (sztychy != DECK_SIZE / hand.rules.players) {
        return "the hand ended after " + std::to_string(sztychy) + " sztychy";
    }
    int card_points = 0;
    for (int points : hand_result(hand).card_points) {
        card_points += points;
    }
    if (card_points != 120) {
        return "the hand handed out " + std::to_string(card_points) + " card points";
    }
    return std::nullopt;
}

std::optional<std::string> check_scores(const std::array<int, MAX_PLAYERS>& scores) {
    for (int score : scores) {
        if (score > LOCK_SCORE && score < WINNING_SCORE) {
            return "a score of " + std::to_string(score);
        }
    }
    return std::nullopt;
}

std::optional<std::string> check_game(const Rules& rules, std::uint64_t seed, long long& hands) {
    GameState game = start_game(rules, Rng(seed));
    Rng chooser(seed, 1);
    std::array<int, MAX_PLAYERS> bombki{};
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
        if (auto broken = check_scores(game.context.scores)) {
            return broken;
        }
        if (hand.stage == Stage::Finished) {
            ++hands;
            if (auto broken = check_finished_hand(hand)) {
                return broken;
            }
            if (hand.bombka && ++bombki[hand.declarer] > rules.bombki_per_player) {
                return "player " + std::to_string(hand.declarer) + " declared too many bombki";
            }
        }
    }
    if (!legal_actions(game).empty()) {
        return "legal actions after the game ended";
    }
    int winners = 0;
    for (int score : game.context.scores) {
        winners += score >= WINNING_SCORE ? 1 : 0;
    }
    if (winners != 1) {
        return std::to_string(winners) + " sides on 1000 or more";
    }
    return std::nullopt;
}

// Uniform random choices from a random game context, which reach the high bids and big
// losses that whole games played with cautious_action rarely do
std::optional<std::string> check_random_hand(const Rules& rules, std::uint64_t seed) {
    constexpr int SCORES[] = {-500, 0, 300, 760, 840, 870, 880};
    Rng rng(seed, 2);
    HandContext context;
    context.dealer = static_cast<int>(rng.below(static_cast<std::uint32_t>(rules.players)));
    for (int seat = 0; seat < rules.players; ++seat) {
        context.bombki_left[seat] =
            static_cast<int>(rng.below(static_cast<std::uint32_t>(rules.bombki_per_player + 1)));
        context.scores[seat] = SCORES[rng.below(static_cast<std::uint32_t>(std::size(SCORES)))];
    }
    HandState hand = start_hand(rules, context, Rng(seed, 3));
    while (hand.stage != Stage::Finished) {
        ActionSet legal = legal_actions(hand);
        if (legal.empty()) {
            return "no legal action before the hand ended";
        }
        apply(hand, nth(legal, rng.below(static_cast<std::uint32_t>(legal.size()))));
        if (!every_card_in_one_place(hand)) {
            return "a card is missing or in two places";
        }
    }
    if (hand.bombka && context.bombki_left[hand.declarer] == 0) {
        return "a bombka with none left";
    }
    if (auto broken = check_finished_hand(hand)) {
        return broken;
    }
    HandResult result = hand_result(hand);
    std::array<int, MAX_PLAYERS> scores = context.scores;
    for (int side = 0; side < sides(rules); ++side) {
        scores[side] += result.change[side];
        bool declaring = side == side_of(rules, hand.declarer);
        if (scores[side] >= WINNING_SCORE && !(declaring && result.made)) {
            return "a side reached 1000 without making a contract";
        }
    }
    return check_scores(scores);
}

bool parse_count(const char* text, std::uint64_t& count) {
    std::string digits(text);
    if (digits.empty() || digits.size() > 18 ||
        digits.find_first_not_of("0123456789") != std::string::npos) {
        return false;
    }
    count = std::stoull(digits);
    return true;
}

} // namespace

int main(int argc, char** argv) {
    std::uint64_t games = 0;
    if (argc != 2 || !parse_count(argv[1], games)) {
        std::fprintf(stderr, "Usage: tysiac-fuzz <games per rule set>\n");
        return 2;
    }
    struct Named {
        const char* name;
        Rules rules;
    };
    for (Named named :
         {Named{"three-player", THREE_PLAYER}, Named{"four-player", FOUR_PLAYER_PAIRS}}) {
        auto start = std::chrono::steady_clock::now();
        long long hands = 0;
        for (std::uint64_t seed = 0; seed < games; ++seed) {
            if (auto broken = check_game(named.rules, seed, hands)) {
                std::fprintf(stderr, "%s, seed %llu: %s\n", named.name,
                             static_cast<unsigned long long>(seed), broken->c_str());
                return 1;
            }
        }
        for (std::uint64_t seed = 0; seed < games; ++seed) {
            if (auto broken = check_random_hand(named.rules, seed)) {
                std::fprintf(stderr, "%s, random hand %llu: %s\n", named.name,
                             static_cast<unsigned long long>(seed), broken->c_str());
                return 1;
            }
        }
        std::chrono::duration<double> taken = std::chrono::steady_clock::now() - start;
        std::printf("%s: %llu games, %lld hands in them, %llu random hands, %.1f s\n", named.name,
                    static_cast<unsigned long long>(games), hands,
                    static_cast<unsigned long long>(games), taken.count());
    }
}
