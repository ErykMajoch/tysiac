#include "tysiac/record.hpp"

#include <algorithm>
#include <array>
#include <format>
#include <stdexcept>
#include <type_traits>

#include <nlohmann/json.hpp>

namespace tysiac {

namespace {

constexpr int RECORD_VERSION = 1;

struct NamedRules {
    std::string_view name;
    Rules rules;
};

constexpr auto RULE_SETS = std::to_array<NamedRules>({
    {"three-player", THREE_PLAYER},
    {"four-player-pairs", FOUR_PLAYER_PAIRS},
});

std::string_view name_of(const Rules& rules) {
    auto named = std::ranges::find(RULE_SETS, rules, &NamedRules::rules);
    if (named == RULE_SETS.end()) {
        throw std::runtime_error("only the three-player and four-player pairs rules can be recorded");
    }
    return named->name;
}

Rules rules_named(const std::string& name) {
    auto named = std::ranges::find(RULE_SETS, name, &NamedRules::name);
    if (named == RULE_SETS.end()) {
        throw std::runtime_error(
            std::format("unknown rule set \"{}\", expected three-player or four-player-pairs", name)
        );
    }
    return named->rules;
}

// Read as a whole number
template <class Number> Number whole(const nlohmann::json& json, const char* field) {
    const nlohmann::json& value = json.at(field);
    constexpr bool is_unsigned = std::is_unsigned_v<Number>;
    bool fits = is_unsigned ? value.is_number_unsigned() : value.is_number_integer();
    if (!fits) {
        std::string_view range = is_unsigned ? " of zero or more" : "";
        throw std::runtime_error(std::format("not a game record: \"{}\" must be a whole number{}", field, range));
    }
    return value.get<Number>();
}

std::vector<Action> actions_from(const nlohmann::json& json) {
    if (!json.is_array()) {
        throw std::runtime_error("not a game record: \"actions\" must be a list");
    }
    std::vector<Action> actions;
    for (const nlohmann::json& value : json) {
        if (!value.is_number_integer()) {
            throw std::runtime_error("not a game record: every action must be a whole number");
        }
        actions.push_back(value.get<Action>());
    }
    return actions;
}

} // namespace

GameState replay(const GameRecord& record) {
    GameState game = start_game(record.rules, Rng(record.seed));
    for (std::size_t i = 0; i < record.actions.size(); ++i) {
        Action action = record.actions[i];
        if (action < 0 || action >= ACTION_COUNT || !legal_actions(game).contains(action)) {
            throw std::runtime_error(std::format("action {} ({}) is not legal at that point", i, action));
        }
        apply(game, action);
    }
    return game;
}

std::string to_json(const GameRecord& record) {
    nlohmann::json json = {
        {"version", RECORD_VERSION},
        {"rules", name_of(record.rules)},
        {"seed", record.seed},
        {"actions", record.actions},
    };
    return json.dump() + "\n";
}

GameRecord record_from_json(std::string_view text) {
    try {
        nlohmann::json json = nlohmann::json::parse(text);
        int version = whole<int>(json, "version");
        if (version != RECORD_VERSION) {
            throw std::runtime_error(
                std::format("record version {} is not supported, this build reads version {}", version, RECORD_VERSION)
            );
        }
        return GameRecord{
            .rules = rules_named(json.at("rules").get<std::string>()),
            .seed = whole<std::uint64_t>(json, "seed"),
            .actions = actions_from(json.at("actions")),
        };
    } catch (const nlohmann::json::exception& error) {
        throw std::runtime_error(std::format("not a game record: {}", error.what()));
    }
}

} // namespace tysiac
