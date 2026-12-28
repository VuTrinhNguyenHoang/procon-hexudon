#include "planner.hpp"
#include <cassert>
#include <iostream>
using namespace std;
using namespace orbit;
using Score=tuple<int,int,int>;
Score score(const State& s){return {popcount(s.brands),s.tc2,s.tc3};}
struct WindowLine {State state;Chain actions;};
bool betterLine(const WindowLine& a,const WindowLine& b){return score(a.state)>score(b.state);}
#include "match_elite.inc"
int main(){
    Game g;g.n=2;g.cap=6;g.cells={0,0};g.starts={0,1};g.shop={-1,0};g.spots={{1,3,1}};
    g.steps={2,2};g.adj.resize(2);g.adj[0][0]=1;
    State s;s.pos=g.starts;s.fuel={2,6};s.traffic={0,0};s.kind={0,1};
    array<vector<Load>,7> loads;for(auto& l:loads)l.assign(2,Load(2));
    Plan moveTo{{0},{-2}},wait{{-2},{-2}},split{{-1,-1},{-2}};
    MatchElite bank;
    auto add=[&](Plan a,Plan b){
        State t=s;
        for(auto& p:{a,b})t=stepWindow(g,t,simulate(g,t,p),Load(2));
        bank.offer({t,{a,b}},s,2);
    };
    add(moveTo,wait);add(moveTo,split);add(moveTo,wait);add(wait,moveTo);add(wait,wait);
    bank.offer({s,{wait}},s,2);
    assert(bank.pool.size()==4);
    auto z=bank.pick(g,s,loads,5);
    assert(z.size()==3 && z[0].actions==Chain({moveTo,wait}) && z[1].actions==Chain({wait,moveTo}));
    assert(z[2].actions.front()==moveTo && z[2].actions.back()==split);
    assert(bank.pool[0].sig[0]==make_tuple(8ULL,1,2));
    assert(bank.pool[0].sig[2]==make_tuple(8ULL,1,1));
    assert(bank.pick(g,s,loads,1).front().actions==z[0].actions);
    assert(bank.pick(g,s,loads,0).empty());
    bank.offer({z[0].state,{Plan{},wait}},s,2);
    assert(bank.pick(g,s,loads,6).size()==3);
    // Stress invalidates only tomorrow under high congestion.
    g.cells[0]=1;g.roads={0};g.busy=5;g.jam=6;loads[1][0][0]=7;
    MatchElite other;
    other.offer({z[1].state,{wait,Plan{{0,-1},{-2}}}},s,2);
    assert(other.pick(g,s,loads,1).size()==1 && other.pool.front().stress.first==1);
    cout<<"elite OK\n";
}
