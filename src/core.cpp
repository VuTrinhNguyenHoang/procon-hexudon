#include "core.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
#include <queue>
#include <stdexcept>

namespace orbit {
namespace {
int number(const Json& x,int lo,int hi) {
    if(x.t!=Json::Num || !(x.n>=lo && x.n<=hi) || std::floor(x.n)!=x.n)
        throw std::invalid_argument("expected integer within game limits");
    return static_cast<int>(x.n);
}
int position(const Game& g,const Json& x) {
    int p=number(x,0,g.n-1);
    if(g.cells[p]==3) throw std::invalid_argument("position in pond");
    return p;
}
void prepare(Game& g) {
    // Direction d always has reverse (d + 3) % 6, including staggered rows.
    constexpr int dy[]={-1,-1,0,1,1,0}, dx[]={0,1,1,1,0,-1};
    g.adj.resize(g.n);
    for(int p=0;p<g.n;++p) {
        if(g.cells[p]==1) g.roads.push_back(p);
        g.adj[p].fill(-1);
        if(g.cells[p]==3) continue;
        int y=p/g.w,x=p%g.w;
        for(int d=0;d<6;++d) {
            int yy=y+dy[d],xx=x+dx[d]-(dy[d]!=0 && (y&1));
            if(xx>=0 && xx<g.w && yy>=0 && yy<g.h && g.cells[yy*g.w+xx]!=3)
                g.adj[p][d]=yy*g.w+xx;
        }
    }
    // Static fuel edges cost 1 or 2. Three circular buckets suffice for Dial's algorithm.
    g.fuelMatrix.assign(g.n*g.n,65535);
    std::array<std::vector<int>,3> buckets;
    for(int src=0;src<g.n;++src) {
        if(g.cells[src]==3) continue;
        auto* dist=&g.fuelMatrix[src*g.n];
        dist[src]=0;
        buckets[0].push_back(src);
        for(int d=0,count=1;count;++d) {
            auto& bucket=buckets[d%3];
            for(int p:bucket) {
                --count;
                if(dist[p]!=d) continue;
                int nd=d+g.cost(p);
                for(int v:g.adj[p]) if(v>=0 && nd<dist[v]) {
                    dist[v]=static_cast<uint16_t>(nd);
                    buckets[nd%3].push_back(v);
                    ++count;
                }
            }
            bucket.clear();
        }
    }
}
}
Game readGame(const Json& input) {
    const auto& p=input.has("problem") ? input["problem"] : input;
    const auto& m=p.has("map") ? p["map"] : p;
    Game g;
    g.h=number(m["height"],1,32);
    g.w=number(m["width"],1,32);
    g.n=g.h*g.w;
    if(m["cells"].a.size()!=size_t(g.h)) throw std::invalid_argument("map height");
    for(const auto& row:m["cells"].a) {
        if(row.a.size()!=size_t(g.w)) throw std::invalid_argument("map width");
        for(const auto& c:row.a) g.cells.push_back(number(c,0,3));
    }
    g.cap=number(p["fuelLimits"],1,1000000);
    g.players=p.has("players") ? number(p["players"],1,1000000)
                               : std::max(1,int(input["teams"].a.size()));
    g.busy=p["busyThreshold"].d();
    g.jam=p["jammedThreshold"].d();
    if(!(g.busy>0 && g.jam>=g.busy && std::isfinite(g.jam)))
        throw std::invalid_argument("traffic thresholds");
    for(const auto& d:p["daySteps"].a) g.steps.push_back(number(d,1,256));
    if(g.steps.empty()) throw std::invalid_argument("no days");
    const auto& starts=p.has("agents")?p["agents"]:p["agentStarts"];
    for(const auto& a:starts.a) g.starts.push_back(position(g,a.has("pos")?a["pos"]:a));
    if(g.starts.empty() || g.starts.size()>64) throw std::invalid_argument("agent count");
    g.shop.assign(g.n,-1);
    for(const auto& s:p["spots"].a) {
        int pos=position(g,s["pos"]);
        if(g.shop[pos]>=0 || g.spots.size()>=64) throw std::invalid_argument("shop count or overlap");
        g.shop[pos]=int(g.spots.size());
        g.spots.push_back({pos,number(s["brand"],0,63),number(s["stocks"],0,1000000)});
    }
    prepare(g);
    return g;
}

State readState(const Game& g,const Json& obs) {
    State s;
    s.day=number(obs["day"],0,int(g.steps.size())-1);
    if(obs["agents"].a.size()!=g.starts.size()) throw std::invalid_argument("agent count");
    for(const auto& a:obs["agents"].a) {
        s.pos.push_back(position(g,a["pos"]));
        s.kind.push_back(number(a["kind"],0,1));
        s.fuel.push_back(number(a["fuel"],0,g.cap));
    }
    s.traffic.assign(g.n,0);
    for(const auto& t:obs["traffics"].a)
        s.traffic[position(g,t["pos"])]=number(t["status"],0,2);
    s.prev.assign(g.n,0);
    if(obs.has("prev")) {
        if(obs["prev"].a.size()!=size_t(g.n)) throw std::invalid_argument("previous road load");
        for(int p:g.roads) s.prev[p]=number(obs["prev"][p],0,1000000000);
    }
    if(obs.has("brands")) {
        const auto& b=obs["brands"];
        if(b.t==Json::Str) s.brands=std::stoull(b.s);
        else if(b.t==Json::Arr) for(const auto& v:b.a) s.brands|=uint64_t(1)<<number(v,0,63);
        else if(b.t==Json::Num && b.n>=0 && b.n<9007199254740992. && std::floor(b.n)==b.n)
            s.brands=static_cast<uint64_t>(b.n);
        else throw std::invalid_argument("invalid brand mask");
    }
    if(obs.has("tc2")) s.tc2=number(obs["tc2"],0,1000000000);
    if(obs.has("tc3")) s.tc3=number(obs["tc3"],0,1000000000);
    return s;
}

std::vector<int> traffic(const Game& g,const std::vector<int>& prev,const std::vector<int>& today) {
    std::vector<int> out(g.n);
    for(int p:g.roads) {
        double load=(prev.empty()?0.:prev.at(p))+(today.empty()?0.:today.at(p));
        out[p]=load<g.busy*g.players ? 0 : load<g.jam*g.players ? 1 : 2;
    }
    return out;
}

Paths::Paths(const Game& game,const State& s)
    : g(game), durations(g.n), trees(std::make_unique<Tree[]>(4*g.n)) {
    for(int p=0;p<g.n;++p) durations[p]=g.duration(p,s.traffic);
}
void Paths::build(int target,int mode,Tree& t) const {
    std::lock_guard<std::mutex> guard(locks[target%locks.size()]);
    if(t.ready.load(std::memory_order_relaxed)) return;
    t.dir.assign(g.n,-1);
    t.time.assign(g.n,65535);
    t.time[target]=0;
    // Reverse search. A transition p->v pays the time and fuel of p, not v.
    using Entry=std::pair<int,int>;
    std::priority_queue<Entry,std::vector<Entry>,std::greater<>> open;
    std::vector<int> score(g.n,std::numeric_limits<int>::max());
    score[target]=0;
    open.emplace(0,target);
    while(!open.empty()) {
        auto [base,v]=open.top();
        open.pop();
        if(score[v]!=base) continue;
        for(int d=0;d<6;++d) {
            int p=g.adj[v][d];
            if(p<0) continue;
            int time=durations[p],fuel=g.cost(p);
            int weight=mode==0 ? time*4096+fuel :
                       mode==1 ? fuel*4096+time :
                       mode==2 ? time+fuel : time*4-(g.shop[v]>=0?3:0);
            int next=base+weight;
            if(next>=score[p]) continue;
            score[p]=next;
            t.dir[p]=static_cast<int8_t>((d+3)%6);
            t.time[p]=static_cast<uint16_t>(time+t.time[v]);
            open.emplace(next,p);
        }
    }
    t.ready.store(true,std::memory_order_release);
}

// Supplier trajectories are independent of patrols. Build them first, then
// replay one patrol at a time. Daily brand and serving totals only depend on
// min(visiting patrol count, stock), so chronological allocation is unnecessary.
Result simulate(const Game& g,const State& state,const Plan& plan) {
    Result r;
    const int cars=int(g.starts.size());
    if(state.day<0 || state.day>=int(g.steps.size()) || int(plan.size())!=cars ||
       state.pos.size()!=plan.size() || state.kind.size()!=plan.size() ||
       state.fuel.size()!=plan.size() || state.traffic.size()!=size_t(g.n)) {
        r.error="state or plan size";
        return r;
    }
    const int steps=g.steps[state.day];
    r.pos=state.pos;
    r.fuel=state.fuel;
    r.stays.assign(g.n,0);
    // A short contiguous list of refueler positions per tick avoids clearing
    // a full board x time matrix on every proposal.
    std::array<std::array<uint16_t,64>,257> suppliers;
    int ns=0;
    int visits[64]={};
    for(int kind=1;kind>=0;--kind) {
        for(int i=0;i<cars;++i) {
            if(state.kind[i]!=kind) continue;
            int p=r.pos[i], fuel=kind?g.cap:r.fuel[i], tick=0;
            uint64_t seen=0;
            for(int a:plan[i]) {
                if(a < -steps || a>5) {
                    r.error="bad action";
                    return r;
                }
                const int length=a<0?-a:g.duration(p,state.traffic);
                const int to=a<0?p:g.adj[p][a];
                if(to<0 || tick+length>steps) {
                    r.error="blocked move or excess duration";
                    return r;
                }
                const int end=tick+length;
                do {
                    if(++tick==end && a>=0) {
                        if(!kind && (fuel-=g.cost(p))<0) {
                            r.error="out of fuel";
                            return r;
                        }
                        p=to;
                    }
                    if(g.cells[p]==1) ++r.stays[p];
                    if(kind) {
                        suppliers[tick][ns]=static_cast<uint16_t>(p);
                        continue;
                    }
                    int j=g.shop[p];
                    if(j>=0 && !(seen & (uint64_t(1)<<j))) {
                        seen|=uint64_t(1)<<j;
                        const Spot& shop=g.spots[j];
                        if(visits[j]++<shop.stocks) {
                            ++r.servings;
                            r.brands|=uint64_t(1)<<shop.brand;
                        }
                    }
                    for(int k=0;k<ns;++k) if(suppliers[tick][k]==p) {
                        fuel=g.cap;
                        break;
                    }
                } while(tick<end);
            }
            if(tick!=steps) {
                r.error="short plan";
                return r;
            }
            if(kind) ++ns;
            r.pos[i]=p;
            r.fuel[i]=fuel;
        }
    }
    r.valid=true;
    return r;
}
}
