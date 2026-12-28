namespace {
// Lower price for K representative labels using a minimum forest.
// A day after the first may begin with up to n free labels.
int fuelCeiling(const Game& g){
    int n=g.starts.size(),D=g.steps.size();
    vector<tuple<int,int,int>> edges;
    uint64_t brands=0;
    for(auto x:g.spots)if(x.stocks){
        brands|=1ULL<<x.brand;
        for(int u:g.starts)edges.emplace_back(g.fuelDist(u,x.pos),64,x.brand);
        for(auto y:g.spots)if(y.stocks && x.brand!=y.brand)
            edges.emplace_back(g.fuelDist(x.pos,y.pos),x.brand,y.brand);
    }
    sort(edges.begin(),edges.end());
    int B=popcount(brands);
    vector<int> prices;
    for(int d=0;d<D;d++){
        int count=d?min(B,n):0;
        prices.insert(prices.end(),count,0);
        int parent[65];iota(parent,parent+65,0);
        auto get=[&](int u){while(u!=parent[u])u=parent[u];return u;};
        for(auto [w,i,j]:edges){
            if(count==B)break;
            if(d && i==64)continue;
            int a=get(i),b=get(j);
            if(a!=b){parent[a]=b;prices.push_back(w);++count;}
        }
    }
    sort(prices.begin(),prices.end());
    int cost=0,k=0;
    for(int w:prices){cost+=w;if(cost>n*g.cap)break;++k;}
    return k;
}
struct FleetTrial {
    Score key{-1,-1,-1};
    Chain path;
};
struct FleetEntry {
    vector<int> kind;
    FleetTrial best;
    Score rank{-1,-1,-1};
    string id()const{string r;for(int v:kind)r+=char('0'+v);return r;}
};
}
vector<int> Planner::selectV2(Time until){
    const auto start=Clock::now();
    const auto& g=game;
    const int n=g.starts.size(),D=g.steps.size(),W=pool.size();
    vector<int> fallback(n);fallback[0]=1;
    if(seconds(until)<.5)return fallback;
    // Local seed stream, consume as many planner draws as complete legacy halving.
    auto copy=rng;
    mt19937_64 stream(copy() ^ 0xd93b07a6c452183fULL);
    int legacy=1+n+n*(n-1)/2;
    while(legacy>1){rng();legacy=(legacy+1)/2;}
    auto at=[&](int pct){return start+(until-start)*pct/100;};
    auto initial=[&](const vector<int>& fleet){
        State s;s.pos=g.starts;s.kind=fleet;s.fuel.assign(n,g.cap);
        s.traffic.assign(g.n,0);s.prev=s.traffic;return s;
    };
    const int cap=fuelCeiling(g);
    cerr<<"fv2 begin workers="<<W<<" cap0="<<cap<<" days="<<D<<'\n';
    vector<FleetEntry> all;
    auto add=[&](int i,int j){
        FleetEntry f;f.kind.assign(n,0);
        if(i>=0)f.kind[i]=1;
        if(j>=0)f.kind[j]=1;
        all.push_back(move(f));
    };
    for(int i=0;i<n;i++)add(i,-1);
    add(-1,-1);
    for(int i=0;i<n;i++)for(int j=i+1;j<n;j++)add(i,j);
    vector<int> ids(all.size());iota(ids.begin(),ids.end(),0);
    // Shared prior, independent of trial order. Reactive opponents are used only in F4.
    vector<Load> loads(D,Load(g.n));
    if(g.players>1 && seconds(at(3))>.01){
        vector<Load> rival(g.players-1,Load(g.n));
        auto salt=stream();
        pool.run(g.players-1,[&](int j){
            auto s=initial(all[(salt+j)%n].kind);
            auto t=slice(at(3),1./(1+(g.players-2-j)/W));
            auto a=search(g,s,salt+j,j%8,t,{},{},opt.local);
            auto r=simulate(g,s,a.best);
            if(r.valid)rival[j]=move(r.stays);
        });
        for(auto& r:rival)for(int c:g.roads)loads[0][c]+=r[c];
        for(int d=1;d<D;d++)for(int c:g.roads)
            loads[d][c]=lround(double(loads[0][c])*g.steps[d]/g.steps[0]);
    }
    auto daily=[&](int i,uint64_t salt,int profile,Time end){
        auto s=initial(all[i].kind);FleetTrial z;
        for(int d=0;d<D;d++){
            if(seconds(end)<.0003)return FleetTrial{};
            auto a=search(g,s,salt+101*d,profile,slice(end,1./(D-d)),{},{},opt.local);
            auto r=simulate(g,s,a.best);
            if(!r.valid)throw logic_error("fleet daily replay");
            z.path.push_back(move(a.best));s=advanceDay(g,s,r,loads[d]);
        }
        z.key=score(s);return z;
    };
    auto rank=[&]{stable_sort(ids.begin(),ids.end(),[&](int i,int j){
        return all[i].rank>all[j].rank;
    });};
    // Lanes of equal wall time, no long jobs for remainders. Commit complete blocks only.
    auto block=[&](string phase,Time end,int reps,auto run){
        int k=ids.size(),jobs=k*reps;
        vector<FleetTrial> trials(jobs);
        auto salt=stream();
        for(int b=0;b<jobs;b+=W){
            if(seconds(end)<.001)return false;
            auto limit=slice(end,1./((jobs-b+W-1)/W));
            pool.run(min(W,jobs-b),[&](int j){
                int h=b+j;
                trials[h]=run(ids[h%k],salt+100003*(h/k),h/k,limit);
            });
        }
        for(auto& z:trials)if(int(z.path.size())!=D)return false;
        for(int h=0;h<jobs;h++){
            auto& f=all[ids[h%k]];
            if(trials[h].key>f.best.key)f.best=move(trials[h]);
            f.rank=f.best.key;
        }
        rank();
        for(int i:ids){
            auto [a,b,c]=all[i].rank;
            cerr<<"fv2 "<<phase<<" "<<all[i].id()<<" "<<a<<" "<<b<<" "<<c<<" reps="<<reps<<'\n';
        }
        return true;
    };
    auto finish=[&](int i,string phase){
        cerr<<"fv2 answer "<<all[i].id()<<" phase="<<phase<<" elapsed="<<-seconds(start)<<'\n';
        return all[i].kind;
    };
    if(!block("screen",at(8),1,daily))return finish(0,"fallback");
    int pairs=0,keep=n<=4?1:n<=5?2:3;
    // Preserve all single suppliers. The fuel ceiling never excludes a competitive no-truck trial.
    auto lead=all[ids.front()].rank;
    uint64_t full=0;
    for(auto x:g.spots)if(x.stocks)full|=1ULL<<x.brand;
    // A predicted leader is not a proof of dominance under unknown traffic.
    bool deprioritizeZero=get<0>(lead)==popcount(full) && cap<get<1>(lead);
    cerr<<"fv2 zero_heuristic="<<deprioritizeZero<<'\n';
    ids.erase(remove_if(ids.begin(),ids.end(),[&](int i){
        if(i==n)return deprioritizeZero;
        return i>n && ++pairs>keep;
    }),ids.end());
    if(!block("F1",at(23),max(1,W/int(ids.size())),daily))return finish(ids.front(),"screen");
    auto improve=[&](int i,uint64_t salt,int rep,Time end){
        ChainOptions o;
        o.relay=true;o.learn=opt.window.chainLearn;o.margin=opt.window.chainMargin;
        o.force=opt.window.chainForce;o.ruin=opt.window.chainRuin;
        o.hot*=rep%2?.7:1.;
        auto s=initial(all[i].kind);
        ChainStats st;
        auto z=chainSearch(g,s,loads,all[i].best.path,salt,end,o,st);
        if(z.actions.size()!=size_t(D))return FleetTrial{};
        for(int d=0;d<D;d++){
            auto r=simulate(g,s,z.actions[d]);
            if(!r.valid)throw logic_error("fleet chain replay");
            s=advanceDay(g,s,r,loads[d]);
        }
        if(score(s)!=Score{z.tc1,z.tc2,z.tc3})throw logic_error("fleet chain score");
        return FleetTrial{score(s),move(z.actions)};
    };
    if(!block("restart",at(33),1,[&](int i,uint64_t x,int,Time t){return daily(i,x,4,t);}))return finish(ids.front(),"F1");
    if(!block("F2",at(57),max(1,W/int(ids.size())),improve))return finish(ids.front(),"restart");
    ids.resize(min<size_t>(ids.size(),W>=16?5:4));
    // Sequential Mini MA with the whole worker pool. Planner and histories are private.
    auto salt=stream();
    vector<FleetTrial> revised;
    for(int j=0;j<int(ids.size());j++){
        int i=ids[j];
        if(seconds(at(84))<.12*(ids.size()-j))return finish(ids.front(),"F2");
        auto end=slice(at(84),1./(ids.size()-j));
        auto a=opt;a.fleetV2=false;a.window.enabled=false;a.width=0;a.roots=6;
        a.replicas=a.learnValue=a.twoDay=a.credit=a.frontier=true;
        a.jointRoot=a.race=a.triple=a.polish=a.replaySeed=true;a.nextCoverage=.35;
        Planner mini(g,pool,a,salt);
        mini.forecast.expected=loads[0];mini.forecast.models.fill(loads[0]);
        auto root=initial(all[i].kind);
        mini.carry=all[i].best.path;mini.carrySource=root;
        auto first=mini.baseline(root,Clock::now(),slice(end,.45));
        Chain main{first};main.insert(main.end(),mini.carry.begin(),mini.carry.end());
        vector<Chain> parents{all[i].best.path};
        mini.anchorPaths.push_back(move(main));
        for(auto& path:mini.anchorPaths)if(int(path.size())==D && find(parents.begin(),parents.end(),path)==parents.end())parents.push_back(move(path));
        vector<FleetTrial> z(W);
        pool.run(W,[&](int w){
            auto s=initial(all[i].kind);ChainStats st;
            ChainOptions o;o.relay=w%2;o.learn=opt.window.chainLearn;o.margin=opt.window.chainMargin;
            o.ruin=opt.window.chainRuin;o.hot*=array<double,3>{1.,.6,1.6}[w%3];
            auto q=chainSearch(g,s,loads,parents[w%parents.size()],salt+w,end,o,st);
            if(q.actions.size()!=size_t(D))return;
            for(int d=0;d<D;d++){
                auto r=simulate(g,s,q.actions[d]);
                if(!r.valid)throw logic_error("mini replay");
                s=advanceDay(g,s,r,loads[d]);
            }
            if(score(s)!=Score{q.tc1,q.tc2,q.tc3})throw logic_error("mini score");
            z[w]={score(s),move(q.actions)};
        });
        auto best=max_element(z.begin(),z.end(),[](auto& a,auto& b){return a.key<b.key;});
        if(get<0>(best->key)<0)return finish(ids.front(),"F2");
        revised.push_back(best->key>all[i].best.key?move(*best):all[i].best);
        cerr<<"fv2 F3 "<<all[i].id()<<" parents="<<parents.size()<<" tc2="<<get<1>(revised.back().key)<<'\n';
    }
    for(int i=0;i<int(ids.size());i++){
        auto& f=all[ids[i]];f.best=move(revised[i]);f.rank=f.best.key;
    }
    rank();ids.resize(min<size_t>(3,ids.size()));
    int k=ids.size(),blocks=max(1,W/k);
    auto seed=stream();
    vector<Score> race(blocks*k,{-1,-1,-1});
    for(int b=0;b<blocks*k;b+=W){
        auto stop=slice(until,1./((blocks*k-b+W-1)/W));
        pool.run(min(W,blocks*k-b),[&](int slot){
            int l=b+slot,i=ids[l%k],rep=l/k;
            auto x=seed+100003*rep;
            const auto& f=all[i];
            State src=initial(f.kind);
            vector<State> teams{src};
            for(int j=1;j<g.players;j++)teams.push_back(initial(all[(x+j)%n].kind));
            for(int d=0;d<D;d++){
                if(seconds(stop)<.001)return;
                auto close=slice(stop,1./(D-d));
                vector<Result> results(g.players);
                auto& a=f.best.path[d];
                auto orig=simulate(g,src,a);
                if(!orig.valid)throw logic_error("race source");
                Paths paths(g,teams[0]);
                // Fleet decision, not a commitment to play a fixed day-one order.
                // Freeze the archive but allow each scenario to replan all its days.
                Plan hint=d?rebuild(g,src,teams[0],a,paths):a;
                auto ownEnd=d+1<D && g.players>1?slice(close,.6):close;
                auto cand=search(g,teams[0],x+101*d,rep%8,ownEnd,{},[&]{return hint;},opt.local,&paths);
                results[0]=simulate(g,teams[0],cand.best);
                if(!results[0].valid)throw logic_error("race order");
                if(d+1==D){
                    race[l]=score(advanceDay(g,teams[0],results[0],Load(g.n)));return;
                }
                for(int j=1;j<g.players;j++){
                    if(seconds(close)<.0001)return;
                    auto r=search(g,teams[j],x+101*d+10007*j,(rep+j)%8,slice(close,1./(g.players-j)),{},{},opt.local);
                    results[j]=simulate(g,teams[j],r.best);
                    if(!results[j].valid)throw logic_error("race opponent");
                }
                advanceFleets(g,teams,results);
                src=advanceDay(g,src,orig,loads[d]);
            }
        });
    }
    int complete=0,target=get<0>(all[ids.front()].rank);
    cerr<<"fv2 target="<<target<<" requested="<<blocks<<'\n';
    vector<array<int,4>> keys(k);
    for(int h=0;h<blocks;h++){
        if(any_of(race.begin()+h*k,race.begin()+(h+1)*k,[](auto& v){return get<0>(v)<0;}))continue;
        ++complete;
        for(int j=0;j<k;j++){
            auto [a,b,c]=race[h*k+j];
            auto& r=keys[j];r[0]+=a>=target;r[1]+=a;r[2]+=b;r[3]+=c;
            cerr<<"fv2 trial "<<h<<" "<<all[ids[j]].id()<<" "<<a<<" "<<b<<" "<<c<<'\n';
        }
    }
    if(!complete)return finish(ids.front(),"F3");
    return finish(ids[max_element(keys.begin(),keys.end())-keys.begin()],"F4");
}
