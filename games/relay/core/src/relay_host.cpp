#include "relay_host.h"
#include "relay.h"

using nlohmann::json;

namespace relay {

std::unique_ptr<gk::Host> makeHost(std::function<std::string()> dataDir,
                                   std::function<std::unique_ptr<gk::ScoreTransport>()> transport,
                                   std::function<std::unique_ptr<gk::Claimer>()> claimer) {
    gk::HostConfig c;
    c.claimer = std::move(claimer);
    c.dataDir = std::move(dataDir);
    c.scoreTransport = std::move(transport);
    c.spec = spec();
    c.envPrefix = "RELAY";
    c.defaultParams = Params().toJson();
    // {"cell": 1-based cell index to rotate, "send": bool}; anything else keeps the last input.
    c.input = [](const json& in) {
        if (!in.is_object()) return -1;
        int v = 0;
        if (in.contains("cell") && in["cell"].is_number_integer()) {
            const int cell = in["cell"].get<int>();
            if (cell < 0 || cell >= kCells) return -1;
            v = (cell + 1) << 1;
        }
        if (in.value("send", false)) v |= kSendBit;
        return v;
    };
    c.picture = [](const gk::Game& gg, json& out) {
        const Game& g = static_cast<const Game&>(gg);
        // The board: one char per cell: kind digit; sinks and the source are letters.
        std::string board;
        board.reserve(kCells);
        for (int y = 0; y < kH; y++)
            for (int x = 0; x < kW; x++) {
                const Cell& c = g.cell(x, y);
                char ch = '0' + c.kind;
                if (c.kind == kSource) ch = 'S';
                else if (c.kind == kSink) ch = 'R';
                board += ch;
            }
        // Rotations and which cells are interference (they turn on their own).
        std::string rots, interf;
        rots.reserve(kCells);
        interf.reserve(kCells);
        for (int y = 0; y < kH; y++)
            for (int x = 0; x < kW; x++) {
                rots += (char)('0' + g.cell(x, y).rot);
                interf += '0';
            }
        for (const auto& s : g.sinkCells()) interf[(size_t)(s.second * kW + s.first)] = '0';
        const auto lit = g.litSinks();
        json litJ = json::array();
        for (size_t i = 0; i < lit.size(); i++) if (lit[i]) litJ.push_back(i);
        out["board"] = board;
        out["rots"] = rots;
        out["interference"] = interf;
        out["sinksLit"] = litJ;
        out["stats"] = {{"level", g.level()}, {"sinks", g.sinks()}, {"lit", g.sinksLit()},
                        {"levelSeconds", g.levelTicksLeft() / kTickHz}, {"levelBudget", g.levelBudget()},
                        {"pending", g.pending()}, {"digested", g.chunks()}, {"goal", g.params().goal},
                        {"stomach", (int64_t)g.queue().size()}, {"maxStomach", g.params().maxStomach},
                        {"wasted", g.wasted()}, {"timeouts", g.timeouts()},
                        {"minSeconds", g.params().minTicks / kTickHz}};
    };
    return std::make_unique<gk::Host>(std::move(c));
}

}