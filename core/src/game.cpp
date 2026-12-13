#include "tysiac/game.hpp"

namespace tysiac {

GameState start_game(Rng rng) {
    HandContext context;
    context.bombki_left.fill(BOMBKI_PER_PLAYER);
    return GameState{.context = context, .hand = start_hand(context, rng)};
}

int current_player(const GameState& game) { return current_player(game.hand); }

ActionSet legal_actions(const GameState& game) { return legal_actions(game.hand); }

void apply(GameState& game, Action action) {
    apply(game.hand, action);
    if (game.hand.stage != Stage::Finished) {
        return;
    }
    HandResult result = hand_result(game.hand);
    for (int seat = 0; seat < PLAYERS; ++seat) {
        game.context.scores[seat] += result.change[seat];
    }
    if (game.hand.bombka) {
        --game.context.bombki_left[game.hand.declarer];
    }
    game.context.dealer = (game.context.dealer + 1) % PLAYERS;
    ++game.hands_played;
    if (!winner(game)) {
        game.hand = start_hand(game.context, game.hand.rng);
    }
}

std::optional<int> winner(const GameState& game) {
    for (int seat = 0; seat < PLAYERS; ++seat) {
        if (game.context.scores[seat] >= WINNING_SCORE) {
            return seat;
        }
    }
    return std::nullopt;
}

} // namespace tysiac
