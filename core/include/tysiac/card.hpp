#pragma once

#include <array>
#include <bit>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <utility>

namespace tysiac {

enum class Suit : std::uint8_t { Clubs, Spades, Hearts, Diamonds };

/// In rising strength
enum class Rank : std::uint8_t { Nine, Jack, Queen, King, Ten, Ace };

inline constexpr int SUITS = 4;
inline constexpr int RANKS = 6;
inline constexpr int DECK_SIZE = SUITS * RANKS;

inline constexpr std::array ALL_SUITS{Suit::Clubs, Suit::Spades, Suit::Hearts, Suit::Diamonds};
static_assert(ALL_SUITS.size() == SUITS);

class Card {
  public:
    constexpr Card() = default;
    constexpr explicit Card(int index) : index_(static_cast<std::uint8_t>(index)) {
        assert(index >= 0 && index < DECK_SIZE);
    }
    constexpr Card(Suit suit, Rank rank) : Card(std::to_underlying(suit) * RANKS + std::to_underlying(rank)) {}

    constexpr int index() const { return index_; }
    constexpr Suit suit() const { return static_cast<Suit>(index_ / RANKS); }
    constexpr Rank rank() const { return static_cast<Rank>(index_ % RANKS); }

    friend constexpr bool operator==(Card, Card) = default;

  private:
    std::uint8_t index_ = 0;
};

/// Cards as bits of a mask with one bit per card index
class CardSet {
  public:
    class Iterator {
      public:
        using iterator_concept = std::forward_iterator_tag;
        using value_type = Card;
        using difference_type = std::ptrdiff_t;

        constexpr Iterator() = default;
        constexpr explicit Iterator(std::uint32_t bits) : bits_(bits) {}
        constexpr Card operator*() const { return Card(std::countr_zero(bits_)); }
        constexpr Iterator& operator++() {
            bits_ &= bits_ - 1;
            return *this;
        }
        constexpr Iterator operator++(int) {
            Iterator old = *this;
            ++*this;
            return old;
        }
        constexpr bool operator==(const Iterator&) const = default;

      private:
        std::uint32_t bits_ = 0;
    };

    constexpr CardSet() = default;
    constexpr explicit CardSet(std::uint32_t bits) : bits_(bits) {}

    static constexpr CardSet of_suit(Suit suit) {
        return CardSet(std::uint32_t{0x3F} << (std::to_underlying(suit) * RANKS));
    }

    constexpr int size() const { return std::popcount(bits_); }
    constexpr bool empty() const { return bits_ == 0; }
    constexpr bool contains(Card card) const { return (bits_ >> card.index()) & 1; }

    constexpr void insert(Card card) { bits_ |= std::uint32_t{1} << card.index(); }
    constexpr void erase(Card card) { bits_ &= ~(std::uint32_t{1} << card.index()); }

    constexpr Iterator begin() const { return Iterator(bits_); }
    constexpr Iterator end() const { return Iterator(0); }

    friend constexpr CardSet operator|(CardSet a, CardSet b) { return CardSet(a.bits_ | b.bits_); }
    friend constexpr CardSet operator&(CardSet a, CardSet b) { return CardSet(a.bits_ & b.bits_); }
    friend constexpr CardSet operator-(CardSet a, CardSet b) { return CardSet(a.bits_ & ~b.bits_); }
    friend constexpr bool operator==(CardSet, CardSet) = default;

  private:
    std::uint32_t bits_ = 0;
};

static_assert(std::forward_iterator<CardSet::Iterator>);

inline constexpr CardSet FULL_DECK{(std::uint32_t{1} << DECK_SIZE) - 1};

constexpr int points(Rank rank) {
    switch (rank) {
    case Rank::Ace:
    case Rank::Ten:
    case Rank::King:
        return 10;
    default:
        return 0;
    }
}

constexpr int redeal_value(Rank rank) {
    constexpr std::array values{0, 2, 3, 4, 10, 11};
    return values[std::to_underlying(rank)];
}

constexpr int meldunek_value(Suit suit) {
    constexpr std::array values{100, 80, 60, 40};
    return values[std::to_underlying(suit)];
}

constexpr int redeal_total(CardSet hand) {
    int total = 0;
    for (Card card : hand) {
        total += redeal_value(card.rank());
    }
    return total;
}

} // namespace tysiac
