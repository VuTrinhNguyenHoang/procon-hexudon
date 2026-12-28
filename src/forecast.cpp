#include "planner.hpp"
#include <algorithm>
#include <cmath>
#include <numeric>

namespace orbit {
using namespace std;
void Forecast::update(const Game& g, State& s, const Json& obs,bool enabled) {
    origin=s.day;
    low.clear();high.clear();
    if(previous.empty()){
        previous.assign(g.n,0);
        older=own=expected=previous;
        models.fill(previous);
    }
    // previous is the last estimate for opponent stays. older holds the
    // reconstructed total one day earlier, needed to fit today's observation.
    if(s.day>0 && enabled && g.players>1) {
        if(!rivals[0].empty()){
            // Weight roads our submitted plan used, without access to hidden orders.
            double norm=0;
            routeError=0;
            array<double,6> loss{};
            for(int c:g.roads){
                double w=1+min(4,own[c])*2;
                auto err=[&](int x){
                    int v=older[c]+own[c]+x;
                    return abs((v>=g.busy*g.players)+(v>=g.jam*g.players)-s.traffic[c]);
                };
                norm+=w;
                routeError+=w*err(previous[c]);
                for(int k=0;k<6;k++)loss[k]+=w*err(rivals[k][c]);
            }
            routeError/=max(1.,norm);
            for(int k=0;k<6;k++)trust[k]=max(.005,trust[k]*exp(-6*loss[k]/max(1.,norm)));
            double total=accumulate(trust.begin(),trust.end(),0.);
            for(double& v:trust)v/=total;
            rivals.fill({});
        }
        for(int k=0;k<3;k++){
            double loss=0,norm=0;
            for(int c:g.roads){
                double count=older[c]+own[c]+models[k][c];
                int predicted=(count>=g.busy*g.players)+(count>=g.jam*g.players);
                double importance=(own[c] || s.traffic[c])?3:1;
                loss+=importance*abs(predicted-s.traffic[c]);
                norm+=importance;
            }
            weights[k]=max(0.025,pow(weights[k],0.8)*exp(-4*loss/max(1.,norm)));
        }
        double sum=accumulate(weights.begin(),weights.end(),0.);
        for(auto& w:weights) w/=sum;
        lastError=0;
        for(int c:g.roads){
            int lower=ceil(g.busy*g.players),upper=ceil(g.jam*g.players);
            int total=previous[c]+own[c]+older[c];
            lastError+=abs((total>=lower)+(total>=upper)-s.traffic[c]);
            int target=s.traffic[c]==0?min(total,lower-1):
                       s.traffic[c]==1?clamp(total,lower,max(lower,upper-1)):max(total,upper);
            previous[c]=max(0,target-own[c]-older[c]);
        }
        lastError/=max<size_t>(1,g.roads.size());
    }
    older=s.prev=own;
    for(int c:g.roads) older[c]=s.prev[c]+=previous[c];
    models.fill(Load(g.n));
    if(enabled && g.players>1) {
        // Model 0 traverses short routes from observed cars, with shop coverage
        // within each opponent team. Model 1 persists inferred loads. Model 2
        // blends current congestion and a spatially distributed road prior.
        Paths paths(g,s);
        for(const auto& team:obs["others"].a){
            uint64_t seen=0;
            for(const auto& car:team["agents"].a){
                int p=car["pos"].i();
                if(p<0 || p>=g.n || g.cells[p]==3)continue;
                int left=g.steps[s.day], fuel=car.has("fuel")?car["fuel"].i():g.cap;
                bool supplier=car["kind"].i()==1;
                while(left>0){
                    int best=1000000,idx=-1;
                    for(int j=0;j<int(g.spots.size());j++){
                        int dst=g.spots[j].pos;
                        if(dst==p || (seen>>j&1))continue;
                        int t=paths.dist(p,dst);
                        if(t<best){best=t;idx=j;}
                    }
                    if(idx<0)break;
                    int dst=g.spots[idx].pos;
                    seen|=1ULL<<idx;
                    while(left>0 && p!=dst){
                        int d=paths.next(p,dst), dt=g.duration(p,s.traffic);
                        if(d<0 || d>=6 || dt>left || (!supplier && fuel<g.cost(p)))break;
                        if(g.cells[p]==1)models[0][p]+=dt-1;
                        left-=dt; fuel-=g.cost(p); p=g.adj[p][d];
                        if(g.cells[p]==1)models[0][p]++;
                    }
                    if(p!=dst)break;
                }
                if(g.cells[p]==1)models[0][p]+=left;
            }
        }
        for(int c:g.roads) {
            models[1][c]=origin?previous[c]:models[0][c];
            models[2][c]=lround(.4*models[0][c]+.3*s.traffic[c]*(g.players-1));
        }
    }
    for(int c:g.roads){
        double avg=0;
        for(int i=0;i<3;i++)avg+=models[i][c]*weights[i];
        expected[c]=lround(avg/accumulate(weights.begin(),weights.end(),0.));
    }
    previous=expected;
}

Load Forecast::predict(const Game& g,int day,int scenario) const {
    Load load(g.n);
    double scale=double(g.steps[day])/g.steps[origin];
    for(int c:g.roads) {
        double v=expected[c];
        if(!low.empty())v=scenario==1?high[c]:scenario==2?low[c]:expected[c];
        else if(scenario==1)v=max(v*1.4,double(max(models[0][c],models[1][c])));
        else if(scenario==2)v=min(v*.6,double(min(models[0][c],models[1][c])));
        load[c]=lround(scale*v);
    }
    return load;
}
}

