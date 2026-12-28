#include "search.hpp"
#include "window.hpp"
#include <tuple>
#include <algorithm>
#include <bit>
#include <cmath>
#include <memory>
#include <numeric>
#include <random>
#include <utility>
#include <vector>

namespace orbit {
namespace {
using namespace std;
using Clock = chrono::steady_clock;
using Mask = uint64_t;

// Link >= 0 means a rendezvous at the supplier's actual position at time t.
// Otherwise move to cell p, then stay until t if early.
struct Stop {
    int p, t=0, mode=0, link=-1;
    bool operator==(const Stop&) const = default;
};
using Route = vector<Stop>;
using Genome = vector<Route>;
struct Trip {
    Mask shops=0;
    int pos=0, fuel=0, used=0, missed=0, extra=0;
    vector<int> cells;
};
struct Evaluation {
    vector<Trip> trips;
    double value=-1e30;
    Mask shops=0, brands=0;
    int servings=0;
};
enum Move {
    Insert, Erase, Relocate, Reverse, Swap, Path, Meeting, Supplier,
    Destroy, Beam, Pair, Joint
};
class Engine {
    friend struct WindowOps;
    const Game& g;
    const State& s;
    const Paths& paths;
    const int n, m, horizon;
    const bool last;
    const unsigned profile;
    const SearchOptions opt;
    const Clock::time_point deadline;
    function<void(const Plan&)> publish;
    function<Plan()> receive;
    mt19937_64 rng;
    vector<int> patrol, supply, duration, pool;
    vector<Mask> brand;
    Genome baseline, elite, imported;
    Evaluation cache;
    SearchResult result;
    double reserve;
    unsigned stagnant=0;
    array<double,12> reward{}, trials{};
    int randn(int bound) { return bound > 1 ? int(rng()%bound) : 0; }
    double uniform() { return generate_canonical<double, 53>(rng); }
    int pick(const vector<int>& a) { return a[randn(a.size())]; }
    bool expired() const { return Clock::now() >= deadline; }
    int randomMode() { return randn(5) ? 0 : 1+randn(3); }
    int target() { return m && randn(3) ? g.spots[randn(m)].pos : pick(pool); }
    static Mask bit(int i) { return Mask(1)<<i; }
    static void wait(vector<int>* actions,int d) {
        if (!actions || d<=0) return;
        if (!actions->empty() && actions->back()<0) actions->back()-=d;
        else actions->push_back(-d);
    }

    // Supplier traces are decoded first. Patrol movements charge fuel on arrival,
    // including any refills during the move's intermediate source-cell steps.
    void decode(int i, const Route& route, Evaluation& ev, vector<int>* output) {
        Trip& trip=ev.trips[i];
        bool tanker=s.kind[i]!=0;
        if (tanker) trip.cells.resize(horizon+1);
        int pos=s.pos[i], f=tanker ? g.cap : s.fuel[i], t=0;
        if (tanker) trip.cells[0]=pos;
        auto refill=[&](int u) {
            for (int j:supply) if (ev.trips[j].cells[u]==pos) return true;
            return false;
        };
        auto tick=[&] {
            ++t;
            if (tanker) trip.cells[t]=pos;
            else {
                int id=g.shop[pos];
                if (id>=0) trip.shops|=bit(id);
                if (refill(t)) f=g.cap;
            }
        };
        auto stay=[&](int until){
            wait(output,until-t);
            while(t<until) tick();
        };
        int done=0;
        for (auto stop:route) {
            if (stop.link>=0) stop.p=ev.trips[stop.link].cells[stop.t];
            while (pos!=stop.p && t<horizon) {
                int d=paths.next(pos,stop.p,stop.mode);
                if (d<0) break;
                int dt=duration[pos], cost=tanker ? 0 : g.cost(pos);
                if(t+dt>horizon) break;
                if (f<cost) {
                    if(g.cap<cost) break;
                    int next=t+1;
                    while(next<=horizon && !refill(next)) ++next;
                    if(next>horizon) break;
                    // First move that will finish strictly after refuelling.
                    stay(max(t,next+1-dt));
                    if(t+dt>horizon) break;
                }
                if (output) output->push_back(d);
                for(int k=1;k<dt;++k) tick();
                f-=cost;
                pos=g.adj[pos][d];
                tick();
            }
            if (pos!=stop.p) break;
            if (stop.link>=0 && t>stop.t && f!=g.cap) ++trip.missed;
            if (stop.t>t) stay(stop.t);
            // A stop on the initial cell requires a tick to collect.
            if (!tanker && !t && g.shop[pos]>=0) stay(1);
            ++done;
        }
        trip.used=t;
        trip.extra=int(route.size())-done;
        stay(horizon);
        trip.pos=pos;
        trip.fuel=f;
    }

