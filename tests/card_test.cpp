#include <catch2/catch_test_macros.hpp>

#include <vector>

#include "tysiac/card.hpp"

using namespace tysiac;

TEST_CASE("a card's index gives back its suit and rank") {
    for (int i = 0; i < DECK_SIZE; ++i) {
        Card card(i);
        CHECK(Card(card.suit(), card.rank()) == card);
    }
}

TEST_CASE("a hand's redeal total adds up its cards") {
    CardSet twenty;
    twenty.insert(Card(Suit::Clubs, Rank::Ace));
    twenty.insert(Card(Suit::Clubs, Rank::King));
    twenty.insert(Card(Suit::Clubs, Rank::Queen));
    twenty.insert(Card(Suit::Clubs, Rank::Jack));
    twenty.insert(Card(Suit::Spades, Rank::Nine));
    twenty.insert(Card(Suit::Hearts, Rank::Nine));
    twenty.insert(Card(Suit::Diamonds, Rank::Nine));
    CHECK(redeal_total(twenty) == 20);

    CardSet twenty_one;
    twenty_one.insert(Card(Suit::Clubs, Rank::Ten));
    twenty_one.insert(Card(Suit::Clubs, Rank::King));
    twenty_one.insert(Card(Suit::Clubs, Rank::Queen));
    twenty_one.insert(Card(Suit::Clubs, Rank::Jack));
    twenty_one.insert(Card(Suit::Diamonds, Rank::Jack));
    twenty_one.insert(Card(Suit::Spades, Rank::Nine));
    twenty_one.insert(Card(Suit::Hearts, Rank::Nine));
    CHECK(redeal_total(twenty_one) == 21);
}

TEST_CASE("a card set adds, removes and combines cards") {
    Card ace(Suit::Spades, Rank::Ace);
    Card nine(Suit::Diamonds, Rank::Nine);

    CardSet set;
    CHECK(set.empty());
    set.insert(ace);
    set.insert(nine);
    set.insert(ace);
    CHECK(set.size() == 2);
    CHECK(set.contains(ace));

    CHECK((set & CardSet::of_suit(Suit::Spades)).size() == 1);
    CHECK((set - CardSet::of_suit(Suit::Spades)).contains(nine));
    CHECK((set | CardSet::of_suit(Suit::Diamonds)).size() == 7);

    set.erase(ace);
    CHECK(!set.contains(ace));
    CHECK(set.size() == 1);
}

TEST_CASE("a card set lists its cards in index order") {
    CardSet set;
    set.insert(Card(23));
    set.insert(Card(0));
    set.insert(Card(9));

    std::vector<int> indices;
    for (Card card : set) {
        indices.push_back(card.index());
    }
    CHECK(indices == std::vector<int>{0, 9, 23});
}
