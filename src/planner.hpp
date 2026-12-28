#pragma once
#include "pool.hpp"
#include "learning.hpp"
#include "search.hpp"
#include "window.hpp"
#include <random>
#include <optional>

namespace orbit {
using Clock=std::chrono::steady_clock;
using Time=Clock::time_point;
using Load=std::vector<int>;
using Chain=std::vector<Plan>;
struct Options {
    SearchOptions local;
    WindowOptions window;
    bool elite=true, diversity=true, robust=true, adaptive=true, forecast=true;
    int width=0, horizon=0;
    double risk=0.3, globalServing=.012, globalNovelty=3, mobility=1, fleetServing=.01;
    int roots=0;
    bool rival=false, frontier=false;
    double nextCoverage=0;
    bool matchedFleet=false, fleetRivals=false;
    bool triple=false, endgame=false, multi=false;
    bool polish=false, jointRoot=false, race=false, mixRival=false, omitRival=false;
    bool replaySeed=false, replicas=false, learnValue=false, credit=false, twoDay=false;
};
struct Forecast {
    std::array<double,3> weights{1.,1.,1.};
    std::array<Load,3> models;
    Load previous, older, own, expected, low, high;
    void ensemble(const Game&,const std::vector<Load>&,uint64_t);
    int origin=0;
    double lastError=0,routeError=0;
    std::array<Load,6> rivals;
    std::array<double,6> trust{.5,.1,.1,.1,.1,.1};
    void blend(const Game&,const std::vector<Load>&);
    void update(const Game&, State&, const Json&, bool);
    void combine(const Game&,const std::vector<Load>&,int mode);
    Load predict(const Game&, int day, int scenario) const;
};
int rivalSampleCount(int workers,int teams);
std::vector<Load> rivalSamples(const Game&,const State&,const Json&,Pool&,Time,uint64_t,SearchOptions,bool diversify=false,std::vector<Load>* separate=nullptr);
struct Planner {
    Game game;
    Pool& pool;
    Options opt;
    std::mt19937_64 rng;
    State history, before;
    Forecast priorForecast;
    Forecast forecast;
    Chain carry;
    std::vector<Chain> anchorPaths;
    State carrySource;
    std::vector<State> carryStates;   // predicted mornings of the carried days
    ValueModel model, priorModel;
    std::array<double,8> terminal{}, priorTerminal{};
    std::array<double,8> quality{};
    std::array<int,8> visits{};
    std::array<SearchOptions,8> profiles;
    std::vector<Plan> policy;
    explicit Planner(Game g, Pool& pool, Options opt, uint64_t seed)
      :game(std::move(g)),pool(pool),opt(opt),rng(seed){profiles.fill(opt.local);}
    std::vector<int> select(Time deadline);
    Plan baseline(const State&,Time,Time);
    Plan planWindow(const State&,Time,Time);
    Plan plan(const Json& obs, Time deadline, bool accepted);
};
}
