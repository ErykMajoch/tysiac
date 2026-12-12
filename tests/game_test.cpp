#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstdint>
#include <vector>

#include "tysiac/game.hpp"

using namespace tysiac;

namespace {

Action nth(const ActionSet& set, std::uint32_t n) {
    auto it = set.begin();
    for (; n > 0; --n) {
        ++it;
    }
    return *it;
}

/// Random, except that every bid is a pas, a declarer on 880 raises to 120 and every meldunek is
/// declared.
Action steady_action(const GameState& game, Rng& chooser) {
    const HandState& hand = game.hand;
    ActionSet legal = legal_actions(game);
    switch (hand.stage) {
    case Stage::Licytacja:
        return PAS;
    case Stage::Raise:
        return game.context.scores[side_of(hand.rules, hand.declarer)] == LOCK_SCORE
                   ? raise_action(120)
                   : NO_RAISE;
    case Stage::Play:
        for (Action action : legal) {
            if (action >= FIRST_MELDUNEK) {
                return action;
            }
        }
        break;
    default:
        break;
    }
    return nth(legal, chooser.below(static_cast<std::uint32_t>(legal.size())));
}

void finish_hand(GameState& game, Rng& chooser) {
    int played = game.hands_played;
    while (game.hands_played == played) {
        apply(game, steady_action(game, chooser));
    }
}

} // namespace

TEST_CASE("each hand passes the deal one seat clockwise") {
    for (const Rules& rules : {THREE_PLAYER, FOUR_PLAYER_PAIRS}) {
        GameState game = start_game(rules, Rng(7));
        Rng chooser(7, 1);
        CHECK(game.hand.context.dealer == 0);
        for (int hands = 1; hands <= rules.players + 1; ++hands) {
            finish_hand(game, chooser);
            REQUIRE(!winner(game));
            CHECK(game.hands_played == hands);
            CHECK(game.context.dealer == hands % rules.players);
            CHECK(game.hand.context.dealer == hands % rules.players);
        }
    }
}

TEST_CASE("a redeal keeps the dealer and does not count as a hand") {
    std::uint64_t seed = 0;
    GameState game = start_game(THREE_PLAYER, Rng(seed));
    while (game.hand.stage != Stage::Redeal) {
        ++seed;
        REQUIRE(seed < 100);
        game = start_game(THREE_PLAYER, Rng(seed));
    }
    apply(game, REDEAL);
    CHECK(game.hands_played == 0);
    CHECK(game.context.dealer == 0);
    CHECK(game.hand.context.dealer == 0);
}

TEST_CASE("each player may declare three bombki each giving the other two 60 and passing the "
          "deal on") {
    GameState game = start_game(THREE_PLAYER, Rng(3));
    for (int hand = 0; hand < 9; ++hand) {
        while (game.hand.stage == Stage::Redeal) {
            apply(game, NO_REDEAL);
        }
        while (game.hand.stage == Stage::Licytacja) {
            apply(game, PAS);
        }
        int declarer = game.hand.declarer;
        CHECK(declarer == (hand + 1) % 3);
        REQUIRE(game.hand.stage == Stage::Bombka);
        apply(game, BOMBKA);
        CHECK(game.context.dealer == (hand + 1) % 3);
        CHECK(game.context.bombki_left[declarer] == 2 - hand / 3);
        if (hand == 0) {
            CHECK(game.context.bombki_left == std::array<int, MAX_PLAYERS>{3, 2, 3, 0});
        }
    }
    CHECK(game.hands_played == 9);
    CHECK(game.context.scores == std::array<int, MAX_PLAYERS>{360, 360, 360, 0});

    while (game.hand.stage == Stage::Redeal) {
        apply(game, NO_REDEAL);
    }
    while (game.hand.stage == Stage::Licytacja) {
        apply(game, PAS);
    }
    CHECK(game.hand.stage == Stage::Give);
}

TEST_CASE("every deal of a game comes from the game's seed") {
    auto second_deal = [](std::uint64_t seed) {
        GameState game = start_game(THREE_PLAYER, Rng(seed));
        Rng chooser(0, 1);
        finish_hand(game, chooser);
        return game.hand.hands;
    };
    CHECK(second_deal(5) == second_deal(5));
    CHECK(second_deal(5) != second_deal(6));
}

TEST_CASE("the same seed and the same choices give the same game") {
    auto actions = [](std::uint64_t seed) {
        GameState game = start_game(THREE_PLAYER, Rng(seed));
        Rng chooser(seed, 1);
        std::vector<Action> taken;
        while (!winner(game)) {
            taken.push_back(steady_action(game, chooser));
            apply(game, taken.back());
        }
        return taken;
    };
    CHECK(actions(5) == actions(5));
    CHECK(actions(5) != actions(6));
}

TEST_CASE("games end with one side on 1000 or more, no score ever sits between 880 and 1000 and "
          "every played hand hands out 120 card points") {
    for (const Rules& rules : {THREE_PLAYER, FOUR_PLAYER_PAIRS}) {
        int bombki = 0;
        for (std::uint64_t seed = 0; seed < 500; ++seed) {
            GameState game = start_game(rules, Rng(seed));
            Rng chooser(seed, 1);
            while (!winner(game)) {
                REQUIRE(game.hands_played < 5000);
                Action action = steady_action(game, chooser);
                HandState hand = game.hand;
                apply(hand, action);
                std::array<int, MAX_PLAYERS> before = game.context.scores;
                apply(game, action);
                if (hand.stage != Stage::Finished) {
                    continue;
                }

                HandResult result = hand_result(hand);
                int card_points = 0;
                for (int side = 0; side < MAX_PLAYERS; ++side) {
                    card_points += result.card_points[side];
                    int score = game.context.scores[side];
                    CHECK(score == before[side] + result.change[side]);
                    CHECK((score <= LOCK_SCORE || score >= WINNING_SCORE));
                }
                if (hand.bombka) {
                    ++bombki;
                } else {
                    CHECK(card_points == 120);
                }
            }

            int winners = 0;
            for (int side = 0; side < MAX_PLAYERS; ++side) {
                if (game.context.scores[side] >= WINNING_SCORE) {
                    ++winners;
                    CHECK(winner(game) == side);
                }
            }
            CHECK(winners == 1);
            CHECK(legal_actions(game).empty());
        }
        CHECK((bombki > 0) == (rules.bombki_per_player > 0));
    }
}
