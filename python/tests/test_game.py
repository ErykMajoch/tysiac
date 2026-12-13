import enum

import pytest

import tysiac


def asking_for_a_redeal(game: tysiac.GameState) -> bool:
    return game.observe(game.current_player()).stage == tysiac.Stage.Redeal


def past_the_redeal_offers(seed: int) -> tysiac.GameState:
    game = tysiac.start_game(seed)
    while asking_for_a_redeal(game):
        game.apply(game.legal_actions()[-1])
    return game


def test_an_illegal_action_is_refused_and_changes_nothing():
    game = tysiac.start_game(1)
    legal = game.legal_actions()
    illegal = next(action for action in range(tysiac.ACTION_COUNT) if action not in legal)
    for action in [illegal, -1, tysiac.ACTION_COUNT]:
        with pytest.raises(ValueError, match="not legal"):
            game.apply(action)
    assert game.legal_actions() == legal


def test_each_seat_sees_its_own_seven_cards_and_no_one_elses():
    game = past_the_redeal_offers(2)
    hands = [game.observe(seat).hand for seat in range(tysiac.PLAYERS)]
    assert all(len(hand) == 7 for hand in hands)
    assert len({card for hand in hands for card in hand}) == 21
    for seat in range(tysiac.PLAYERS):
        seen = game.observe(seat)
        assert seen.seat == seat
        assert seen.kupka == []
        assert seen.received == [[], [], []]


def test_observations_carry_enums_and_cards():
    seen = past_the_redeal_offers(2).observe(0)
    assert isinstance(seen.stage, enum.Enum)
    assert seen.stage == tysiac.Stage.Licytacja
    assert seen.trumf is None
    card = seen.hand[0]
    assert tysiac.Card(card.suit, card.rank) == card
    assert tysiac.Card(card.index) == card
    assert card != card.index
    assert card in {card}


def test_only_the_seat_being_asked_may_observe_a_redeal_offer():
    game = next(filter(asking_for_a_redeal, map(tysiac.start_game, range(100))))
    other = (game.current_player() + 1) % tysiac.PLAYERS
    with pytest.raises(ValueError, match="redeal"):
        game.observe(other)


def test_a_bot_chooses_one_of_the_legal_actions():
    game = past_the_redeal_offers(4)
    seat = game.current_player()
    legal = game.legal_actions()
    rng = tysiac.Rng(4, 1)
    for bot in [tysiac.RandomBot(), tysiac.GreedyBot(), tysiac.make_bot("random")]:
        assert bot.choose(game.observe(seat), legal, 0, rng) in legal
    with pytest.raises(ValueError, match="legal action"):
        tysiac.RandomBot().choose(game.observe(seat), [], 0, rng)


def test_an_unknown_bot_name_is_refused():
    with pytest.raises(ValueError, match="random, greedy"):
        tysiac.make_bot("clever")