    // Changing only a patrol leaves all other trajectories invariant. Aggregate
    // stock totals are min(stock,distinct visiting patrols), even on tied visits.
    Evaluation evaluate(const Genome& x,Plan* out=nullptr) {
        ++result.stats.evaluations;
        Evaluation ev;
        ev.trips.resize(n);
        if(out) out->assign(n,{});
        bool reuse=!out && !baseline.empty();
        for (int i:supply) {
            if(reuse && baseline[i]==x[i]) ev.trips[i]=cache.trips[i];
            else {
                reuse=false;
                decode(i,x[i],ev,out?&(*out)[i]:nullptr);
            }
        }
        int counts[64]={};
        double secondary=0, fuelValue=0;
        for(int i:patrol) {
            if(reuse && baseline[i]==x[i]) {
                ev.trips[i]=cache.trips[i];
                ++result.stats.reusedRoutes;
            } else decode(i,x[i],ev,out?&(*out)[i]:nullptr);
            auto& tr=ev.trips[i];
            ev.shops|=tr.shops;
            for(Mask mask=tr.shops;mask;mask&=mask-1) {
                int j=countr_zero(mask);
                if(++counts[j]<=g.spots[j].stocks) {
                    ev.brands|=brand[j];
                    ++ev.servings;
                }
            }
            secondary-=.002*tr.extra+.003*tr.missed+.00017*tr.used;
            if(!last) {
                int dist=g.cap;
                for(int j:supply) dist=min(dist,g.fuelDist(tr.pos,ev.trips[j].pos));
                if(opt.price){
                    int shift=0;
                    auto& ref=opt.price->days[s.day+1].supplyPos;
                    if(!ref.empty())for(int j:supply)
                        shift=max(shift,g.fuelDist(ev.trips[j].pos,ref[j]));
                    fuelValue+=opt.price->value(g,s.day+1,i,tr.fuel,tr.pos,dist,shift);
                }
                secondary+=.0018*min(tr.fuel,g.cap/2)-reserve*max(0,dist-tr.fuel);
                if(tr.fuel<g.cost(tr.pos)) secondary-=opt.stranded;
            }
        }
        for(int j:supply) secondary-=.002*ev.trips[j].extra;
        ev.value=(s.day||last?opt.novelty:0.)*popcount(ev.brands & ~s.brands)
               +popcount(ev.brands)+ev.servings*(last?opt.lastServing:opt.serving)
               +(last ? .0001:1.)*secondary;
        if(opt.windowProposal){
            // Local proposal ordering only. One more brand beats all possible servings.
            ev.value=popcount(ev.brands)+double(ev.servings)/(1+patrol.size()*g.spots.size());
            if(opt.price)ev.value+=fuelValue;
            if(opt.novelty>0)ev.value+=(1+g.spots.size())*popcount(ev.brands & ~s.brands);
        }
        return ev;
    }

