#include "chain.hpp"
#include <cmath>
#include <cstring>
#include <memory>
#include <numeric>

namespace orbit {
void ChainStats::add(const ChainStats& x){
    stockTrials+=x.stockTrials;stockWins+=x.stockWins;rescued+=x.rescued;iterations+=x.iterations;accepted+=x.accepted;trips+=x.trips;lastBest=std::max(lastBest,x.lastBest);
    for(size_t i=0;i<ops.size();++i){
        ops[i].attempts+=x.ops[i].attempts;ops[i].accepted+=x.ops[i].accepted;
        ops[i].best+=x.ops[i].best;ops[i].nanoseconds+=x.ops[i].nanoseconds;
    }
}
namespace {
using namespace std;
using Clock=chrono::steady_clock;
using Mask=uint64_t;

__extension__ typedef unsigned __int128 Wide;
struct Rng {
    uint64_t s;
    explicit Rng(uint64_t x):s(x*0x9E3779B97F4A7C15ull+0x1234567){}
    uint64_t next(){s+=0x9E3779B97F4A7C15ull;uint64_t z=s;z=(z^(z>>30))*0xBF58476D1CE4E5B9ull;
        z=(z^(z>>27))*0x94D049BB133111EBull;return z^(z>>31);}
    int below(int n){return n>1?int((Wide(next())*unsigned(n))>>64):0;}
    double unit(){return double(next()>>11)*0x1p-53;}
};
// Same meaning as in the day search: go to p, wait there until t. link>=0 is the
// place of that supplier at time t.
struct Stop {
    int16_t p,t=0;
    int8_t mode=0,link=-1;
    bool operator==(const Stop&)const=default;
};
using Route=vector<Stop>;
using Roads=array<uint64_t,16>;
// Travel trees towards one cell, as in Paths but private to a worker. All arc weights are
// small integers, so a ring of buckets replaces the heap.
class Trees {
public:
    struct Grid {
        struct In {int16_t cell;int8_t dir;};
        vector<array<In,6>> in;
        vector<uint8_t> count,fuel,shop;
        explicit Grid(const Game& g):in(g.n),count(g.n),fuel(g.n),shop(g.n){
            for(int v=0;v<g.n;++v){
                fuel[v]=g.cost(v);shop[v]=g.shop[v]>=0;
                for(int d=0;d<6;++d)if(int p=g.adj[v][d];p>=0)in[v][count[v]++]={int16_t(p),int8_t((d+3)%6)};
            }
        }
    };
    struct Tree {vector<int8_t> dir;vector<uint16_t> time;};
    Trees(const Grid& grid,const vector<uint8_t>& duration):grid(grid),duration(duration),trees(4*duration.size()){}
    const int8_t* dirs(int to,int mode=0){return tree(to,mode).dir.data();}
    int dist(int from,int to,int mode=0){int d=tree(to,mode).time[from];return d==65535?1000000:d;}
private:
    const Grid& grid;
    const vector<uint8_t> duration;
    vector<unique_ptr<Tree>> trees;
    const Tree& tree(int to,int mode){
        auto& t=trees[mode*duration.size()+to];
        if(!t){t=make_unique<Tree>();switch(mode){
            case 0:build<0>(to,*t);break;case 1:build<1>(to,*t);break;
            case 2:build<2>(to,*t);break;default:build<3>(to,*t);}}
        return *t;
    }
    template<int Mode> void build(int target,Tree& t)const{
        const int n=duration.size();
        thread_local array<vector<int16_t>,17> ring;
        thread_local vector<uint32_t> key;
        t.dir.assign(n,-1);t.time.assign(n,65535);key.assign(n,~0u);
        t.time[target]=0;key[target]=0;
        for(auto& r:ring)r.clear();
        ring[0].push_back(target);
        int left=1;
        for(uint32_t at=0;left;++at){
            auto& bucket=ring[at%17];
            for(size_t x=0;x<bucket.size();++x){
                int v=bucket[x];--left;
                if(key[v]>>16!=at)continue;
                const auto& in=grid.in[v];
                for(int c=0;c<grid.count[v];++c){
                    int p=in[c].cell,time=duration[p],fuel=grid.fuel[p];
                    // Primary weight in the high half, tie break in the low half.
                    uint32_t w=Mode==0?uint32_t(time)<<16|fuel:Mode==1?uint32_t(fuel)<<16|time:
                        Mode==2?uint32_t(time+fuel)<<16:uint32_t(4*time-3*grid.shop[v])<<16;
                    uint32_t next=key[v]+w;
                    if(next>=key[p])continue;
                    if(key[p]>>16!=next>>16){ring[(next>>16)%17].push_back(p);++left;}
                    key[p]=next;t.dir[p]=in[c].dir;t.time[p]=time+t.time[v];
                }
            }
            bucket.clear();
        }
    }
};
struct Trip {
    int from=-1,fuel0=0;            // inputs
    int pos=0,fuel=0,used=0,extra=0,missed=0,idle=0;
    Mask shops=0;
    Roads touch{};                  // road cells whose speed was read
    vector<pair<uint16_t,uint16_t>> stays;
    vector<uint16_t> cells;         // suppliers only, position per tick
};
struct Day {
    vector<Route> routes;
    vector<Trip> trips;
    vector<int> load;               // ticks per road, every team
    vector<uint8_t> status,duration;// per road, per cell
    shared_ptr<Trees> paths;
    Mask brands=0;
    int servings=0,waste=0;
    double slack=0,gain=0;          // idle share, weighted labels
};

class Chain {
    enum Op {Missing,Extra,Drop,Relocate,Swap,Reverse,Tails,Border,Mode,Supply,Meet,Ruin,Tree,Shift,Relay,Ops};
    const Game& g;
    const State& root;
    const vector<vector<int>>& loads;
    const ChainOptions opt;
    ChainStats& stats;
    Rng rng;
    const int n,m,first,last;
    const Trees::Grid grid;
    vector<int> patrol,supply;
    vector<int> road;
    vector<vector<int>> shopsOf;    // by brand, stocked shops
    vector<int> brandList;
    Mask allBrands=0;
    int busy,jam;
    vector<Day> cur;                // index day-first
    vector<Trip> fresh;             // [day*n+car]
    vector<char> redone;
    struct Undo {int day,road,delta;};
    vector<Undo> loadUndo;
    struct Flip {int day,road;uint8_t old;};
    vector<Flip> flips;
    vector<vector<int>> moved;      // roads with a changed load, per day
    struct Edit {int day,car;Route old;};
    vector<Edit> edits;
    struct Totals {int day;Mask brands;int servings,waste;double slack,gain;};
    vector<array<double,64>> weight;    // per day and label, 1 until a label stays missing
    vector<Totals> dayUndo;
    vector<pair<int,shared_ptr<Trees>>> treeUndo;
    vector<Route> spare;
    double value=0;
    int days()const{return last-first;}
    int horizon(int k)const{return g.steps[first+k];}

