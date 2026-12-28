#include "../src/chain.cpp"
#include <iostream>
#include <cassert>
using namespace std;
using namespace orbit;
int main(int argc,char** argv){
    // At stock=2 a second patrol can reach the same shop for another
    // serving. With stock=1 or an empty fuel tank it cannot.
    for(int stock:{1,2})for(int fuel:{0,2}){
        auto g=readGame(js::parse(R"({"height":1,"width":2,"cells":[[1,1]],"fuelLimits":2,"busyThreshold":2,"jammedThreshold":3,"agentStarts":[0,1],"daySteps":[2],"spots":[{"pos":0,"brand":0,"stocks":2}]})"));
        g.spots[0].stocks=stock;
        State s;s.pos={0,1};s.kind={0,0};s.fuel={2,fuel};s.prev=s.traffic={0,0};
        vector<vector<int>> loads{{0,0}};
        ChainStats st;ChainOptions o;
        Chain c(g,s,loads,1,o,st);
        assert(c.load({Plan{{-2},{-2}}}));
        assert(c.score()==make_tuple(1,1,1));
        c.stockPass(chrono::steady_clock::now()+chrono::milliseconds(100));
        c.check();
        assert(c.score()==make_tuple(1,1,1+(stock==2 && fuel==2)));
    }
    uint64_t probes=0,wins=0;
    uint64_t tries=0,taken=0,improvements=0;
    int cases=0;
    for(int arg=1;arg<argc;++arg){
        Game g=readGame(js::parseFile(argv[arg]));
        for(int run=0;run<6;++run){
            g.players=run%2?9:2;
            State s;s.day=run%3==2?int(g.steps.size())-1:0;
            s.pos=g.starts;s.fuel.assign(g.starts.size(),g.cap);s.kind.assign(g.starts.size(),0);
            for(int i=0;i<run%3 && i+1<int(s.pos.size());++i)s.kind[i]=1;
            if(run==4)s.fuel.back()=0;
            s.prev.assign(g.n,0);s.traffic.assign(g.n,0);
            vector<vector<int>> loads(g.steps.size(),vector<int>(g.n));
            for(int d=0;d<int(g.steps.size());++d)
                for(int p:g.roads)loads[d][p]=((p+run+d)%5)*g.players;
            vector<Plan> warm;
            for(int d=s.day;d<int(g.steps.size());++d)warm.emplace_back(s.pos.size(),vector<int>{-g.steps[d]});
            auto replay=[&](const vector<Plan>& x){
                State cur=s;
                for(auto& plan:x){auto r=simulate(g,cur,plan);assert(r.valid);cur=stepWindow(g,cur,r,loads.at(cur.day));}
                assert(cur.day==int(g.steps.size()));
                return tuple{popcount(cur.brands),cur.tc2,cur.tc3};
            };
            auto floor=replay(warm);
            ChainOptions opt;opt.relay=true;opt.learn=.03;opt.ruin=15;opt.cycles=3;
            ChainStats stats;
            for(int j=0;j<2;++j){
                opt.stock=(j==1);
                auto res=chainSearch(g,s,loads,warm,100*arg+run+j,chrono::steady_clock::now()+chrono::milliseconds(35),opt,stats);
                auto score=replay(res.actions);
                assert(score==make_tuple(res.tc1,res.tc2,res.tc3));
                assert(score>=floor);
                improvements+=score>floor;floor=score;warm=res.actions;++cases;
            }
            probes+=stats.stockTrials;wins+=stats.stockWins;
            tries+=stats.ops[14].attempts;taken+=stats.ops[14].accepted;
        }
    }
    assert(tries && taken && improvements && probes);
    cout<<"stock tests OK trials="<<probes<<" improvements="<<wins<<endl;
    cout<<"chain OK cases="<<cases<<" relay="<<tries<<" accepted="<<taken<<" records="<<improvements<<endl;
}