    // Import structural stops only. Rebuild and check all timings locally.
    Genome structural(const Plan& p,const State* source=nullptr) {
        if(int(p.size())!=n) return {};
        Genome x(n);
        vector<vector<int>> cells(n,vector<int>(horizon+1));
        for(int i=0;i<n;++i) {
            int t=0, pos=source?source->pos[i]:s.pos[i];
            cells[i][0]=pos;
            for(int d:p[i]) {
                if(d < -horizon || d>5) return {};
                int dt=d<0?-d:(source?g.duration(pos,source->traffic):duration[pos]);
                if(t+dt>horizon) return {};
                for(int j=1;j<dt;++j) cells[i][++t]=pos;
                if(d>=0) pos=g.adj[pos][d];
                if(pos<0) return {};
                cells[i][++t]=pos;
            }
            if(t!=horizon) return {};
        }
        for(int t=1;t<=horizon;++t) {
            for(int i:patrol) {
                int pos=cells[i][t];
                if(g.shop[pos]>=0 && (t==1 || pos!=cells[i][t-1])) x[i].push_back({pos});
                for(int j:supply) if(pos==cells[j][t] && (t==1 || cells[i][t-1]!=cells[j][t-1])) {
                    x[i].push_back({pos,t,0,j});
                    x[j].push_back({pos,t});
                    break;
                }
            }
        }
        for(int i=0;i<n;++i) x[i].push_back({cells[i].back()});
        return x;
    }


    void insertStop(Route& r, Stop a) { r.insert(r.begin()+randn(r.size()+1),a); }
    void drop(Route& r) { if(!r.empty()) r.erase(r.begin()+randn(r.size())); }

    // A destroy pass re-inserts shops by team-wide marginal gain or regret.
    void repair(Genome& x,int rounds,bool regret) {
        for(int k=0;k<rounds && !expired();++k) {
            auto base=evaluate(x);
            double top=-1e10;
            int a=-1, at=0, p=0;
            for(int j=0;j<m && !expired();++j) {
                if(base.shops & bit(j)){
                    if(!opt.stockRepair)continue;
                    int served=0;
                    for(int i:patrol)served+=bool(base.trips[i].shops&bit(j));
                    if(served>=g.spots[j].stocks)continue;
                }
                double best=-1e10, next=-1e10;
                int car=-1, idx=0;
                for(int i:patrol) {
                    if(opt.stockRepair && (base.trips[i].shops&bit(j)))continue;
                    auto& r=x[i];
                    for(int q=0;q<=int(r.size());++q) {
                        r.insert(r.begin()+q,Stop{g.spots[j].pos});
                        double gain=evaluate(x).value-base.value;
                        r.erase(r.begin()+q);
                        if(gain>best) {
                            next=best; best=gain; car=i; idx=q;
                        } else next=max(next,gain);
                    }
                }
                if(best<=.0001) continue;
                double rank=best-(regret?.92*max(0.,next):0.)+.002*uniform();
                if(rank>top) {top=rank; a=car; at=idx; p=g.spots[j].pos;}
            }
            if(a<0) break;
            x[a].insert(x[a].begin()+at,Stop{p});
        }
    }

    // Conditional beam: leave other routes fixed, score entire fleet after
    // every prefix. Include rendezvous candidates even if they earn no stock.
    void beam(Genome& x,int i) {
        if(expired()) return;
        struct Label {Route r; Mask shops; double value;};
        double best=evaluate(x).value;
        Route saved=x[i];
        vector<Label> layer(1,Label{{},0,0});
        const int width=4+int(profile%5);
        for(int d=0;d<13 && !layer.empty() && !expired();++d) {
            vector<Label> candidates;
            for(auto& l:layer) {
                x[i]=l.r;
                auto extend=[&](Stop stop){
                    x[i].push_back(stop);
                    auto ev=evaluate(x);
                    auto& tr=ev.trips[i];
                    if(tr.extra==0 && (tr.shops!=l.shops || stop.link>=0)) {
                        double v=ev.value;
                        if(v>best) {best=v; saved=x[i];}
                        candidates.push_back({x[i],tr.shops,v-.009*tr.used+.001*tr.fuel+.02*uniform()});
                    }
                    x[i].pop_back();
                };
                for(int j=0;j<m;++j) if(!(l.shops & bit(j))) extend({g.spots[j].pos,0,randomMode()});
                if(l.r.empty() || l.r.back().link<0) {
                    for(int j:supply) for(int q=1;q<=3;++q)
                        extend({0,max(1,horizon*q/4),0,j});
                }
                if(expired()) break;
            }
            sort(candidates.begin(),candidates.end(),[](auto& a,auto& b){return a.value>b.value;});
            layer.clear();
            for(auto& a:candidates) {
                bool duplicate=false;
                for(auto& b:layer)
                    if(a.shops==b.shops && a.r.back()==b.r.back()) duplicate=true;
                if(!duplicate) layer.push_back(move(a));
                if(int(layer.size())>=width) break;
            }
        }
        x[i]=move(saved);
    }

