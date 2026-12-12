#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstdint>

#include "tysiac/deal.hpp"
#include "tysiac/rng.hpp"

using namespace tysiac;

TEST_CASE("the generator matches the published PCG32 sequence") {
    Rng rng(42, 54);
    const std::array<std::uint32_t, 6> expected = {0xa15c02b7, 0x7b47f409, 0xba1d3330,
                                                   0x83d2f293, 0xbfa4784b, 0xcbed606e};
    for (std::uint32_t value : expected) {
        CHECK(rng.next() == value);
    }
}

TEST_CASE("different streams from one seed give different sequences") {
    Rng a(7, 0);
    Rng b(7, 1);
    int same = 0;
    for (int i = 0; i < 100; ++i) {
        same += a.next() == b.next();
    }
    CHECK(same < 3);
}

TEST_CASE("a bounded draw stays in range and reaches every value") {
    Rng rng(1);
    std::array<int, 6> counts{};
    for (int i = 0; i < 6000; ++i) {
        std::uint32_t value = rng.below(6);
        REQUIRE(value < 6);
        ++counts[value];
    }
    for (int count : counts) {
        CHECK(count > 800);
        CHECK(count < 1200);
    }
}

TEST_CASE("seed 1 shuffles the deck into the same order on every platform") {
    Rng rng(1);
    Deck deck = ordered_deck();
    shuffle(deck, rng);

    std::array<int, DECK_SIZE> indices{};
    for (int i = 0; i < DECK_SIZE; ++i) {
        indices[i] = deck[i].index();
    }
    const std::array<int, DECK_SIZE> expected = {17, 1, 4, 7,  15, 23, 6,  9,  2,  20, 16, 14,
                                                 3,  5, 8, 13, 12, 11, 19, 10, 22, 18, 0,  21};
    CHECK(indices == expected);
}
