#include <algorithm>
#include <array>
#include <cstdint>
#include <format>
#include <memory>
#include <ranges>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <pybind11/native_enum.h>
#include <pybind11/pybind11.h>
#include <pybind11/stl.h>

#include "tysiac/action.hpp"
#include "tysiac/bot.hpp"
#include "tysiac/card.hpp"
#include "tysiac/game.hpp"
#include "tysiac/hand.hpp"
#include "tysiac/match.hpp"
#include "tysiac/observation.hpp"
#include "tysiac/record.hpp"
#include "tysiac/rng.hpp"
#include "tysiac/rules.hpp"
#include "tysiac/version.hpp"

namespace py = pybind11;
using namespace tysiac;

namespace {

std::vector<Card> cards(CardSet set) { return std::ranges::to<std::vector>(set); }

ActionSet action_set(const std::vector<Action>& actions) {
    ActionSet set;
    for (Action action : actions) {
        if (action < 0 || action >= ACTION_COUNT) {
            throw py::value_error(std::format("{} is not an action, they run from 0 to {}", action, ACTION_COUNT - 1));
        }
        set.insert(action);
    }
    return set;
}

void check_seat(int seat) {
    if (seat < 0 || seat >= PLAYERS) {
        throw py::value_error(std::format("{} is not a seat, they run from 0 to {}", seat, PLAYERS - 1));
    }
}

} // namespace

