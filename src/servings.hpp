#pragma once
#include "planner.hpp"
#include <algorithm>
#include <bit>
#include <map>
#include <string>
#include <tuple>

namespace orbit {
// Exact single-day repair for three patrols with fixed supply traces.
// Dominance is only used inside this repair. Keep the original for the beam.
inline Plan repairServings(const Game& g,const State& s,const Plan& seed,Time end){
    using namespace std;
    if(g.n>256 || g.spots.size()>16 || count(s.kind.begin(),s.kind.end(),0)!=3 ||
       Clock::now()>=end || !simulate(g,s,seed).valid)return {};
    int h=g.steps[s.day];
    vector<unsigned> shop(g.n);
    unsigned two=0,three=0;
    for(unsigned i=0;i<g.spots.size();i++){
        const auto& a=g.spots[i];
        if(!a.stocks)return {};
        shop[a.pos]=1u<<i;
        if(a.stocks>=2)two|=1u<<i;
        if(a.stocks>=3)three|=1u<<i;
    }
    vector<vector<char>> fill(h+1,vector<char>(g.n));
    vector<int> cars;
    for(int i=0;i<int(seed.size());i++){
        if(!s.kind[i]){cars.push_back(i);continue;}
        int p=s.pos[i],t=0;
        for(int a:seed[i]){
            int z=a<0?-a:g.duration(p,s.traffic);
            while(--z)fill[++t][p]=1;
            if(a>=0)p=g.adj[p][a];
            fill[++t][p]=1;
        }
    }
    struct Label {unsigned mask;int fuel;string path;};
    array<vector<Label>,3> options;
    unsigned ticks=0;
    for(int j=0;j<3;j++){
        int i=cars[j];
        vector<vector<Label>> dp((h+1)*g.n);
        dp[s.pos[i]].push_back({0,s.fuel[i],{}});
        for(int t=0;t<h;t++){
            if(Clock::now()>=end)return {};
            for(int p=0;p<g.n;p++){
                auto& from=dp[t*g.n+p];
                if(from.empty())continue;
                for(int a=-1;a<6;a++){
                    int q=a<0?p:g.adj[p][a],u=t+(a<0?1:g.duration(p,s.traffic));
                    if(q<0 || u>h)continue;
                    unsigned extra=shop[q];
                    bool refuel=false;
                    for(int z=t+1;z<u;z++){extra|=shop[p];refuel|=fill[z][p];}
                    auto& dest=dp[u*g.n+q];
                    for(auto& x:from){
                        if(!(++ticks%512) && Clock::now()>=end)return {};
                        int f=(refuel?g.cap:x.fuel)-(a<0?0:g.cost(p));
                        if(f<0)continue;
                        if(fill[u][q])f=g.cap;
                        auto m=x.mask|extra;
                        if(any_of(dest.begin(),dest.end(),[&](auto& y){return y.fuel>=f && (m&y.mask)==m;}))continue;
                        erase_if(dest,[&](auto& y){return f>=y.fuel && (m&y.mask)==y.mask;});
                        dest.push_back({m,f,x.path+char(a+1)});
                    }
                }
                from.clear();
            }
        }
        map<unsigned,Label> best;
        for(int p=0;p<g.n;p++)for(auto& l:dp[h*g.n+p])
            if(!best.count(l.mask)||best[l.mask].fuel<l.fuel)best[l.mask]=l;
        for(auto& [m,l]:best){
            if(Clock::now()>=end)return {};
            if(none_of(best.begin(),best.end(),[&](auto& b){return b.first!=m && (b.first&m)==m;}))
                options[j].push_back(l);
        }
    }
    tuple<int,int,int,int> key{-1,-1,-1,-1};
    array<const Label*,3> winner{};
    for(auto& x:options[0])for(auto& y:options[1])for(auto& z:options[2]){
        if(!(++ticks%512) && Clock::now()>=end)return {};
        unsigned a=x.mask,b=y.mask,c=z.mask,m=a|b|c;
        uint64_t brands=0;
        for(auto v=m;v;v&=v-1)brands|=1ULL<<g.spots[countr_zero(v)].brand;
        auto k=tuple{popcount(brands|s.brands),popcount(brands),
            popcount(m)+popcount(two&((a&b)|(a&c)|(b&c)))+popcount(three&a&b&c),
            x.fuel+y.fuel+z.fuel};
        if(k>key){key=k;winner={&x,&y,&z};}
    }
    if(!winner[0])return {};
    Plan out=seed;
    for(int j=0;j<3;j++){
        auto& route=out[cars[j]];
        route.clear();
        for(char a:winner[j]->path)route.push_back(int(a)-1);
    }
    return out;
}
}
