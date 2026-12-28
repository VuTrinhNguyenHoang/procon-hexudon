// Rolling horizon. The second action of an edge is a proposal, not a commitment.
namespace {
struct WindowLine {
    State state;
    Chain actions;
    int profile=-1,op=-1;
};
struct WindowNode {
    WindowLine prefix;
    State projected;
    WindowSeed hint;
    int root=-1;
    int capacity=-1;
};
bool sameMorning(const State& l,const State& r){
    return l.day==r.day && l.kind==r.kind && l.pos==r.pos && l.fuel==r.fuel &&
        l.brands==r.brands && l.traffic==r.traffic && l.prev==r.prev &&
        l.tc2==r.tc2 && l.tc3==r.tc3;
}
bool betterLine(const WindowLine& a,const WindowLine& b){
    return score(a.state)>score(b.state);
}
#include "match_elite.inc"
// Rotate among priorities. Keep distinct first actions before duplicates.
vector<WindowNode> windowPrune(vector<WindowNode>& nodes,int width,const FuelBook* pricing=nullptr,const Game* game=nullptr){
    // A fifth list promotes states in rare endpoint regions among competitive nodes.
    using Region=pair<uint64_t,vector<int>>;
    map<Region,int> density;
    for(auto& x:nodes)++density[{x.prefix.state.brands,x.prefix.state.pos}];
    vector<int> rarity;
    for(auto& x:nodes)rarity.push_back(-density.at({x.prefix.state.brands,x.prefix.state.pos}));
    bool lookahead=!nodes.empty() && all_of(nodes.begin(),nodes.end(),[](auto& x){return x.capacity>=0;});
    vector<double> values;
    if(pricing && game)for(auto& x:nodes)values.push_back(x.projected.tc2+pricing->total(*game,x.projected));
    int lanes=(lookahead || !values.empty())?6:5;
    array<vector<int>,6> order;
    for(int k=0;k<lanes;k++){
        auto& ids=order[k];ids.resize(nodes.size());iota(ids.begin(),ids.end(),0);
        auto key=[&](int i){
            const auto& s=nodes[i].prefix.state;const auto& h=nodes[i].projected;
            if(k==0)return Score{h.tc2,h.tc3,s.tc2};
            if(k==1)return Score{s.tc2,s.tc3,h.tc2};
            if(lookahead && k==2)return Score{h.tc2+nodes[i].capacity,h.tc2,h.tc3};
            if(k==(lookahead?3:2))return score(h);
            if(k==4)return Score{rarity[i],h.tc2,h.tc3};
            return Score{h.tc3,h.tc2,s.tc2};
        };
        stable_sort(ids.begin(),ids.end(),[&](int a,int b){
            if(k==5 && !values.empty() && values[a]!=values[b])return values[a]>values[b];
            return key(a)>key(b);
        });
    }
    vector<WindowNode> kept;
    set<int> roots;
    vector<bool> used(nodes.size());
    for(bool fresh:{true,false}){
        array<size_t,6> idx{};
        for(bool progress=true;progress && int(kept.size())<width;){
            progress=false;
            for(int k=0;k<lanes && int(kept.size())<width;k++){
                while(idx[k]<order[k].size()){
                    int i=order[k][idx[k]++];
                    if(used[i])continue;
                    auto& c=nodes[i];
                    if(fresh && roots.count(c.root))continue;
                    used[i]=true;
                    if(any_of(kept.begin(),kept.end(),[&](auto& p){
                        return sameMorning(p.prefix.state,c.prefix.state) && p.hint.a==c.hint.a;
                    }))continue;
                    roots.insert(c.root);kept.push_back(move(c));progress=true;
                    break;
                }
            }
        }
    }
    return kept;
}
struct RaceRound {
    vector<WindowLine> line;
    int scenario;
};
// Each sample is shared by all contenders. Stress tests protect TC1.
// Otherwise use central paired wins, then median deltas, then incumbent order.
vector<int> pairedOrder(const vector<RaceRound>& blocks,int k,int target){
    vector<int> ids(k),wins(k),hits(k);
    iota(ids.begin(),ids.end(),0);
    if(blocks.empty())return ids;
    for(auto& z:blocks)for(int i=0;i<k;i++)hits[i]+=popcount(z.line.at(i).state.brands)>=target;
    auto median=[](vector<int> v){
        sort(v.begin(),v.end());
        return v.empty()?0:v[(v.size()-1)/2]+v[v.size()/2];
    };
    for(int i=0;i<k;i++)for(int j=0;j<i;j++){
        int net=0;
        vector<int> d2,d3;
        for(auto& z:blocks)if(z.scenario==0 || z.scenario>=3){
            auto& a=z.line[i].state;auto& b=z.line[j].state;
            net+=(score(a)>score(b))-(score(a)<score(b));
            if(popcount(a.brands)==popcount(b.brands)){
                d2.push_back(a.tc2-b.tc2);d3.push_back(a.tc3-b.tc3);
            }
        }
        auto key=tuple{net,median(d2),median(d3)};
        auto zero=tuple{0,0,0};
        int outcome=(key>zero)-(key<zero);
        wins[i]+=outcome;wins[j]-=outcome;
    }
    stable_sort(ids.begin(),ids.end(),[&](int a,int b){
        return pair{hits[a],wins[a]}>pair{hits[b],wins[b]};
    });
    return ids;
}

// The same blocks, ordered by average TC2 then TC3 over the central and rival models.
vector<int> meanOrder(const vector<RaceRound>& blocks,int k,int target){
    vector<int> ids(k),hits(k);
    vector<pair<double,double>> mean(k);
    iota(ids.begin(),ids.end(),0);
    for(auto& z:blocks)for(int i=0;i<k;++i){
        auto& s=z.line.at(i).state;
        hits[i]+=popcount(s.brands)>=target;
        if(z.scenario==0 || z.scenario>=3){mean[i].first+=s.tc2;mean[i].second+=s.tc3;}
    }
    stable_sort(ids.begin(),ids.end(),[&](int a,int b){return pair{hits[a],mean[a]}>pair{hits[b],mean[b]};});
    return ids;
}

struct WindowPlanner {
    Planner& p;
    const Game& g;
    const State& root;
    const int n,remaining;
    WindowOptions flags;
    FuelBook book;
    array<vector<Load>,7> loads;
    int modelCount=0;
    WindowStats stats;
    vector<WindowLine> finals,anchors;
    WindowLine backup;
    vector<WindowSeed> hints;
    array<int,5> credit{};
    int rounds=0,partials=0,expanded=0,pruned=0;
    array<int,21> surviving{},finished{};
    vector<int> fragile;
    int focus=-1;
    WindowPlanner(Planner& p,const State& root):p(p),g(p.game),root(root),n(p.pool.size()),
        remaining(int(g.steps.size())-root.day),flags(p.opt.window),book(g,flags.fuelMode){
        if(flags.fuelMode)flags.price=&book;
        fragile.assign(remaining,0);
        for(int q=0;q<3;q++){
            loads[q].resize(g.steps.size()+1,Load(g.n));
            for(int d=root.day;d<int(g.steps.size());d++)loads[q][d]=p.forecast.predict(g,d,q);
        }
        if(flags.scenarios && p.opt.forecast && g.players>1 && remaining>1){
            for(int k=2;k<6;k++){
                const auto& sample=p.forecast.rivals[k];
                if(int(sample.size())!=g.n)continue;
                auto& alt=loads[3+modelCount];
                alt=loads[0];
                for(int d=root.day;d<int(g.steps.size());d++)
                    for(int c:g.roads)alt[d][c]=lround(double(sample[c])*g.steps[d]/g.steps[root.day]);
                if(alt==loads[0])continue;
                bool unique=true;
                for(int j=3;j<3+modelCount;++j)if(alt==loads[j])unique=false;
                if(unique)++modelCount;
            }
        }
        Plan wait(root.kind.size(),vector<int>{-g.steps[root.day]});
        auto remember=[&](const Plan& plan){
            auto r=simulate(g,root,plan);
            if(!r.valid)return;
            WindowLine x{advanceDay(g,root,r,loads[0][root.day]),{plan}};
            if(backup.actions.empty()||betterLine(x,backup))backup=x;
            hints.push_back({plan,{},root,{}});
        };
        if(!p.carry.empty()){
            auto plan=p.carry.front();
            if(!simulate(g,root,plan).valid && p.carrySource.day==root.day){
                Paths paths(g,root);
                plan=rebuild(g,p.carrySource,root,plan,paths);
            }
            if(!plan.empty())remember(plan);
        }
        for(auto& x:p.policy)remember(x);
        if(backup.actions.empty())backup={advanceDay(g,root,simulate(g,root,wait),loads[0][root.day]),{wait}};
    }
    void save(WindowLine line){
        if(line.state.day!=int(g.steps.size()) || int(line.actions.size())!=remaining)
            throw logic_error("incomplete final");
        for(auto& f:finals)if(f.actions[0]==line.actions[0]){
            if(betterLine(line,f))f=move(line);
            return;
        }
        finals.push_back(move(line));
    }
    // Yesterday's plan for the days that are left, re-timed day by day for the observed roads.
    void carried(){
        if(!flags.carryChain || int(p.carry.size())!=remaining || int(p.carryStates.size())!=remaining || p.carryStates[0].day!=root.day)return;
        WindowLine line{root,{}};
        int kept=0;
        for(int d=0;d<remaining;++d){
            auto plan=p.carry[d];
            auto r=simulate(g,line.state,plan);
            if(r.valid)++kept;
            else {
                Paths paths(g,line.state);
                plan=rebuild(g,p.carryStates[d],line.state,plan,paths);
                if(plan.empty())return;
                r=simulate(g,line.state,plan);
                if(!r.valid)return;
            }
            line.state=stepWindow(g,line.state,r,loads[0][line.state.day]);
            line.actions.push_back(std::move(plan));
        }
        cerr<<"wcarry tc2="<<line.state.tc2<<" tc3="<<line.state.tc3<<" kept="<<kept<<" of="<<remaining<<'\n';
        save(std::move(line));
    }
    // Share the same observations, forecast and workers, isolate learning
    // and history. Only valid orders are transferred to the window planner.
    void anchor(Time until){
        Options a=p.opt;
        a.window.enabled=false;a.width=0;a.roots=6;
        a.replicas=a.learnValue=a.twoDay=a.credit=a.frontier=true;
        a.jointRoot=a.race=a.triple=a.polish=a.replaySeed=true;
        a.nextCoverage=.35;
        Planner other(g,p.pool,a,p.rng());
        other.forecast=p.forecast;
        other.carry=p.carry;
        other.carrySource=p.carrySource;
        auto first=other.baseline(root,Clock::now(),until);
        WindowLine path{root,{},-1,-1};
        Chain chain{first};
        chain.insert(chain.end(),other.carry.begin(),other.carry.end());
        for(auto& plan:chain){
            if(path.state.day>=int(g.steps.size()))break;
            auto r=simulate(g,path.state,plan);
            if(!r.valid)break;
            path.state=stepWindow(g,path.state,r,loads[0][path.state.day]);
            path.actions.push_back(plan);
        }
        cerr<<"wanchor depth="<<path.actions.size()<<" projected2="<<path.state.tc2<<'\n';
        if(flags.multiAnchor){
            for(auto& actions:other.anchorPaths){
                if(int(actions.size())!=remaining)continue;
                WindowLine alt{root,{},-1,-1};
                for(auto& a:actions){
                    auto r=simulate(g,alt.state,a);
                    if(!r.valid)break;
                    alt.state=stepWindow(g,alt.state,r,loads[0][alt.state.day]);
                }
                if(alt.state.day!=int(g.steps.size()))continue;
                alt.actions=move(actions);
                anchors.push_back(alt);
                save(move(alt));
            }
            cerr<<"manchors day="<<root.day<<" count="<<anchors.size()<<" projected=";
            for(auto& z:anchors)cerr<<z.state.tc2<<'/'<<z.state.tc3<<',';
            cerr<<'\n';
        }
        if(path.actions.empty())return;
        hints.insert(hints.begin(),seed(path));
        if(int(path.actions.size())==remaining)save(move(path));
    }
    WindowSeed seed(const WindowLine& f)const{
        WindowSeed w{f.actions[0],{},root,{}};
        if(f.actions.size()>1){
            w.b=f.actions[1];w.sourceB=stepWindow(g,root,simulate(g,root,w.a),loads[0][root.day]);
        }
        return w;
    }
    WindowTrace solve(const State& s,const WindowSeed& w,const Paths& graph,int q,
                      uint64_t salt,int profile,Time end,WindowStats& data,const WindowSeed* donor=nullptr)const{
        return solveWindow(g,s,loads[q][s.day],loads[q][s.day+1],w,graph,salt,profile,end,
                           flags,p.opt.local,data,donor);
    }
    // Drop only when even zero traffic, unlimited fuel and no day-boundary
    // constraints cannot match a completed incumbent's distinct-brand count.
    int upper(const State& s)const{
        int steps=accumulate(g.steps.begin()+s.day,g.steps.end(),0);
        uint64_t reach=s.brands;
        for(auto& z:g.spots)if(z.stocks){
            for(size_t i=0;i<s.kind.size();i++)if(!s.kind[i]&&g.fuelDist(s.pos[i],z.pos)<=2*steps){
                reach|=uint64_t(1)<<z.brand;break;
            }
        }
        return popcount(reach);
    }
    // Probe a legal next day on every candidate's own morning. The score is
    // only a ranking feature, never committed to either prefix or terminal.
    void estimateCapacity(vector<WindowNode>& nodes,Time close){
        if(nodes.empty() || nodes.front().projected.day>=int(g.steps.size()))return;
        int count=nodes.size(),waves=(count+n-1)/n;
        double budget=seconds(close)/waves;
        if(budget<.003)return;
        auto salt=p.rng();
        p.pool.run(count,[&](int i){
            auto& node=nodes[i];
            auto& s=node.projected;
            Time until=min(close,Clock::now()+chrono::duration_cast<Clock::duration>(chrono::duration<double>(budget)));
            if(seconds(until)<.001)return;
            auto trial=search(g,s,salt,0,until,{},{},p.opt.local);
            auto r=simulate(g,s,trial.best);
            if(!r.valid)return;
            node.capacity=popcount(r.brands);
            node.hint.b=move(trial.best);node.hint.sourceB=s;
        });
        int measured=count_if(nodes.begin(),nodes.end(),[](auto& x){return x.capacity>=0;});
        cerr<<"wcapacity measured="<<measured<<" total="<<count<<'\n';
    }
    #include "fuel_probe.inc"
    void beam(Time stop,int width,int pass){
        vector<WindowNode> parents{{{root,{}},root,{},-1}};
        int bound=0;
        for(auto& f:finals)bound=max(bound,popcount(f.state.brands));
        vector<Plan> roots;
        int layers=max(1,remaining-int(flags.pair));
        for(int d=0;d<layers && seconds(stop)>.002 && !parents.empty();++d){
            // Extra time on the layer preceding the first broken continuation.
            double extra=pass==2 && focus>=d?.5:0.;
            auto close=slice(stop,(1.+(d==focus?extra:0.))/(layers-d+extra));
            bool terminal=d+1==layers;
            auto layerClose=close;
            bool estimate=flags.capacity && !terminal && seconds(close)>.15;
            bool probe=flags.fuelMode>=2 && (!terminal || (!d && remaining>1)) && seconds(close)>.08;
            if(estimate || probe)close=slice(close,.90);
            bool polish=p.opt.polish && !d && g.n<=256 && seconds(close)>.15;
            auto end=polish?close-min(chrono::duration_cast<Clock::duration>(chrono::milliseconds(100)),
                                     (close-Clock::now())/8):close;
            int batches=clamp(int(seconds(end)/(pass==0?.32:1.1)+.5),1,32);
            int count=parents.size(),jobs=max(count,n);
            vector<unique_ptr<Paths>> paths;
            vector<vector<WindowSeed>> archive(count);
            vector<array<optional<WindowTrace>,5>> elites(count);
            for(int i=0;i<count;i++){
                paths.push_back(make_unique<Paths>(g,parents[i].prefix.state));
                if(!d)archive[i]=hints;
                else if(!parents[i].hint.a.empty())archive[i].push_back(parents[i].hint);
            }
            vector<WindowNode> nodes;
            vector<WindowTrace> firstLayer;
            optional<State> tomorrow;
            auto append=[&](int pi,WindowTrace w){
                if(probe && !d && (!tomorrow || score(w.middle)>score(*tomorrow)))tomorrow=w.middle;
                auto& parent=parents[pi];
                auto line=parent.prefix;
                line.state=w.middle;line.actions.push_back(w.a);
                int id=parent.root;
                if(!d){
                    line.profile=w.profile;line.op=w.op;
                    if(betterLine(line,backup))backup=line;
                    auto it=find(roots.begin(),roots.end(),w.a);
                    id=it-roots.begin();if(it==roots.end())roots.push_back(w.a);
                }
                if(terminal){
                    if(!w.b.empty())line.actions.push_back(move(w.b));
                    line.state=move(w.end);save(move(line));return;
                }
                if(bound && upper(line.state)<bound){++pruned;return;}
                WindowSeed h{move(w.b),{},line.state,{}};
                nodes.push_back({move(line),move(w.end),move(h),id});
            };
            for(int batch=0;batch<batches && seconds(end)>.001;++batch){
                auto finish=slice(end,1./(batches-batch));
                vector<WindowStats> info(jobs);
                vector<WindowTrace> answers(jobs);
                auto salt=p.rng();
                auto favored=int(max_element(credit.begin(),credit.end())-credit.begin());
                p.pool.run(jobs,[&](int i){
                    if(seconds(finish)<.0002)return;
                    int pi=(i+batch)%count;
                    auto& ar=archive[pi];
                    WindowSeed empty;
                    size_t idx=ar.empty()?0:(i/count+batch)%ar.size();
                    const auto& warm=(ar.empty()||(!d&&(i+batch)%4==3))?empty:ar[idx];
                    auto donor=ar.size()<2?nullptr:&ar[(idx+1)%ar.size()];
                    int mode=(i+batch+d+pass)%5;
                    if(pass==2 && i%4==3 && credit[favored]>0)mode=favored;
                    // Give exploration workers a fresh start in each parent.
                    answers[i]=solve(parents[pi].prefix.state,mode==4?empty:warm,*paths[pi],0,salt+i,mode,finish,info[i],donor);
                });
                for(int i=0;i<jobs;i++){
                    stats.add(info[i]);
                    auto& w=answers[i];if(w.a.empty())continue;
                    int pi=(i+batch)%count;
                    ++expanded;
                    auto& ar=archive[pi];
                    if(p.opt.elite){
                        auto& best=elites[pi][w.profile];
                        auto& morning=parents[pi].prefix.state;
                        int floor=best?best->end.tc2-morning.tc2:0;
                        if(!best || windowKey(g,morning,w,floor,flags)>windowKey(g,morning,*best,floor,flags)){
                            best=w;
                            if(ar.size()>=size_t(d?6:24))ar.erase(ar.begin());
                            ar.push_back({w.a,w.b,morning,w.middle});
                        }
                    }
                    if(polish)firstLayer.push_back(w);
                    append(pi,move(w));
                }
            }
            if(polish && !firstLayer.empty() && seconds(close)>.002){
                stable_sort(firstLayer.begin(),firstLayer.end(),[](auto& a,auto& b){
                    return score(a.middle)>score(b.middle);
                });
                int k=min(n,int(firstLayer.size()));
                vector<Plan> repaired(k);
                p.pool.run(k,[&](int i){repaired[i]=repairServings(g,root,firstLayer[i].a,close);});
                for(int i=0;i<k;++i)if(!repaired[i].empty()){
                    auto& old=firstLayer[i];
                    WindowTrace w;w.a=move(repaired[i]);w.profile=old.profile;w.op=old.op;
                    w.middle=stepWindow(g,root,simulate(g,root,w.a),loads[0][root.day]);
                    if(score(w.middle)<=score(old.middle))continue;
                    w.end=w.middle;
                    if(!old.b.empty()){
                        Paths next(g,w.middle);
                        w.b=rebuild(g,old.middle,w.middle,old.b,next);
                        if(w.b.empty())continue;
                        w.end=stepWindow(g,w.middle,simulate(g,w.middle,w.b),loads[0][root.day+1]);
                    }
                    append(0,move(w));
                }
            }
            if(estimate)estimateCapacity(nodes,layerClose);
            if(tomorrow)probeMorning(*tomorrow,nodes.empty()?layerClose:slice(layerClose,.5));
            if(probe && !nodes.empty())probeFuel(nodes,layerClose);
            parents=windowPrune(nodes,width,flags.price,&g);
            for(auto& node:parents)if(node.prefix.op>=0)++surviving[node.prefix.op];
            cerr<<"wbeam pass="<<pass<<" layer="<<d<<" kept="<<parents.size()
                <<" roots="<<roots.size()<<" finals="<<finals.size()<<'\n';
        }
        stable_sort(finals.begin(),finals.end(),betterLine);
        if(finals.size()>48)finals.resize(48);
        if(!finals.empty()){
            hints.clear();
            for(size_t i=0;i<min<size_t>(8,finals.size());i++)hints.push_back(seed(finals[i]));
        }
    }


