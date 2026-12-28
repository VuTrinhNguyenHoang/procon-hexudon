#pragma once
#include <algorithm>
#include <array>
#include <numeric>
#include <cmath>

namespace orbit {
// Online residual correction from matched continuations within one game.
// Features are normalized fleet fuel, shortage, immobility, reachable
// coverage, uncollected reachable coverage and mean road congestion.
using Features=std::array<double,6>;
struct ValueModel {
    Features weights{};
    unsigned samples=0;
    double predict(const Features& x) const {
        return std::clamp(std::inner_product(x.begin(),x.end(),weights.begin(),0.),-1.,1.);
    }
    void observe(const Features& a,const Features& b,double delta) {
        Features diff;
        for(int j=0;j<6;j++)diff[j]=a[j]-b[j];
        double norm=std::inner_product(diff.begin(),diff.end(),diff.begin(),0.);
        if(norm<1e-8)return;
        double error=std::clamp(delta-predict(diff),-2.,2.);
        for(int j=0;j<6;j++)
            weights[j]=std::clamp(.998*weights[j]+.12*error*diff[j]/(.1+norm),-2.,2.);
        ++samples;
    }
};
struct Layout {
    int block, parallel, serial;
    Layout(int workers,int k,bool enabled):block(k*3),parallel(enabled?std::max(1,workers/block):1),
        serial(enabled && workers>=block?workers%block:0){}
    int jobs() const {return block*parallel+serial;}
    int rounds() const {return parallel+serial;}
    int first(int job) const {return job<block*parallel?job:block*(parallel+job-block*parallel);}
    int count(int job) const {return job<block*parallel?1:block;}
};
}
