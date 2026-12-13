from pathlib import Path

import pytest

import tysiac

RECORDS = Path(__file__).parents[2] / "tests" / "records"


def stored(name: str) -> str:
    # read_text gives \n line ends even where git checked the file out with \r\n
    return (RECORDS / name).read_text()


def test_greedy_bots_stepped_through_python_play_the_stored_greedy_game():
    seed = 10
    game = tysiac.start_game(seed)
    bots = [tysiac.GreedyBot() for _ in range(tysiac.PLAYERS)]
    streams = [tysiac.Rng(seed, seat + 1) for seat in range(tysiac.PLAYERS)]
    actions = []
    while game.winner() is None and game.hands_played < tysiac.MAX_HANDS:
        seat = game.current_player()
        action = bots[seat].choose(game.observe(seat), game.legal_actions(), 0, streams[seat])
        game.apply(action)
        actions.append(action)
    assert tysiac.to_json(tysiac.GameRecord(seed, actions)) == stored("greedy_10.json")


def test_the_match_runner_plays_the_stored_greedy_game():
    greedy = tysiac.GreedyBot()
    played = tysiac.play_game([greedy, greedy, greedy], 10)
    assert played.game.winner() is not None
    assert tysiac.to_json(played.record) == stored("greedy_10.json")


@pytest.mark.parametrize(
    ("name", "scores"),
    [("game_32.json", [50, 600, 1000]), ("game_167.json", [400, 1000, 210]), ("game_288.json", [0, 150, 1010])],
)
def test_stored_games_played_move_by_move_reach_their_stored_scores(name: str, scores: list[int]):
    record = tysiac.record_from_json(stored(name))
    game = tysiac.start_game(record.seed)
    for action in record.actions:
        game.apply(action)
    assert game.winner() is not None
    assert game.context.scores == scores
    assert tysiac.replay(record).context.scores == scores


def test_a_record_reads_back_as_it_was_written():
    record = tysiac.play_game([tysiac.RandomBot(), tysiac.GreedyBot(), tysiac.GreedyBot()], 3).record
    read = tysiac.record_from_json(tysiac.to_json(record))
    assert read.seed == record.seed
    assert read.actions == record.actions


def test_text_that_is_not_a_record_is_refused():
    with pytest.raises(RuntimeError, match="not a game record"):
        tysiac.record_from_json('{"version": 2, "seed": -1, "actions": []}')


def test_replaying_an_illegal_action_is_refused():
    with pytest.raises(RuntimeError, match="not legal"):
        tysiac.replay(tysiac.GameRecord(1, [tysiac.ACTION_COUNT - 1]))