    // Re-position the supplier and reconnect its dependent routes together.
    void jointMeeting(Genome& x,int i) {
        int j=pick(supply), t=1+randn(horizon);
        auto& r=x[j];
        int p=randn(2) ? cache.trips[i].pos : target();
        if(randn(2)) r.clear();
        insertStop(r,{p,t,randomMode()});
        for(int a:patrol) {
            bool linked=any_of(x[a].begin(),x[a].end(),[&](Stop b){return b.link==j;});
            if(a!=i && !linked && randn(3)) continue;
            erase_if(x[a],[&](Stop b){return b.link==j;});
            auto it=x[a].begin()+min<int>(x[a].size(),int(x[a].size()+1)*t/(horizon+1));
            x[a].insert(it,{p,t,0,j});
        }
    }

    // Alternating two-car beam. Branch on the left or right patrol at
    // each depth, with shared stock and the same supply trace.
    void pairBeam(Genome& x,int i,int j) {
        if(i==j || expired()) return;
        struct Label {Route left,right; Mask a,b; double rank;};
        Route left=x[i], right=x[j];
        double high=evaluate(x).value;
        vector<Label> layer(1);
        for(int depth=0;depth<12 && !layer.empty() && !expired();++depth) {
            vector<Label> next;
            for(auto& label:layer) {
                x[i]=label.left;
                x[j]=label.right;
                for(int k:{i,j}) {
                    if(expired()) break;
                    auto extend=[&](Stop stop) {
                        x[k].push_back(stop);
                        auto e=evaluate(x);
                        if(!e.trips[k].extra) {
                            auto a=e.trips[i].shops,b=e.trips[j].shops;
                            if(e.value>high) {left=x[i]; right=x[j]; high=e.value;}
                            if(stop.link>=0 || a!=label.a || b!=label.b) {
                                double rank=e.value-.012*(e.trips[i].used+e.trips[j].used)+.02*uniform();
                                next.push_back({x[i],x[j],a,b,rank});
                            }
                        }
                        x[k].pop_back();
                    };
                    for(int id=0;id<m;++id) if(!((k==i?label.a:label.b)&bit(id)))
                        extend({g.spots[id].pos,0,randomMode()});
                    if(x[k].empty() || x[k].back().link<0)
                        for(int u:supply) extend({0,1+randn(horizon),0,u});
                }
            }
            sort(next.begin(),next.end(),[](auto& a,auto& b){return a.rank>b.rank;});
            layer.clear();
            for(auto& z:next) {
                if(any_of(layer.begin(),layer.end(),[&](auto& other){
                    return z.a==other.a && z.b==other.b &&
                           z.left.size()==other.left.size() && z.right.size()==other.right.size();
                })) continue;
                layer.push_back(move(z));
                if(layer.size()==4) break;
            }
        }
        x[i]=move(left);
        x[j]=move(right);
    }

