#pragma once
#include "window.hpp"
#include <chrono>
namespace orbit {
// Simulated annealing over the complete remaining match. The state is the route of every car
// on every day; one change re-decodes only the trips whose start, supplier or road speed moved.
struct ChainOptions {
    bool relay=false,stock=false;
    double hot=.35,cold=.05;        // temperatures, in TC2
    double serving=.02;             // guide value of one serving, in TC2
    double ruin=5;                  // weight of the string removal moves, out of about 100
    int force=50;                   // percentage of them built around a missing label
    double margin=.5;               // what later days may win back before a move is dropped early, in TC2
    double learn=0;                 // weight gained per 1024 moves by a label a day keeps missing
    int cycles=0;                   // annealing cycles, 0 picks one per 1.5 s up to four
    double slack=.1;                // guide value of one car idle for a whole day, in TC2
};
struct ChainStats {
    uint64_t rescued=0,stockTrials=0,stockWins=0;
    uint64_t iterations=0,accepted=0,trips=0;
    std::array<OperatorStats,16> ops{};
    double lastBest=0;              // progress in [0,1] of the last record
    void add(const ChainStats&);
};
struct ChainResult {
    std::vector<Plan> actions;
    int tc1=0,tc2=0,tc3=0;
};
// loads[d]: opponents' ticks per cell on absolute day d. An empty result means the start was not usable.
ChainResult chainSearch(const Game&,const State& root,const std::vector<std::vector<int>>& loads,
    const std::vector<Plan>& start,uint64_t seed,std::chrono::steady_clock::time_point until,
    const ChainOptions&,ChainStats&);
}