namespace orbit {
// blend() needs the same number of samples for each of the four opponent styles.
// Take up to four waves for that. With more opponents than workers use one pooled forecast.
int rivalSampleCount(int workers,int teams){
    int count=workers/teams;
    if(count>=4)return count/4*4;
    return teams<=workers?4:std::max(1,count);
}
// All samples see the same public morning snapshot. No rival order or
// hidden collection history is available. Use coverage of the current day.
std::vector<Load> rivalSamples(const Game& g,const State& morning,const Json& obs,
                              Pool& pool,Time deadline,uint64_t seed,SearchOptions opts,bool diversify,vector<Load>* separate) {
    if(separate)separate->clear();
    using namespace std;
    vector<State> opponents;
    for(const auto& team:obs["others"].a){
        if(team["agents"].a.size()!=g.starts.size())continue;
        State s;
        s.day=morning.day; s.traffic=morning.traffic;
        for(const auto& car:team["agents"].a){
            int p=car["pos"].i(), kind=car["kind"].i(), fuel=car.has("fuel")?car["fuel"].i():g.cap;
            if(p<0 || p>=g.n || g.cells[p]==3 || kind<0 || kind>1 || fuel<0 || fuel>g.cap)break;
            s.pos.push_back(p);s.kind.push_back(kind);s.fuel.push_back(fuel);
        }
        if(s.pos.size()==g.starts.size())opponents.push_back(move(s));
    }
    int teams=opponents.size();
    if(!teams || teams!=g.players-1 || Clock::now()>=deadline)return {};
    const bool split=separate && teams>=7 && teams<=9 && pool.size()>=teams;
    int count=split?4:rivalSampleCount(pool.size(),teams);
    Paths paths(g,morning);
    vector<Load> loads(count*teams);
    int batch=split?max(1,pool.size()/teams):count;
    for(int first=0;first<count;first+=batch){
      auto start=Clock::now();
      auto until=start+(deadline-start)/((count-first+batch-1)/batch);
      pool.run(min(batch,count-first)*teams,[&](int index){
        int job=first*teams+index;
        auto now=Clock::now();
        if(now>=until)return;
        auto stop=split?until:now+(deadline-now)/(1+(count*teams-1-job)/pool.size());
        auto& s=opponents[job%teams];
        auto style=opts;
        if(diversify)switch((job/teams)%4){
            case 1: style.serving=.09;break;
            case 2: style.fuelScale*=1.9;break;
            case 3: style.clusterStart=style.cluster;break;
        }
        auto a=search(g,s,seed+job,(job/teams)%8,stop,{},{},style,&paths);
        auto r=simulate(g,s,a.best);
        if(r.valid)loads[job]=move(r.stays);
      });
    }
    vector<Load> out;
    for(int i=0;i<count;i++){
        Load all(g.n);
        bool valid=true;
        for(int j=0;j<teams;j++){
            auto& x=loads[i*teams+j];
            if(x.empty()){valid=false;break;}
            for(int c:g.roads)all[c]+=x[c];
        }
        if(valid)out.push_back(move(all));
    }
    if(split && int(out.size())==count)*separate=move(loads);
    return out;
}

// Recombine whole routes, not individual cells. Keep 16 scenarios with a
// common policy and 48 with independent style choices across opponents.
void Forecast::ensemble(const Game& g,const vector<Load>& routes,uint64_t seed){
    int n=g.players-1;
    low.clear();high.clear();
    if(n<7 || n>9 || int(routes.size())!=4*n)return;
    mt19937_64 gen(seed);
    vector<Load> totals(64,Load(g.n));
    for(int i=0;i<64;i++)for(int j=0;j<n;j++){
        int style=i<16?i%4:int(gen()%4);
        const auto& route=routes[style*n+j];
        for(int c:g.roads)totals[i][c]+=route[c];
    }
    low=high=expected;
    for(int c:g.roads){
        array<int,64> v;
        for(int i=0;i<64;i++)v[i]=totals[i][c];
        sort(v.begin(),v.end());
        expected[c]=lround(.5*expected[c]+.25*(v[31]+v[32]));
        low[c]=min(expected[c],v[12]);
        high[c]=max(expected[c],v[51]);
    }
    previous=expected;
}

void Forecast::blend(const Game& g,const vector<Load>& samples){
    if(samples.size()<4 || samples.size()%4){combine(g,samples,3);return;}
    rivals[1]=expected;
    combine(g,samples,3);
    rivals[0]=expected;
    for(int j=0;j<4;j++){
        vector<Load> group;
        for(size_t i=j;i<samples.size();i+=4)group.push_back(samples[i]);
        combine(g,group,3);
        rivals[2+j]=expected;
    }
    for(int c:g.roads){
        double v=0;
        for(int i=0;i<6;i++)v+=trust[i]*rivals[i][c];
        // Shrink toward the pooled median in short, noisy matches.
        expected[c]=lround(.45*rivals[0][c]+.55*v);
    }
    previous=expected;
}
void Forecast::combine(const Game& g,const vector<Load>& samples,int mode){
    if(!mode || samples.empty())return;
    vector<int> v;
    for(int c:g.roads){
        v.clear();
        for(auto& s:samples)v.push_back(s[c]);
        sort(v.begin(),v.end());
        double avg=accumulate(v.begin(),v.end(),0.)/v.size();
        double mid=.5*(v[(v.size()-1)/2]+v[v.size()/2]);
        switch(mode){
            case 1: expected[c]=samples.front()[c];break;
            case 2: expected[c]=lround(avg);break;
            case 3: expected[c]=lround(mid);break;
            case 4: expected[c]=lround((avg+expected[c])*.5);break;
            case 5: expected[c]=v[(v.size()-1)*3/5];break;
        }
    }
    previous=expected;
}
}
