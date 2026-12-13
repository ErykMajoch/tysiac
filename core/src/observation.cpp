#include "tysiac/observation.hpp"

#include <cassert>

namespace tysiac {

Observation observe(const HandState& state, int seat) {
    assert(seat >= 0 && seat < PLAYERS);
    assert(state.stage != Stage::Redeal || seat == state.to_act);
    Observation seen{
        .seat = seat,
        .stage = state.stage,
        .context = state.context,
        .hand = state.hands[seat],
        .contract = state.contract,
        .declarer = state.declarer,
        .trumf = state.trumf,
        .sztych = state.sztych,
        .turns = state.turns,
        .turn_count = state.turn_count,
    };
    bool bidding = state.stage == Stage::Redeal || state.stage == Stage::Licytacja;
    if (seat == state.declarer && !bidding) {
        seen.kupka = state.kupka;
        seen.received = state.received;
    } else {
        seen.received[seat] = state.received[seat];
    }
    return seen;
}

Observation observe(const GameState& game, int seat) { return observe(game.hand, seat); }

} // namespace tysiac