    int classify(int total)const{return total<busy?0:total<jam?1:2;}
    static void addStay(Trip& t,int r,int ticks){
        if(!t.stays.empty() && t.stays.back().first==r)t.stays.back().second+=ticks;
        else t.stays.push_back({uint16_t(r),uint16_t(ticks)});
    }
    // Decode one car. Must match simulate(): fuel is paid on arrival, refills
    // happen on every tick shared with a supplier, ticks count for the cell left until the last one.
    template<bool Out=false>
    void walk(int k,int car,const Route& route,int from,int fuel,Trip& T,vector<int>* out=nullptr){
        ++stats.trips;
        const Day& day=cur[k];
        const int H=horizon(k);
        const bool tanker=root.kind[car]!=0;
        const uint8_t* duration=day.duration.data();
        const uint16_t* sup[8];
        int ns=0;
        if(!tanker)for(int j:supply)if(ns<8)sup[ns++]=trip(k,j).cells.data();
        T.from=from;T.fuel0=fuel;T.shops=0;T.touch={};T.stays.clear();T.missed=0;T.idle=0;
        if(tanker){T.cells.resize(H+1);T.cells[0]=from;}
        int pos=from,f=tanker?g.cap:fuel,t=0,done=0;
        auto met=[&](int u){for(int j=0;j<ns;++j)if(sup[j][u]==pos)return true;return false;};
        auto stay=[&](int until){
            if(until<=t)return;
            if constexpr(Out){
                if(!out->empty()&&out->back()<0)out->back()-=until-t;else out->push_back(t-until);
            }
            if(tanker)for(int u=t+1;u<=until;++u)T.cells[u]=pos;
            else {
                if(g.shop[pos]>=0)T.shops|=Mask(1)<<g.shop[pos];
                if(f<g.cap)for(int u=t+1;u<=until;++u)if(met(u)){f=g.cap;break;}
            }
            if(road[pos]>=0)addStay(T,road[pos],until-t);
            t=until;
        };
        for(auto stop:route){
            const Mask shops=T.shops;
            const int arrive=t;
            if(stop.link>=0)stop.p=trip(k,stop.link).cells[min<int>(stop.t,H)];
            if(pos!=stop.p && t<H){
                const int8_t* dir=day.paths->dirs(stop.p,stop.mode);
                while(pos!=stop.p && t<H){
                    int d=dir[pos];
                    if(d<0)break;
                    int dt=duration[pos],cost=tanker?0:g.cost(pos);
                    if(road[pos]>=0)T.touch[road[pos]>>6]|=1ull<<(road[pos]&63);
                    if(t+dt>H)break;
                    if(f<cost){
                        if(g.cap<cost)break;
                        int next=t+1;
                        while(next<=H && !met(next))++next;
                        if(next>H)break;
                        stay(max(t,next+1-dt));
                        if(t+dt>H)break;
                    }
                    if constexpr(Out)out->push_back(d);
                    if(dt>1){
                        if(tanker)for(int u=1;u<dt;++u)T.cells[t+u]=pos;
                        else {
                            if(g.shop[pos]>=0)T.shops|=Mask(1)<<g.shop[pos];
                            for(int u=1;u<dt;++u)if(met(t+u))f=g.cap;
                        }
                        if(road[pos]>=0)addStay(T,road[pos],dt-1);
                    }
                    t+=dt;f-=cost;pos=g.adj[pos][d];
                    if(tanker)T.cells[t]=pos;
                    else {
                        if(g.shop[pos]>=0)T.shops|=Mask(1)<<g.shop[pos];
                        if(met(t))f=g.cap;
                    }
                    if(road[pos]>=0)addStay(T,road[pos],1);
                }
            }
            if(pos!=stop.p)break;
            if(stop.link>=0){
                // Leave as soon as the tank is full, at the latest at the agreed time.
                if(f<g.cap){
                    int u=t+1,until=min<int>(stop.t,H);
                    while(u<until && !met(u))++u;
                    if(u<=until)stay(u);
                    else ++T.missed;
                }
            }else if(stop.t>t)stay(min<int>(stop.t,H));
            if(!tanker && !t && g.shop[pos]>=0)stay(1);
            ++done;
            T.idle+=!tanker && stop.link<0 && (T.shops==shops || t==arrive);
        }
        T.used=t;T.extra=int(route.size())-done;
        stay(H);
        T.pos=pos;T.fuel=f;
    }
    // The trip under evaluation if it was re-decoded, else the current one.
    const Trip& trip(int k,int i)const{return redone[k*n+i]?fresh[k*n+i]:cur[k].trips[i];}

