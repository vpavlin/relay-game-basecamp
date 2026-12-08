#pragma once
// Relay's bot: plays the game for the tests (sdk/test/testkit) and drives the view harness
// (sdk/harness). It knows the generating solution (the answer key): it turns each solution
// piece to its carved rotation, then sends. Human effort is the puzzle under the level clock;
// the bot stands in for a fast, accurate player.
#include "game.h"

namespace relay {
int bot(const gk::Game& g);
constexpr int kBotEvery = 1;   // decides every tick: a repeat (-1) would rotate again, which a
                               // puzzle bot must not do (humans tap; the view sends new inputs)
}