    optional<WindowLine> continuation(const WindowLine& f,int q,uint64_t salt,Time end,WindowStats& data,int& raw,int& fallback)const{
        vector<State> source{root};
        State direct=root;
        bool valid=true;
        for(auto& a:f.actions){
            auto& old=source.back();
            source.push_back(stepWindow(g,old,simulate(g,old,a),loads[0][old.day]));
            if(valid){
                auto r=simulate(g,direct,a);
                if(r.valid)direct=stepWindow(g,direct,r,loads[q][direct.day]);
                else valid=false;
            }
        }
        auto& first=f.actions[0];
        WindowLine x{stepWindow(g,root,simulate(g,root,first),loads[q][root.day]),{first},f.profile,f.op};
        WindowSeed rolling;
        for(int d=1;d<remaining;++d){
            if(seconds(end)<.00025)return {};
            WindowSeed w{f.actions[d],{},source[d],{}};
            if(d+1<remaining){
                w.b=f.actions[d+1];w.sourceB=source[d+1];
            }
            if(!rolling.a.empty()){
                w.a=move(rolling.a);w.sourceA=move(rolling.sourceA);
            }
            Paths graph(g,x.state);
            int left=max(1,remaining-d-int(flags.pair));
            auto t=solve(x.state,w,graph,q,salt+101*d,(salt+d)%5,slice(end,1./left),data);
            x.actions.push_back(move(t.a));x.state=move(t.middle);
            if(!t.b.empty() && d+2==remaining){
                x.actions.push_back(move(t.b));x.state=move(t.end);break;
            }
            rolling.a=move(t.b);rolling.sourceA=x.state;
        }
        if(x.state.day!=int(g.steps.size()) || int(x.actions.size())!=remaining)return {};
        raw=x.state.tc2;
        fallback=valid && score(direct)>score(x.state);
        if(fallback){x.actions=f.actions;x.state=move(direct);}
        return x;
    }
    ChainOptions chainOptions()const{
        ChainOptions opt;
        opt.stock=flags.stock;opt.hot=flags.chainHot;opt.cold=flags.chainCold;opt.serving=flags.chainServing;opt.slack=flags.chainSlack;
        opt.learn=flags.chainLearn;opt.margin=flags.chainMargin;opt.ruin=flags.chainRuin;opt.force=flags.chainForce;
        return opt;
    }
    // Value of a first day under one load model: re-time the rest of its own chain there, then
    // improve that rest with the full-horizon search. Never worse than the re-timed chain.
    optional<WindowLine> chainTail(const WindowLine& f,int q,uint64_t salt,Time end,int& raw,int& fallback)const{
        State source=root;
        WindowLine x{root,{},f.profile,f.op};
        for(int d=0;d<remaining;++d){
            auto plan=f.actions[d];
            auto r=simulate(g,x.state,plan);
            if(!r.valid){
                Paths paths(g,x.state);
                plan=rebuild(g,source,x.state,plan,paths);
                if(plan.empty())return {};
                r=simulate(g,x.state,plan);
                if(!r.valid)return {};
            }
            source=stepWindow(g,source,simulate(g,source,f.actions[d]),loads[0][source.day]);
            x.state=stepWindow(g,x.state,r,loads[q][x.state.day]);
            x.actions.push_back(std::move(plan));
        }
        raw=x.state.tc2;
        fallback=0;
        if(remaining<2 || seconds(end)<.003)return x;
        auto next=stepWindow(g,root,simulate(g,root,f.actions[0]),loads[q][root.day]);
        ChainStats info;
        auto opt=chainOptions();
        opt.hot=min(opt.hot,.3);
        vector<vector<int>> view(loads[q].begin(),loads[q].end());
        auto out=chainSearch(g,next,view,Chain(x.actions.begin()+1,x.actions.end()),salt,end,opt,info);
        if(out.actions.empty() || Score{out.tc1,out.tc2,out.tc3}<=score(x.state)){fallback=1;return x;}
        x.state=next;
        for(size_t d=0;d<out.actions.size();++d){
            auto r=simulate(g,x.state,out.actions[d]);
            if(!r.valid)return {};
            x.state=stepWindow(g,x.state,r,loads[q][x.state.day]);
            x.actions[d+1]=std::move(out.actions[d]);
        }
        return x;
    }
    int race(const vector<int>& ids,Time stop,int phase){
        int k=ids.size();
        if(k<2 || seconds(stop)<.004)return ids.front();
        int jobs=max(n,3*k);
        // Every worker has one trial. Spare jobs form additional complete
        // central blocks. Any unmatched remainder is used for diagnostics only.
        int groups=jobs/k;
        vector<WindowStats> data(jobs);
        vector<optional<WindowLine>> results(jobs);
        auto salt=p.rng();
        vector<int> raw(jobs,-1),fallback(jobs,0);
        auto scenario=[&](int b){return b<3?b:modelCount?3+(b-3+phase)%modelCount:0;};
        p.pool.run(jobs,[&](int j){
            auto deadline=slice(stop,1./(1+(jobs-1-j)/n));
            if(seconds(deadline)<.0003)return;
            if(flags.chainRace)results[j]=chainTail(finals[ids[j%k]],scenario(j/k),salt+10007*(j/k),deadline,raw[j],fallback[j]);
            else results[j]=continuation(finals[ids[j%k]],scenario(j/k),salt+10007*(j/k),deadline,data[j],raw[j],fallback[j]);
        });
        for(auto& z:data)stats.add(z);
        if(flags.scenarios){
            cerr<<"wadapt phase="<<phase<<" models="<<modelCount<<" rawTC2/model/fallback=";
            for(int j=0;j<groups*k;++j)cerr<<raw[j]<<'/'<<scenario(j/k)<<'/'<<fallback[j]<<',';
            cerr<<'\n';
        }
        vector<RaceRound> samples;
        for(int b=0;b<groups;++b){
            bool done=true;
            for(int i=0;i<k;i++)done&=results[b*k+i].has_value();
            if(!done){++partials;continue;}
            RaceRound z{{},scenario(b)};
            for(int i=0;i<k;i++)z.line.push_back(move(*results[b*k+i]));
            samples.push_back(move(z));
        }
        // No decision without all three matched scenario groups.
        for(int q=0;q<3;q++)if(none_of(samples.begin(),samples.end(),[&](auto& z){return z.scenario==q;}))
            return ids.front();
        rounds+=samples.size();
        int target=popcount(finals.front().state.brands);
        auto order=flags.chainRace?meanOrder(samples,k,target):pairedOrder(samples,k,target);
        int winner=ids[order.front()];
        for(int i=0;i<k;i++){
            auto& x=finals[ids[i]];
            cerr<<"wtrial phase="<<phase<<" id="<<ids[i]<<" profile="<<x.profile<<" op="<<x.op<<" samples=";
            for(auto& z:samples){
                auto& trial=z.line[i];auto [a,b,c]=score(trial.state);
                cerr<<z.scenario<<'/'<<a<<'/'<<b<<'/'<<c<<',';
                if(!z.scenario && betterLine(trial,x))x=trial;
            }
            cerr<<'\n';
        }
        if(phase==0){
            // Stress replay locates the earliest broken day in each incumbent.
            // Re-open the preceding window even when the re-optimized trial was OK.
            for(int i:ids)for(int q:{1,2}){
                State cur=root;
                for(int d=0;d<remaining;d++){
                    auto r=simulate(g,cur,finals[i].actions[d]);
                    if(!r.valid){++fragile[max(0,d-1)];break;}
                    cur=stepWindow(g,cur,r,loads[q][cur.day]);
                }
            }
            auto f=max_element(fragile.begin(),fragile.end());
            if(*f)focus=f-fragile.begin();
            cerr<<"wfeedback focus_layer="<<focus<<" broken="<<accumulate(fragile.begin(),fragile.end(),0)<<'\n';
            hints.clear();
            for(int i:order)hints.push_back(seed(finals[ids[i]]));
            auto index=finals[winner].profile;
            if(index>=0)credit[index]++;
            for(auto& z:samples)if(popcount(z.line[order[0]].state.brands)<target)credit[2]++;
        }
        cerr<<"wrace phase="<<phase<<" chosen="<<winner<<" blocks="<<samples.size()<<'\n';
        return winner;
    }
    // Full-horizon annealing from the best complete plans. Every worker keeps its own chain;
    // between rounds the workers restart from the best chains with different first days.
    void chains(Time stop){
        if(finals.empty() || seconds(stop)<.02)return;
        auto opt=chainOptions();
        ChainStats total;
        vector<vector<int>> view(loads[0].begin(),loads[0].end());
        MatchElite elite;
        bool share=flags.matchElite && remaining>1;
        int before=0,after=0,failed=0;
        for(int round=0,rounds=max(1,flags.chainRounds);round<rounds && seconds(stop)>.01;++round){
            stable_sort(finals.begin(),finals.end(),betterLine);
            if(!round)before=finals[0].state.tc2;
            auto close=slice(stop,1./(rounds-round));
            int k=min<int>(finals.size(),max(1,round?n/4:n/2));
            // Immutable parents: saving a stronger tail must not change the
            // provenance or starting score of jobs already dispatched.
            vector<WindowLine> parents(finals.begin(),finals.begin()+k);
            if(!round && !anchors.empty()){
                parents=anchors;
                for(auto& f:finals){
                    if(int(parents.size())>=max(1,n/2))break;
                    if(none_of(parents.begin(),parents.end(),[&](auto& x){return x.actions==f.actions;}))
                        parents.push_back(f);
                }
            }
            if(share && round && seconds(stop)>.02){
                auto picked=elite.pick(g,root,loads,max(1,n/4));
                int changed=0;
                for(auto& x:picked)if(none_of(parents.begin(),parents.end(),[&](auto& y){return x.actions==y.actions;}))++changed;
                set<Plan> roots;
                for(auto& x:picked)roots.insert(x.actions.front());
                cerr<<"melite day="<<root.day<<" pool="<<elite.pool.size()<<" picked="<<picked.size()<<" roots="<<roots.size()<<" new="<<changed<<'\n';
                if(!picked.empty())parents=move(picked);
            }
            if(share)for(auto& x:parents)elite.offer(x,x.state,remaining);
            k=parents.size();
            vector<ChainResult> out(n);
            vector<ChainStats> info(n);
            auto salt=p.rng();
            p.pool.run(n,[&](int i){
                auto o=opt;
                o.relay=flags.relay && ((i/2+round)%2==0);
                o.hot*=array<double,4>{1.,.6,1.6,1.}[i%4];
                // Half of the later runs also hunt servings. The record stays lexicographic.
                if(round && i%2)o.serving=max(o.serving,flags.chainPolish);
                out[i]=chainSearch(g,root,view,parents[i%k].actions,salt+i,close,o,info[i]);
            });
            cerr<<"wchain round="<<round<<" starts="<<k<<" from="<<finals[0].state.tc2<<'/'<<finals[0].state.tc3<<" got=";
            for(int i=0;i<n;++i){
                total.add(info[i]);
                cerr<<out[i].tc2<<'/'<<out[i].tc3<<'@'<<int(100*info[i].lastBest)<<',';
                if(out[i].actions.empty()){++failed;continue;}
                WindowLine line{root,{},parents[i%k].profile,parents[i%k].op};
                bool ok=true;
                for(auto& a:out[i].actions){
                    auto r=simulate(g,line.state,a);
                    if(!r.valid){ok=false;break;}
                    line.state=stepWindow(g,line.state,r,loads[0][line.state.day]);
                }
                if(!ok || score(line.state)!=Score{out[i].tc1,out[i].tc2,out[i].tc3}){
                    cerr<<"chain mismatch\n";
                    continue;
                }
                line.actions=std::move(out[i].actions);
                if(share && round+1<rounds)elite.offer(line,parents[i%k].state,remaining);
                save(std::move(line));
            }
            cerr<<'\n';
        }
        stable_sort(finals.begin(),finals.end(),betterLine);
        after=finals[0].state.tc2;
        if(finals.size()>48)finals.resize(48);
        cerr<<"wchain total from="<<before<<" to="<<after<<" iter="<<total.iterations<<" accepted="<<total.accepted
            <<" stock="<<flags.stock<<" stock_trials="<<total.stockTrials<<" stock_wins="<<total.stockWins
            <<" rescued="<<total.rescued<<" relay="<<flags.relay<<" trips="<<total.trips<<" failed="<<failed<<" ops attempts/accepted/best";
        for(auto& o:total.ops)cerr<<' '<<o.attempts<<'/'<<o.accepted<<'/'<<o.best;
        cerr<<'\n';
    }
    vector<int> shortlist()const{
        vector<int> ids;
        for(int i=0;i<int(finals.size())&&ids.size()<4;i++)
            if(popcount(finals[i].state.brands)==popcount(finals[0].state.brands))ids.push_back(i);
        return ids;
    }
};
} // namespace

