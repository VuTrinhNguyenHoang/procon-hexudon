#pragma once
#include <bit>
#include <stdexcept>
#include <algorithm>
#include "search.hpp"
#include <tuple>
namespace orbit {
struct WindowOptions {
    bool relay=false,stock=false,multiAnchor=false,matchElite=false;
    // Full-horizon search, see ChainOptions for the units.
    double chain=0;                 // part of the time before the races, 0 is off, 1 replaces the beams
    double chainHot=.35,chainCold=.05,chainServing=.02,chainPolish=.2;
    double chainSlack=.1,chainLearn=.03,chainMargin=1,chainRuin=15;
    int chainForce=50,chainRounds=2;
    bool carryChain=false;          // yesterday's re-timed plan is a starting point
    bool chainRace=false;           // the races re-plan the later days with the same search
    int fuelMode=0;
    const FuelBook* price=nullptr;
    bool capacity=false, anchor=false, scenarios=false;
    bool enabled=false, pair=true, schedule=true, early=false, fuel=false, rollout=true;
};
using WindowClock=std::chrono::steady_clock;
struct WindowSeed {
    Plan a,b;
    State sourceA,sourceB;
};
struct WindowTrace {
    Plan a,b;
    State middle,end;
    int profile=0, op=-1;
};
struct WindowStats {
    uint64_t iterations=0,accepted=0,meetings=0,imports=0,repairs=0;
    std::array<OperatorStats,21> ops{};
    void add(const WindowStats& x){
        iterations+=x.iterations;accepted+=x.accepted;meetings+=x.meetings;
        imports+=x.imports;repairs+=x.repairs;
        for(size_t i=0;i<ops.size();++i){
            auto& a=ops[i];auto& b=x.ops[i];
            a.attempts+=b.attempts;a.accepted+=b.accepted;
            a.best+=b.best;a.nanoseconds+=b.nanoseconds;
        }
    }
};
inline State stepWindow(const Game& g,const State& s,const Result& r,std::vector<int> load){
    if(!r.valid || int(load.size())!=g.n)throw std::logic_error("bad window transition");
    State next=s;
    next.day++;next.pos=r.pos;next.fuel=r.fuel;
    next.brands|=r.brands;next.tc2+=std::popcount(r.brands);next.tc3+=r.servings;
    for(int p:g.roads)load[p]+=r.stays[p];
    next.traffic=traffic(g,s.prev,load);next.prev=std::move(load);
    return next;
}
using WKey=std::tuple<double,int,int>;
inline WKey windowKey(const Game& g,const State& s,const WindowTrace& w,int floor,WindowOptions flags){
    int x=w.end.tc2-s.tc2,y=w.end.tc3-s.tc3,a=w.middle.tc2-s.tc2;
    int brands=std::popcount(w.end.brands);
    if(w.end.day==int(g.steps.size())||w.profile==2||(flags.early&&w.profile==0))
        return {double(brands),x,y};
    if(w.profile==1)return {double(a),x,y};
    if(w.profile==3)return {double(x>=floor?y:x-floor),x,a};
    if(flags.price && (w.profile==0 || w.profile==4))
        return {double(x)+flags.price->total(g,w.end),y,a};
    if(flags.fuel&&w.profile==0){
        double v=x;
        auto& t=w.end;
        for(size_t i=0;i<t.pos.size();i++)if(!t.kind[i]){
            int d=g.cap;
            for(size_t j=0;j<t.pos.size();j++)if(t.kind[j])d=std::min(d,g.fuelDist(t.pos[i],t.pos[j]));
            v+=.007*std::min(t.fuel[i],2*g.cap/3)-.009*std::max(0,d-t.fuel[i])-.6*(t.fuel[i]<g.cost(t.pos[i]));
        }
        return {v,y,a};
    }
    return {double(x),y,a};
}
WindowTrace solveWindow(const Game&,const State&,const std::vector<int>&,const std::vector<int>&,
    const WindowSeed&,const Paths&,uint64_t,int,WindowClock::time_point,WindowOptions,SearchOptions,
    WindowStats&,const WindowSeed* donor=nullptr);
}