    // Supply beam searches ordered pickup sites and release times. Use real
    // team evaluation (including incidental fills) to rank each prefix.
    void supplyBeam(Genome& x,int j) {
        if(expired() || patrol.empty()) return;
        struct Request {int p,t;};
        vector<Request> points;
        for(int i:patrol) {
            points.push_back({s.pos[i],max(1,horizon/8)});
            points.push_back({cache.trips[i].pos,horizon});
            for(auto a:x[i]) if(a.link==j)
                points.push_back({cache.trips[j].cells[a.t],a.t});
            if(!x[i].empty()) {
                auto z=x[i][randn(x[i].size())];
                if(z.link<0) points.push_back({z.p,max(1,horizon/2)});
            }
        }
        shuffle(points.begin(),points.end(),rng);
        if(points.size()>16) points.resize(16);
        struct Prefix { Route r; double score; };
        vector<Prefix> layer(1);
        Route champion=x[j];
        double high=evaluate(x).value;
        for(int depth=0;depth<4 && !layer.empty() && !expired();++depth) {
            vector<Prefix> next;
            for(auto& label:layer) {
                for(auto [p,t]:points) {
                    if(expired()) break;
                    if(!label.r.empty() && label.r.back().p==p) continue;
                    for(int until:{0,t}) {
                        x[j]=label.r;
                        x[j].push_back({p,until,0});
                        auto ev=evaluate(x);
                        if(ev.trips[j].extra>0) continue;
                        if(ev.value>high) {high=ev.value; champion=x[j];}
                        if(ev.trips[j].used<horizon)
                            next.push_back({x[j],ev.value-.002*ev.trips[j].used+.02*uniform()});
                    }
                }
            }
            sort(next.begin(),next.end(),[](auto& a,auto& b){return a.score>b.score;});
            layer.clear();
            for(auto& z:next) {
                if(any_of(layer.begin(),layer.end(),[&](auto& q){return z.r.back().p==q.r.back().p;})) continue;
                layer.push_back(move(z));
                if(layer.size()==4) break;
            }
        }
        x[j]=move(champion);
    }

    // Jointly re-time a supplier and up to four patrols. Keep multiple
    // partial assignments so that one unprofitable visit can enable another.
    void clusterBeam(Genome& x,int car) {
        int j=pick(supply);
        vector<int> group{car}, extra;
        for(int a:patrol)if(a!=car){
            if(any_of(x[a].begin(),x[a].end(),[&](Stop z){return z.link==j;}))
                group.push_back(a);
            else extra.push_back(a);
        }
        shuffle(group.begin()+1,group.end(),rng);
        shuffle(extra.begin(),extra.end(),rng);
        group.insert(group.end(),extra.begin(),extra.end());
        group.resize(min<size_t>(4,group.size()));
        struct Label { Genome genome; int tick; double value; };
        vector<Label> beam;
        for(int a:group){
            Genome y=x;
            int t=1+randn(horizon);
            insertStop(y[j],{cache.trips[a].pos,t,randomMode()});
            beam.push_back({move(y),t,0});
        }
        for(int a:group){
            vector<Label> next;
            for(auto& parent:beam){
                for(int shift:{0,-4,4}){
                    if(expired())return;
                    auto y=parent.genome;
                    auto& route=y[a];
                    erase_if(route,[&](Stop z){return z.link==j;});
                    int t=clamp(parent.tick+shift,1,horizon);
                    int at=min<int>(route.size(),(route.size()+1)*t/(horizon+1));
                    route.insert(route.begin()+at,{0,t,0,j});
                    double v=evaluate(y).value;
                    next.push_back({move(y),parent.tick,v});
                }
            }
            stable_sort(next.begin(),next.end(),[](auto& a,auto& b){return a.value>b.value;});
            next.resize(min<size_t>(3,next.size()));
            beam=move(next);
        }
        x=move(beam.front().genome);
    }
    int mate(int i) {
        int choice=pick(patrol);
        double best=-1;
        for(int j:patrol) if(i!=j) {
            double link=popcount(cache.trips[i].shops & cache.trips[j].shops);
            for(auto a:baseline[i]) if(a.link>=0)
                for(auto b:baseline[j]) if(a.link==b.link) link+=1;
            double v=(1+link)*uniform();
            if(v>best) {best=v; choice=j;}
        }
        return choice;
    }
    void mutate(Genome& x,int op) {
        int i=pick(patrol);
        auto& r=x[i];
        if(r.empty() && op!=Meeting && op!=Supplier && op!=Beam && op!=Joint) op=Insert;
        int a=randn(r.size()), b=randn(r.size());
        if(a>b) swap(a,b);
        switch(op) {
        case Insert: {
            int id=randn(m);
            for(int k=0;k<5 && (cache.shops&bit(id));++k) id=randn(m);
            insertStop(r,{g.spots[id].pos,0,randomMode()});
            break;
        }
        case Erase: drop(r); break;
        case Relocate: {
            Stop z=r[a]; r.erase(r.begin()+a);
            insertStop(x[randn(2)?pick(patrol):i],z);
            break;
        }
        case Reverse: reverse(r.begin()+a,r.begin()+b+1); break;
        case Swap: {
            auto& other=x[pick(patrol)];
            if(!other.empty()) swap(r[a],other[randn(other.size())]);
            break;
        }
        case Path: r[a].mode=randn(4); break;
        case Meeting:
            if(!r.empty() && r[a].link>=0) r[a].t=clamp(r[a].t+randn(11)-5,1,horizon);
            else insertStop(r,{0,1+randn(horizon),randomMode(),pick(supply)});
            break;
        case Supplier: {
            int j=pick(supply);
            if(opt.beam && !randn(24)) {supplyBeam(x,j);break;}
            auto& sr=x[j];
            int k=randn(sr.size());
            if(sr.empty() || randn(4)==0) insertStop(sr,{target(),randn(horizon+1),randomMode()});
            else if(randn(4)==0) drop(sr);
            else if(randn(2)) sr[k].t=clamp(sr[k].t+randn(17)-8,0,horizon);
            else sr[k].p=randn(2)?cache.trips[i].pos:target();
            break;
        }
        case Destroy: {
            // Enlarge the neighborhood after stalls. Remove a linked group
            // around a shared fill, overlapping shop or brand, then rebuild.
            int count=1+randn(opt.adaptive ? 2+min(8u,stagnant/120) : 5);
            int j=mate(i);
            auto z=r[randn(r.size())];
            int id=g.shop[z.p];
            int removed=0;
            if(opt.joint && randn(2)) {
                for(int car:patrol) {
                    if(car!=i && car!=j && z.link<0) continue;
                    erase_if(x[car],[&](const Stop& stop){
                        if(removed>=count) return false;
                        int at=g.shop[stop.p];
                        bool match=z.link>=0 ? stop.link==z.link && abs(stop.t-z.t)<=horizon/4 :
                            stop.link<0 && id>=0 && at>=0 && brand[at]==brand[id];
                        if(match) ++removed;
                        return match;
                    });
                }
            }
            for(int k=removed;k<count;++k) drop(x[randn(2)?i:j]);
            repair(x,count+1,randn(2));
            break;
        }
        case Beam: beam(x,i); break;
        case Pair: {
            int j=mate(i);
            if(opt.beam && !randn(24)) {pairBeam(x,i,j); break;}
            auto& o=x[j];
            if(j!=i) {
                Route suffix(r.begin()+a,r.end());
                r.resize(a);
                int at=randn(o.size()+1);
                r.insert(r.end(),o.begin()+at,o.end());
                o.resize(at);
                o.insert(o.end(),suffix.begin(),suffix.end());
            }
            if(opt.beam && !randn(6)) {beam(x,i);beam(x,j);}
            break;
        }
        case Joint:
            if(opt.cluster && opt.beam && patrol.size()>=2 && !randn(24))clusterBeam(x,i);
            else jointMeeting(x,i);
            break;
        }
        for(auto& route:x) if(route.size()>40) route.resize(40);
    }