    Route& edit(int k,int i){
        for(auto& e:edits)if(e.day==k && e.car==i)return cur[k].routes[i];
        Route old;
        if(!spare.empty()){old=move(spare.back());spare.pop_back();}
        old=cur[k].routes[i];
        edits.push_back({k,i,move(old)});
        return cur[k].routes[i];
    }
    bool edited(int k,int i)const{
        for(auto& e:edits)if(e.day==k && e.car==i)return true;
        return false;
    }
    static bool cross(const Roads& a,const Roads& b,int w){
        for(int i=0;i<w;++i)if(a[i]&b[i])return true;
        return false;
    }
    void setTree(int k,shared_ptr<Trees> p){
        treeUndo.push_back({k,move(cur[k].paths)});
        cur[k].paths=move(p);
    }
    // Decode what the edits touch, day by day. Leaves cur holding the new roads
    // and day totals; accept() or reject() must follow.
    // With a floor, stop once the days decoded so far lose more than the later ones usually return.
    double evaluate(bool all=false,double floor=-1e18){
        double sum=value;
        const bool prune=floor>-1e17 && covered();
        const int D=days(),W=(int(g.roads.size())+63)/64;
        int lo=D;
        for(auto& e:edits)lo=min(lo,e.day);
        for(auto& t:treeUndo)lo=min(lo,t.first);
        int hi=lo;
        for(auto& e:edits)hi=max(hi,e.day);
        for(auto& t:treeUndo)hi=max(hi,t.first);
        if(all){lo=0;hi=D-1;}
        for(int k=lo;k<D;++k){
            Day& day=cur[k];
            Roads diff{};
            bool slow=false;
            if(k){
                auto recheck=[&](int r){
                    int total=(k>1?cur[k-2].load[r]:prior(r))+cur[k-1].load[r];
                    uint8_t c=classify(total);
                    if(c==day.status[r])return;
                    flips.push_back({k,r,day.status[r]});
                    day.status[r]=c;day.duration[g.roads[r]]=1<<c;
                    diff[r>>6]|=1ull<<(r&63);slow=true;
                };
                if(all)for(int r=0;r<int(g.roads.size());++r)recheck(r);
                else for(int b=1;b<=2 && b<=k;++b)for(int r:moved[k-b])recheck(r);
            }
            bool tree=all;
            for(auto& t:treeUndo)tree|=t.first==k;
            bool any=false,supplies=false,visits=false;
            for(int pass=0;pass<2;++pass)for(int i:pass?patrol:supply){
                const Trip& old=day.trips[i];
                int pos=root.pos[i],fuel=root.fuel[i];
                if(k){const auto& p=trip(k-1,i);pos=p.pos;fuel=p.fuel;}
                bool need=tree || (pass && supplies) || pos!=old.from || (pass && fuel!=old.fuel0) ||
                    (slow && cross(old.touch,diff,W)) || edited(k,i);
                if(!need)continue;
                Trip& T=fresh[k*n+i];
                walk(k,i,day.routes[i],pos,fuel,T);
                redone[k*n+i]=1;any=true;
                if(!pass && T.cells!=old.cells)supplies=true;
                if(T.shops!=old.shops)visits=true;
                if(all || T.stays!=old.stays){
                    for(auto [r,c]:old.stays){day.load[r]-=c;loadUndo.push_back({k,r,c});moved[k].push_back(r);}
                    for(auto [r,c]:T.stays){day.load[r]+=c;loadUndo.push_back({k,r,-int(c)});moved[k].push_back(r);}
                }
            }
            if(any){
                dayUndo.push_back({k,day.brands,day.servings,day.waste,day.slack,day.gain});
                if(visits || all)tally(k);
                day.waste=0;
                int free=0;
                for(int i=0;i<n;++i){
                    auto& T=trip(k,i);
                    day.waste+=2*T.extra+3*T.missed+T.idle;
                    if(!root.kind[i] && !T.extra)free+=horizon(k)-T.used;
                }
                day.slack=double(free)/horizon(k);
                if(prune){
                    auto& u=dayUndo.back();
                    sum+=day.gain-u.gain+opt.serving*(day.servings-u.servings)+opt.slack*(day.slack-u.slack)-.001*(day.waste-u.waste);
                    if(sum+opt.margin<floor)return -1e18;
                }
            }else if(k>=hi && moved[k].empty() && (!k || moved[k-1].empty()))break;
        }
        return total();
    }
    bool covered()const{
        Mask seen=root.brands;
        for(auto& d:cur)seen|=d.brands;
        return !(allBrands&~seen);
    }
    int prior(int r)const{return root.prev.empty()?0:root.prev[g.roads[r]];}
    void tally(int k){
        int count[64]={};
        Day& day=cur[k];
        day.brands=0;day.servings=0;
        for(int i:patrol)for(Mask x=trip(k,i).shops;x;x&=x-1){
            int j=countr_zero(x);
            if(++count[j]<=g.spots[j].stocks){++day.servings;day.brands|=Mask(1)<<g.spots[j].brand;}
        }
        reweigh(k);
    }
    void reweigh(int k){
        double sum=0;
        for(Mask x=cur[k].brands;x;x&=x-1)sum+=weight[k][countr_zero(x)];
        cur[k].gain=sum;
    }
    // Labels a day keeps missing gain weight, the rest drift back to 1.
    void learn(){
        for(int k=0;k<days();++k){
            Mask miss=allBrands&~cur[k].brands;
            for(Mask x=allBrands;x;x&=x-1){
                int b=countr_zero(x);
                double& w=weight[k][b];
                w=1+(w-1)*.98;
                if(miss>>b&1)w=min(3.,w+opt.learn);
            }
            reweigh(k);
        }
    }
    double total()const{
        Mask seen=root.brands;
        int three=0,waste=0;
        double slack=0,two=0;
        for(auto& d:cur){seen|=d.brands;two+=d.gain;three+=d.servings;waste+=d.waste;slack+=d.slack;}
        // TC1 leads. Losing one brand for the match costs more than any move can win back in TC2.
        return 20.*popcount(seen)+two+opt.serving*three+opt.slack*slack-.001*waste;
    }
    void clear(){
        for(auto& u:loadUndo)moved[u.day].clear();
        loadUndo.clear();flips.clear();dayUndo.clear();treeUndo.clear();
        for(auto& e:edits){spare.push_back(move(e.old));}
        edits.clear();
        fill(redone.begin(),redone.end(),0);
    }
    void accept(){
        // Visits past the first one the car could not finish are dead weight.
        for(size_t x=0;x<redone.size();++x)if(redone[x] && fresh[x].extra>1){
            auto& r=cur[x/n].routes[x%n];
            r.resize(r.size()-fresh[x].extra+1,Stop{0});
            cur[x/n].waste-=2*(fresh[x].extra-1);
            fresh[x].extra=1;
        }
        for(size_t x=0;x<redone.size();++x)if(redone[x])swap(cur[x/n].trips[x%n],fresh[x]);
        clear();
    }
    void reject(){
        for(auto& u:loadUndo)cur[u.day].load[u.road]+=u.delta;
        for(auto it=flips.rbegin();it!=flips.rend();++it){
            cur[it->day].status[it->road]=it->old;
            cur[it->day].duration[g.roads[it->road]]=1<<it->old;
        }
        for(auto& u:dayUndo){auto& d=cur[u.day];d.brands=u.brands;d.servings=u.servings;d.waste=u.waste;d.slack=u.slack;d.gain=u.gain;}
        for(auto it=treeUndo.rbegin();it!=treeUndo.rend();++it)cur[it->first].paths=move(it->second);
        for(auto& e:edits)swap(cur[e.day].routes[e.car],e.old);
        clear();
    }

