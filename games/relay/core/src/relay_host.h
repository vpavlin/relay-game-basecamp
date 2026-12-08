#pragma once
// Relay's module surface on gk::Host: the shared methods plus the live board in every frame's
// picture (pieces, sinks, which are lit, the level clock and your numbers). Plain C++, shared by
// the Basecamp module, the tests and the harness.
#include <functional>
#include <memory>
#include "host.h"

namespace relay {
// dataDir: where the leaderboard and nickname live; transport: how scores travel (none: no
// leaderboard); claimer: how a win claims an RLN membership (none: no claiming).
std::unique_ptr<gk::Host> makeHost(std::function<std::string()> dataDir = nullptr,
                                   std::function<std::unique_ptr<gk::ScoreTransport>()> transport = nullptr,
                                   std::function<std::unique_ptr<gk::Claimer>()> claimer = nullptr);
}