    int selectMove() {
        constexpr double base[]={16,12,15,7,9,7,8,13,1.,.6,6,4};
        double sum=0,prefix[12];
        for(int i=0;i<12;++i) {
            bool ok=!(supply.empty() && (i==Supplier || i==Meeting || i==Joint))
                    && (opt.alns || i!=Destroy) && (opt.beam || i!=Beam)
                    && (opt.joint || (i!=Joint && i!=Pair));
            double u=reward[i]/(trials[i]+1)+.5*sqrt(log(2.+result.stats.iterations)/(trials[i]+1));
            if(ok) sum+=base[i]*(profile%12==unsigned(i)?2.:1.)*(opt.adaptive?clamp(.4+u,.4,4.):1.);
            prefix[i]=sum;
        }
        double v=uniform()*sum;
        for(int i=0;i<12;++i) if(v<prefix[i]) return i;
        return Insert;
    }


    void commit(Genome x,Evaluation e) {
        baseline=move(x);
        cache=move(e);
    }
    void sendBest() {
        // Search detours around stops, including waits before meetings.
        // Keep the incumbent and publish a score-first alternative separately.
        if(opt.stockRepair && publish && !expired() && !patrol.empty()){
            auto base=evaluate(elite);
            Genome trial=elite,best;
            double tie=-1e30;
            int high=base.servings;
            for(int j=0;j<m && !expired();j++){
                int served=0;
                for(int i:patrol)served+=bool(base.trips[i].shops&bit(j));
                if(served>=g.spots[j].stocks)continue;
                for(int i:patrol){
                    if(base.trips[i].shops&bit(j))continue;
                    auto& r=trial[i];
                    for(int q=0;q<=int(r.size()) && !expired();q++){
                        r.insert(r.begin()+q,Stop{g.spots[j].pos});
                        auto e=evaluate(trial);
                        if((e.brands&base.brands)==base.brands && e.servings>base.servings &&
                           (e.servings>high || (e.servings==high && e.value>tie))){
                            high=e.servings;tie=e.value;best=trial;
                        }
                        r.erase(r.begin()+q);
                    }
                }
            }
            if(!best.empty()){
                Plan p;
                evaluate(best,&p);
                publish(p);
                ++result.stats.publications;
            }
        }
        evaluate(elite,&result.best);
#ifdef ORBIT_CHECK_SEARCH
        auto fresh=evaluate(elite);
        auto exact=simulate(g,s,result.best);
        if(!exact.valid || exact.brands!=fresh.brands || exact.servings!=fresh.servings ||
           abs(fresh.value-result.value)>1e-6)
            throw logic_error("search evaluation mismatch");
        for(int i=0;i<n;++i) {
            if(exact.pos[i]!=fresh.trips[i].pos || exact.fuel[i]!=fresh.trips[i].fuel)
                throw logic_error("search trajectory mismatch");
        }
#endif
        if(publish) {
            publish(result.best);
            ++result.stats.publications;
        }
    }
public:
    Engine(const Game& game,const State& state,const Paths& graph,uint64_t seed,int id,
           Clock::time_point until,function<void(const Plan&)> send,function<Plan()> get,SearchOptions flags)
        : g(game),s(state),paths(graph),n(s.pos.size()),m(g.spots.size()),horizon(g.steps[s.day]),
          last(s.day+1==int(g.steps.size())),profile(id),opt(flags),deadline(until),
          publish(move(send)),receive(move(get)),rng(seed) {
        reserve=array<double,7>{.003,.005,.008,.010,.013,.017,.024}[profile%7]*opt.fuelScale;
        for(int i=0;i<n;++i) (s.kind[i]?supply:patrol).push_back(i);
        for(int p=0;p<g.n;++p) {
            duration.push_back(g.duration(p,s.traffic));
            if(g.cells[p]!=3) pool.push_back(p);
        }
        for(auto& spot:g.spots) brand.push_back(bit(spot.brand));
    }

