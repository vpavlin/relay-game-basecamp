#include "bot.h"
#include "relay.h"

namespace relay {

// The bot: walk the solution pieces; turn the first one that is not at its carved rotation
// (one tap per decision), and when all are, send.
int bot(const gk::Game& gg) {
    const Game& g = static_cast<const Game&>(gg);
    const auto& sol = g.solutionRots();
    const auto& on = g.onSolution();
    for (int i = 0; i < kCells; i++) {
        if (!on[i]) continue;
        const Cell& c = g.cell(i % kW, i / kW);
        if (c.kind == kSource || c.kind == kSink) continue;
        if (c.rot != sol[i]) return ((i + 1) << 1);   // rotate cell i (0-based from the view)
    }
    return kSendBit;   // the wiring is the carved solution: send
}

}