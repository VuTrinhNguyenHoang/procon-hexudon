#pragma once
#include "json.hpp"
#include <array>
#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>
#include <vector>

namespace orbit {
using Json = js::Value;
using Plan = std::vector<std::vector<int>>;
struct Spot { int pos, brand, stocks; };
struct Game {
    int n=0,w=0,h=0,cap=0,players=1;
    double busy=1,jam=2;
    std::vector<int> steps,starts,cells,roads,shop;
    std::vector<Spot> spots;
    std::vector<std::array<int,6>> adj;
    std::vector<uint16_t> fuelMatrix;
    int cost(int p) const { return cells[p]==0 ? 1 : 2; }
    int duration(int p,const std::vector<int>& traffic) const {
        return cells[p]==1 ? (1 << traffic[p]) : cells[p]==0 ? 2 : 3;
    }
    int fuelDist(int from,int to) const {
        int d=fuelMatrix[from*n+to];
        return d==65535 ? 1000000 : d;
    }
};
struct State {
    int day=0;
    std::vector<int> pos,fuel,kind,traffic,prev;
    uint64_t brands=0;
    int tc2=0,tc3=0;
};
struct Result {
    bool valid=false;
    std::vector<int> pos,fuel,stays;
    uint64_t brands=0;
    int servings=0;
    const char* error=nullptr;
};
Game readGame(const Json& problem);
State readState(const Game&,const Json& obs);
Result simulate(const Game&,const State&,const Plan&);
std::vector<int> traffic(const Game&,const std::vector<int>& prev,const std::vector<int>& today);

// One cache per traffic snapshot, shared by workers. Game must outlive Paths.
class Paths {
    struct Tree {
        std::vector<int8_t> dir;
        std::vector<uint16_t> time;
        std::atomic<bool> ready{false};
    };
    const Game& g;
    std::vector<int> durations;
    std::unique_ptr<Tree[]> trees;
    mutable std::array<std::mutex,32> locks;
    void build(int target,int mode,Tree&) const;
    const Tree& tree(int to,int mode) const {
        auto& row=trees[mode*g.n+to];
        if (!row.ready.load(std::memory_order_acquire)) build(to,mode,row);
        return row;
    }
public:
    Paths(const Game&,const State&);
    // Modes 0 fastest, 1 fuel, 2 balanced, 3 shop-aware. Time is for the selected path.
    int next(int from,int to,int mode=0) const {return tree(to,mode).dir[from];}
    int dist(int from,int to,int mode=0) const {
        int d=tree(to,mode).time[from];
        return d==65535 ? 1000000 : d;
    }
};
}
