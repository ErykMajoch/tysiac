#include <array>
#include <cctype>
#include <charconv>
#include <cstdint>
#include <cstdio>
#include <format>
#include <fstream>
#include <iostream>
#include <iterator>
#include <memory>
#include <optional>
#include <print>
#include <random>
#include <ranges>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "tysiac/bot.hpp"
#include "tysiac/game.hpp"
#include "tysiac/observation.hpp"
#include "tysiac/record.hpp"

using namespace tysiac;

namespace {

constexpr int HUMAN = 0;
// The viewer in a replay who sees every hand
constexpr int EVERYONE = -1;

std::string_view suit_name(Suit suit) {
    constexpr std::array<std::string_view, SUITS> names{"clubs", "spades", "hearts", "diamonds"};
    return names[std::to_underlying(suit)];
}

std::string card_name(Card card) {
    constexpr std::array<std::string_view, RANKS> ranks{"nine", "jack", "queen", "king", "ten", "ace"};
    return std::format("{} of {}", ranks[std::to_underlying(card.rank())], suit_name(card.suit()));
}

// Grouped by suit, highest first
std::string cards_text(CardSet cards) {
    constexpr std::array<std::string_view, RANKS> symbols{"9", "J", "Q", "K", "10", "A"};
    std::string text;
    for (Suit suit : ALL_SUITS) {
        if ((cards & CardSet::of_suit(suit)).empty()) {
            continue;
        }
        text += std::format("{}{}:", text.empty() ? "" : "   ", suit_name(suit));
        for (int rank = RANKS - 1; rank >= 0; --rank) {
            if (cards.contains(Card(suit, static_cast<Rank>(rank)))) {
                text += std::format(" {}", symbols[rank]);
            }
        }
    }
    return text.empty() ? "none" : text;
}

// "a, b, c"
std::string joined(std::ranges::input_range auto&& parts) {
    return parts | std::views::join_with(std::string_view(", ")) | std::ranges::to<std::string>();
}

std::string name(int seat, int viewer) { return seat == viewer ? "you" : std::format("player {}", seat); }

std::string capitalised(std::string text) {
    text[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(text[0])));
    return text;
}

std::string action_text(const HandState& hand, Action action, int viewer) {
    switch (hand.stage) {
    case Stage::Redeal:
        return action == REDEAL ? "ask for a redeal" : "keep the cards";
    case Stage::Licytacja:
        return action == PAS ? "pas" : std::format("bid {}", bid_value(action));
    case Stage::Bombka:
        return action == BOMBKA ? "bombka" : "play the hand";
    case Stage::Give: {
        int to = next_recipient(hand);
        bool seen = viewer == EVERYONE || viewer == hand.declarer || viewer == to;
        std::string card = seen ? std::format("the {}", card_name(given_card(action))) : "a card";
        return std::format("give {} to {}", card, name(to, viewer));
    }
    case Stage::Raise:
        return action == NO_RAISE ? std::format("stay at {}", hand.contract)
                                  : std::format("raise to {}", raise_value(action));
    case Stage::Play:
        if (action >= FIRST_MELDUNEK) {
            return std::format("lead the queen of {} with a meldunek", suit_name(meldunek_suit(action)));
        }
        return "play the " + card_name(played_card(action));
    case Stage::Finished:
        break;
    }
    return "";
}

void show_scores(const HandState& hand, int viewer) {
    auto seats = std::views::iota(0, PLAYERS);
    auto score = [&](int seat) { return std::format("{} on {}", name(seat, viewer), hand.context.scores[seat]); };
    auto bombki = [&](int seat) { return std::format("{} {}", name(seat, viewer), hand.context.bombki_left[seat]); };
    std::println("Scores: {}", joined(seats | std::views::transform(score)));
    std::println("Bombki left: {}", joined(seats | std::views::transform(bombki)));
}

void show_deal(const HandState& hand, int viewer) {
    if (viewer != EVERYONE) {
        std::println("Your cards: {}", cards_text(hand.hands[viewer]));
        return;
    }
    for (int seat = 0; seat < PLAYERS; ++seat) {
        std::println("{}: {}", capitalised(name(seat, viewer)), cards_text(hand.hands[seat]));
    }
    std::println("Kupka: {}", cards_text(hand.kupka));
}

// The opener's 100 is on the table without a decision
void show_opening(const HandState& hand, int viewer) {
    if (hand.stage == Stage::Licytacja) {
        std::println("{} opens at {}.", capitalised(name(hand.declarer, viewer)), hand.contract);
    }
}

