// Relay's tests: gamekit's test kit (sdk/test/testkit.h: replay, tamper, claim) with a bot,
// plus a smoke test of the module surface (relay_host) in-process.
// usage: game_test [games] [--show]
#include "relay.h"
#include "relay_host.h"
#include "testkit.h"
#include "bot.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>

using namespace relay;
using nlohmann::json;

// The module surface, as the view uses it: a practice game, frames with rotations and a send.
static int smokeHost() {
    int fails = 0;
    auto h = makeHost();
    json g = json::parse(h->newGame("{\"practice\":true}"));
    const std::string id = g.value("gameId", "");
    if (!g.value("ok", false)) { printf("FAIL host: newGame\n"); fails++; }
    json f;
    for (int i = 0; i < 20; i++) f = json::parse(h->frame(id, "{\"cell\":5}"));
    if (!f.value("ok", false) || !f.contains("board") || !f.contains("claimBytes")) { printf("FAIL host: frame: %s\n", f.dump().substr(0, 200).c_str()); fails++; }
    f = json::parse(h->frame(id, "{\"send\":true}"));
    if (!f.value("ok", false)) { printf("FAIL host: send frame\n"); fails++; }
    h->abandon(id);
    printf("host: %s\n", fails ? "FAILED" : "ok");
    return fails;
}

int main(int argc, char** argv) {
    gk::test::Options o;
    o.bot = relay::bot;
    o.botEvery = kBotEvery;
    o.games = argc > 1 ? atoi(argv[1]) : 10;
    o.show = argc > 2 && !strcmp(argv[2], "--show");
    if (const char* v = getenv("WRITE_VECTORS")) o.vectorsOut = v;
    const gk::Spec sp = spec();
    // The bot knows the answer key, so it plays fast; the checks run on easy rules (a couple of
    // chunks) with minTicks 0 so the win stays bound to gameplay (a mid-record tamper then
    // changes the end tick, which the score check catches). Real games enforce a minimum length
    // through the gifter's Limits, not here. The defaults' bot results are only reported.
    gk::test::report(sp, o, std::max(2, o.games / 3), "default rules");
    o.params = {{"goal", 6}, {"minTicks", 0}, {"levelTicks", 900}};
    int fails = gk::test::run(sp, o);
    fails += smokeHost();
    return fails ? 1 : 0;
}