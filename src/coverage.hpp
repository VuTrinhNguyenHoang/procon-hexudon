#pragma once
#include "core.hpp"
#include <algorithm>
#include <bit>
#include <chrono>
#include <queue>
#include <tuple>

namespace orbit {
// Exact upper bound on a small board for a single morning, ignoring fuel.
// Shortest paths between successive first brand visits suffice. Incidental
// brands are harmless since they can also be inserted at no extra cost.
inline int coverageBound(const Game& g,const State& s,std::chrono::steady_clock::time_point until) {
    using namespace std;
    if(g.n>256 || g.spots.size()>16 || s.day>=int(g.steps.size()))return -1;
    const int h=g.steps[s.day],m=g.spots.size();
    uint64_t all=0;
    for(auto& a:g.spots){
        if(a.stocks<1)return -1;
        all|=1ULL<<a.brand;
    }
    using Mask=uint64_t;
    auto add=[](vector<Mask>& sets,Mask mask){
        for(auto x:sets)if((x&mask)==mask)return;
        erase_if(sets,[&](Mask x){return (x&mask)==x;});
        sets.push_back(mask);
    };
    Paths paths(g,s);
    vector<Mask> team{0};
    unsigned ticks=0;
    for(int car=0;car<int(s.pos.size());car++)if(!s.kind[car]){
        if(chrono::steady_clock::now()>=until)return -1;
        using Label=tuple<int,int,Mask>;
        priority_queue<Label,vector<Label>,greater<>> q;
        q.push({0,-1,0});
        vector<vector<Mask>> seen(m);
        vector<Mask> routes{0};
        while(!q.empty()){
            if(!(++ticks%128) && chrono::steady_clock::now()>=until)return -1;
            auto [t,j,mask]=q.top();q.pop();
            if(j>=0){
                auto& row=seen[j];
                if(any_of(row.begin(),row.end(),[&](Mask a){return (a&mask)==mask;}))continue;
                add(row,mask);
                add(routes,mask);
            }
            int p=j<0?s.pos[car]:g.spots[j].pos;
            for(int k=0;k<m;k++){
                auto& shop=g.spots[k];
                Mask b=1ULL<<shop.brand;
                if(mask&b)continue;
                // A slow first move spends a tick on the starting shop.
                int arrival=t+paths.dist(p,shop.pos);
                if(j<0 && p==shop.pos && g.duration(p,s.traffic)==1)arrival=1;
                if(arrival<=h)q.push({arrival,k,mask|b});
            }
        }
        vector<Mask> next;
        for(auto a:team)for(auto b:routes){
            if(!(++ticks%128) && chrono::steady_clock::now()>=until)return -1;
            if((a|b)==all)return popcount(all);
            add(next,a|b);
        }
        team=move(next);
    }
    int best=0;
    for(auto x:team)best=max(best,popcount(x));
    return best;
}
}
