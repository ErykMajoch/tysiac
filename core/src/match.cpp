#include "tysiac/match.hpp"

#include <cassert>
#include <vector>

#include "tysiac/observation.hpp"

namespace tysiac {

PlayedGame play_game(const std::array<Bot*, PLAYERS>& bots, std::uint64_t seed, int budget) {
    PlayedGame played{.record = {.seed = seed}, .game = start_game(Rng(seed))};
    std::vector<Rng> streams;
    for (int seat = 0; seat < PLAYERS; ++seat) {
        streams.emplace_back(seed, seat + 1);
    }
    GameState& game = played.game;
    while (!winner(game) && game.hands_played < MAX_HANDS) {
        int seat = current_player(game);
        ActionSet legal = legal_actions(game);
        Action action = bots[seat]->choose(observe(game, seat), legal, budget, streams[seat]);
        assert(legal.contains(action));
        apply(game, action);
        played.record.actions.push_back(action);
    }
    return played;
}

} // namespace tysiac
