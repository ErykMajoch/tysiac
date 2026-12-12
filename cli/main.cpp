#include <cctype>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <optional>
#include <random>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include "tysiac/game.hpp"
#include "tysiac/record.hpp"

using namespace tysiac;

namespace {

constexpr int HUMAN = 0;
// The viewer in a replay who sees every hand
constexpr int EVERYONE = -1;

const char* suit_name(Suit suit) {
    constexpr const char* names[SUITS] = {"clubs", "spades", "hearts", "diamonds"};
    return names[static_cast<int>(suit)];
}

std::string card_name(Card card) {
    constexpr const char* ranks[RANKS] = {"nine", "jack", "queen", "king", "ten", "ace"};
    return std::string(ranks[static_cast<int>(card.rank())]) + " of " + suit_name(card.suit());
}

// Grouped by suit
std::string cards_text(CardSet cards) {
    constexpr const char* symbols[RANKS] = {"9", "J", "Q", "K", "10", "A"};
    std::string text;
    for (int s = 0; s < SUITS; ++s) {
        auto suit = static_cast<Suit>(s);
        if ((cards & CardSet::of_suit(suit)).empty()) {
            continue;
        }
        text += text.empty() ? "" : "   ";
        text += suit_name(suit);
        text += ":";
        for (int rank = RANKS - 1; rank >= 0; --rank) {
            if (cards.contains(Card(suit, static_cast<Rank>(rank)))) {
                text += " ";
                text += symbols[rank];
            }
        }
    }
    return text.empty() ? "none" : text;
}

std::string name(int seat, int viewer) {
    return seat == viewer ? "you" : "player " + std::to_string(seat);
}

std::string capitalised(std::string text) {
    text[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(text[0])));
    return text;
}

std::string side_name(const Rules& rules, int side, int viewer) {
    if (sides(rules) == rules.players) {
        return name(side, viewer);
    }
    return name(side, viewer) + " and " + name(side + 2, viewer);
}

std::string action_text(const HandState& hand, Action action, int viewer) {
    switch (hand.stage) {
    case Stage::Redeal:
        return action == REDEAL ? "ask for a redeal" : "keep the cards";
    case Stage::Licytacja:
        return action == PAS ? "pas" : "bid " + std::to_string(bid_value(action));
    case Stage::Bombka:
        return action == BOMBKA ? "bombka" : "play the hand";
    case Stage::Give: {
        int to = next_recipient(hand);
        bool seen = viewer == EVERYONE || viewer == hand.declarer || viewer == to;
        return "give " + (seen ? "the " + card_name(given_card(action)) : "a card") + " to " +
               name(to, viewer);
    }
    case Stage::Raise:
        return action == NO_RAISE ? "stay at " + std::to_string(hand.contract)
                                  : "raise to " + std::to_string(raise_value(action));
    case Stage::Play:
        if (action >= FIRST_MELDUNEK) {
            return "lead the queen of " + std::string(suit_name(meldunek_suit(action))) +
                   " with a meldunek";
        }
        return "play the " + card_name(played_card(action));
    case Stage::Finished:
        break;
    }
    return "";
}

void show_scores(const HandState& hand, int viewer) {
    std::cout << "Scores:";
    for (int side = 0; side < sides(hand.rules); ++side) {
        std::cout << (side == 0 ? " " : ", ") << side_name(hand.rules, side, viewer) << " on "
                  << hand.context.scores[side];
    }
    std::cout << "\n";
    if (hand.rules.bombki_per_player > 0) {
        std::cout << "Bombki left:";
        for (int seat = 0; seat < hand.rules.players; ++seat) {
            std::cout << (seat == 0 ? " " : ", ") << name(seat, viewer) << " "
                      << hand.context.bombki_left[seat];
        }
        std::cout << "\n";
    }
}

void show_deal(const HandState& hand, int viewer) {
    if (viewer != EVERYONE) {
        std::cout << "Your cards: " << cards_text(hand.hands[viewer]) << "\n";
        return;
    }
    for (int seat = 0; seat < hand.rules.players; ++seat) {
        std::cout << capitalised(name(seat, viewer)) << ": " << cards_text(hand.hands[seat])
                  << "\n";
    }
    std::cout << "Kupka: " << cards_text(hand.kupka) << "\n";
}

