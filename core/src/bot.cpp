#include "tysiac/bot.hpp"

#include <algorithm>
#include <optional>
#include <utility>

namespace tysiac {

namespace {

// By rank, then by suit
int order(Card card) { return std::to_underlying(card.rank()) * SUITS + std::to_underlying(card.suit()); }

Card lowest(CardSet cards) { return std::ranges::min(cards, {}, order); }

Card highest(CardSet cards) { return std::ranges::max(cards, {}, order); }

std::optional<Suit> best_meldunek(ActionSet legal) {
    std::optional<Suit> best;
    for (Suit suit : ALL_SUITS) {
        if (legal.contains(meldunek_action(suit)) && (!best || meldunek_value(suit) > meldunek_value(*best))) {
            best = suit;
        }
    }
    return best;
}

Action greedy_play(const Observation& seen, ActionSet legal) {
    if (seen.sztych.size == 0) {
        if (std::optional<Suit> suit = best_meldunek(legal)) {
            return meldunek_action(*suit);
        }
        return play_action(highest(seen.hand));
    }
    // A player must beat when able, so either every legal card takes the sztych or none does, and the cheapest that
    // takes it is the lowest legal card either way
    CardSet playable;
    for (Action action : legal) {
        playable.insert(played_card(action));
    }
    return play_action(lowest(playable));
}

} // namespace

Action random_action(ActionSet legal, Rng& rng) { return legal.nth(rng.below(legal.size())); }

Action RandomBot::choose(const Observation&, ActionSet legal, int, Rng& rng) { return random_action(legal, rng); }

Action GreedyBot::choose(const Observation& seen, ActionSet legal, int, Rng&) {
    switch (seen.stage) {
    case Stage::Redeal:
        return NO_REDEAL;
    case Stage::Licytacja:
        return PAS;
    case Stage::Bombka:
        return NO_BOMBKA;
    case Stage::Give:
        return give_action(lowest(seen.hand));
    case Stage::Raise: {
        // From 880 only a contract of 120 or more can win
        bool locked = seen.context.scores[seen.seat] == LOCK_SCORE;
        return locked ? raise_action(WINNING_SCORE - LOCK_SCORE) : NO_RAISE;
    }
    case Stage::Play:
        return greedy_play(seen, legal);
    case Stage::Finished:
        break;
    }
    std::unreachable();
}

std::unique_ptr<Bot> make_bot(std::string_view name) {
    if (name == "random") {
        return std::make_unique<RandomBot>();
    }
    if (name == "greedy") {
        return std::make_unique<GreedyBot>();
    }
    return nullptr;
}

} // namespace tysiac
