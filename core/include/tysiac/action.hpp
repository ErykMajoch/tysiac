#pragma once

#include <bit>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <utility>

#include "tysiac/card.hpp"

namespace tysiac {

/// An index into the one action space shared by every stage of a hand:
///
///   0         pas
///   1..30     bid 110 to 400
///   31, 32    bombka, no bombka
///   33, 34    redeal, no redeal
///   35..58    give a card, by card index
///   59..82    play a card, by card index
///   83..86    lead the queen of a suit and declare its meldunek, by suit
///   87..116   raise to 110 to 400
///   117       no raise
///

using Action = int;

inline constexpr int OPENING_BID = 100;
inline constexpr int MAX_BID = 400;
inline constexpr int BID_STEP = 10;
/// Three-player bids and raises above this need a king and queen of one suit in hand
inline constexpr int BID_CAP = 120;

inline constexpr int BID_VALUES = (MAX_BID - OPENING_BID) / BID_STEP;

inline constexpr Action PAS = 0;
inline constexpr Action FIRST_BID = 1;
inline constexpr Action BOMBKA = FIRST_BID + BID_VALUES;
inline constexpr Action NO_BOMBKA = BOMBKA + 1;
inline constexpr Action REDEAL = NO_BOMBKA + 1;
inline constexpr Action NO_REDEAL = REDEAL + 1;
inline constexpr Action FIRST_GIVE = NO_REDEAL + 1;
inline constexpr Action FIRST_PLAY = FIRST_GIVE + DECK_SIZE;
inline constexpr Action FIRST_MELDUNEK = FIRST_PLAY + DECK_SIZE;
inline constexpr Action FIRST_RAISE = FIRST_MELDUNEK + SUITS;
inline constexpr Action NO_RAISE = FIRST_RAISE + BID_VALUES;
inline constexpr int ACTION_COUNT = NO_RAISE + 1;

constexpr Action bid_action(int value) {
    assert(value > OPENING_BID && value <= MAX_BID && value % BID_STEP == 0);
    return FIRST_BID + (value - OPENING_BID) / BID_STEP - 1;
}

constexpr int bid_value(Action action) {
    assert(action >= FIRST_BID && action < BOMBKA);
    return OPENING_BID + (action - FIRST_BID + 1) * BID_STEP;
}

constexpr Action give_action(Card card) { return FIRST_GIVE + card.index(); }

constexpr Card given_card(Action action) {
    assert(action >= FIRST_GIVE && action < FIRST_PLAY);
    return Card(action - FIRST_GIVE);
}

constexpr Action play_action(Card card) { return FIRST_PLAY + card.index(); }

constexpr Card played_card(Action action) {
    assert(action >= FIRST_PLAY && action < FIRST_MELDUNEK);
    return Card(action - FIRST_PLAY);
}

constexpr Action meldunek_action(Suit suit) { return FIRST_MELDUNEK + std::to_underlying(suit); }

constexpr Suit meldunek_suit(Action action) {
    assert(action >= FIRST_MELDUNEK && action < FIRST_RAISE);
    return static_cast<Suit>(action - FIRST_MELDUNEK);
}

constexpr Action raise_action(int value) {
    assert(value > OPENING_BID && value <= MAX_BID && value % BID_STEP == 0);
    return FIRST_RAISE + (value - OPENING_BID) / BID_STEP - 1;
}

constexpr int raise_value(Action action) {
    assert(action >= FIRST_RAISE && action < NO_RAISE);
    return OPENING_BID + (action - FIRST_RAISE + 1) * BID_STEP;
}

/// Actions as bits of a mask with one bit per action index
class ActionSet {
  public:
    class Iterator {
      public:
        using iterator_concept = std::forward_iterator_tag;
        using value_type = Action;
        using difference_type = std::ptrdiff_t;

        constexpr Iterator() = default;
        constexpr Iterator(std::uint64_t low, std::uint64_t high) : low_(low), high_(high) {}
        constexpr Action operator*() const { return low_ != 0 ? std::countr_zero(low_) : 64 + std::countr_zero(high_); }
        constexpr Iterator& operator++() {
            if (low_ != 0) {
                low_ &= low_ - 1;
            } else {
                high_ &= high_ - 1;
            }
            return *this;
        }
        constexpr Iterator operator++(int) {
            Iterator old = *this;
            ++*this;
            return old;
        }
        constexpr bool operator==(const Iterator&) const = default;

      private:
        std::uint64_t low_ = 0;
        std::uint64_t high_ = 0;
    };

    constexpr int size() const { return std::popcount(low_) + std::popcount(high_); }
    constexpr bool empty() const { return low_ == 0 && high_ == 0; }

    constexpr bool contains(Action action) const {
        assert(action >= 0 && action < ACTION_COUNT);
        return action < 64 ? (low_ >> action) & 1 : (high_ >> (action - 64)) & 1;
    }

    constexpr void insert(Action action) {
        assert(action >= 0 && action < ACTION_COUNT);
        if (action < 64) {
            low_ |= std::uint64_t{1} << action;
        } else {
            high_ |= std::uint64_t{1} << (action - 64);
        }
    }

    constexpr Iterator begin() const { return Iterator(low_, high_); }
    constexpr Iterator end() const { return Iterator(0, 0); }

    /// The nth action in index order, counting from 0
    constexpr Action nth(int n) const {
        assert(n >= 0 && n < size());
        return *std::ranges::next(begin(), n);
    }

    friend constexpr bool operator==(ActionSet, ActionSet) = default;

  private:
    std::uint64_t low_ = 0;
    std::uint64_t high_ = 0;
};

static_assert(ACTION_COUNT <= 128);
static_assert(std::forward_iterator<ActionSet::Iterator>);

} // namespace tysiac
