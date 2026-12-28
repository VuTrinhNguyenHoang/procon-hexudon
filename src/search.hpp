#pragma once
#include "core.hpp"
#include "price.hpp"
#include <array>
#include <chrono>
#include <functional>
#include <cstdint>

namespace orbit {
struct OperatorStats {
    uint64_t attempts=0, accepted=0, improved=0, best=0, nanoseconds=0;
    double gain=0;
};
struct SearchStats {
    uint64_t iterations=0, evaluations=0, accepted=0, improved=0,
             restarts=0, imports=0, publications=0, reusedRoutes=0;
    std::array<OperatorStats,12> operators{};
};
struct SearchResult {
    Plan best;
    double value=-1e30;
    SearchStats stats;
};
struct SearchOptions {
    bool sa=true, alns=true, beam=true, joint=true, adaptive=true;
    double heat=1, fuelScale=1;
    double novelty=65, serving=.013, lastServing=.009, stranded=1.03;
    bool windowProposal=false;
    const FuelBook* price=nullptr;
    bool cluster=false, clusterStart=false, stockRepair=false;
};
Plan rebuild(const Game&,const State& source,const State& destination,const Plan&,const Paths&);
SearchResult search(const Game&,const State&,uint64_t seed,int profile,
    std::chrono::steady_clock::time_point deadline,
    std::function<void(const Plan&)> publish={}, std::function<Plan()> receive={},
    SearchOptions options={}, const Paths* sharedPaths=nullptr);
}