Plan Planner::planWindow(const State& root,Time start,Time deadline){
    WindowPlanner w(*this,root);
    // Too short for the annealing to pay off. Use the beams alone.
    if(seconds(deadline)<.4){w.flags.chain=0;w.flags.chainRace=w.flags.carryChain=false;}
    w.carried();
    if(w.flags.anchor && w.remaining>1 && seconds(deadline)>1.5){
        auto original=deadline-start;
        w.anchor(slice(deadline,.30));
        start=Clock::now();
        deadline-=chrono::duration_cast<Clock::duration>((original-(deadline-start))*(.55/59.));
    }
    cerr<<"fuelmode="<<w.flags.fuelMode<<" anchor="<<w.flags.anchor<<'\n';
    auto span=deadline-start;
    auto at=[&](double t){return start+chrono::duration_cast<Clock::duration>(span*(t/59.55));};
    int width=clamp(opt.width?opt.width:12,1,pool.size());
    Time finish=at(59);
    bool roll=w.flags.rollout && game.players>1 && w.remaining>1;
    int chosen=0;
    if(w.flags.chain>0){
        // The chain search replaces part of the beams. The races keep their slots.
        double tail=roll?48:59,share=w.flags.chain;
        double split=tail*(1-share);
        // The last day has no Anchor plan, and the day search is strong on a single day.
        if(w.remaining==1)split=max(split,.5*tail);
        if(split>0 || w.finals.empty()){
            split=max(split,.15*tail);
            if(w.remaining>2 && split>14)w.beam(at(7),min(width,4),0);
            w.beam(at(split),width,1);
        }
        w.chains(at(tail));
        if(roll && !w.finals.empty()){
            auto ids=w.shortlist();
            int first=w.race(ids,at(54),1);
            chosen=first;
            if(ids.size()>1){
                int other=first==ids.front()?ids[1]:ids.front();
                chosen=w.race({first,other},finish,2);
            }
        }
    }else if(w.remaining==1){
        w.beam(finish,width,1);
    }else{
        if(w.remaining>2)w.beam(at(7),min(width,4),0);
        w.beam(at(roll?26:33),width,1);
        if(roll && !w.finals.empty())w.race(w.shortlist(),at(33),0);
        w.beam(roll?at(48):finish,width,2);
        if(roll && !w.finals.empty()){
            auto ids=w.shortlist();
            int first=w.race(ids,at(54),1);
            chosen=first;
            if(ids.size()>1){
                int other=first==ids.front()?ids[1]:ids.front();
                chosen=w.race({first,other},finish,2);
            }
        }
    }
    auto& final=w.finals.empty()?w.backup:w.finals[chosen];
    auto answer=final.actions[0];
    auto r=simulate(game,root,answer);
    if(!r.valid)throw logic_error("invalid window answer");
    history=stepWindow(game,root,r,w.loads[0][root.day]);
    forecast.own=r.stays;
    carrySource=history;
    carry.assign(final.actions.begin()+1,final.actions.end());
    auto check=history;
    carryStates.clear();
    for(auto& plan:carry){carryStates.push_back(check);check=stepWindow(game,check,simulate(game,check,plan),w.loads[0][check.day]);}
    if(!sameMorning(check,final.state))throw logic_error("window overlap or stale tail");
    cerr<<"window day="<<root.day<<" today="<<popcount(r.brands)<<" servings="<<r.servings
        <<" tc2_before="<<root.tc2<<" projected="<<final.state.tc2<<" projected3="<<final.state.tc3
        <<" forecast1="<<popcount(final.state.brands)<<" winner="<<chosen<<" roots="<<w.finals.size()
        <<" expanded="<<w.expanded<<" blocks="<<w.rounds<<" partial="<<w.partials
        <<" pruned="<<w.pruned<<" iter="<<w.stats.iterations<<" accepted="<<w.stats.accepted
        <<" meetings="<<w.stats.meetings<<" repairs="<<w.stats.repairs<<" imports="<<w.stats.imports
        <<" elapsed="<<chrono::duration<double>(Clock::now()-start).count()<<'\n';
    for(auto& x:w.finals)if(x.op>=0)++w.finished[x.op];
    cerr<<"wcredit op/kept/finals";
    for(int i=0;i<21;i++)cerr<<' '<<i<<'/'<<w.surviving[i]<<'/'<<w.finished[i];
    cerr<<'\n';
    cerr<<"wops attempts/accepted/best/ns";
    for(auto& z:w.stats.ops)cerr<<' '<<z.attempts<<'/'<<z.accepted<<'/'<<z.best<<'/'<<z.nanoseconds;
    cerr<<'\n';
    return answer;
}