// The opener's 100 is on the table without a decision
void show_opening(const HandState& hand, int viewer) {
    if (hand.stage == Stage::Licytacja) {
        std::cout << capitalised(name(hand.declarer, viewer)) << " opens at " << hand.contract
                  << ".\n";
    }
}

void show_hand_start(const HandState& hand, int number, int viewer) {
    std::cout << "\nHand " << number << ". " << capitalised(name(hand.context.dealer, viewer))
              << (hand.context.dealer == viewer ? " deal" : " deals") << ".\n";
    show_scores(hand, viewer);
    show_deal(hand, viewer);
    show_opening(hand, viewer);
}

// What the action changed beyond the action itself
void show_consequences(const HandState& before, const HandState& after, Action action, int viewer) {
    const Rules& rules = before.rules;
    if (before.stage == Stage::Redeal && action == NO_REDEAL) {
        show_opening(after, viewer);
    }
    if (before.stage == Stage::Licytacja && after.stage != Stage::Licytacja) {
        std::cout << capitalised(name(after.declarer, viewer)) << " won the bidding at "
                  << after.contract << ".\n";
        if (viewer == EVERYONE || viewer == after.declarer) {
            std::cout << "Kupka: " << cards_text(after.kupka) << "\n";
        }
    }
    if (before.stage != Stage::Play) {
        return;
    }
    for (int side = 0; side < sides(rules); ++side) {
        int gained = after.meldunki[side] - before.meldunki[side];
        if (gained > 0) {
            std::cout << (action >= FIRST_MELDUNEK ? "Meldunek" : "Siadanie") << ": " << gained
                      << " to " << side_name(rules, side, viewer) << ". Trumf is now "
                      << suit_name(*after.trumf) << ".\n";
        }
    }
    if (before.sztych.size == rules.players - 1) {
        std::cout << "Sztych to " << name(after.sztych.leader, viewer) << ".\n";
    }
}

void show_result(const HandState& hand, int viewer) {
    const Rules& rules = hand.rules;
    HandResult result = hand_result(hand);
    int declarer = side_of(rules, hand.declarer);
    std::cout << "\n" << capitalised(name(hand.declarer, viewer));
    if (hand.bombka) {
        std::cout << " declared a bombka.\n";
    } else {
        int total = result.card_points[declarer] + result.meldunki[declarer];
        std::cout << " played for " << hand.contract << ", took " << total << " and "
                  << (result.made ? "made it" : "failed") << ".\n";
    }
    for (int side = 0; side < sides(rules); ++side) {
        std::cout << "  " << capitalised(side_name(rules, side, viewer)) << ": ";
        if (!hand.bombka) {
            std::cout << result.card_points[side] << " in cards, " << result.meldunki[side]
                      << " in meldunki, ";
        }
        int score = hand.context.scores[side] + result.change[side];
        std::cout << (result.change[side] >= 0 ? "+" : "") << result.change[side] << ", now "
                  << score << "\n";
    }
}

// Status for the human before a choice
void show_table(const HandState& hand) {
    if (hand.stage == Stage::Licytacja) {
        std::cout << "Highest bid: " << hand.contract << " by " << name(hand.declarer, HUMAN)
                  << ".\n";
    } else if (hand.stage != Stage::Redeal) {
        std::cout << "Contract: " << hand.contract << ", " << name(hand.declarer, HUMAN)
                  << " playing. Trumf: " << (hand.trumf ? suit_name(*hand.trumf) : "none") << ".\n";
    }
    if (hand.stage == Stage::Play && hand.sztych.size > 0) {
        std::cout << "Sztych:";
        for (int i = 0; i < hand.sztych.size; ++i) {
            int seat = (hand.sztych.leader + i) % hand.rules.players;
            std::cout << (i == 0 ? " " : ", ") << name(seat, HUMAN) << " "
                      << card_name(hand.sztych.cards[i]);
        }
        std::cout << "\n";
    }
    std::cout << "Your cards: " << cards_text(hand.hands[HUMAN]) << "\n";
}

