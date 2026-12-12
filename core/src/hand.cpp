#include "tysiac/hand.hpp"

#include <cassert>

namespace tysiac {

namespace {

constexpr int REDEAL_LIMIT = 21;
constexpr int BOMBKA_POINTS = 60;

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

std::optional<Card> best_of_suit(const Sztych& sztych, Suit suit) {
    std::optional<Card> best;
    for (int i = 0; i < sztych.size; ++i) {
        Card card = sztych.cards[i];
        if (card.suit() == suit && (!best || card.rank() > best->rank())) {
            best = card;
        }
    }
    return best;
}

// The cards that beat the best one of their suit or all of them if none can
CardSet must_beat(CardSet cards, std::optional<Card> best) {
    if (!best) {
        return cards;
    }
    CardSet higher;
    for (Card card : cards) {
        if (card.rank() > best->rank()) {
            higher.insert(card);
        }
    }
    return higher.empty() ? cards : higher;
}

CardSet playable(const HandState& state) {
    CardSet hand = state.hands[state.to_act];
    Suit led = state.sztych.cards[0].suit();
    CardSet following = hand & CardSet::of_suit(led);
    if (!following.empty()) {
        return must_beat(following, best_of_suit(state.sztych, led));
    }
    if (state.trumf) {
        CardSet trumfy = hand & CardSet::of_suit(*state.trumf);
        if (!trumfy.empty()) {
            return must_beat(trumfy, best_of_suit(state.sztych, *state.trumf));
        }
    }
    return hand;
}

bool takes(std::optional<Suit> trumf, Card card, Card best) {
    if (card.suit() == best.suit()) {
        return card.rank() > best.rank();
    }
    return card.suit() == trumf;
}

// Decided by the trumf at the end of the sztych
int sztych_winner(const HandState& state) {
    const Sztych& sztych = state.sztych;
    int best = 0;
    for (int i = 1; i < sztych.size; ++i) {
        if (takes(state.trumf, sztych.cards[i], sztych.cards[best])) {
            best = i;
        }
    }
    return (sztych.leader + best) % state.rules.players;
}

bool sits(const HandState& state, Card card) {
    const Sztych& sztych = state.sztych;
    return state.rules.siadanie && card.rank() == Rank::King && sztych.size > 0 &&
           sztych.cards[sztych.size - 1] == Card(card.suit(), Rank::Queen);
}

void take_meldunek(HandState& state, Suit suit) {
    state.trumf = suit;
    state.meldunki[side_of(state.rules, state.to_act)] += meldunek_value(suit);
}

void play_card(HandState& state, Card card) {
    Sztych& sztych = state.sztych;
    state.hands[state.to_act].erase(card);
    sztych.cards[sztych.size] = card;
    ++sztych.size;
    if (sztych.size < state.rules.players) {
        state.to_act = next_seat(state, state.to_act);
        return;
    }
    int winner = sztych_winner(state);
    int side = side_of(state.rules, winner);
    for (int i = 0; i < sztych.size; ++i) {
        state.won[side].insert(sztych.cards[i]);
    }
    ++state.sztychy[side];
    state.sztych = Sztych{.leader = winner};
    state.to_act = winner;
    if (state.hands[winner].empty()) {
        state.stage = Stage::Finished;
    }
}

int card_points(CardSet cards) {
    int total = 0;
    for (Card card : cards) {
        total += points(card.rank());
    }
    return total;
}

// Only the declarer may pass 880 and only to 1000 or more
int capped_change(int score, int gain, bool declarer) {
    int next = score + gain;
    if (next > LOCK_SCORE && !(declarer && next >= WINNING_SCORE)) {
        next = LOCK_SCORE;
    }
    return next - score;
}

} // namespace

int side_of(const Rules& rules, int seat) { return rules.players == 4 ? seat % 2 : seat; }

int sides(const Rules& rules) { return rules.players == 4 ? 2 : rules.players; }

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

// The declarer itself once every other player has a card
int next_recipient(const HandState& state) {
    int seat = (state.declarer + 1) % state.rules.players;
    while (!state.received[seat].empty()) {
        seat = (seat + 1) % state.rules.players;
    }
    return seat;
}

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
        if (state.sztych.size == 0) {
            CardSet hand = state.hands[state.to_act];
            for (Card card : hand) {
                actions.insert(play_action(card));
                if (card.rank() == Rank::Queen && hand.contains(Card(card.suit(), Rank::King))) {
                    actions.insert(meldunek_action(card.suit()));
                }
            }
        } else {
            for (Card card : playable(state)) {
                actions.insert(play_action(card));
            }
        }
        break;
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
        state.sztych.leader = state.declarer;
        break;
    case Stage::Play:
        if (action >= FIRST_MELDUNEK) {
            Suit suit = meldunek_suit(action);
            take_meldunek(state, suit);
            play_card(state, Card(suit, Rank::Queen));
        } else {
            Card card = played_card(action);
            if (sits(state, card)) {
                take_meldunek(state, card.suit());
            }
            play_card(state, card);
        }
        break;
    case Stage::Finished:
        break;
    }
}

HandResult hand_result(const HandState& state) {
    assert(state.stage == Stage::Finished);
    HandResult result;
    int declarer = side_of(state.rules, state.declarer);
    for (int side = 0; side < sides(state.rules); ++side) {
        bool declaring = side == declarer;
        int gain = 0;
        if (state.bombka) {
            gain = declaring ? 0 : BOMBKA_POINTS;
        } else {
            result.card_points[side] = card_points(state.won[side]);
            result.meldunki[side] = state.sztychy[side] > 0 ? state.meldunki[side] : 0;
            int total = result.card_points[side] + result.meldunki[side];
            gain = total;
            if (declaring) {
                result.made = total >= state.contract;
                bool contract_only = state.rules.declarer_reward == DeclarerReward::Contract;
                gain = !result.made ? -state.contract : contract_only ? state.contract : total;
            }
        }
        result.change[side] = capped_change(state.context.scores[side], gain, declaring);
    }
    return result;
}

} // namespace tysiac
