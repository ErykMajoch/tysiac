#include "tysiac/game.hpp"

namespace tysiac {

GameState start_game(const Rules& rules, Rng rng) {
    HandContext context;
    for (int seat = 0; seat < rules.players; ++seat) {
        context.bombki_left[seat] = rules.bombki_per_player;
    }
    return GameState{.context = context, .hand = start_hand(rules, context, rng)};
}

int current_player(const GameState& game) { return current_player(game.hand); }

ActionSet legal_actions(const GameState& game) { return legal_actions(game.hand); }

void apply(GameState& game, Action action) {
    apply(game.hand, action);
    if (game.hand.stage != Stage::Finished) {
        return;
    }
    const Rules& rules = game.hand.rules;
    HandResult result = hand_result(game.hand);
    for (int side = 0; side < sides(rules); ++side) {
        game.context.scores[side] += result.change[side];
    }
    if (game.hand.bombka) {
        --game.context.bombki_left[game.hand.declarer];
    }
    game.context.dealer = (game.context.dealer + 1) % rules.players;
    ++game.hands_played;
    if (!winner(game)) {
        game.hand = start_hand(rules, game.context, game.hand.rng);
    }
}

std::optional<int> winner(const GameState& game) {
    for (int side = 0; side < sides(game.hand.rules); ++side) {
        if (game.context.scores[side] >= WINNING_SCORE) {
            return side;
        }
    }
    return std::nullopt;
}

} // namespace tysiac