std::optional<Action> ask(const GameState& game) {
    show_table(game.hand);
    ActionSet legal = legal_actions(game);
    std::vector<Action> choices;
    for (Action action : legal) {
        choices.push_back(action);
    }
    bool rows = game.hand.stage == Stage::Licytacja || game.hand.stage == Stage::Raise;
    for (std::size_t i = 0; i < choices.size(); ++i) {
        std::string label =
            std::to_string(i + 1) + ". " + action_text(game.hand, choices[i], HUMAN);
        bool last_in_row = !rows || i % 5 == 4 || i + 1 == choices.size();
        if (!last_in_row) {
            label.resize(18, ' ');
        }
        std::cout << (!rows || i % 5 == 0 ? "  " : "") << label << (last_in_row ? "\n" : "");
    }
    while (true) {
        std::cout << "> " << std::flush;
        std::string line;
        if (!std::getline(std::cin, line) || line == "q") {
            return std::nullopt;
        }
        std::size_t pick = 0;
        std::istringstream(line) >> pick;
        if (pick >= 1 && pick <= choices.size()) {
            return choices[pick - 1];
        }
        std::cout << "Type a number from 1 to " << choices.size() << ", or q to quit.\n";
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
        int seat = current_player(before);
        bool secret = viewer != EVERYONE && before.stage == Stage::Redeal && *action == NO_REDEAL;
        if (!secret) {
            std::cout << capitalised(name(seat, viewer)) << ": "
                      << action_text(before, *action, viewer) << "\n";
        }
        show_consequences(before, after, *action, viewer);
        apply(game, *action);
        if (after.stage == Stage::Finished) {
            show_result(after, viewer);
            if (!winner(game)) {
                show_hand_start(game.hand, game.hands_played + 1, viewer);
            }
        } else if (*action == REDEAL) {
            std::cout << "Redeal.\n";
            show_deal(game.hand, viewer);
            show_opening(game.hand, viewer);
        }
    }
    int side = *winner(game);
    std::cout << "\n"
              << capitalised(side_name(game.hand.rules, side, viewer)) << " won with "
              << game.context.scores[side] << ".\n";
}

int play(std::uint64_t seed) {
    std::cout << "Seed " << seed << ". You are player 0, against two random players.\n";
    Rng bots(seed, 1);
    run(start_game(THREE_PLAYER, Rng(seed)), HUMAN, [&](const GameState& game) {
        ActionSet legal = legal_actions(game);
        if (current_player(game) == HUMAN) {
            return ask(game);
        }
        auto it = legal.begin();
        for (auto n = bots.below(static_cast<std::uint32_t>(legal.size())); n > 0; --n) {
            ++it;
        }
        return std::optional<Action>(*it);
    });
    return 0;
}

int replay_file(const std::string& path) {
    std::ifstream file(path);
    if (!file) {
        std::cerr << "Cannot open " << path << "\n";
        return 1;
    }
    std::stringstream text;
    text << file.rdbuf();
    GameRecord record;
    try {
        record = record_from_json(text.str());
    } catch (const std::runtime_error& error) {
        std::cerr << path << ": " << error.what() << "\n";
        return 1;
    }
    std::cout << "Seed " << record.seed << ".\n";
    std::size_t next = 0;
    bool broken = false;
    run(start_game(record.rules, Rng(record.seed)), EVERYONE,
        [&](const GameState& game) -> std::optional<Action> {
            if (next == record.actions.size()) {
                std::cout << "\nThe record ends here, before the game is won.\n";
                return std::nullopt;
            }
            Action action = record.actions[next];
            if (action < 0 || action >= ACTION_COUNT || !legal_actions(game).contains(action)) {
                std::cerr << path << ": action " << next << " (" << action
                          << ") is not legal at that point\n";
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
    std::vector<std::string> args(argv + 1, argv + argc);
    if (args.size() == 2 && args[0] == "replay") {
        return replay_file(args[1]);
    }
    if (args.empty()) {
        return play(std::random_device{}());
    }
    if (args.size() == 1 && !args[0].empty() &&
        args[0].find_first_not_of("0123456789") == std::string::npos && args[0].size() <= 19) {
        return play(std::stoull(args[0]));
    }
    std::cerr << "Usage: tysiac-cli [seed]\n"
                 "       tysiac-cli replay <record.json>\n";
    return 2;
}
