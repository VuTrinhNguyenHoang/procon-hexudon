#pragma once
#include "core.hpp"
#include <algorithm>
#include <cmath>
#include <bit>
namespace orbit {
// The price table is private to one planning call. It is immutable during
// parallel search and is updated only after the probe jobs have joined.
struct FuelCell {
    double gain=0,span=0;
    int samples=0;
    void add(double g,double n){gain+=g;span+=n;++samples;}
    double rate(double prior,double weight)const{
        return (gain+prior*weight)/(span+weight);
    }
};
struct FuelDay {
    FuelCell team,joint;
    std::vector<FuelCell> individual;
    std::vector<double> price;
    std::vector<int> limit,reference,supplyPos;
    std::vector<std::vector<int>> demand;
    explicit FuelDay(int n=0):individual(n),price(n,.007),limit(n),reference(n,-1),demand(n){}
};
struct FuelBook {
    int mode;
    std::vector<FuelDay> days;
    FuelBook(const Game& g,int m):mode(m),days(g.steps.size(),FuelDay(g.starts.size())){
        for(auto& d:days)std::fill(d.limit.begin(),d.limit.end(),2*g.cap/3);
    }
    void refresh(const Game& g,const State& s){
        auto& d=days.at(s.day);
        double w=std::max(1,g.cap/4);
        double common=d.team.rate(.007,w);
        double group=d.joint.rate(common,w);
        double correction=mode==4 && d.joint.samples && common>0 ?
            std::min(1.,group/common):1.;
        for(int i=0;i<int(s.pos.size());++i)if(!s.kind[i]){
            auto& z=d.individual[i];
            d.price[i]=(mode==2?common:z.rate(common,w))*correction;
            if(mode==4 && !d.demand[i].empty()){
                auto a=d.demand[i];std::sort(a.begin(),a.end());
                d.limit[i]=a[a.size()/2];d.reference[i]=s.pos[i];
            }
        }
    }
    double value(const Game& g,int day,int i,int f,int pos,int dist,int shift=0)const{
        if(!mode || day>=int(days.size()))return 0;
        if(mode==1)return .007*std::min(f,2*g.cap/3)-.009*std::max(0,dist-f)-.6*(f<g.cost(pos));
        auto& d=days[day];
        int cap=2*g.cap/3;
        // A tested route only guarantees its own starting positions.
        // Limit the effect of a displaced route by its relocation cost.
        if(mode==4 && d.reference[i]>=0)
            cap=std::min(g.cap,d.limit[i]+g.fuelDist(pos,d.reference[i])+shift);
        return -d.price[i]*std::max(0,cap-f);
    }
    double total(const Game& g,const State& s)const{
        if(!mode || s.day>=int(days.size()))return 0;
        double sum=0;
        int shift=0;
        auto& ref=days[s.day].supplyPos;
        if(mode==4 && !ref.empty())for(int j=0;j<int(s.kind.size());++j)
            if(s.kind[j])shift=std::max(shift,g.fuelDist(s.pos[j],ref[j]));
        for(int i=0;i<int(s.pos.size());++i)if(!s.kind[i]){
            int dist=g.cap;
            if(mode==1)for(int j=0;j<int(s.pos.size());++j)if(s.kind[j])
                dist=std::min(dist,g.fuelDist(s.pos[i],s.pos[j]));
            sum+=value(g,s.day,i,s.fuel[i],s.pos[i],dist,shift);
        }
        return sum;
    }
};
// Minimum morning fuel preserving the entire high-fuel plan. Replay
// includes overlapping visits and refills during multi-tick movement.
inline int requiredFuel(const Game& g,State state,const Plan& plan,int i){
    int lo=0,hi=state.fuel[i];
    while(lo<hi){
        int m=(lo+hi)/2;state.fuel[i]=m;
        if(simulate(g,state,plan).valid)hi=m;
        else lo=m+1;
    }
    return lo;
}
}

