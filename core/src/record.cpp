#include "tysiac/record.hpp"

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

constexpr NamedRules RULE_SETS[] = {
    {"three-player", THREE_PLAYER},
    {"four-player-pairs", FOUR_PLAYER_PAIRS},
};

std::string_view name_of(const Rules& rules) {
    for (const NamedRules& named : RULE_SETS) {
        if (named.rules == rules) {
            return named.name;
        }
    }
    throw std::runtime_error("only the three-player and four-player pairs rules can be recorded");
}

Rules rules_named(const std::string& name) {
    for (const NamedRules& named : RULE_SETS) {
        if (named.name == name) {
            return named.rules;
        }
    }
    throw std::runtime_error("unknown rule set \"" + name +
                             "\", expected three-player or four-player-pairs");
}

// Read as a whole number
template <class Number> Number whole(const nlohmann::json& json, const char* field) {
    const nlohmann::json& value = json.at(field);
    bool fits = std::is_unsigned_v<Number> ? value.is_number_unsigned() : value.is_number_integer();
    if (!fits) {
        throw std::runtime_error(std::string("not a game record: \"") + field +
                                 "\" must be a whole number" +
                                 (std::is_unsigned_v<Number> ? " of zero or more" : ""));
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
            throw std::runtime_error("action " + std::to_string(i) + " (" + std::to_string(action) +
                                     ") is not legal at that point");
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
            throw std::runtime_error("record version " + std::to_string(version) +
                                     " is not supported, this build reads version " +
                                     std::to_string(RECORD_VERSION));
        }
        return GameRecord{
            .rules = rules_named(json.at("rules").get<std::string>()),
            .seed = whole<std::uint64_t>(json, "seed"),
            .actions = actions_from(json.at("actions")),
        };
    } catch (const nlohmann::json::exception& error) {
        throw std::runtime_error(std::string("not a game record: ") + error.what());
    }
}

} // namespace tysiac