void show_hand_start(const HandState& hand, int number, int viewer) {
    int dealer = hand.context.dealer;
    std::println("\nHand {}. {} {}.", number, capitalised(name(dealer, viewer)), dealer == viewer ? "deal" : "deals");
    show_scores(hand, viewer);
    show_deal(hand, viewer);
    show_opening(hand, viewer);
}

// What the action changed beyond the action itself
void show_consequences(const HandState& before, const HandState& after, Action action, int viewer) {
    if (before.stage == Stage::Redeal && action == NO_REDEAL) {
        show_opening(after, viewer);
    }
    if (before.stage == Stage::Licytacja && after.stage != Stage::Licytacja) {
        std::println("{} won the bidding at {}.", capitalised(name(after.declarer, viewer)), after.contract);
        if (viewer == EVERYONE || viewer == after.declarer) {
            std::println("Kupka: {}", cards_text(after.kupka));
        }
    }
    if (before.stage != Stage::Play) {
        return;
    }
    if (action >= FIRST_MELDUNEK) {
        Suit suit = meldunek_suit(action);
        std::string to = name(current_player(before), viewer);
        std::println("Meldunek: {} to {}. Trumf is now {}.", meldunek_value(suit), to, suit_name(suit));
    }
    if (before.sztych.size == PLAYERS - 1) {
        std::println("Sztych to {}.", name(after.sztych.leader, viewer));
    }
}

void show_result(const HandState& hand, int viewer) {
    HandResult result = hand_result(hand);
    int declarer = hand.declarer;
    std::string who = capitalised(name(declarer, viewer));
    if (hand.bombka) {
        std::println("\n{} declared a bombka.", who);
    } else {
        int total = result.card_points[declarer] + result.meldunki[declarer];
        std::string_view outcome = result.made ? "made it" : "failed";
        std::println("\n{} played for {}, took {} and {}.", who, hand.contract, total, outcome);
    }
    for (int seat = 0; seat < PLAYERS; ++seat) {
        std::string taken;
        if (!hand.bombka) {
            taken = std::format("{} in cards, {} in meldunki, ", result.card_points[seat], result.meldunki[seat]);
        }
        int score = hand.context.scores[seat] + result.change[seat];
        std::println("  {}: {}{:+}, now {}", capitalised(name(seat, viewer)), taken, result.change[seat], score);
    }
}

// Status for the human before a choice
void show_table(const HandState& hand) {
    if (hand.stage == Stage::Licytacja) {
        std::println("Highest bid: {} by {}.", hand.contract, name(hand.declarer, HUMAN));
    } else if (hand.stage != Stage::Redeal) {
        std::println(
            "Contract: {}, {} playing. Trumf: {}.", hand.contract, name(hand.declarer, HUMAN),
            hand.trumf ? suit_name(*hand.trumf) : "none"
        );
    }
    if (hand.stage == Stage::Play && hand.sztych.size > 0) {
        auto played = [&](int i) {
            int seat = (hand.sztych.leader + i) % PLAYERS;
            return std::format("{} {}", name(seat, HUMAN), card_name(hand.sztych.cards[i]));
        };
        std::println("Sztych: {}", joined(std::views::iota(0, hand.sztych.size) | std::views::transform(played)));
    }
    std::println("Your cards: {}", cards_text(hand.hands[HUMAN]));
}

// The whole text as a number, or nothing
std::optional<std::uint64_t> number(std::string_view text) {
    std::uint64_t value = 0;
    auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
    if (text.empty() || error != std::errc{} || end != text.data() + text.size()) {
        return std::nullopt;
    }
    return value;
}

std::optional<Action> ask(const GameState& game) {
    show_table(game.hand);
    auto choices = legal_actions(game) | std::ranges::to<std::vector>();
    // Bids and raises are short and many, so they go in rows of five
    bool rows = game.hand.stage == Stage::Licytacja || game.hand.stage == Stage::Raise;
    for (std::size_t i = 0; i < choices.size(); ++i) {
        std::string label = std::format("{}. {}", i + 1, action_text(game.hand, choices[i], HUMAN));
        if (!rows || i % 5 == 0) {
            std::print("  ");
        }
        if (!rows || i % 5 == 4 || i + 1 == choices.size()) {
            std::println("{}", label);
        } else {
            std::print("{:<18}", label);
        }
    }
    while (true) {
        std::print("> ");
        std::fflush(stdout);
        std::string line;
        if (!std::getline(std::cin, line) || line == "q") {
            return std::nullopt;
        }
        if (auto pick = number(line); pick && *pick >= 1 && *pick <= choices.size()) {
            return choices[*pick - 1];
        }
        std::println("Type a number from 1 to {}, or q to quit.", choices.size());
    }
}

