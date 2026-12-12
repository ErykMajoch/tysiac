#include "tysiac/hand.hpp"

#include <cassert>

namespace tysiac {

namespace {

constexpr int REDEAL_LIMIT = 21;

int next_seat(const HandState& state, int seat) { return (seat + 1) % state.rules.players; }

bool has_meldunek(CardSet hand) {
    for (int suit = 0; suit < SUITS; ++suit) {
        auto s = static_cast<Suit>(suit);
        if (hand.contains(Card(s, Rank::King)) && hand.contains(Card(s, Rank::Queen))) {
            return true;
        }
    }
    return false;
}

bool within_cap(const HandState& state, int value) {
    return !state.rules.bid_cap || value <= BID_CAP || has_meldunek(state.hands[state.to_act]);
}

void start_licytacja(HandState& state) {
    int opener = next_seat(state, state.context.dealer);
    state.stage = Stage::Licytacja;
    state.contract = OPENING_BID;
    state.declarer = opener;
    state.to_act = next_seat(state, opener);
}

// Turn to the first seat from here round to the dealer that may ask for a redeal, if any
void offer_redeal_from(HandState& state, int seat) {
    while (true) {
        if (state.rules.under_21_redeal && redeal_total(state.hands[seat]) < REDEAL_LIMIT) {
            state.stage = Stage::Redeal;
            state.to_act = seat;
            return;
        }
        if (seat == state.context.dealer) {
            start_licytacja(state);
            return;
        }
        seat = next_seat(state, seat);
    }
}

void take_deal(HandState& state, const Deal& dealt) {
    state.hands = dealt.hands;
    state.kupka = dealt.kupka;
    offer_redeal_from(state, next_seat(state, state.context.dealer));
}

void take_kupka(HandState& state) {
    state.hands[state.declarer] = state.hands[state.declarer] | state.kupka;
    state.to_act = state.declarer;
    bool bombka_left =
        state.rules.bombki_per_player > 0 && state.context.bombki_left[state.declarer] > 0;
    state.stage = bombka_left ? Stage::Bombka : Stage::Give;
}

void next_bidder(HandState& state) {
    int seat = next_seat(state, state.to_act);
    while (state.passed[seat]) {
        seat = next_seat(state, seat);
    }
    // Everyone after the highest bidder has passed by the time the turn comes back to them
    if (seat == state.declarer) {
        take_kupka(state);
    } else {
        state.to_act = seat;
    }
}

// The declarer itself once every other player has a card
int next_recipient(const HandState& state) {
    int seat = next_seat(state, state.declarer);
    while (!state.received[seat].empty()) {
        seat = next_seat(state, seat);
    }
    return seat;
}

} // namespace

HandState start_hand(const Rules& rules, const HandContext& context, Rng rng) {
    Deal dealt = deal(rules, rng);
    return start_hand(rules, context, dealt, rng);
}

HandState start_hand(const Rules& rules, const HandContext& context, const Deal& dealt, Rng rng) {
    HandState state{.rules = rules, .context = context, .rng = rng};
    take_deal(state, dealt);
    return state;
}

int current_player(const HandState& state) { return state.to_act; }

ActionSet legal_actions(const HandState& state) {
    ActionSet actions;
    switch (state.stage) {
    case Stage::Redeal:
        actions.insert(REDEAL);
        actions.insert(NO_REDEAL);
        break;
    case Stage::Licytacja:
        actions.insert(PAS);
        for (int value = state.contract + BID_STEP; value <= MAX_BID; value += BID_STEP) {
            if (within_cap(state, value)) {
                actions.insert(bid_action(value));
            }
        }
        break;
    case Stage::Bombka:
        actions.insert(BOMBKA);
        actions.insert(NO_BOMBKA);
        break;
    case Stage::Give:
        for (Card card : state.hands[state.declarer]) {
            actions.insert(give_action(card));
        }
        break;
    case Stage::Raise:
        actions.insert(NO_RAISE);
        for (int value = state.contract + BID_STEP; value <= MAX_BID; value += BID_STEP) {
            if (within_cap(state, value)) {
                actions.insert(raise_action(value));
            }
        }
        break;
    case Stage::Play:
    case Stage::Finished:
        break;
    }
    return actions;
}

void apply(HandState& state, Action action) {
    assert(legal_actions(state).contains(action));
    switch (state.stage) {
    case Stage::Redeal:
        if (action == REDEAL) {
            take_deal(state, deal(state.rules, state.rng));
        } else if (state.to_act == state.context.dealer) {
            start_licytacja(state);
        } else {
            offer_redeal_from(state, next_seat(state, state.to_act));
        }
        break;
    case Stage::Licytacja:
        if (action == PAS) {
            state.passed[state.to_act] = true;
        } else {
            state.contract = bid_value(action);
            state.declarer = state.to_act;
        }
        next_bidder(state);
        break;
    case Stage::Bombka:
        if (action == BOMBKA) {
            state.bombka = true;
            state.stage = Stage::Finished;
        } else {
            state.stage = Stage::Give;
        }
        break;
    case Stage::Give: {
        Card card = given_card(action);
        int recipient = next_recipient(state);
        state.hands[state.declarer].erase(card);
        state.hands[recipient].insert(card);
        state.received[recipient].insert(card);
        if (next_recipient(state) == state.declarer) {
            state.stage = Stage::Raise;
        }
        break;
    }
    case Stage::Raise:
        if (action != NO_RAISE) {
            state.contract = raise_value(action);
        }
        state.stage = Stage::Play;
        break;
    case Stage::Play:
    case Stage::Finished:
        break;
    }
}

} // namespace tysiac
