#include "planner.hpp"
#include "anchors.hpp"
#include "coverage.hpp"
#include "servings.hpp"
#include "chain.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
#include <iostream>
#include <numeric>
#include <tuple>
#include <set>
#include <map>

namespace orbit {
using namespace std;
namespace {
using Score=tuple<int,int,int>;
void rankRollouts(vector<int>& ids,const vector<tuple<int,int,double,double>>& keys){
    stable_sort(ids.begin(),ids.end(),[&](int a,int b){return keys.at(a)>keys.at(b);});
}
Score score(const State& s){return {popcount(s.brands),s.tc2,s.tc3};}
double seconds(Time stop){return chrono::duration<double>(stop-Clock::now()).count();}
Time slice(Time stop,double fraction){
    auto now=Clock::now();
    return now+chrono::duration_cast<Clock::duration>((stop-now)*fraction);
}
State advanceDay(const Game& g,const State& s,const Result& r,Load others){
    State next=s;
    ++next.day; next.pos=r.pos; next.fuel=r.fuel;
    next.brands|=r.brands;
    next.tc2+=popcount(r.brands);
    next.tc3+=r.servings;
    for(int p:g.roads) others[p]+=r.stays[p];
    next.traffic=traffic(g,s.prev,others);
    next.prev=move(others);
    return next;
}
void advanceFleets(const Game& g,vector<State>& teams,const vector<Result>& results){
    Load total(g.n);
    for(const auto& r:results)for(int p:g.roads)total[p]+=r.stays[p];
    for(size_t j=0;j<teams.size();j++){
        auto others=total;
        for(int p:g.roads)others[p]-=results[j].stays[p];
        teams[j]=advanceDay(g,teams[j],results[j],move(others));
    }
}
double potential(const Game& g,const State& s,Features* features=nullptr) {
    // Remaining mobility and coverage. Never added to a terminal score.
    if(s.day==int(g.steps.size()))return 0;
    double v=0;
    uint64_t reach=0;
    Features x{};
    for(int i=0;i<int(s.kind.size());++i) if(!s.kind[i]){
        int need=g.cap;
        for(int j=0;j<int(s.kind.size());++j) if(s.kind[j])
            need=min(need,g.fuelDist(s.pos[i],s.pos[j]));
        if(features) {
            x[0]+=s.fuel[i];
            x[1]+=max(0,need-s.fuel[i]);
            x[2]+=s.fuel[i]<g.cost(s.pos[i]);
        }
        v+=.007*min(s.fuel[i],g.cap*2/3)-.009*max(0,need-s.fuel[i]);
        if(s.fuel[i]<g.cost(s.pos[i]))v-=.6;
        for(const auto& shop:g.spots)
            if(g.fuelDist(s.pos[i],shop.pos)<=s.fuel[i])reach|=1ULL<<shop.brand;
    }
    if(features){
        double cars=max<size_t>(1,s.kind.size());
        x[0]/=cars*max(1,g.cap); x[1]/=cars*max(1,g.cap); x[2]/=cars;
        x[3]=double(popcount(reach))/max<size_t>(1,g.spots.size());
        x[4]=double(popcount(reach & ~s.brands))/max<size_t>(1,g.spots.size());
        for(int c:g.roads)x[5]+=s.traffic[c];
        x[5]/=2.*max<size_t>(1,g.roads.size());
        *features=x;
    }
    return v+.045*popcount(reach)+.18*popcount(reach & ~s.brands);
}
double estimate(const Game& g,const State& s,const Options& opt,const ValueModel& model){
    Features x{};
    double v=opt.mobility*potential(g,s,opt.learnValue?&x:nullptr);
    return s.tc2+opt.globalServing*s.tc3+popcount(s.brands)*(s.day==1?.20:opt.globalNovelty)
        +v+(opt.learnValue?model.predict(x):0.);
}
struct Entry {
    Plan plan;
    Result result;
    double value;
    int profile;
};
struct Archive {
    const Game& g;
    const State& state;
    Paths paths;
    mutex mu;
    vector<Entry> list;
    optional<Entry> extra;
    Score extraScore{-1,-1,-1};
    // Only called after all writers have crossed the batch barrier.
    bool distinctFrontier() const {
        return extra && none_of(list.begin(),list.end(),[&](auto& e){return e.plan==extra->plan;});
    }
    int limit;
    const Options& opt;
    const ValueModel& model;
    Archive(const Game& game,const State& s,int k,const Options& o,const ValueModel& m)
        :g(game),state(s),paths(g,s),limit(k),opt(o),model(m){}
    void add(const Plan& p,int profile=-1){
        auto r=simulate(g,state,p);
        if(!r.valid)return;
        auto next=advanceDay(g,state,r,Load(g.n));
        double v=estimate(g,next,opt,model);
        if(next.day==int(g.steps.size()))
            v=popcount(next.brands)*1e6+next.tc2*1e3+next.tc3;
        lock_guard lock(mu);
        if(opt.frontier && (score(next)>extraScore ||
                (score(next)==extraScore && extra && v>extra->value))){
            extraScore=score(next);
            extra=Entry{p,r,v,profile};
        }
        for(auto& e:list) if(e.result.pos==r.pos && e.result.fuel==r.fuel &&
                e.result.brands==r.brands && e.result.stays==r.stays) {
            if(e.result.servings>=r.servings)return;
            e={p,move(r),v,profile};
            stable_sort(list.begin(),list.end(),[](auto& a,auto& b){return a.value>b.value;});
            return;
        }
        if(int(list.size())>=limit && v<=list.back().value)return;
        auto it=lower_bound(list.begin(),list.end(),v,[](auto& e,double x){return e.value>x;});
        list.insert(it,{p,move(r),v,profile});
        if(int(list.size())>limit)list.pop_back();
    }
    Plan get(uint64_t salt){
        lock_guard lock(mu);
        if(list.empty())return {};
        return list[salt%min<size_t>(5,list.size())].plan;
    }
};
struct Node {
    State s;
    Chain chain;
    int root=-1;
    double value=0;
    int origin=-1;
    Plan tomorrow{},third{};
    bool protectedRoot=false;
};
double separation(const State& a,const State& b){
    double d=0;
    for(int i=0;i<int(a.pos.size());++i)
        d+=(a.pos[i]!=b.pos[i])+.025*min(20,abs(a.fuel[i]-b.fuel[i]));
    return d/max<size_t>(1,a.pos.size())+.10*popcount(a.brands^b.brands);
}
vector<Node> prune(vector<Node>& nodes,int width,bool diversity,bool final,int rootsWanted){
    sort(nodes.begin(),nodes.end(),[&](auto& a,auto& b){
        return final?score(a.s)>score(b.s):a.value>b.value;
    });
    vector<Node> beam;
    vector<double> nearest(nodes.size(),1.);
    set<int> roots, available;
    if(rootsWanted)for(auto& x:nodes)available.insert(x.root);
    int quota=min({rootsWanted,width,int(available.size())});
    while(int(beam.size())<width) {
        int pick=-1;
        double best=-1e30;
        int backup=-1;
        double backupRank=-1e30;
        for(int i=0;i<int(nodes.size());i++){
            if(nearest[i]<0)continue;
            auto& n=nodes[i];
            if(!beam.empty()){
                auto& x=beam.back().s;
                if(n.s.pos==x.pos && n.s.fuel==x.fuel && n.s.brands==x.brands &&
                   n.s.traffic==x.traffic && n.s.prev==x.prev && score(n.s)==score(x)){
                    nearest[i]=-1; continue;
                }
                if(diversity)nearest[i]=min(nearest[i],separation(n.s,x));
            }
            if(final || beam.empty()){pick=i;break;}
            double rank=n.value+(n.protectedRoot?1e5:0.)+(diversity?.45*nearest[i]+(roots.count(n.root)?0.:.65):0.);
            if(int(roots.size())<quota && roots.count(n.root)){
                if(rank>backupRank){backup=i;backupRank=rank;}
                continue;
            }
            if(rank>best){best=rank;pick=i;}
        }
        if(pick<0)pick=backup;
        if(pick<0)break;
        nearest[pick]=-1; roots.insert(nodes[pick].root);
        beam.push_back(move(nodes[pick]));
    }
    return beam;
}

struct Totals {
    SearchStats stats{};
    int tasks=0;
    void collect(const SearchStats& a) {
        ++tasks;
        stats.evaluations+=a.evaluations; stats.iterations+=a.iterations;
        stats.improved+=a.improved; stats.accepted+=a.accepted;
        stats.imports+=a.imports; stats.restarts+=a.restarts;
        stats.publications+=a.publications; stats.reusedRoutes+=a.reusedRoutes;
        for(int i=0;i<12;i++){
            auto& x=stats.operators[i];auto& y=a.operators[i];
            x.attempts+=y.attempts; x.best+=y.best; x.nanoseconds+=y.nanoseconds;
            x.gain+=y.gain; x.accepted+=y.accepted; x.improved+=y.improved;
        }
    }
    void log() const {
        cerr<<"tasks="<<tasks<<" eval="<<stats.evaluations<<" iter="<<stats.iterations
            <<" accepted="<<stats.accepted<<" improved="<<stats.improved
            <<" imports="<<stats.imports<<" updates="<<stats.publications
            <<" cycles="<<stats.restarts<<" reused="<<stats.reusedRoutes<<'\n';
        cerr<<"operator attempts/best/ns";
        for(auto& op:stats.operators)cerr<<' '<<op.attempts<<'/'<<op.best<<'/'<<op.nanoseconds;
        cerr<<'\n';
    }
};
} // namespace

vector<int> Planner::select(Time until) {
    // Successive halving over actual multi-day play, covering all single
    // suppliers, none and pairs. Equal time per active trial at each round.
    const auto& g=game;
    int n=g.starts.size(), workers=pool.size();
    struct Candidate {vector<int> kind; double sum=0;int count=0;};
    vector<Candidate> choices;
    choices.push_back({vector<int>(n)});
    for(int i=0;i<n && n>=2;i++){
        auto a=vector<int>(n);a[i]=1;choices.push_back({a});
    }
    for(int i=0;i<n && n>=3;i++)for(int j=i+1;j<n;j++){
        auto a=vector<int>(n);a[i]=a[j]=1;choices.push_back({a});
    }
    if(n>1)swap(choices.front(),choices[1]);
    // Paired selection compares every surviving fleet on identical seed
    // schedules. Opponents can react to congestion only on subsequent days.
    if(opt.matchedFleet || opt.fleetRivals){
        int opponents=opt.fleetRivals && g.players<=10 ? g.players-1 : 0;
        const auto population=choices;
        int round=0;
        while(choices.size()>1 && seconds(until)>.02){
            int k=choices.size();
            auto end=slice(until,k<=2?1.:.36);
            int reps=max(1,2*workers/k);
            int jobs=k*reps, waves=(jobs+workers-1)/workers;
            if(seconds(end)<.1*waves)reps=max(1,workers/k);
            jobs=k*reps; waves=(jobs+workers-1)/workers;
            int depth=clamp(int(seconds(end)/waves/(.008+.002*opponents)),1,int(g.steps.size()));
            uint64_t base=rng();
            mt19937_64 scenarioRng(base ^ 0x519d2fbULL);
            vector<vector<vector<int>>> squads(reps);
            for(int t=0;t<reps;t++)for(int j=0;j<opponents;j++){
                const auto& source=(round==0 || (t+j)%4==3)?population:choices;
                squads[t].push_back(source[scenarioRng()%source.size()].kind);
            }
            struct Trial{bool complete=false; int tc1=0,tc2=0,tc3=0; double value=0;};
            vector<Trial> trials(jobs);
            for(int wave=0;wave<waves;wave++){
                auto stop=slice(end,1./(waves-wave));
                pool.run(min(workers,jobs-wave*workers),[&](int slot){
                    int job=wave*workers+slot,rep=job/k;
                    vector<State> states(1+opponents);
                    for(int i=0;i<=opponents;i++){
                        auto& s=states[i];
                        s.kind=i?squads[rep][i-1]:choices[job%k].kind;
                        s.pos=g.starts;s.fuel.assign(n,g.cap);
                        s.traffic.assign(g.n,0);s.prev=s.traffic;
                    }
                    for(int d=0;d<depth;d++){
                        if(seconds(stop)<.0003)return;
                        auto close=slice(stop,1./(depth-d));
                        // No need to solve rival orders on the last simulated day.
                        int rivals=d+1<depth?opponents:0;
                        auto ownEnd=rivals?slice(close,.65):close;
                        vector<Result> results(1+rivals);
                        for(int j=0;j<=rivals;j++){
                            auto finish=j?slice(close,1./(rivals-j+1)):ownEnd;
                            if(seconds(finish)<.00004)return;
                            auto local=opt.local;
                            if(j && (j+rep)%3==1)local.serving=.085;
                            if(j && (j+rep)%3==2)local.fuelScale*=1.7;
                            auto a=search(g,states[j],base+101*d+rep+100000*j,
                                          (round+rep+j)%8,finish,{},{},local);
                            results[j]=simulate(g,states[j],a.best);
                            if(!results[j].valid)return;
                        }
                        if(!rivals){
                            states[0]=advanceDay(g,states[0],results[0],Load(g.n));
                        }else advanceFleets(g,states,results);
                    }
                    auto& x=states.front();
                    int brands=popcount(x.brands);
                    trials[job]={true,brands,x.tc2,x.tc3,
                        (x.tc2+opt.fleetServing*x.tc3+2*brands+potential(g,x))/depth};
                });
            }
            int complete=0;
            for(int t=0;t<reps;t++){
                if(!all_of(trials.begin()+t*k,trials.begin()+(t+1)*k,[](auto& a){return a.complete;}))continue;
                ++complete;
                for(int i=0;i<k;i++){
                    auto& a=trials[t*k+i];
                    auto& c=choices[i];
                    c.sum+=a.value;++c.count;
                    cerr<<"fleet_trial round="<<round<<" rep="<<t<<" kind=";
                    for(int v:c.kind)cerr<<v;
                    cerr<<" tc1="<<a.tc1<<" tc2="<<a.tc2<<" tc3="<<a.tc3<<'\n';
                }
            }
            cerr<<"fleet_pairs round="<<round<<" k="<<k<<" opponents="<<opponents
                <<" depth="<<depth<<" matched="<<complete<<" requested="<<reps<<'\n';
            if(!complete)break;
            stable_sort(choices.begin(),choices.end(),[](const auto& a,const auto& b){
                return a.sum>b.sum; // All survivors have equal sample counts.
            });
            choices.resize((k+1)/2);
            ++round;
        }
        return choices.front().kind;
    }
    int round=0;
    while(choices.size()>1 && seconds(until)>.02){
        int k=choices.size(), jobs=max(workers,k);
        int rounds=1+int(ceil(log2(k)));
        auto end=slice(until,k<=2?1.:max(.36,1./rounds));
        int depth=min<int>(g.steps.size(),max(1,int(seconds(end)*workers/jobs/.025)));
        vector<double> values(jobs,-1e20);
        uint64_t base=rng();
        pool.run(jobs,[&](int j){
            if(seconds(end)<=.001)return;
            int waves=(jobs-1-j)/workers+1;
            auto finish=slice(end,1./waves);
            State s;
            s.pos=g.starts; s.kind=choices[j%k].kind;
            s.fuel.assign(n,g.cap); s.traffic.assign(g.n,0);s.prev=s.traffic;
            for(int d=0;d<depth;d++) {
                if(seconds(finish)<.0004)return;
                auto result=search(g,s,base+101*d+j/k,(round+j/k)%8,
                                 slice(finish,1./(depth-d)),{},{},opt.local);
                auto r=simulate(g,s,result.best);
                if(!r.valid)return;
                s=advanceDay(g,s,r,Load(g.n));
            }
            values[j]=s.tc2+opt.fleetServing*s.tc3+popcount(s.brands)*2+potential(g,s);
        });
        if(find(values.begin(),values.begin()+k,-1e20)!=values.begin()+k)break;
        for(int j=0;j<jobs;j++) if(values[j]>-1e19){
            auto& c=choices[j%k];
            c.sum+=values[j]/depth;c.count++;
        }
        stable_sort(choices.begin(),choices.end(),[](const auto& a,const auto& b){
            return a.sum/a.count>b.sum/b.count;
        });
        cerr<<"fleet round="<<round++<<" candidates="<<k<<" depth="<<depth
            <<" leader="<<choices[0].sum/choices[0].count<<'\n';
        choices.resize((k+1)/2);
    }
    return choices.front().kind;
}

#include "window_plan.inc"
Plan Planner::plan(const Json& obs,Time deadline,bool accepted) {
    const auto& g=game;
    auto start=Clock::now();
    State root=readState(g,obs);
    if(!before.pos.empty() && root.day==before.day) {
        history=before;
        forecast=priorForecast; model=priorModel; terminal=priorTerminal;
        carry.clear();
    } else if(!accepted) {
        carry.clear();
        if(!before.pos.empty() && root.day==before.day+1){
            auto wait=simulate(g,before,Plan(before.pos.size(),vector<int>{-g.steps[before.day]}));
            history=before;
            history.brands|=wait.brands;
            history.tc2+=popcount(wait.brands);
            history.tc3+=wait.servings;
            forecast.own=wait.stays;
        } else forecast.own.assign(g.n,0);
    }
    if(!obs.has("brands"))root.brands=history.brands;
    if(!obs.has("tc2"))root.tc2=history.tc2;
    if(!obs.has("tc3"))root.tc3=history.tc3;
    before=root;
    priorForecast=forecast; priorModel=model; priorTerminal=terminal;
    forecast.update(g,root,obs,opt.forecast);
    const int n=pool.size(),left=g.steps.size()-root.day;
    const int depth=opt.horizon>0?min(left,opt.horizon):left;
    if(opt.rival && opt.forecast && g.players>1 && depth>1 && seconds(deadline)>.4){
        // Independent RNG stream. Preserve the planner's own seed schedule.
        auto begin=Clock::now();
        auto stop=min(deadline,begin+chrono::milliseconds(min(250,int(seconds(deadline)*50))));
        vector<Load> separate;
        bool multi=opt.multi && g.players>=8 && g.players<=10 && n>=g.players-1;
        auto samples=rivalSamples(g,root,obs,pool,stop,12345+1000*root.day,opt.local,opt.mixRival,multi?&separate:nullptr);
        if(opt.mixRival){
            if(samples.size()==size_t(multi?4:rivalSampleCount(n,g.players-1)))forecast.blend(g,samples);
            else forecast.combine(g,samples,3);
            if(!separate.empty()){
                forecast.ensemble(g,separate,31415+root.day);
                cerr<<"ensemble routes="<<separate.size()<<" scenarios=64\n";
            }
            cerr<<"mixture route_mae="<<forecast.routeError<<" trust=";
            for(double w:forecast.trust)cerr<<w<<',';
            cerr<<'\n';
        }else forecast.combine(g,samples,3);
        cerr<<"rival samples="<<samples.size()<<" seconds="<<chrono::duration<double>(Clock::now()-begin).count()<<'\n';
    }
    if(opt.omitRival){
        forecast.expected.assign(g.n,0);
        forecast.models.fill(Load(g.n));
        forecast.low.clear();forecast.high.clear();
    }
    if(opt.window.enabled)return planWindow(root,start,deadline);
    return baseline(root,start,deadline);
}
Plan Planner::baseline(const State& root,Time start,Time deadline){
    const auto& g=game;
    const int n=pool.size(),left=g.steps.size()-root.day;
    const int depth=opt.horizon>0?min(left,opt.horizon):left;
    const bool robust=opt.robust && g.players>1 && depth>1 && seconds(deadline)>1.5;
    const auto beamEnd=slice(deadline,robust?.78:1.);
    const int width=opt.width?opt.width:clamp(n-2,3,32);
    Totals totals;
    vector<Node> finalists;
    Plan safe(root.kind.size(),vector<int>{-g.steps[root.day]});
    Node fallback{root,{safe},-1,-1e30};
    AnchorBank bank;
    auto addFinal=[&](Node x) {
        if(opt.window.multiAnchor && x.s.day==int(g.steps.size()))
            bank.offer(x.chain,score(x.s),left);
        auto same=find_if(finalists.begin(),finalists.end(),[&](const Node& z){
            return z.chain.front()==x.chain.front();
        });
        if(same==finalists.end())finalists.push_back(move(x));
        else if(score(x.s)>score(same->s))*same=move(x);
    };
    auto initial=make_shared<Archive>(g,root,max(24,4*width),opt,model);
    if(!carry.empty()){
        initial->add(carry.front());
        bool valid=!initial->list.empty();
        cerr<<"carry_valid="<<valid<<'\n';
        if(!valid && opt.replaySeed && carrySource.day==root.day){
            auto plan=rebuild(g,carrySource,root,carry.front(),initial->paths);
            if(!plan.empty())initial->add(plan);
            cerr<<"carry_rebuilt="<<!initial->list.empty()<<'\n';
        }
    }
    for(const auto& plan:policy)initial->add(plan);
    int passes=0;
    // Plans from another parent are never executed verbatim. Project the
    // visit sequence into the new context before giving it to a local worker.
    auto transfer=[&](const State& src,const State& dst,const Plan& plan, const Paths& paths) {
        Plan seed(plan.size());
        for(size_t i=0;i<plan.size();++i){
            int origin=src.pos[i], pos=dst.pos[i], remaining=g.steps[dst.day];
            vector<int> waypoints;
            for(int a:plan[i]){
                if(a>=0)origin=g.adj[origin][a];
                if(a<0 || g.shop[origin]>=0)waypoints.push_back(origin);
            }
            waypoints.push_back(origin);
            for(int target:waypoints)while(pos!=target){
                int d=paths.next(pos,target);
                int dt=g.duration(pos,dst.traffic);
                if(d<0 || dt>remaining)break;
                seed[i].push_back(d);
                pos=g.adj[pos][d];remaining-=dt;
            }
            if(remaining)seed[i].push_back(-remaining);
        }
        return seed;
    };
    while(seconds(beamEnd)>.003) {
        bool scout=passes==0 && depth>1 && seconds(beamEnd)>.5;
        auto stop=scout?slice(beamEnd,.12):beamEnd;
        ++passes;
        vector<Node> beam{{root,{},-1,0}};
        for(int d=0;d<depth && seconds(stop)>.002;d++){
            const bool terminal=d+1==depth;
            auto layerStop=slice(stop,1./(depth-d));
            bool useBound=!terminal && opt.nextCoverage>0 && g.n<=256 && g.spots.size()<=16 && seconds(layerStop)>.08;
            auto layerEnd=useBound?layerStop-min(chrono::duration_cast<Clock::duration>(chrono::milliseconds(35)),
                                             (layerStop-Clock::now())/8):layerStop;
            auto jointEnd=layerEnd;
            bool joint=!d && !terminal && opt.jointRoot && seconds(layerEnd)>.13;
            bool finishJoint=joint && opt.endgame && depth==left && left<=3;
            bool triple=joint && depth>=3 && (opt.triple || finishJoint);
            if(joint)layerEnd=slice(layerEnd,finishJoint?.60:.76);
            auto repairEnd=layerEnd;
            bool repair=opt.polish && !d && g.n<=256 && seconds(layerEnd)>.14;
            if(repair)layerEnd-=min(chrono::duration_cast<Clock::duration>(chrono::milliseconds(110)),
                                    (layerEnd-Clock::now())/8);
            double t=seconds(layerEnd);
            if(t<=0)break;
            int batches=clamp(int(t/(scout?.30:1.25)+.5),1,32);
            vector<shared_ptr<Archive>> archives;
            if(!d)archives.push_back(initial);
            else for(auto& b:beam)archives.push_back(make_shared<Archive>(g,b.s,6,opt,model));
            if(d==1 || d==2)for(size_t i=0;i<beam.size();i++)
                if(!beam[i].tomorrow.empty())archives[i]->add(beam[i].tomorrow);
            int groups=beam.size();
            int jobs=max(n,groups);
            int waves=(jobs+n-1)/n;
            for(int b=0;b<batches && seconds(layerEnd)>.001;b++){
                auto until=slice(layerEnd,1./(batches-b));
                vector<SearchResult> results(jobs);
                vector<int> profiles(jobs), parents(jobs);
                vector<double> ranks(groups,0);
                for(int i=0;i<groups;i++){
                    auto& li=archives[i]->list;
                    ranks[i]=li.empty()?beam[i].value:li[0].value;
                }
                for(int i=0;i<jobs;i++){
                    int profile=(i+b+passes+d)%8;
                    if(opt.adaptive && i>=8 && i%3!=0){
                        int other=rng()%8;
                        auto ucb=[&](int p){return quality[p]+(opt.credit?this->terminal[p]:0.)+.6/sqrt(1.+visits[p]);};
                        if(ucb(other)>ucb(profile))profile=other;
                    }
                    profiles[i]=profile;
                    // Keep at least one task per parent. Spare slots sample
                    // two candidates and prefer the better current estimate.
                    int parent=i%groups;
                    if(i>=groups && opt.adaptive) {
                        int j=rng()%groups;
                        if(ranks[j]>ranks[parent])parent=j;
                    }
                    parents[i]=parent;
                }
                vector<Plan> transferSeeds(groups);
                if(opt.elite && b>0 && groups>1) for(int p=0;p<groups;p++){
                    int source=(p+1)%groups;
                    if(!archives[source]->list.empty())
                        transferSeeds[p]=transfer(beam[source].s,beam[p].s,archives[source]->list.front().plan,archives[p]->paths);
                }
                uint64_t base=rng();
                pool.run(jobs,[&](int i){
                    int p=parents[i];
                    auto& ar=*archives[p];
                    auto end=waves==1?until:slice(until,1./(1+(jobs-i-1)/n));
                    if(seconds(end)<.0002)return;
                    unsigned imports=0;
                    auto receive=[&]()->Plan {
                        if(!opt.elite)return {};
                        if(imports++==0){
                            if((i+b)%3==0)return {};
                            if((i+b)%3==1 && !transferSeeds[p].empty())return transferSeeds[p];
                        }
                        return ar.get(base+imports+i);
                    };
                    auto publish=[&](const Plan& a){if(opt.elite)ar.add(a,profiles[i]);};
                    auto style=this->profiles[profiles[i]];
                    if(opt.polish && (i+b+passes)%5==0){
                        style.serving=.085;
                        style.fuelScale*=.6;
                        style.stockRepair=true;
                        style.clusterStart=style.cluster && b>0;
                    }
                    results[i]=search(g,beam[p].s,base+i,profiles[i],end,publish,receive,style,&ar.paths);
                    ar.add(results[i].best,profiles[i]);
                });
                for(int i=0;i<jobs;i++){
                    auto& a=results[i]; totals.collect(a.stats);
                    if(a.best.empty())continue;
                    auto& ar=*archives[parents[i]];
                    if(ar.list.empty())continue;
                    int p=profiles[i];
                    double reward=(a.best==ar.list[0].plan)?1.:0.;
                    quality[p]=quality[p]*.9+.1*reward;
                    ++visits[p];
                }
                // Copy a competitive profile, perturb the scales, keep all base
                // policies present and avoid updating while tasks are in flight.
                if(opt.adaptive && *min_element(visits.begin(),visits.end())>=8){
                    auto [lo,hi]=minmax_element(quality.begin(),quality.end());
                    int weak=lo-quality.begin(), strong=hi-quality.begin();
                    auto& target=this->profiles[weak];
                    target=this->profiles[strong];
                    target.heat=clamp(target.heat*(rng()%2?.8:1.25),.4,2.5);
                    target.fuelScale=clamp(target.fuelScale*(rng()%2?.8:1.25),.4,2.5);
                    visits[weak]=0; quality[weak]=.5*(*hi);
                }
            }
            vector<Node> candidates;
            int id=0;
            Load load=forecast.predict(g,root.day+d,0);
            for(int p=0;p<groups;p++){
                auto& parent=beam[p];
                const auto& ar=*archives[p];
                const size_t count=ar.list.size()+size_t(ar.distinctFrontier());
                for(size_t index=0;index<count;index++){
                    const auto& entry=index<ar.list.size()?ar.list[index]:*ar.extra;
                    Node x{advanceDay(g,parent.s,entry.result,load),parent.chain,d?parent.root:id++};
                    x.chain.push_back(entry.plan);
                    if(d==1 && !parent.third.empty() && entry.plan==parent.tomorrow)
                        x.tomorrow=parent.third;
                    x.origin=d?parent.origin:entry.profile;
                    x.value=estimate(g,x.s,opt,model);
                    if(!d && x.value>fallback.value)fallback=x;
                    candidates.push_back(move(x));
                }
            }
            if(candidates.empty())break;
            if(repair){
                int count=min(n,int(candidates.size()));
                vector<Plan> plans(count);
                pool.run(count,[&](int i){
                    plans[i]=repairServings(g,root,candidates[i].chain.front(),repairEnd);
                });
                int gained=0,done=0;
                for(int i=0;i<count;i++)if(!plans[i].empty()){
                    auto r=simulate(g,root,plans[i]);
                    if(!r.valid)throw logic_error("invalid DP plan");
                    ++done;
                    auto next=advanceDay(g,root,r,load);
                    if(score(next)<=score(candidates[i].s))continue;
                    ++gained;
                    Node x{next,{move(plans[i])},id++,estimate(g,next,opt,model),candidates[i].origin};
                    candidates.push_back(move(x));
                }
                cerr<<"polish completed="<<done<<" improved="<<gained<<'\n';
            }
            // Seed mixed objectives. Each worker can change today's plan,
            // rebuild tomorrow's meetings and keep the better two-day pair.
            if(joint && seconds(jointEnd)>.015){
                int k=min(n,int(candidates.size()));
                vector<int> order(candidates.size()),byScore;
                iota(order.begin(),order.end(),0);
                byScore=order;
                stable_sort(order.begin(),order.end(),[&](int a,int b){return candidates[a].value>candidates[b].value;});
                stable_sort(byScore.begin(),byScore.end(),[&](int a,int b){return score(candidates[a].s)>score(candidates[b].s);});
                vector<Node> winners(k);
                vector<int> tried(k),changed(k);
                Load tomorrowLoad=forecast.predict(g,root.day+1,0);
                Load thirdLoad=triple?forecast.predict(g,root.day+2,0):Load{};
                vector<optional<Node>> endings(k);
                vector<int> completed3(k);
                uint64_t salt=rng();
                int rounds=clamp(int(seconds(jointEnd)/.16),2,8);
                pool.run(k,[&](int i){
                    auto& best=winners[i];
                    best=candidates[i%2?order[i/2]:byScore[i/2]];
                    double merit=-1e30;
                    State bestSecond;
                    auto style=opt.local;
                    if(opt.polish && i%3==0)style.serving=.085;
                    for(int j=0;j<rounds && seconds(jointEnd)>.003;j++){
                        auto end=slice(jointEnd,1./(rounds-j));
                        auto x=best;
                        if(j){
                            style.clusterStart=style.cluster && (i+j)%2;
                            auto a=search(g,root,salt+i*100+j,i%8,slice(end,triple?.30:.40),{},
                                          [&]{return best.chain.front();},style,&initial->paths);
                            auto r=simulate(g,root,a.best);
                            if(!r.valid)break;
                            x.chain[0]=move(a.best);
                            x.s=advanceDay(g,root,r,load);
                            x.value=estimate(g,x.s,opt,model);
                            x.origin=i%8;
                        }
                        if(seconds(end)<.001)break;
                        Paths paths(g,x.s);
                        Plan warm;
                        if(!best.tomorrow.empty())warm=rebuild(g,best.s,x.s,best.tomorrow,paths);
                        auto b=search(g,x.s,salt+i*100+50+j,(i+1)%8,triple?slice(end,.52):end,{},[&]{return warm;},style,&paths);
                        auto r=simulate(g,x.s,b.best);
                        if(!r.valid)break;
                        auto after=advanceDay(g,x.s,r,tomorrowLoad);
                        State horizon=after;
                        if(triple){
                            if(seconds(end)<.0005)break;
                            Paths tailPaths(g,after);
                            Plan carry3;
                            if(!best.third.empty())carry3=rebuild(g,bestSecond,after,best.third,tailPaths);
                            auto c=search(g,after,salt+i*100+75+j,(i+2)%8,end,{},[&]{return carry3;},style,&tailPaths);
                            auto tail=simulate(g,after,c.best);
                            if(!tail.valid)break;
                            horizon=advanceDay(g,after,tail,thirdLoad);
                            x.third=move(c.best);
                            ++completed3[i];
                        }
                        // Match scoring at terminal depth. For partial windows
                        // keep V4's estimate, evaluated one morning further.
                        double value=horizon.tc2+.055*horizon.tc3+3*popcount(horizon.brands)
                                    +.12*potential(g,horizon)+.05*x.s.tc2;
                        if(finishJoint)value=popcount(horizon.brands)*1e9+horizon.tc2*1e5+horizon.tc3;
                        ++tried[i];
                        if(value>merit){
                            merit=value;
                            x.tomorrow=move(b.best);
                            bestSecond=after;
                            if(finishJoint){
                                Node full{horizon,{x.chain.front(),x.tomorrow},x.root,value,x.origin};
                                if(triple)full.chain.push_back(x.third);
                                endings[i]=move(full);
                            }
                            best=move(x);
                            changed[i]=j>0;
                        }
                    }
                    if(!best.tomorrow.empty())best.value=merit;
                });
                int saved=0;
                for(auto& optNode:endings)if(optNode){
                    auto replay=root;
                    for(auto& moves:optNode->chain){
                        auto r=simulate(g,replay,moves);
                        if(!r.valid)throw logic_error("bad endgame continuation");
                        replay=advanceDay(g,replay,r,forecast.predict(g,replay.day,0));
                    }
                    if(replay.day!=int(g.steps.size()) || score(replay)!=score(optNode->s))
                        throw logic_error("bad endgame score");
                    addFinal(move(*optNode));
                    ++saved;
                }
                if(triple || finishJoint)
                    cerr<<"window depth="<<(triple?3:2)<<" triples="<<accumulate(completed3.begin(),completed3.end(),0)
                        <<" saved="<<saved<<'\n';
                stable_sort(winners.begin(),winners.end(),[](auto& a,auto& b){
                    if(a.tomorrow.empty()!=b.tomorrow.empty())return !a.tomorrow.empty();
                    return a.value>b.value;
                });
                int protectedCount=0;
                for(auto& x:winners){
                    if(x.tomorrow.empty())continue;
                    auto it=find_if(candidates.begin(),candidates.end(),[&](auto& y){return y.chain[0]==x.chain[0];});
                    if(it==candidates.end()){
                        x.root=id++;
                        x.value=estimate(g,x.s,opt,model);
                        candidates.push_back(move(x));
                        it=prev(candidates.end());
                    }else if(it->tomorrow.empty()){
                        it->tomorrow=move(x.tomorrow);
                        it->third=move(x.third);
                    }
                    if(!it->protectedRoot && protectedCount<min(3,width/3)){
                        it->protectedRoot=true;
                        ++protectedCount;
                    }
                }
                cerr<<"joint_root pairs="<<accumulate(tried.begin(),tried.end(),0)
                    <<" revised="<<accumulate(changed.begin(),changed.end(),0)<<" reserved="<<protectedCount<<'\n';
            }
            if(!d && !terminal && opt.polish && width>=4){
                auto best=max_element(candidates.begin(),candidates.end(),[](auto& a,auto& b){
                    return score(a.s)!=score(b.s)?score(a.s)<score(b.s):a.value<b.value;
                });
                best->protectedRoot=true;
            }
            if(useBound){
                vector<int> bounds(candidates.size(),-1);
                pool.run(int(candidates.size()),[&](int i){
                    if(Clock::now()<layerStop)bounds[i]=coverageBound(g,candidates[i].s,layerStop);
                });
                auto [lo,hi]=minmax_element(bounds.begin(),bounds.end());
                // All-or-none prevents queue order bias at a tight deadline.
                if(*lo>=0)for(size_t i=0;i<candidates.size();i++)
                    candidates[i].value+=opt.nextCoverage*(bounds[i]-*hi);
                cerr<<"coverage day="<<root.day+d<<" lo="<<*lo<<" hi="<<*hi<<'\n';
            }
            int keep=scout?max(2,width/3):width;
            keep=min(keep,max(2,int(n*max(.1,t)/.04)));
            cerr<<"beam pass="<<passes<<" d="<<root.day+d<<" candidates="<<candidates.size();
            if(terminal){
                for(auto& x:candidates)addFinal(move(x));
                cerr<<" complete="<<finalists.size()<<'\n';
                break;
            }
            // Diagnose immediate score vs future pruning on the real pool.
            if(!d){
                auto top=max_element(candidates.begin(),candidates.end(),[](auto& a,auto& b){return score(a.s)<score(b.s);});
                auto peak=score(top->s);
                auto leader=max_element(candidates.begin(),candidates.end(),[](auto& a,auto& b){return a.value<b.value;});
                cerr<<"frontier top2="<<get<1>(peak)<<" top3="<<get<2>(peak)
                    <<" lead2="<<leader->s.tc2<<" lead3="<<leader->s.tc3<<'\n';
            }
            beam=prune(candidates,keep,opt.diversity,false,opt.roots);
            set<int> uniqueRoots;
            for(auto& x:beam)uniqueRoots.insert(x.root);
            cerr<<" kept="<<beam.size()<<" roots="<<uniqueRoots.size()<<" leader="<<beam.front().s.tc2<<'\n';
        }
        if(!scout)break;
    }

    sort(finalists.begin(),finalists.end(),[&](auto& a,auto& b){
        return depth==left?score(a.s)>score(b.s):a.value>b.value;
    });
    Node chosen=finalists.empty()?fallback:finalists.front();
    // Matched scenario trials use the same seeds for each root and replan
    // every future day. Score only fully completed, balanced comparisons.
    if(robust && finalists.size()>1 && seconds(deadline)>.02) {
        vector<const Node*> choices;
        for(auto& x:finalists){
            if(popcount(x.s.brands)!=popcount(chosen.s.brands))continue;
            choices.push_back(&x);
            if(choices.size()>=size_t(clamp(n/3,2,6)))break;
        }
        int k=choices.size();
        // Store full matched rounds. A second allocation uses independent
        // seeds but identical scenario schedules for the shortlisted roots.
        using Key=tuple<int,int,double,double>;
        struct Samples {
            int min1=100,sum1=0;
            double weight=0,sum3=0;
            array<double,3> tc2{};
            Key key(double risk) const {
                double mean=accumulate(tc2.begin(),tc2.end(),0.)/(3*weight);
                double worst=*min_element(tc2.begin(),tc2.end())/weight;
                return {min1,sum1,(1-risk)*mean+risk*worst,sum3/weight};
            }
        };
        vector<Samples> stats(k);
        vector<int> all(k);
        iota(all.begin(),all.end(),0);
        vector<State> mornings;
        for(int i=0;i<3*k;i++){
            auto r=simulate(g,root,choices[i%k]->chain[0]);
            mornings.push_back(advanceDay(g,root,r,forecast.predict(g,root.day,i/k)));
        }
        uint64_t evaluations=0;
        auto runTrials=[&](const vector<int>& ids,Time finishAt,double allocation){
            int size=ids.size();
            Layout layout(n,size,opt.replicas);
            int jobs=layout.jobs(), block=layout.block;
            uint64_t base=rng();
            vector<optional<Score>> scores(block*layout.rounds());
            vector<uint64_t> counts(scores.size()), pairs(scores.size());
            // Full waves use one worker per trajectory. Each spare worker runs
            // a shorter complete matched block. Never score a partial block.
            pool.run(jobs,[&](int job){
                int count=layout.count(job);
                auto stop=slice(finishAt,1./(1+(jobs-job-1)/n));
                for(int j=0;j<count;j++){
                    int i=layout.first(job)+j, round=i/block, scenario=i%block/size;
                    auto end=slice(stop,1./(count-j));
                    int idx=ids[i%size];
                    auto& candidate=*choices[idx];
                    State cur=mornings[scenario*k+idx];
                    State source=mornings[idx];
                    for(int d=1;d<depth;d++){
                        if(seconds(end)<.0005)return;
                        auto until=slice(end,1./(depth-d));
                        Plan seed=candidate.chain[d];
                        // Follow the original chain on its own timeline. Rebuild
                        // dependent meetings for this scenario and day's start.
                        if(opt.replaySeed){
                            auto expected=simulate(g,source,seed);
                            if(!expected.valid)return;
                            if(source.pos!=cur.pos || source.traffic!=cur.traffic || source.fuel!=cur.fuel){
                                Paths paths(g,cur);
                                seed=rebuild(g,source,cur,seed,paths);
                            }
                            source=advanceDay(g,source,expected,forecast.predict(g,source.day,0));
                        }
                        // Re-open a supplier cluster and compare its continuation
                        // against the regular search over the same two days.
                        if(opt.twoDay && opt.local.cluster && opt.local.joint && opt.local.beam &&
                           opt.replaySeed && d+1<depth && seconds(until)>.04 &&
                           count_if(cur.kind.begin(),cur.kind.end(),[](int v){return v!=0;})>0 &&
                           std::count(cur.kind.begin(),cur.kind.end(),0)>=2){
                            auto pairEnd=slice(end,2./(depth-d));
                            auto r2=simulate(g,source,candidate.chain[d+1]);
                            if(!r2.valid)return;
                            auto nextSource=advanceDay(g,source,r2,forecast.predict(g,source.day,0));
                            optional<State> winner;
                            for(int branch=0;branch<2;branch++){
                                State trial=cur;
                                for(int step=0;step<2;step++){
                                    if(seconds(pairEnd)<.0005)return;
                                    auto finish=slice(pairEnd,1./(4-branch*2-step));
                                    auto opts=opt.local;
                                    opts.clusterStart=branch && !step;
                                    Plan warm=seed;
                                    Paths paths(g,trial);
                                    if(step)warm=rebuild(g,source,trial,candidate.chain[d+1],paths);
                                    auto a=search(g,trial,base+d+step+scenario*100+round*1000,
                                        (d+step+round)%8,finish,{},[&]{return warm;},opts,&paths);
                                    counts[i]+=a.stats.evaluations;
                                    auto r=simulate(g,trial,a.best);
                                    if(!r.valid)return;
                                    trial=advanceDay(g,trial,r,forecast.predict(g,trial.day,scenario));
                                }
                                if(!winner || (trial.day==int(g.steps.size())?
                                   score(trial)>score(*winner):
                                   estimate(g,trial,opt,model)>estimate(g,*winner,opt,model)))
                                    winner=move(trial);
                            }
                            cur=move(*winner);
                            source=move(nextSource);
                            ++pairs[i]; ++d;
                            continue;
                        }
                        auto a=search(g,cur,base+d+scenario*100+round*1000,(d+round)%8,until,{},
                                      [&]{return seed;},opt.local);
                        counts[i]+=a.stats.evaluations;
                        auto r=simulate(g,cur,a.best);
                        if(!r.valid)return;
                        cur=advanceDay(g,cur,r,forecast.predict(g,cur.day,scenario));
                    }
                    scores[i]=score(cur);
                }
            });
            vector<int> complete;
            for(int t=0;t<layout.rounds();t++)
                if(all_of(scores.begin()+t*block,scores.begin()+(t+1)*block,
                          [](auto& x){return x.has_value();}))complete.push_back(t);
            cerr<<"rollout jobs="<<jobs<<" rounds="<<layout.rounds()<<" complete_rounds="<<complete.size()<<" two_day="<<accumulate(pairs.begin(),pairs.end(),uint64_t{})<<'\n';
            evaluations+=accumulate(counts.begin(),counts.end(),uint64_t{});
            for(int t:complete)for(int i=0;i<size;i++){
                auto& acc=stats[ids[i]];
                double w=allocation*(t<layout.parallel?1.:1./block);
                acc.weight+=w;
                for(int q=0;q<3;q++){
                    auto [a,b,c]=*scores[t*block+q*size+i];
                    acc.min1=min(acc.min1,a);
                    acc.sum1+=a;
                    acc.tc2[q]+=w*b;
                    acc.sum3+=w*c;
                }
            }
            return !complete.empty();
        };
        bool race=opt.race && k>=2 && seconds(deadline)>.4;
        bool ok=runTrials(all,race?slice(deadline,.65):deadline,race?.65:1.);
        if(race && seconds(deadline)>.025){
            vector<int> shortlist=all;
            if(ok){
                // Materialize keys once. FMA contraction on opposite sides of
                // a comparison can otherwise order equal scores inconsistently.
                vector<Key> ranking;
                for(const auto& trial:stats)ranking.push_back(trial.key(opt.risk));
                rankRollouts(shortlist,ranking);
                auto [a,b,c,z]=ranking.at(shortlist.front());
                erase_if(shortlist,[&](int i){
                    auto [x,y,v,w]=ranking.at(i);
                    return x!=a || y!=b || v<c-.35;
                });
                if(shortlist.size()<2)shortlist=all;
                else if(shortlist.size()>3)shortlist.resize(3);
            }
            bool done=runTrials(shortlist,deadline,.35);
            cerr<<"race contenders="<<shortlist.size()<<" complete="<<done<<" ids=";
            for(int i:shortlist)cerr<<i<<',';
            cerr<<'\n';
            if(done){all=shortlist;ok=true;}
        }
        if(ok){
            vector<Key> keys;
            vector<Features> features(k);
            vector<double> residual(k);
            for(int i:all){
                auto [min1,sum1,total,sum3,tc2]=stats[i];
                for(auto& v:tc2)v/=total;
                double mean=(tc2[0]+tc2[1]+tc2[2])/3.;
                double worst=*min_element(tc2.begin(),tc2.end());
                double robust2=(1.-opt.risk)*mean+opt.risk*worst;
                keys.emplace_back(min1,sum1,robust2,sum3/total);
                const State& next=mornings[i];
                double prior=potential(g,next,&features[i])*opt.mobility;
                residual[i]=mean-next.tc2-prior;
                cerr<<"rollout candidate="<<i<<" mean="<<mean<<" min="<<worst
                    <<" forecast="<<choices[i]->s.tc2<<" min1="<<min1<<" sum1="<<sum1
                    <<" robust2="<<robust2<<" mean3="<<sum3/(3*total)
                    <<" profile="<<choices[i]->origin<<" prior="<<prior<<" remaining="<<mean-next.tc2<<'\n';
            }
            int best=all[max_element(keys.begin(),keys.end())-keys.begin()];
            chosen=*choices[best];
            if(depth==left && all.size()>1){
                array<double,8> gains{};
                array<int,8> seen{};
                for(int u=0;u<int(all.size());u++){
                    int i=all[u],p=choices[i]->origin;
                    if(opt.credit && opt.adaptive && p>=0){
                        for(auto& key:keys)gains[p]+=double(keys[u]>key)-double(keys[u]<key);
                        seen[p]+=int(all.size())-1;
                    }
                    if(opt.learnValue)for(int v=0;v<u;v++){
                        int j=all[v];
                        if(get<0>(keys[u])==get<0>(keys[v]) && get<1>(keys[u])==get<1>(keys[v])
                           && popcount(mornings[i].brands)==popcount(mornings[j].brands))
                            model.observe(features[i],features[j],residual[i]-residual[j]);
                    }
                }
                for(int p=0;p<8;p++)if(seen[p])
                    terminal[p]=.8*terminal[p]+.2*.35*gains[p]/seen[p];
            }
            cerr<<"rollout chosen="<<best<<" samples="<<model.samples<<" weights=";
            for(double v:model.weights)cerr<<v<<',';
            cerr<<" credit=";
            for(double v:terminal)cerr<<v<<',';
            cerr<<'\n';
        }
        cerr<<"rollout eval="<<evaluations<<'\n';
    }
    if(opt.window.multiAnchor)
        anchorPaths=bank.pick(chosen.chain,std::max(2,n/4));
    const auto& answer=chosen.chain.front();
    auto r=simulate(g,root,answer);
    if(!r.valid)throw logic_error("invalid final candidate");
    history=root;
    history.brands|=r.brands;history.tc2+=popcount(r.brands);history.tc3+=r.servings;
    forecast.own=r.stays;
    carry.assign(chosen.chain.begin()+1,chosen.chain.end());
    if(opt.replaySeed && !carry.empty())carrySource=advanceDay(g,root,r,forecast.predict(g,root.day,0));
    totals.log();
    cerr<<"tc2_before="<<root.tc2<<" day="<<root.day<<" projected="<<chosen.s.tc2<<" today="<<popcount(r.brands)
        <<" error="<<forecast.lastError<<" elapsed="<<chrono::duration<double>(Clock::now()-start).count()<<'\n';
    return answer;
}
} // namespace orbit