template <class Choose> void run(GameState game, int viewer, Choose choose) {
    show_hand_start(game.hand, game.hands_played + 1, viewer);
    while (!winner(game)) {
        std::optional<Action> action = choose(game);
        if (!action) {
            return;
        }
        HandState before = game.hand;
        HandState after = before;
        apply(after, *action);
        bool secret = viewer != EVERYONE && before.stage == Stage::Redeal && *action == NO_REDEAL;
        if (!secret) {
            std::println(
                "{}: {}", capitalised(name(current_player(before), viewer)), action_text(before, *action, viewer)
            );
        }
        show_consequences(before, after, *action, viewer);
        apply(game, *action);
        if (after.stage == Stage::Finished) {
            show_result(after, viewer);
            if (!winner(game)) {
                show_hand_start(game.hand, game.hands_played + 1, viewer);
            }
        } else if (*action == REDEAL) {
            std::println("Redeal.");
            show_deal(game.hand, viewer);
            show_opening(game.hand, viewer);
        }
    }
    int seat = *winner(game);
    std::println("\n{} won with {}.", capitalised(name(seat, viewer)), game.context.scores[seat]);
}

int play(std::uint64_t seed, std::string_view first, std::string_view second) {
    std::array<std::string_view, PLAYERS> names{"", first, second};
    std::array<std::unique_ptr<Bot>, PLAYERS> bots;
    for (int seat = HUMAN + 1; seat < PLAYERS; ++seat) {
        bots[seat] = make_bot(names[seat]);
        if (!bots[seat]) {
            std::println(stderr, "No bot called \"{}\". Bots: random, greedy", names[seat]);
            return 2;
        }
    }
    std::println("Seed {}. You are player 0, against {} as player 1 and {} as player 2.", seed, first, second);
    std::vector<Rng> streams;
    for (int seat = 0; seat < PLAYERS; ++seat) {
        streams.emplace_back(seed, seat + 1);
    }
    run(start_game(Rng(seed)), HUMAN, [&](const GameState& game) -> std::optional<Action> {
        int seat = current_player(game);
        if (seat == HUMAN) {
            return ask(game);
        }
        return bots[seat]->choose(observe(game, seat), legal_actions(game), 0, streams[seat]);
    });
    return 0;
}

int replay_file(const std::string& path) {
    std::ifstream file(path);
    if (!file) {
        std::println(stderr, "Cannot open {}", path);
        return 1;
    }
    GameRecord record;
    try {
        record = record_from_json(std::string(std::istreambuf_iterator<char>(file), {}));
    } catch (const std::runtime_error& error) {
        std::println(stderr, "{}: {}", path, error.what());
        return 1;
    }
    std::println("Seed {}.", record.seed);
    std::size_t next = 0;
    bool broken = false;
    run(start_game(Rng(record.seed)), EVERYONE, [&](const GameState& game) -> std::optional<Action> {
        if (next == record.actions.size()) {
            std::println("\nThe record ends here, before the game is won.");
            return std::nullopt;
        }
        Action action = record.actions[next];
        if (action < 0 || action >= ACTION_COUNT || !legal_actions(game).contains(action)) {
            std::println(stderr, "{}: action {} ({}) is not legal at that point", path, next, action);
            broken = true;
            return std::nullopt;
        }
        ++next;
        return action;
    });
    return broken ? 1 : 0;
}

} // namespace

int main(int argc, char** argv) {
    std::vector<std::string_view> args(argv + 1, argv + argc);
    if (args.size() == 2 && args[0] == "replay") {
        return replay_file(std::string(args[1]));
    }
    std::optional<std::uint64_t> seed = args.empty() ? std::random_device{}() : number(args[0]);
    if (seed && args.size() <= 1) {
        return play(*seed, "random", "random");
    }
    if (seed && args.size() == 3) {
        return play(*seed, args[1], args[2]);
    }
    std::println(stderr, "Usage: tysiac-cli [seed [<bot> <bot>]]\n       tysiac-cli replay <record.json>");
    return 2;
}
