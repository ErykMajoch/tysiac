#include <chrono>
#include <cstdint>
#include <cstdio>
#include <string>

#include "tysiac/hand.hpp"

using namespace tysiac;

// Random-play hands per second
int main(int argc, char** argv) {
    long long hands = 1'000'000;
    if (argc > 1) {
        std::string count(argv[1]);
        if (argc > 2 || count.empty() || count.size() > 18 ||
            count.find_first_not_of("0123456789") != std::string::npos) {
            std::fprintf(stderr, "Usage: tysiac-bench [hands per rule set]\n");
            return 2;
        }
        hands = std::stoll(count);
    }
    struct Named {
        const char* name;
        Rules rules;
    };
    for (Named named :
         {Named{"three-player", THREE_PLAYER}, Named{"four-player", FOUR_PLAYER_PAIRS}}) {
        HandContext context;
        context.bombki_left.fill(named.rules.bombki_per_player);
        Rng chooser(0, 1);
        long long checksum = 0;
        auto start = std::chrono::steady_clock::now();
        for (long long i = 0; i < hands; ++i) {
            HandState hand = start_hand(named.rules, context, Rng(static_cast<std::uint64_t>(i)));
            while (hand.stage != Stage::Finished) {
                ActionSet legal = legal_actions(hand);
                auto it = legal.begin();
                for (auto n = chooser.below(static_cast<std::uint32_t>(legal.size())); n > 0; --n) {
                    ++it;
                }
                apply(hand, *it);
            }
            checksum += hand_result(hand).change[0];
        }
        std::chrono::duration<double> taken = std::chrono::steady_clock::now() - start;
        std::printf("%s: %lld hands in %.2f s, %.0f hands per second (checksum %lld)\n", named.name,
                    hands, taken.count(), static_cast<double>(hands) / taken.count(), checksum);
    }
}