    Plan rebuildFrom(const State& source,const Plan& p) {
        if(source.day!=s.day || source.kind!=s.kind || source.pos.size()!=s.pos.size())return {};
        auto x=structural(p,&source);
        Plan plan;
        if(!x.empty())evaluate(x,&plan);
        return plan;
    }
    SearchResult run() {
        auto start=Clock::now();
        Genome initial(n);
        if(receive) imported=structural(receive());
        if(!imported.empty()) {initial=imported; ++result.stats.imports;}
        else if(!patrol.empty() && m) {
            for(int j:supply) {
                int p=pick(patrol);
                for(int i:patrol) if(s.fuel[i]<s.fuel[p]) p=i;
                initial[j].push_back({s.fuel[p]<g.cap/3?s.pos[p]:target(),horizon/2});
                for(int i:patrol) if(s.fuel[i]<g.cap/3)
                    initial[i].push_back({0,max(1,horizon/2),0,j});
            }
            repair(initial,m,profile%4==1);
        }
        if(opt.clusterStart && !supply.empty() && patrol.size()>=2 && m){
            cache=evaluate(initial);
            clusterBeam(initial,pick(patrol));
        }
        auto e=evaluate(initial);
        commit(initial,move(e));
        elite=baseline;
        result.value=cache.value;
        sendBest();
        if(patrol.empty() || !m) return move(result);
        int cycles=clamp(1+int(chrono::duration<double>(deadline-start).count()*18),1,12);
        double scale=(.19+.07*(profile%7))*opt.heat;
        double loss=.7;
        int epoch=0;
        array<double,48> history;
        history.fill(cache.value);
        auto sent=start;
        bool changed=false;
        while(!expired()) {
            auto before=Clock::now();
            double progress=clamp(double((before-start).count())/max<double>(1,(deadline-start).count()),0.,1.);
            double phase=progress*cycles;
            if(int(phase)>epoch) {
                epoch=int(phase);
                ++result.stats.restarts;
                Genome next=elite;
                if(receive) imported=structural(receive());
                if(!imported.empty()) {
                    ++result.stats.imports;
                    for(int i=0;i<n;++i) if(randn(2)) next[i]=imported[i];
                }
                if(opt.alns && randn(2)) mutate(next,Destroy);
                auto test=evaluate(next);
                if(test.value>result.value) {elite=next;result.value=test.value;changed=true;}
                commit(move(next),move(test));
                history.fill(cache.value);
            }
            int op=selectMove();
            Genome x=baseline;
            mutate(x,op);
            auto ev=evaluate(x);
            double gain=ev.value-cache.value;
            auto& st=result.stats.operators[op];
            ++st.attempts;
            ++result.stats.iterations;
            if(gain<-.001 && gain>-6) loss=.98*loss+.02*(-gain);
            double temperature=scale*(opt.adaptive?loss:1.)*pow(.008,phase-floor(phase));
            if(progress>.92) temperature*=.05;
            // One profile in four uses late acceptance, then cools down
            // to hill climbing. --no-sa disables both uphill escape rules.
            auto& late=history[result.stats.iterations%history.size()];
            bool accepted=gain>=0 || (opt.sa && (profile%4==3 ?
                (progress<.92 && ev.value>=late) : uniform()<exp(gain/temperature)));
            bool record=ev.value>result.value;
            if(accepted) {
                ++result.stats.accepted;
                ++st.accepted;
                if(gain>0) {++st.improved; ++result.stats.improved; st.gain+=gain;}
                if(record) {
                    ++st.best; elite=x; result.value=ev.value; changed=true;
                }
                commit(move(x), move(ev));
            }
            late=cache.value;
            stagnant=record ? 0 : stagnant+1;
            auto elapsed=chrono::duration_cast<chrono::nanoseconds>(Clock::now()-before).count();
            st.nanoseconds+=elapsed;
            double utility=(record?10.:0.)+min(3.,max(0.,gain));
            trials[op]=.98*trials[op]+1;
            reward[op]=.98*reward[op]+utility*min(10.,20000./max<double>(1,elapsed));
            if(changed && before-sent>chrono::milliseconds(20)) {
                sendBest(); changed=false; sent=before;
            }
        }
        if(changed) sendBest();
        return move(result);
    }
};
#include "window_local.inc"
} // namespace

Plan rebuild(const Game& g,const State& src,const State& dst,const Plan& p,const Paths& paths) {
    return Engine(g,dst,paths,0,0,Clock::now(),{},{},{}).rebuildFrom(src,p);
}

SearchResult search(const Game& g,const State& s,uint64_t seed,int profile,
                    Clock::time_point deadline,function<void(const Plan&)> publish,
                    function<Plan()> receive, SearchOptions options,const Paths* sharedPaths) {
    unique_ptr<Paths> privatePaths;
    if(!sharedPaths) {
        privatePaths=make_unique<Paths>(g,s);
        sharedPaths=privatePaths.get();
    }
    return Engine(g,s,*sharedPaths,seed,profile,deadline,move(publish),move(receive),options).run();
}
} // namespace orbit
namespace orbit {
WindowTrace solveWindow(const Game& g,const State& s,const std::vector<int>& l,
    const std::vector<int>& f,const WindowSeed& w,const Paths& graph,uint64_t seed,int profile,
    WindowClock::time_point until,WindowOptions cfg,SearchOptions style,WindowStats& stats,const WindowSeed* donor){
    return WindowOps::solve(g,s,l,f,w,graph,seed,profile,until,cfg,style,stats,donor);
}
}
