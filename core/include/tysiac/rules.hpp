#pragma once

#include "tysiac/card.hpp"

namespace tysiac {

inline constexpr int PLAYERS = 3;
inline constexpr int DEAL_SIZE = 7;
inline constexpr int KUPKA_SIZE = 3;

/// A player whose dealt cards are worth less than this on the redeal values may ask for a redeal
inline constexpr int REDEAL_LIMIT = 21;

inline constexpr int OPENING_BID = 100;
inline constexpr int BID_STEP = 10;
/// Every card point and all four meldunki
inline constexpr int MAX_BID = 400;
/// Bids and raises above this need a king and queen of one suit in hand
inline constexpr int BID_CAP = 120;

/// In each game
inline constexpr int BOMBKI_PER_PLAYER = 3;
/// What each opponent scores when the declarer gives up the hand
inline constexpr int BOMBKA_POINTS = 60;

/// No score may sit above this and below the winning score
inline constexpr int LOCK_SCORE = 880;
inline constexpr int WINNING_SCORE = 1000;

static_assert(PLAYERS * DEAL_SIZE + KUPKA_SIZE == DECK_SIZE);

} // namespace tysiac
