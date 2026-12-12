#pragma once

#include <cstdint>

#include "tysiac/game.hpp"

namespace tysiac {

inline Action nth(const ActionSet& set, std::uint32_t n) {
    auto it = set.begin();
    for (; n > 0; --n) {
        ++it;
    }
    return *it;
}

/// Random, except that bids and raises stay low, a declarer on 880 raises to 120 and a meldunek is
/// mostly declared. Uniform random choices fail nearly every contract and the game never ends.
inline Action cautious_action(const GameState& game, Rng& chooser) {
    const HandState& hand = game.hand;
    ActionSet legal = legal_actions(game);
    int next = hand.contract + BID_STEP;
    switch (hand.stage) {
    case Stage::Licytacja:
        if (chooser.below(4) == 0 && next <= MAX_BID && legal.contains(bid_action(next))) {
            return bid_action(next);
        }
        return PAS;
    case Stage::Raise:
        if (game.context.scores[side_of(hand.rules, hand.declarer)] == LOCK_SCORE &&
            hand.contract < 120) {
            return raise_action(120);
        }
        if (chooser.below(4) == 0 && next <= MAX_BID && legal.contains(raise_action(next))) {
            return raise_action(next);
        }
        return NO_RAISE;
    case Stage::Play:
        for (Action action : legal) {
            if (action >= FIRST_MELDUNEK && chooser.below(4) != 0) {
                return action;
            }
        }
        break;
    default:
        break;
    }
    return nth(legal, chooser.below(static_cast<std::uint32_t>(legal.size())));
}

} // namespace tysiac
