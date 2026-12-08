#pragma once
// Relay: a seeded beam-routing puzzle. You are a node operator on the mesh. Each level is a grid
// of rotatable wire tiles made from the game seed: spin them to build a path from the SOURCE to
// every SINK (receiver), then send. A sent signal travels the wiring you built; when every sink
// is lit the level is solved and its work is queued for digestion (proof of work, done by the
// SDK's workers). Solve enough digested chunks to win, then claim an RLN membership with the game.
//
// Deterministic by construction (gamekit rules): integers only, gk::Rng from the seed, a fixed
// tick, a fixed update order. Every level's mesh is made from the seed, so every game is a new
// mesh, and every level is solvable by construction (the generator carves a connected tree, then
// randomises rotations; the carving is kept as the solution the bot uses).
//
// Pieces connect on four sides (bit 0 up, 1 right, 2 down, 3 left). A signal passes from a cell
// to a neighbour when both sides open towards each other.
//
// Interference: from a level on, decoy tiles (never on the solution) rotate on a fixed schedule,
// so the board moves and the moment you send matters. A wasted send (not every sink lit) burns
// level time. A level that runs out of time is rebuilt from the seed: same level, new mesh.

#include <cstdint>
#include <string>
#include <vector>
#include <nlohmann/json.hpp>
#include "game.h"

namespace relay {

constexpr const char* kGameId = "relay";
constexpr int kRulesVersion = 1;
constexpr int kTickHz = 30;

constexpr int kW = 9, kH = 7;          // grid cells
constexpr int kCells = kW * kH;
constexpr int kSendBit = 1;            // input bit: send this tick (low, so flipping it changes
                                       // the input's effect: every input value does something)
constexpr int kInputMax = kCells * 2 + 1;

// Piece kinds. A kind has a connection mask at rotation 0; rotation r turns it r quarter-turns
// clockwise (mask bits move up->right->down->left).
enum Kind : int {
    kEmpty = 0, kStraight = 1, kElbow = 2, kTee = 3, kCross = 4,
    kSource = 5, kSink = 6, kBlocked = 7, kNKind = 8
};
// Connection masks at rotation 0: up|down, up|right, up|right|down, all four, one (source/sink),
// none (blocked).
constexpr uint8_t kMask0[kNKind] = {0, 0x5, 0x3, 0x7, 0xF, 0x1, 0x1, 0};

struct Params {
    int64_t goal = 8;            // digested chunks (solved levels) to win
    int64_t minTicks = 3600;     // 120 s
    int64_t maxTicks = 27000;    // 15 min (the claim's size bound)
    int64_t maxStomach = 2;      // chunks waiting for proofs
    int64_t levelTicks = 2700;   // 90 s per level at level 1, +300 per extra sink
    int64_t wasteTicks = 150;    // a send that lights nothing new burns 5 s
    nlohmann::json toJson() const;
    static bool fromJson(const nlohmann::json& j, Params& out, std::string& why);
};

// One cell's live state.
struct Cell {
    uint8_t kind = kEmpty;
    uint8_t rot = 0;         // 0..3 quarter-turns clockwise
};

class Game : public gk::Game {
public:
    Game(const std::string& seedHex, const Params& p);

    std::string step(int input, const std::vector<int64_t>& digests) override;
    int64_t tick() const override { return tick_; }
    bool over() const override { return over_; }
    bool won() const override { return won_; }
    std::string why() const override { return why_; }
    int64_t chunks() const override { return (int64_t)digested_.size(); }
    const std::vector<gk::Queued>& queue() const override { return queue_; }
    uint32_t stateHash32() const override;
    nlohmann::json summary() const override;

    // The grid, row by row.
    const Cell& cell(int x, int y) const { return cells_[(size_t)(y * kW + x)]; }
    Cell& cell(int x, int y) { return cells_[(size_t)(y * kW + x)]; }
    static uint8_t mask(const Cell& c);                 // connections after rotation
    bool wall(int x, int y) const { return inGrid(x, y) && cell(x, y).kind == kBlocked; }
    static bool inGrid(int x, int y) { return x >= 0 && y >= 0 && x < kW && y < kH; }

    int level() const { return level_; }
    int sinksLit() const { return sinksLit_; }
    int64_t levelTicksLeft() const { return levelBudget_ - levelTicks_; }
    int levelBudget() const { return levelBudget_; }
    int sinks() const { return (int)sinks_.size(); }
    const std::vector<std::pair<int, int>>& sinkCells() const { return sinks_; }
    int pending() const { return pending_; }
    int wasted() const { return (int)wasted_; }
    int timeouts() const { return (int)timeouts_; }
    const Params& params() const { return p; }

    // The generating rotation of each solution cell (bot/tests only; the picture never shows it).
    const std::vector<uint8_t>& solutionRots() const { return solutionRots_; }
    const std::vector<char>& onSolution() const { return onSolution_; }

    // Sinks lit by the current wiring, computed without stepping (for the live preview).
    std::vector<bool> litSinks() const;

private:
    void buildLevel();
    bool carvePath(const std::pair<int, int>& from, const std::pair<int, int>& to);
    void scatterDecoys();
    void scramble();
    void solveLevel();
    void queueWork();
    void interference();
    void nextLevel();

    Params p;
    gk::Rng rng;
    std::vector<Cell> cells_;
    std::vector<char> onSolution_;        // 1 when the cell is part of the carved solution
    std::vector<uint8_t> solutionRots_;   // the rotation each solution cell had when carved
    std::vector<std::pair<int, int>> sinks_;
    std::vector<int> interference_;       // decoy cell indices that rotate on a schedule
    std::vector<gk::Queued> queue_;
    std::vector<gk::Queued> digested_;

    int level_ = 1;
    int levelBudget_ = 0;
    int64_t levelTicks_ = 0;
    int64_t tick_ = 0;
    int sinksLit_ = 0;
    int pending_ = 0;          // solved levels whose chunk is not queued yet
    int64_t wasted_ = 0;
    int64_t timeouts_ = 0;
    int lastInput_ = 0;
    bool over_ = false, won_ = false;
    std::string why_;
};

gk::Spec spec();

}