    // ---- moves ----
    int pick(const vector<int>& a){return a[rng.below(a.size())];}
    int randomMode(){return rng.below(5)?0:1+rng.below(3);}
    int cellOf(int k,const Stop& s)const{return s.link>=0?cur[k].trips[s.link].cells[min<int>(s.t,horizon(k))]:s.p;}
    int startOf(int k,int i)const{return cur[k].trips[i].from;}
    // Cheapest place for a visit, by travel time on the current trees, with noise.
    double place(int k,int i,int p,int& at){
        const auto& r=cur[k].routes[i];
        auto& paths=*cur[k].paths;
        double best=1e9;
        int a=startOf(k,i),ap=paths.dist(a,p);
        for(int q=0;q<=int(r.size());++q){
            double c=ap;
            if(q<int(r.size())){
                int b=cellOf(k,r[q]);
                c+=paths.dist(p,b)-paths.dist(a,b);
                a=b;ap=paths.dist(b,p);
            }
            c+=1+rng.below(4);
            if(c<best){best=c;at=q;}
        }
        return best;
    }
    int putCar=0,putAt=0;           // where insertNear put the last visit
    bool insertNear(int k,int shop,int only=-1){
        int p=g.spots[shop].pos,car=-1,at=0;
        double best=1e9;
        for(int i:patrol){
            if(only>=0 && i!=only)continue;
            int q=0;
            double c=place(k,i,p,q)*(.6+.8*rng.unit());
            if(c<best){best=c;car=i;at=q;}
        }
        if(car<0 || cur[k].routes[car].size()>=24)return false;
        putCar=car;putAt=at;
        auto& r=edit(k,car);
        r.insert(r.begin()+at,Stop{int16_t(p),0,int8_t(randomMode())});
        return true;
    }
    // Remove a visit whose brand the day keeps without it, or any visit.
    void dropOne(int k,int i,bool safe){
        auto& r0=cur[k].routes[i];
        if(r0.empty())return;
        int c=rng.below(r0.size());
        if(safe)for(int tries=0;tries<4;++tries){
            int id=r0[c].link>=0?-1:g.shop[r0[c].p];
            if(id<0)break;
            int others=0;
            for(int j:patrol)for(int s:shopsOf[g.spots[id].brand])
                others+=(cur[k].trips[j].shops>>s&1) && (j!=i || s!=id);
            if(others)break;
            c=rng.below(r0.size());
        }
        auto& r=edit(k,i);
        r.erase(r.begin()+c);
    }
    bool addMissing(int k,bool eject){
        Mask miss=allBrands&~cur[k].brands;
        if(!miss)return false;
        int x=rng.below(popcount(miss));
        while(x--)miss&=miss-1;
        auto& s=shopsOf[countr_zero(miss)];
        size_t before=edits.size();
        if(!insertNear(k,s[rng.below(s.size())]))return false;
        if(eject && edits.size()>before){
            int car=edits.back().car;
            for(int c=1+rng.below(2);c--;)dropOne(k,car,true);
        }
        return true;
    }
    int randomDay(){return rng.below(days());}
    vector<uint16_t> trace(int k,int car){
        // Positions per tick of the current trip.
        vector<int> acts;Trip T;
        const auto& old=cur[k].trips[car];
        walk<true>(k,car,cur[k].routes[car],old.from,old.fuel0,T,&acts);
        vector<uint16_t> c(horizon(k)+1);
        int p=old.from,t=0;c[0]=p;
        for(int a:acts){
            int dt=a<0?-a:cur[k].duration[p];
            for(int u=1;u<=dt;++u)c[++t]=p;
            if(a>=0)c[t]=p=g.adj[p][a];
        }
        return c;
    }
    static int slot(const Route& r,int t,int H){
        return min<int>(r.size(),(int(r.size())+1)*t/(H+1));
    }
    void meet(int k){
        // Put the supplier on a cell of a patrol's own trajectory at the same time.
        int i=pick(patrol),j=pick(supply),H=horizon(k);
        auto c=trace(k,i);
        int t=1+rng.below(H);
        if(rng.below(3)==0){
            // Prefer the moment the car runs dry: the start of its longest wait.
            int best=0,len=0;
            for(int a=0;a<=H;){int b=a;while(b<H && c[b+1]==c[a])++b;if(b-a>len){len=b-a;best=a;}a=b+1;}
            t=max(1,best);
        }
        int p=c[t];
        auto& sr=edit(k,j);
        if(rng.below(3)==0)sr.clear();
        else if(!sr.empty() && rng.below(2))sr.erase(sr.begin()+rng.below(sr.size()));
        auto at=find_if(sr.begin(),sr.end(),[&](auto& s){return s.t>t;});
        sr.insert(at,Stop{int16_t(p),int16_t(t),0,-1});
        if(rng.below(2)){
            auto& r=edit(k,i);
            if(rng.below(2))erase_if(r,[&](auto& s){return s.link==j;});
            r.insert(r.begin()+slot(r,t,H),Stop{int16_t(p),int16_t(t),0,int8_t(j)});
        }
    }
    void tweakSupply(int k){
        int j=pick(supply),H=horizon(k);
        auto& r=edit(k,j);
        int c=rng.below(5);
        if(r.empty() || c==0){
            int i=pick(patrol),p=rng.below(2)?cur[k].trips[i].pos:g.spots[rng.below(m)].pos;
            r.insert(r.begin()+rng.below(r.size()+1),Stop{int16_t(p),int16_t(rng.below(H+1)),0,-1});
        }else if(c==1)r.erase(r.begin()+rng.below(r.size()));
        else if(c==2){
            // Wait tonight where a patrol sleeps.
            int i=pick(patrol);
            r.push_back(Stop{int16_t(cur[k].trips[i].pos),int16_t(H),0,-1});
        }else{
            auto& s=r[rng.below(r.size())];
            if(c==3)s.t=clamp<int>(s.t+rng.below(17)-8,0,H);
            else s.p=rng.below(2)?cur[k].trips[pick(patrol)].pos:g.spots[rng.below(m)].pos;
        }
        if(c<3 && rng.below(3)==0){
            int i=pick(patrol),t=1+rng.below(H);
            auto& q=edit(k,i);
            q.insert(q.begin()+slot(q,t,H),Stop{0,int16_t(t),0,int8_t(j)});
        }
    }
    // Move one meeting in time or place and keep every car that was booked on it.
    bool shift(int k){
        int j=pick(supply),H=horizon(k);
        auto& r0=cur[k].routes[j];
        int c=-1,seen=0;
        for(int q=0;q<int(r0.size());++q)if(r0[q].t>0 && rng.below(++seen)==0)c=q;
        if(c<0)return false;
        auto& r=edit(k,j);
        const int old=r[c].t;
        const int before=c?r[c-1].t:0;
        int next=H;
        for(int q=c+1;q<int(r.size());++q)if(r[q].t>0){next=r[q].t;break;}
        int kind=rng.below(3);
        if(kind)r[c].t=clamp(old+rng.below(13)-6,min(before+1,H),max(min(before+1,H),next));
        if(kind!=1){
            if(rng.below(3)){
                int p=g.adj[r[c].p][rng.below(6)];
                if(p>=0)r[c].p=p;
            }else r[c].p=trace(k,pick(patrol))[r[c].t];
        }
        for(int i:patrol){
            bool booked=false;
            for(auto& s:cur[k].routes[i])booked|=s.link==j && s.t==old;
            if(!booked || r[c].t==old)continue;
            for(auto& s:edit(k,i))if(s.link==j && s.t==old)s.t=cur[k].routes[j][c].t;
        }
        return true;
    }
    void ruin(int k){
        int i=pick(patrol),j=pick(patrol);
        // Take a string of visits from two cars, then put missing brands back where they are cheapest.
        for(int c:{i,j}){
            auto& r0=cur[k].routes[c];
            if(r0.empty())continue;
            int len=1+rng.below(min<int>(4,r0.size())),at=rng.below(int(r0.size())-len+1);
            auto& r=edit(k,c);
            r.erase(r.begin()+at,r.begin()+at+len);
            if(i==j)break;
        }
        refill(k,i,j);
    }
    // Put every label the edited day lost back at its cheapest place, in random order.
    void refill(int d,int i,int j){
        Mask have=0;
        for(int c:patrol){
            if(edited(d,c)){for(auto& s:cur[d].routes[c])if(s.link<0 && g.shop[s.p]>=0)have|=Mask(1)<<g.spots[g.shop[s.p]].brand;}
            else for(Mask x=cur[d].trips[c].shops;x;x&=x-1)have|=Mask(1)<<g.spots[countr_zero(x)].brand;
        }
        Mask miss=allBrands&~have;
        int left=popcount(miss);
        while(left){
            int x=rng.below(left);
            Mask z=miss;
            while(x--)z&=z-1;
            int b=countr_zero(z);
            miss&=~(Mask(1)<<b);--left;
            auto& s=shopsOf[b];
            insertNear(d,s[rng.below(s.size())],rng.below(4)?-1:(rng.below(2)?i:j));
        }
    }
    // Visit a missing label first, take out the visits around it, then place those again.
    bool force(){
        int sum=0,k=0;
        for(auto& d:cur)sum+=popcount(allBrands&~d.brands);
        if(!sum)return false;
        int x=rng.below(sum);
        for(;;++k){int c=popcount(allBrands&~cur[k].brands);if(x<c)break;x-=c;}
        Mask miss=allBrands&~cur[k].brands;
        while(x--)miss&=miss-1;
        auto& s=shopsOf[countr_zero(miss)];
        if(!insertNear(k,s[rng.below(s.size())]))return false;
        const int car=putCar;
        auto& r=edit(k,car);
        int len=1+rng.below(3),from=putAt+1,back=rng.below(len+1);
        int hi=min<int>(r.size(),from+len-back);
        r.erase(r.begin()+from,r.begin()+max(from,hi));
        int lo=max(0,putAt-back);
        r.erase(r.begin()+lo,r.begin()+putAt);
        refill(k,car,pick(patrol));
        return true;
    }
    #include "relay.inc"
    bool alter(int op){
        int k=randomDay(),i=pick(patrol),j=pick(patrol);
        auto& r=cur[k].routes[i];
        switch(op){
        case Missing:{
            // Every absent (day, brand) pair is equally likely.
            int sum=0;
            for(auto& d:cur)sum+=popcount(allBrands&~d.brands);
            if(!sum)return false;
            int x=rng.below(sum);
            for(k=0;;++k){int c=popcount(allBrands&~cur[k].brands);if(x<c)break;x-=c;}
            return addMissing(k,rng.below(2));
        }
        case Extra:{
            int id=rng.below(m);
            for(int c=0;c<3 && (!g.spots[id].stocks || (cur[k].trips[i].shops>>id&1));++c)id=rng.below(m);
            if(!insertNear(k,id,rng.below(2)?i:-1))return false;
            if(rng.below(3)==0)dropOne(k,edits.back().car,true);
            return true;
        }
        case Drop:
            if(r.empty())return false;
            dropOne(k,i,rng.below(2));return true;
        case Relocate:{
            if(r.empty())return false;
            auto& a=edit(k,i);
            int q=rng.below(a.size());
            Stop s=a[q];a.erase(a.begin()+q);
            if(s.link<0 && g.shop[s.p]>=0 && rng.below(3))return insertNear(k,g.shop[s.p],rng.below(3)?-1:i);
            auto& b=edit(k,j);
            b.insert(b.begin()+rng.below(b.size()+1),s);
            return true;
        }
        case Swap:{
            if(r.empty() || cur[k].routes[j].empty())return false;
            auto& a=edit(k,i);
            if(i==j){swap(a[rng.below(a.size())],a[rng.below(a.size())]);return true;}
            auto& b=edit(k,j);
            swap(cur[k].routes[i][rng.below(cur[k].routes[i].size())],b[rng.below(b.size())]);
            return true;
        }
        case Reverse:{
            if(r.size()<2)return false;
            auto& a=edit(k,i);
            int x=rng.below(a.size()),y=rng.below(a.size());
            if(x>y)swap(x,y);
            reverse(a.begin()+x,a.begin()+y+1);
            return x!=y;
        }
        case Tails:{
            if(i==j)return false;
            // Exchange the rest of the day, and usually every later day as well:
            // each car then inherits the future that starts where it now ends.
            edit(k,i);edit(k,j);
            auto& a=cur[k].routes[i];auto& b=cur[k].routes[j];
            int x=rng.below(a.size()+1),y=a.empty()||b.empty()||rng.below(3)==0?rng.below(b.size()+1):
                min<int>(b.size(),max(0,int(x*b.size()/a.size())+rng.below(3)-1));
            Route ta(a.begin()+x,a.end()),tb(b.begin()+y,b.end());
            a.resize(x,Stop{0});b.resize(y,Stop{0});
            a.insert(a.end(),tb.begin(),tb.end());b.insert(b.end(),ta.begin(),ta.end());
            if(rng.below(4))for(int d=k+1;d<days();++d){
                edit(d,i);edit(d,j);
                swap(cur[d].routes[i],cur[d].routes[j]);
            }
            return true;
        }
        case Border:{
            if(days()<2)return false;
            k=rng.below(days()-1);
            int c=rng.below(3);
            if(c==0){
                // Do tomorrow's first visit today.
                if(cur[k+1].routes[i].empty())return false;
                auto& b=edit(k+1,i);
                Stop s=b.front();b.erase(b.begin());
                if(s.link>=0)return true;
                s.t=0;edit(k,i).push_back(s);
            }else if(c==1){
                if(cur[k].routes[i].empty())return false;
                auto& a=edit(k,i);
                Stop s=a.back();a.pop_back();
                if(s.link>=0)return true;
                s.t=0;auto& b=edit(k+1,i);b.insert(b.begin(),s);
            }else{
                // Spend the evening on the way to tomorrow's first visit.
                if(cur[k+1].routes[i].empty())return false;
                Stop s=cur[k+1].routes[i].front();
                if(s.link>=0)return false;
                s.t=0;
                auto& a=edit(k,i);
                if(!a.empty() && rng.below(2))a.pop_back();
                a.push_back(s);
            }
            return true;
        }
        case Mode:{
            if(rng.below(8)==0){
                int c=rng.below(n);
                if(cur[k].routes[c].empty())return false;
                auto& a=edit(k,c);
                a[rng.below(a.size())].mode=rng.below(4);
                return true;
            }
            if(r.empty())return false;
            auto& a=edit(k,i);
            a[rng.below(a.size())].mode=rng.below(4);
            return true;
        }
        case Supply:if(supply.empty())return false;tweakSupply(k);return true;
        case Meet:if(supply.empty())return false;meet(k);return true;
        case Relay:return relay();
        case Ruin:if(rng.below(100)<opt.force)return force();ruin(k);return true;
        case Shift:return !supply.empty() && shift(k);
        case Tree:{
            if(!k)return false;
            setTree(k,make_shared<Trees>(grid,cur[k].duration));
            return true;
        }
        }
        return false;
    }
    // Cells per tick of an executed plan.
    vector<vector<int>> traceCells(int day,const State& s,const Plan& p)const{
        int H=g.steps[day];
        vector<vector<int>> c(n,vector<int>(H+1));
        for(int i=0;i<n;++i){
            int t=0,pos=s.pos[i];
            c[i][0]=pos;
            for(int a:p[i]){
                int dt=a<0?-a:g.duration(pos,s.traffic);
                if(t+dt>H)return {};
                for(int u=1;u<dt;++u)c[i][++t]=pos;
                if(a>=0)pos=g.adj[pos][a];
                c[i][++t]=pos;
            }
            if(t!=H)return {};
        }
        return c;
    }
    // Visits, meetings and the last cell. Paths are chosen again, so timing can change.
    vector<Route> import(const vector<vector<int>>& c)const{
        int H=int(c[0].size())-1;
        vector<Route> x(n);
        for(int t=1;t<=H;++t)for(int i:patrol){
            int pos=c[i][t];
            if(g.shop[pos]>=0 && (t==1 || pos!=c[i][t-1]))x[i].push_back({int16_t(pos)});
            for(int j:supply)if(pos==c[j][t] && (t==1 || c[i][t-1]!=c[j][t-1])){
                x[i].push_back({int16_t(pos),int16_t(t),0,int8_t(j)});
                x[j].push_back({int16_t(pos),int16_t(t)});
                break;
            }
        }
        for(int i=0;i<n;++i)x[i].push_back({int16_t(c[i].back())});
        return x;
    }
    // The same trajectory cell by cell: waits become timed stops, and a leg no tree
    // reproduces is cut at way points.
    Route exact(const Day& d,const vector<int>& c)const{
        struct Run {int cell,in,out;};
        vector<Run> run;
        int H=int(c.size())-1;
        for(int t=0;t<=H;){
            int u=t;
            while(u<H && c[u+1]==c[t])++u;
            // The tick after u is the arrival at the next cell.
            run.push_back({c[t],t,u==H?H:u+1-d.duration[c[t]]});
            t=u+1;
        }
        Route x;
        Mask seen=0;
        int at=0,last=int(run.size())-1;
        auto same=[&](int a,int b,int mode){
            const int8_t* dir=d.paths->dirs(run[b].cell,mode);
            int p=run[a].cell;
            for(int q=a;q<b;++q){
                int z=dir[p];
                if(z<0 || (p=g.adj[p][z])!=run[q+1].cell)return false;
            }
            return true;
        };
        for(int e=0;e<=last;++e){
            int id=g.shop[run[e].cell];
            bool visit=e && id>=0 && !(seen>>id&1),wait=run[e].out>run[e].in;
            if(id>=0)seen|=Mask(1)<<id;
            if(!visit && !wait && e!=last)continue;
            while(at<e){
                int to=e,mode=-1;
                for(;;to=at+(to-at)/2){
                    for(int z=0;z<4 && mode<0;++z)if(same(at,to,z))mode=z;
                    if(mode>=0 || to==at+1)break;
                }
                x.push_back({int16_t(run[to].cell),0,int8_t(max(0,mode))});
                at=to;
            }
            if(wait && e!=last){
                if(!e)x.push_back({int16_t(run[0].cell)});
                x.back().t=run[e].out;
            }
        }
        if(x.empty())x.push_back({int16_t(c.back()),int16_t(H)});
        return x;
    }
public:
    Chain(const Game& g,const State& root,const vector<vector<int>>& loads,uint64_t seed,const ChainOptions& o,ChainStats& st)
        :g(g),root(root),loads(loads),opt(o),stats(st),rng(seed),n(root.pos.size()),m(g.spots.size()),
         first(root.day),last(g.steps.size()),grid(g),road(g.n,-1),shopsOf(64){
        for(int i=0;i<n;++i)(root.kind[i]?supply:patrol).push_back(i);
        for(size_t r=0;r<g.roads.size();++r)road[g.roads[r]]=r;
        for(int j=0;j<m;++j)if(g.spots[j].stocks>0){
            shopsOf[g.spots[j].brand].push_back(j);allBrands|=Mask(1)<<g.spots[j].brand;
        }
        busy=int(ceil(g.busy*g.players));jam=int(ceil(g.jam*g.players));
        fresh.resize(days()*n);redone.assign(days()*n,0);moved.resize(days());
        weight.resize(days());
        for(auto& w:weight)w.fill(1);
    }
    bool usable()const{return !patrol.empty() && allBrands && supply.size()<=8 && g.roads.size()<=1024;}
    bool load(const vector<Plan>& plans){
        if(int(plans.size())!=days())return false;
        cur.assign(days(),{});
        State s=root;
        for(int k=0;k<days();++k){
            auto r=simulate(g,s,plans[k]);
            if(!r.valid)return false;
            Day& d=cur[k];
            auto c=traceCells(s.day,s,plans[k]);
            if(c.empty())return false;
            d.trips.resize(n);
            d.duration.resize(g.n);
            for(int p=0;p<g.n;++p)d.duration[p]=g.duration(p,s.traffic);
            d.paths=make_shared<Trees>(grid,d.duration);
            for(int p:g.roads){d.status.push_back(s.traffic[p]);d.load.push_back(loads[s.day][p]);}
            d.routes=import(c);
            // Prefer the short encoding when it reproduces the trajectory.
            for(int pass=0;pass<2;++pass)for(int i:pass?patrol:supply){
                Trip& T=d.trips[i];
                vector<int> acts;
                walk<true>(k,i,d.routes[i],s.pos[i],s.fuel[i],T,&acts);
                if(acts!=plans[k][i])d.routes[i]=exact(d,c[i]);
                walk(k,i,d.routes[i],s.pos[i],s.fuel[i],T);
#ifdef ORBIT_CHECK_SEARCH
                if(T.pos!=r.pos[i] || (pass && T.fuel!=r.fuel[i]))throw logic_error("chain import mismatch");
#endif
            }
            for(auto& T:d.trips){T.stays.clear();T.from=-1;}
            s=stepWindow(g,s,r,loads[s.day]);
        }
        evaluate(true);
        accept();value=total();
#ifdef ORBIT_CHECK_SEARCH
        if(score()!=tuple{popcount(s.brands),s.tc2,s.tc3})throw logic_error("chain import score mismatch");
#endif
        return true;
    }
    struct Snapshot {vector<vector<Route>> routes;vector<shared_ptr<Trees>> trees;double value=-1e18;tuple<int,int,int> score{-1,-1,-1};};
    tuple<int,int,int> score()const{
        Mask seen=root.brands;int two=root.tc2,three=root.tc3;
        for(auto& d:cur){seen|=d.brands;two+=popcount(d.brands);three+=d.servings;}
        return {popcount(seen),two,three};
    }
    void save(Snapshot& s)const{
        s.routes.resize(days());s.trees.resize(days());
        for(int k=0;k<days();++k){s.routes[k]=cur[k].routes;s.trees[k]=cur[k].paths;}
        s.value=value;s.score=score();
    }
    void restore(const Snapshot& s){
        for(int k=0;k<days();++k){cur[k].routes=s.routes[k];cur[k].paths=s.trees[k];}
        evaluate(true);
        accept();value=total();
#ifdef ORBIT_CHECK_SEARCH
        if(score()!=s.score)throw logic_error("chain restore mismatch");
#endif
    }
    void check(){
        // A full decode must reproduce the incremental one.
        for(int k=1;k<days();++k)for(size_t r=0;r<g.roads.size();++r)
            if(classify((k>1?cur[k-2].load[r]:prior(r))+cur[k-1].load[r])!=cur[k].status[r])throw logic_error("chain traffic mismatch");
        auto before=score();double v=value;
        double again=evaluate(true);
        if(before!=score() || abs(again-v)>1e-6)throw logic_error("chain evaluation mismatch");
        accept();
    }
    #include "stock.inc"
    ChainResult run(Clock::time_point until){
        const double base[Ops]={24,10,4,10,6,3,6,10,6,8,8,opt.ruin,.05,6};
        Snapshot best;
        save(best);
        auto begin=Clock::now();
        const auto finish=until;
        if(opt.stock && until-begin>chrono::milliseconds(20))
            until-=min(chrono::duration_cast<Clock::duration>(chrono::milliseconds(40)),(until-begin)/40);
        const double span=max(1e-6,chrono::duration<double>(until-begin).count());
        const int cycles=opt.cycles?opt.cycles:clamp(int(span/1.5),1,4);
        int epoch=0;
        double temperature=opt.hot,progress=0;
        auto stamp=begin;
        for(uint64_t iter=0;;++iter){
            if(iter%16==0){
                stamp=Clock::now();
                progress=chrono::duration<double>(stamp-begin).count()/span;
                if(progress>=1)break;
                double phase=progress*cycles;
                if(int(phase)>epoch){
                    epoch=phase;restore(best);
                    // Paths for the roads as they are now.
                    for(int k=1;k<days();++k){
                        setTree(k,make_shared<Trees>(grid,cur[k].duration));
                        double next=evaluate();
                        if(next>=value-1e-9){accept();value=total();}else reject();
                    }
                }
                // Later cycles start cooler.
                double hot=opt.hot*pow(.75,epoch);
                temperature=hot*pow(opt.cold/hot,phase-floor(phase));
                if(opt.learn>0 && iter%1024==0){learn();value=total();}
#ifdef ORBIT_CHECK_SEARCH
                if(iter%512==0)check();
#endif
            }
            double sum=0;
            for(double w:base)sum+=w;
            double x=rng.unit()*sum;
            int op=0;
            while(op+1<Ops && (x-=base[op])>=0)++op;
            if(opt.relay && op==Ruin && rng.below(2))op=Relay;
            auto& st=stats.ops[op];
            ++st.attempts;++stats.iterations;
            if(!alter(op)){reject();continue;}
            if((op==Relocate||op==Swap||op==Extra) && rng.below(8)==0)alter(Reverse);
            // Metropolis rule with the random threshold drawn first.
            const double floor=value+temperature*log(max(1e-300,rng.unit()));
            double next=evaluate(false,op==Relay?-1e18:floor);
            double gain=next-value;
            if(next>=floor){
                accept();value=total();
                ++st.accepted;++stats.accepted;
                if((opt.relay || gain!=0) && score()>best.score){
                    save(best);++st.best;stats.lastBest=progress;
                }
            }else{
                // A valid terminal record may be worse under the guide. Only
                // save a complete evaluation, never a prefix pruned by floor.
                if(opt.relay && next>-1e17 && score()>best.score){
                    double previous=value;value=next;save(best);value=previous;
                    ++stats.rescued;++st.best;stats.lastBest=progress;
                }
                reject();
            }
        }
        restore(best);
        if(opt.stock && Clock::now()<finish){
            stockPass(finish);
#ifdef ORBIT_CHECK_SEARCH
            check();
            if(score()<best.score)throw logic_error("stock pass regression");
#endif
        }
        ChainResult out;
        tie(out.tc1,out.tc2,out.tc3)=score();
        for(int k=0;k<days();++k){
            Plan p(n);
            for(int i=0;i<n;++i){Trip T;walk<true>(k,i,cur[k].routes[i],cur[k].trips[i].from,cur[k].trips[i].fuel0,T,&p[i]);}
            out.actions.push_back(std::move(p));
        }
        return out;
    }
};
}
ChainResult chainSearch(const Game& g,const State& root,const vector<vector<int>>& loads,const vector<Plan>& start,
        uint64_t seed,Clock::time_point until,const ChainOptions& opt,ChainStats& stats){
    if(root.day>=int(g.steps.size()))return {};
    Chain c(g,root,loads,seed,opt,stats);
    if(!c.usable() || !c.load(start))return {};
    return c.run(until);
}
}
