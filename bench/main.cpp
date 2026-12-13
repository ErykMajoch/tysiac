#include <charconv>
#include <chrono>
#include <cstdint>
#include <print>
#include <string_view>
#include <utility>

#include "tysiac/hand.hpp"

using namespace tysiac;

// Random-play hands per second
int main(int argc, char** argv) {
    long long hands = 1'000'000;
    if (argc > 1) {
        std::string_view text = argv[1];
        auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), hands);
        if (argc > 2 || error != std::errc{} || end != text.data() + text.size() || hands <= 0) {
            std::println(stderr, "Usage: tysiac-bench [hands per rule set]");
            return 2;
        }
    }
    for (auto [name, rules] : {std::pair{"three-player", THREE_PLAYER}, std::pair{"four-player", FOUR_PLAYER_PAIRS}}) {
        HandContext context;
        context.bombki_left.fill(rules.bombki_per_player);
        Rng chooser(0, 1);
        long long checksum = 0;
        auto start = std::chrono::steady_clock::now();
        for (long long i = 0; i < hands; ++i) {
            HandState hand = start_hand(rules, context, Rng(static_cast<std::uint64_t>(i)));
            while (hand.stage != Stage::Finished) {
                ActionSet legal = legal_actions(hand);
                apply(hand, legal.nth(chooser.below(legal.size())));
            }
            checksum += hand_result(hand).change[0];
        }
        std::chrono::duration<double> taken = std::chrono::steady_clock::now() - start;
        std::println(
            "{}: {} hands in {:.2f} s, {:.0f} hands per second (checksum {})", name, hands, taken.count(),
            hands / taken.count(), checksum
        );
    }
}