PYBIND11_MODULE(_core, m) {
    m.attr("PLAYERS") = PLAYERS;
    m.attr("ACTION_COUNT") = ACTION_COUNT;
    m.attr("MAX_HANDS") = MAX_HANDS;
    m.def("version", [] { return std::string(version()); });

    py::native_enum<Suit>(m, "Suit", "enum.Enum")
        .value("Clubs", Suit::Clubs)
        .value("Spades", Suit::Spades)
        .value("Hearts", Suit::Hearts)
        .value("Diamonds", Suit::Diamonds)
        .finalize();

    py::native_enum<Rank>(m, "Rank", "enum.Enum")
        .value("Nine", Rank::Nine)
        .value("Jack", Rank::Jack)
        .value("Queen", Rank::Queen)
        .value("King", Rank::King)
        .value("Ten", Rank::Ten)
        .value("Ace", Rank::Ace)
        .finalize();

    py::native_enum<Stage>(m, "Stage", "enum.Enum")
        .value("Redeal", Stage::Redeal)
        .value("Licytacja", Stage::Licytacja)
        .value("Bombka", Stage::Bombka)
        .value("Give", Stage::Give)
        .value("Raise", Stage::Raise)
        .value("Play", Stage::Play)
        .value("Finished", Stage::Finished)
        .finalize();

    py::class_<Card>(m, "Card")
        .def(
            py::init([](int index) {
                if (index < 0 || index >= DECK_SIZE) {
                    throw py::value_error(std::format("{} is not a card, they run from 0 to {}", index, DECK_SIZE - 1));
                }
                return Card(index);
            }),
            py::arg("index")
        )
        .def(py::init<Suit, Rank>(), py::arg("suit"), py::arg("rank"))
        .def_property_readonly("index", &Card::index)
        .def_property_readonly("suit", &Card::suit)
        .def_property_readonly("rank", &Card::rank)
        .def(
            "__eq__", [](Card a, Card b) { return a == b; }, py::is_operator()
        )
        .def("__hash__", &Card::index)
        .def("__repr__", [](Card card) {
            return py::str("Card({}, {})").format(py::cast(card.suit()), py::cast(card.rank()));
        });

    py::class_<Rng>(m, "Rng").def(py::init<std::uint64_t, std::uint64_t>(), py::arg("seed"), py::arg("stream") = 0);

    py::class_<HandContext>(m, "HandContext")
        .def_readonly("dealer", &HandContext::dealer)
        .def_property_readonly("bombki_left", [](const HandContext& context) { return context.bombki_left; })
        .def_property_readonly("scores", [](const HandContext& context) { return context.scores; });

    py::class_<Sztych>(m, "Sztych")
        .def_readonly("leader", &Sztych::leader)
        .def_property_readonly("cards", [](const Sztych& sztych) {
            return std::vector<Card>(sztych.cards.begin(), sztych.cards.begin() + sztych.size);
        });

    py::class_<Turn>(m, "Turn").def_readonly("seat", &Turn::seat).def_readonly("action", &Turn::action);

    py::class_<Observation>(m, "Observation")
        .def_readonly("seat", &Observation::seat)
        .def_readonly("stage", &Observation::stage)
        .def_property_readonly("context", [](const Observation& seen) { return seen.context; })
        .def_property_readonly("hand", [](const Observation& seen) { return cards(seen.hand); })
        .def_property_readonly("kupka", [](const Observation& seen) { return cards(seen.kupka); })
        .def_property_readonly(
            "received",
            [](const Observation& seen) {
                return std::ranges::to<std::vector>(seen.received | std::views::transform(cards));
            }
        )
        .def_readonly("contract", &Observation::contract)
        .def_readonly("declarer", &Observation::declarer)
        .def_property_readonly("trumf", [](const Observation& seen) { return seen.trumf; })
        .def_property_readonly("sztych", [](const Observation& seen) { return seen.sztych; })
        .def_property_readonly("turns", [](const Observation& seen) {
            return std::vector<Turn>(seen.turns.begin(), seen.turns.begin() + seen.turn_count);
        });

    py::class_<GameState>(m, "GameState")
        .def_property_readonly("context", [](const GameState& game) { return game.context; })
        .def_readonly("hands_played", &GameState::hands_played)
        .def("current_player", [](const GameState& game) { return current_player(game); })
        .def("legal_actions", [](const GameState& game) { return std::ranges::to<std::vector>(legal_actions(game)); })
        .def(
            "apply",
            [](GameState& game, Action action) {
                if (action < 0 || action >= ACTION_COUNT || !legal_actions(game).contains(action)) {
                    throw py::value_error(std::format("action {} is not legal now", action));
                }
                apply(game, action);
            },
            py::arg("action")
        )
        .def("winner", [](const GameState& game) { return winner(game); })
        .def(
            "observe",
            [](const GameState& game, int seat) {
                check_seat(seat);
                if (game.hand.stage == Stage::Redeal && seat != current_player(game)) {
                    throw py::value_error("during the redeal offers only the seat being asked may observe");
                }
                return observe(game, seat);
            },
            py::arg("seat")
        );

    m.def("start_game", [](std::uint64_t seed) { return start_game(Rng(seed)); }, py::arg("seed"));

    py::class_<Bot>(m, "Bot").def(
        "choose",
        [](Bot& bot, const Observation& seen, const std::vector<Action>& legal, int budget, Rng& rng) {
            if (legal.empty()) {
                throw py::value_error("a bot needs at least one legal action to choose from");
            }
            return bot.choose(seen, action_set(legal), budget, rng);
        },
        py::arg("seen"), py::arg("legal"), py::arg("budget"), py::arg("rng")
    );
    py::class_<RandomBot, Bot>(m, "RandomBot").def(py::init<>());
    py::class_<GreedyBot, Bot>(m, "GreedyBot").def(py::init<>());

    m.def(
        "make_bot",
        [](std::string_view name) {
            std::unique_ptr<Bot> bot = make_bot(name);
            if (!bot) {
                throw py::value_error(std::format("No bot called \"{}\". Bots: random, greedy", name));
            }
            return bot;
        },
        py::arg("name")
    );

    py::class_<GameRecord>(m, "GameRecord")
        .def(
            py::init([](std::uint64_t seed, std::vector<Action> actions) {
                return GameRecord{seed, std::move(actions)};
            }),
            py::arg("seed"), py::arg("actions")
        )
        .def_readonly("seed", &GameRecord::seed)
        .def_property_readonly("actions", [](const GameRecord& record) { return record.actions; });

    py::class_<PlayedGame>(m, "PlayedGame")
        .def_property_readonly("record", [](const PlayedGame& played) { return played.record; })
        .def_property_readonly("game", [](const PlayedGame& played) { return played.game; });

    m.def(
        "play_game",
        [](const std::array<Bot*, PLAYERS>& bots, std::uint64_t seed, int budget) {
            if (std::ranges::contains(bots, nullptr)) {
                throw py::value_error("every seat needs a bot");
            }
            py::gil_scoped_release release;
            return play_game(bots, seed, budget);
        },
        py::arg("bots"), py::arg("seed"), py::arg("budget") = 0
    );

    m.def(
        "replay",
        [](const GameRecord& record) {
            py::gil_scoped_release release;
            return replay(record);
        },
        py::arg("record")
    );
    m.def("to_json", &to_json, py::arg("record"));
    m.def("record_from_json", &record_from_json, py::arg("text"));
}
