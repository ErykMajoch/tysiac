#pragma once

#include <memory>
#include <string_view>

#include "tysiac/action.hpp"
#include "tysiac/observation.hpp"
#include "tysiac/rng.hpp"

namespace tysiac {

/// Chooses every decision in a game from what its seat knows
class Bot {
  public:
    virtual ~Bot() = default;

    virtual Action choose(const Observation& seen, ActionSet legal, int budget, Rng& rng) = 0;
};

class RandomBot final : public Bot {
  public:
    Action choose(const Observation& seen, ActionSet legal, int budget, Rng& rng) override;
};

/// Never bids, gives its lowest cards, declares every meldunek, leads high and takes sztychy as
/// cheaply as it can
class GreedyBot final : public Bot {
  public:
    Action choose(const Observation& seen, ActionSet legal, int budget, Rng& rng) override;
};

Action random_action(ActionSet legal, Rng& rng);

/// "random" or "greedy", or null for any other name
std::unique_ptr<Bot> make_bot(std::string_view name);

} // namespace tysiac
