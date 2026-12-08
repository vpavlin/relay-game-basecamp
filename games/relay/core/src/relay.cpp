#include "relay.h"
#include <algorithm>

using nlohmann::json;

namespace relay {

namespace {
const int DX[4] = {0, 1, 0, -1}, DY[4] = {-1, 0, 1, 0};   // up, right, down, left

// Turn a rotation-0 mask by r quarter-turns clockwise.
uint8_t rotateMask(uint8_t m, int r) {
    uint8_t out = 0;
    for (int i = 0; i < 4; i++) if (m & (1 << i)) out |= 1 << ((i + r) & 3);
    return out;
}
}

json Params::toJson() const {
    return {{"goal", goal}, {"minTicks", minTicks}, {"maxTicks", maxTicks}, {"maxStomach", maxStomach},
            {"levelTicks", levelTicks}, {"wasteTicks", wasteTicks}};
}

bool Params::fromJson(const json& j, Params& o, std::string& why) {
    if (j.is_null()) return true;
    if (!j.is_object()) { why = "params must be an object"; return false; }
    auto num = [&](const char* k, int64_t& v, int64_t lo, int64_t hi) {
        if (!j.contains(k)) return true;
        if (!j[k].is_number_integer() || j[k].get<int64_t>() < lo || j[k].get<int64_t>() > hi) { why = std::string(k) + " out of range"; return false; }
        v = j[k].get<int64_t>();
        return true;
    };
    return num("goal", o.goal, 1, 255) && num("minTicks", o.minTicks, 0, 1000000)
        && num("maxTicks", o.maxTicks, 1, 1000000) && num("maxStomach", o.maxStomach, 1, 8)
        && num("levelTicks", o.levelTicks, 300, 100000) && num("wasteTicks", o.wasteTicks, 0, 10000);
}

uint8_t Game::mask(const Cell& c) { return rotateMask(kMask0[c.kind], c.rot); }

Game::Game(const std::string& seedHex, const Params& params) : p(params) {
    rng.seed(seedHex);
    cells_.assign(kCells, Cell{});
    buildLevel();
}

// Carve a self-avoiding path from one carved cell to another, giving each cell the piece kind
// its neighbours on the path need. Greedy steps towards the target with a seeded wiggle; a step
// may not revisit a cell. Returns whether the target was reached; on failure the cells this call
// marked are unmarked (the caller retries with the next seeded wiggle).
bool Game::carvePath(const std::pair<int, int>& from, const std::pair<int, int>& to) {
    int x = from.first, y = from.second;
    const int tx = to.first, ty = to.second;
    std::vector<std::pair<int, int>> path = {from};
    std::vector<Cell> saved = cells_;
    std::vector<char> savedOn = onSolution_;
    onSolution_[(size_t)(y * kW + x)] = 1;
    int guard = 0;
    bool reached = false;
    while (guard++ < 4 * kCells) {
        if (x == tx && y == ty) { reached = true; break; }
        int opts[4], n = 0;
        for (int d = 0; d < 4; d++) {
            const int nx = x + DX[d], ny = y + DY[d];
            if (!inGrid(nx, ny) || onSolution_[(size_t)(ny * kW + nx)]) continue;
            opts[n++] = d;   // every free neighbour is a candidate
        }
        if (!n) break;
        // Prefer the step into the target (the last step always), else a step in its row or
        // column, else a wiggle: pick among the best group at random.
        auto score = [&](int d) {
            const int nx = x + DX[d], ny = y + DY[d];
            if (nx == tx && ny == ty) return 2;
            return (nx == tx || ny == ty) ? 1 : 0;
        };
        int bestScore = -1;
        for (int i = 0; i < n; i++) bestScore = std::max(bestScore, score(opts[i]));
        int cnt = 0;
        for (int i = 0; i < n; i++) if (score(opts[i]) == bestScore) cnt++;
        int r = (int)rng.below(cnt), pick = 0;
        int d = opts[0];
        for (int i = 0; i < n; i++)
            if (score(opts[i]) == bestScore && pick++ == r) { d = opts[i]; break; }
        x += DX[d]; y += DY[d];
        onSolution_[(size_t)(y * kW + x)] = 1;
        path.push_back({x, y});
    }
    if (!reached) { cells_ = saved; onSolution_ = savedOn; return false; }
    for (const auto& [cx, cy] : path) {
        const size_t idx = (size_t)(cy * kW + cx);
        Cell& c = cells_[idx];
        if (c.kind == kSource || c.kind == kSink) continue;
        uint8_t m = 0;
        for (int d = 0; d < 4; d++) {
            const int nx = cx + DX[d], ny = cy + DY[d];
            if (inGrid(nx, ny) && onSolution_[(size_t)(ny * kW + nx)]) m |= 1 << d;
        }
        int r = 0;
        const uint8_t kinds[4] = {kStraight, kElbow, kTee, kCross};
        for (; r < 4 * 4; r++) {
            const uint8_t kind = kinds[r / 4];
            if (rotateMask(kMask0[kind], r % 4) == m) { c.kind = kind; c.rot = (uint8_t)(r % 4); break; }
        }
        if (r == 16) { c.kind = kCross; c.rot = 0; }   // unreachable on a simple path
        solutionRots_[idx] = c.rot;
    }
    return true;
}

void Game::buildLevel() {
    cells_.assign(kCells, Cell{});
    onSolution_.assign(kCells, 0);
    solutionRots_.assign(kCells, 0);
    sinks_.clear();
    interference_.clear();

    const int sx = (int)(1 + rng.below(2)), sy = (int)rng.below(kH);
    cells_[(size_t)(sy * kW + sx)].kind = kSource;
    onSolution_[(size_t)(sy * kW + sx)] = 1;   // the source is the root of the carved tree

    const int wantSinks = 1 + std::min(2, (level_ - 1) / 3);
    int tries = 0;
    while ((int)sinks_.size() < wantSinks && tries++ < 200) {
        const int x = (int)(kW - 2 - rng.below(3)), y = (int)rng.below(kH);
        Cell& c = cells_[(size_t)(y * kW + x)];
        if (c.kind != kEmpty) continue;
        bool near = false;
        for (const auto& s : sinks_) if (std::abs(s.first - x) + std::abs(s.second - y) < 3) near = true;
        if (near) continue;
        sinks_.push_back({x, y});
        c.kind = kSink;
    }
    if (sinks_.empty()) { sinks_.push_back({kW - 2, sy}); cells_[(size_t)(sy * kW + kW - 2)].kind = kSink; }

    for (const auto& s : sinks_) {
        // Carve from the closest carved cell, retrying (the next seeded wiggle) if the walk gets
        // trapped before reaching the sink.
        bool done = false;
        for (int attempt = 0; attempt < 50 && !done; attempt++) {
            int bestX = -1, bestY = -1, bestD = 1 << 20;
            for (int y = 0; y < kH; y++)
                for (int x = 0; x < kW; x++)
                    if (onSolution_[(size_t)(y * kW + x)]) {
                        const int d = std::abs(x - s.first) + std::abs(y - s.second);
                        if (d < bestD) { bestD = d; bestX = x; bestY = y; }
                    }
            done = carvePath({bestX, bestY}, s);
        }
        cells_[(size_t)(s.second * kW + s.first)].kind = kSink;
        // The sink keeps one opening, towards its carved neighbour.
        {
            uint8_t m = 0;
            for (int d = 0; d < 4; d++) {
                const int nx = s.first + DX[d], ny = s.second + DY[d];
                if (inGrid(nx, ny) && onSolution_[(size_t)(ny * kW + nx)]) m |= 1 << d;
            }
            if (!m) m = 0x1;
            Cell& sc = cells_[(size_t)(s.second * kW + s.first)];
            for (int r = 0; r < 4; r++) if (rotateMask(kMask0[kSink], r) == m) { sc.rot = (uint8_t)r; break; }
            solutionRots_[(size_t)(s.second * kW + s.first)] = sc.rot;
        }
    }
    // The source keeps one opening, towards a carved neighbour.
    {
        uint8_t m = 0;
        for (int d = 0; d < 4; d++) {
            const int nx = sx + DX[d], ny = sy + DY[d];
            if (inGrid(nx, ny) && onSolution_[(size_t)(ny * kW + nx)]) m |= 1 << d;
        }
        if (!m) m = 0x1;
        Cell& sc = cells_[(size_t)(sy * kW + sx)];
        for (int r = 0; r < 4; r++) if (rotateMask(kMask0[kSource], r) == m) { sc.rot = (uint8_t)r; break; }
        solutionRots_[(size_t)(sy * kW + sx)] = sc.rot;
    }

    scatterDecoys();

    if (level_ >= 4) {
        const int want = std::min(4, 1 + (level_ - 4) / 2);
        int t = 0;
        while ((int)interference_.size() < want && t++ < 100) {
            const int i = (int)rng.below(kCells);
            if (onSolution_[i]) continue;
            const Cell& c = cells_[i];
            if (c.kind == kEmpty || c.kind == kSource || c.kind == kSink) continue;
            bool dup = false;
            for (int j : interference_) if (j == i) dup = true;
            if (!dup) interference_.push_back(i);
        }
    }

    scramble();

    levelBudget_ = (int)(p.levelTicks + 300 * ((int)sinks_.size() - 1));
    levelTicks_ = 0;
    sinksLit_ = 0;
}

void Game::scatterDecoys() {
    const int want = std::min(kCells / 3, 6 + 2 * level_);
    int t = 0, placed = 0;
    static const uint8_t kinds[5] = {kStraight, kElbow, kElbow, kTee, kBlocked};
    while (placed < want && t++ < 200) {
        const int i = (int)rng.below(kCells);
        Cell& c = cells_[i];
        if (c.kind != kEmpty || onSolution_[i]) continue;
        c.kind = kinds[rng.below(5)];
        c.rot = (uint8_t)rng.below(4);
        placed++;
    }
}

// Randomise every rotatable solution piece so the level is never pre-solved; if the wiring
// somehow already lights every sink, turn one solution piece.
void Game::scramble() {
    for (size_t i = 0; i < cells_.size(); i++) {
        if (!onSolution_[i]) continue;
        const Cell& c = cells_[i];
        if (c.kind == kSource || c.kind == kSink) continue;
        cells_[i].rot = (uint8_t)rng.below(4);
    }
    if (!sinks_.empty() && litSinks().size() == sinks_.size()) {
        for (size_t i = 0; i < cells_.size(); i++)
            if (onSolution_[i] && cells_[i].kind != kSource && cells_[i].kind != kSink) {
                cells_[i].rot = (uint8_t)((cells_[i].rot + 1) & 3);
                break;
            }
    }
}

// Sinks lit by the current wiring: BFS from the source over openings that match.
std::vector<bool> Game::litSinks() const {
    std::vector<bool> lit(sinks_.size(), false);
    if (sinks_.empty()) return lit;
    int srcX = -1, srcY = -1;
    for (int y = 0; y < kH; y++)
        for (int x = 0; x < kW; x++)
            if (cells_[(size_t)(y * kW + x)].kind == kSource) { srcX = x; srcY = y; }
    if (srcX < 0) return lit;
    std::vector<char> seen(kCells, 0);
    std::vector<int> q = {srcY * kW + srcX};
    seen[srcY * kW + srcX] = 1;
    while (!q.empty()) {
        const int c = q.back(); q.pop_back();
        const int x = c % kW, y = c / kW;
        const uint8_t m = mask(cells_[c]);
        for (int d = 0; d < 4; d++) {
            if (!(m & (1 << d))) continue;
            const int nx = x + DX[d], ny = y + DY[d];
            if (!inGrid(nx, ny)) continue;
            const int n = ny * kW + nx;
            if (seen[n]) continue;
            if (!(mask(cells_[n]) & (1 << ((d + 2) & 3)))) continue;   // the neighbour must open back
            seen[n] = 1;
            q.push_back(n);
        }
    }
    for (size_t i = 0; i < sinks_.size(); i++) lit[i] = seen[(size_t)(sinks_[i].second * kW + sinks_[i].first)] != 0;
    return lit;
}

void Game::queueWork() {
    while (pending_ > 0 && (int64_t)queue_.size() < p.maxStomach
           && (int64_t)digested_.size() + (int64_t)queue_.size() < p.goal) {
        queue_.push_back({tick_, stateHash32()});
        pending_--;
    }
}

void Game::solveLevel() {
    pending_++;
    queueWork();
    level_++;
    buildLevel();
}

void Game::interference() {
    if (interference_.empty() || (tick_ % 90) != 0) return;   // every 3 s
    for (int i : interference_) cells_[i].rot = (uint8_t)((cells_[i].rot + 1) & 3);
}

std::string Game::step(int input, const std::vector<int64_t>& digests) {
    if (over_) return "the game is over";
    if (input < -1 || input > kInputMax) return "bad input";

    // 1. Digestions: in stomach order.
    for (int64_t c : digests) {
        if (queue_.empty() || c != (int64_t)digested_.size()) return "digestion of chunk " + std::to_string(c) + " out of order";
        digested_.push_back(queue_.front());
        queue_.erase(queue_.begin());
    }
    queueWork();

    // 2. The player's input (-1 repeats the last one).
    if (input < 0) input = lastInput_;
    lastInput_ = input;
    const bool send = (input & kSendBit) != 0;
    const int cellIdx = input >> 1;   // 0 = no rotation this tick, else the 0-based cell
    if (cellIdx > 0) {
        Cell& c = cells_[(size_t)(cellIdx - 1)];
        if (c.kind != kSource && c.kind != kSink && c.kind != kBlocked) c.rot = (uint8_t)((c.rot + 1) & 3);
    }

    // 3. Send: light the sinks; all lit solves the level, otherwise the time burns.
    if (send) {
        const auto lit = litSinks();
        int n = 0;
        for (bool b : lit) if (b) n++;
        sinksLit_ = n;
        if ((int)lit.size() == sinks_.size() && n == (int)sinks_.size()) solveLevel();
        else {
            wasted_++;
            levelTicks_ += p.wasteTicks;
        }
    }

    // 4. Interference rotates decoys on a fixed schedule.
    interference();

    // 5. The level clock.
    levelTicks_++;
    if (levelTicks_ >= levelBudget_) {
        timeouts_++;
        buildLevel();   // same level, a new mesh from the seed
    }

    tick_++;
    if ((int64_t)digested_.size() >= p.goal && tick_ >= p.minTicks) { over_ = won_ = true; why_ = "won"; }
    else if (tick_ >= p.maxTicks) { over_ = true; why_ = "time is up"; }
    return "";
}

uint32_t Game::stateHash32() const {
    uint32_t h = 2166136261u;
    auto mix = [&](int64_t v) { for (int i = 0; i < 8; i++) { h ^= (uint32_t)(v >> (8 * i)) & 0xff; h *= 16777619u; } };
    mix(tick_); mix(level_); mix(levelTicks_); mix(pending_); mix(wasted_); mix(timeouts_);
    mix((int64_t)queue_.size()); mix((int64_t)digested_.size());
    for (const auto& c : cells_) { mix(c.kind); mix(c.rot); }
    for (const auto& s : sinks_) { mix(s.first); mix(s.second); }
    for (int i : interference_) mix(i);
    for (uint32_t s : rng.s) mix(s);
    return h;
}

json Game::summary() const {
    return {{"chunks", (int64_t)digested_.size()}, {"level", level_}, {"wasted", wasted_}, {"timeouts", timeouts_}};
}

gk::Spec spec() {
    gk::Spec s;
    s.id = kGameId;
    s.rulesVersion = kRulesVersion;
    s.make = [](const std::string& seedHex, const json& params, gk::Limits& lim, std::string& why) -> std::unique_ptr<Game> {
        Params p;
        if (!Params::fromJson(params, p, why)) return nullptr;
        if (p.minTicks > p.maxTicks) { why = "minTicks > maxTicks"; return nullptr; }
        lim.goalChunks = p.goal; lim.minTicks = p.minTicks; lim.maxTicks = p.maxTicks; lim.tickHz = kTickHz;
        return std::make_unique<Game>(seedHex, p);
    };
    // The leaderboard: the time a win took (in ticks), fastest first.
    s.score = [](const gk::Game& g, int64_t& score) {
        if (!g.won()) return false;
        score = g.tick();
        return true;
    };
    s.lowerIsBetter = true;
    s.scoreUnit = "ticks";
    return s;
}

}