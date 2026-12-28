// Included alongside Engine to share its route representation and decoder.
struct WindowOps {
    using Pair=array<Genome,2>;
    struct Request {int car,pos,earliest,latest;};
    static Genome import(Engine& e,const Plan& p,const State& from){
        if(p.empty())return {};
        if(from.pos.empty())return e.structural(p);
        if(from.day!=e.s.day || from.kind!=e.s.kind)return {};
        return e.structural(p,&from);
    }
    static void sync(Engine& e,const Genome& x){
        e.baseline.clear();
        auto z=e.evaluate(x);
        e.commit(x,move(z));
    }
    static State decode(Engine& e,const Genome& x,Plan& p,const vector<int>& load){
        auto ev=e.evaluate(x,&p);
        auto r=simulate(e.g,e.s,p);
        if(!r.valid || ev.brands!=r.brands || ev.servings!=r.servings)
            throw logic_error("window decoder disagrees with simulator");
#ifdef ORBIT_CHECK_SEARCH
        for(int i=0;i<e.n;++i) if(ev.trips[i].fuel!=r.fuel[i]||ev.trips[i].pos!=r.pos[i])
            throw logic_error("window trace mismatch");
#endif
        return stepWindow(e.g,e.s,r,load);
    }
    // Generate time intervals from actual patrol occupancy, including waits
    // at empty tanks. Multiple patrols can share a stop by incidental contact.
    static vector<Request> demands(Engine& e,const Genome& x){
        Plan p;
        auto eval=e.evaluate(x,&p);
        vector<Request> requests;
        for(int i:e.patrol){
            int pos=e.s.pos[i], tick=0,f=e.s.fuel[i];
            vector<Request> car;
            for(int a:p[i]){
                int dt=a<0?-a:e.duration[pos];
                for(int t=1;t<=dt;++t){
                    if(t==dt && a>=0){f-=e.g.cost(pos);pos=e.g.adj[pos][a];}
                    ++tick;
                    if(f<e.g.cap){
                        if(!car.empty() && car.back().pos==pos && car.back().latest+1==tick)
                            car.back().latest=tick;
                        else car.push_back({i,pos,tick,tick});
                    }
                    for(int j:e.supply)if(eval.trips[j].cells[tick]==pos)f=e.g.cap;
                }
            }
            if(car.empty()) continue;
            requests.push_back(car.back());
            if(car.size()>1)requests.push_back(car[e.randn(car.size()-1)]);
        }
        return requests;
    }
    static void schedule(Engine& e,Genome& x,bool deep,WindowStats& stats){
        if(e.supply.empty() || e.patrol.empty() || e.expired())return;
        struct Label {Genome x;double score;vector<int> tick;uint64_t served;};
        auto base=e.evaluate(x);
        Label best{x,base.value,vector<int>(e.n),0};
        auto start=best;
        for(int j:e.supply)start.x[j].clear();
        for(int i:e.patrol)erase_if(start.x[i],[](auto& a){return a.link>=0;});
        vector<Label> beam{move(start)};
        // In a tie prefer a different feasible calendar as a proposal;
        // the two-day acceptance rule still has to approve it.
        for(int layer=0;layer<(deep?4:1) && !beam.empty() && !e.expired();++layer){
            vector<Label> next;
            for(auto& parent:beam){
                auto tasks=demands(e,parent.x);
                for(auto q:tasks)for(int j:e.supply){
                    if(e.expired())break;
                    int from=parent.x[j].empty()?e.s.pos[j]:parent.x[j].back().p;
                    int arrive=parent.tick[j]+e.paths.dist(from,q.pos);
                    int t=max({1,arrive,q.earliest});
                    if(t>q.latest||t>e.horizon||t<=parent.tick[j]) continue;
                    Label z=parent;
                    z.x[j].push_back({q.pos,t});
                    z.tick[j]=t;
                    auto v=e.evaluate(z.x);
                    if(v.trips[j].extra || v.trips[j].cells[t]!=q.pos)continue;
                    z.served|=uint64_t(1)<<q.car;
                    z.score=v.value;
                    if(z.score>=best.score)best=z;
                    next.push_back(move(z));
                    ++stats.meetings;
                }
            }
            stable_sort(next.begin(),next.end(),[](auto& a,auto& b){
                return tuple{a.score,popcount(a.served)}>tuple{b.score,popcount(b.served)};
            });
            beam.clear();
            for(auto& z:next){
                if(any_of(beam.begin(),beam.end(),[&](auto& y){return z.x==y.x;}))continue;
                beam.push_back(move(z));if(beam.size()==4)break;
            }
        }
        if(best.x!=x){x=move(best.x);++stats.repairs;}
    }

    // Stops are scoped to a day. Never copy a timed link across horizons.
    static void alter(Pair& x,Engine& a,Engine& b,int op,int side,WindowStats& st,
                      const Pair* donor){
        auto& e=side?b:a;auto& other=side?a:b;
        auto& u=x[side];auto& v=x[1-side];
        int i=e.pick(e.patrol),j=e.pick(e.patrol);
        if(op<12){e.mutate(u,op);return;}
        auto randomShop=[&](Route& r,bool novel){
            int found=-1,count=0;
            for(int k=0;k<int(r.size());++k){
                if(r[k].link>=0)continue;
                int id=e.g.shop[r[k].p];
                if(id<0 || (novel && (a.s.brands&e.brand[id])))continue;
                if(!e.randn(++count))found=k;
            }
            return found;
        };
        if(op==12||op==13||op==14){
            int k=randomShop(u[i],op==14);
            if(k<0){e.mutate(u,Insert);return;}
            int l=randomShop(v[j],false);
            if(op==13 && l>=0){
                swap(u[i][k].p,v[j][l].p);
            }else{
                other.insertStop(v[j],{u[i][k].p,0,other.randomMode()});
                u[i].erase(u[i].begin()+k);
            }
        }else if(op==15){
            // Move the overnight boundary toward tomorrow's first target.
            if(!x[0][i].empty() && e.randn(2))x[0][i].pop_back();
            int k=randomShop(x[1][i],false);
            if(k>=0)x[0][i].push_back({x[1][i][k].p,0,e.randomMode()});
            else x[0][i].push_back({e.target()});
        }else if(op==16 && !e.supply.empty()){
            int s=e.pick(e.supply);
            erase_if(u[i],[&](auto& z){return z.link==s;});
            auto& tr=u[s];
            if(!tr.empty())tr.erase(tr.begin()+(side?0:tr.size()-1));
            int t=side?max(1,a.horizon-a.randn(max(1,a.horizon/4))):1+b.randn(max(1,b.horizon/4));
            if(side){
                v[s].push_back({a.cache.trips[i].pos,t});
                v[i].push_back({0,t,0,s});
            }else{
                v[s].insert(v[s].begin(),Stop{b.s.pos[i],t});
                v[i].insert(v[i].begin(),Stop{0,t,0,s});
            }
        }else if(op==17){
            for(int car:{i,j}){
                if(!x[0][car].empty())x[0][car].pop_back();
                if(!x[1][car].empty())x[1][car].erase(x[1][car].begin());
            }
            a.repair(x[0],2,a.randn(2));
        }else if(op==18 && !e.supply.empty()){
            schedule(e,u,e.randn(3)==0,st);
        }else if(op==19 && donor){
            if(e.randn(2))u=(*donor)[side];
            else {u[i]=(*donor)[side][i];u[j]=(*donor)[side][j];}
            ++st.imports;
        }else{
            // Insert a different shop of a served brand or another paid visit.
            auto& z=e.cache;
            for(int k=0;k<e.m;++k){
                int id=e.randn(e.m);
                if(!(e.brand[id]&z.brands) || (z.trips[i].shops&e.bit(id)))continue;
                int count=0;
                for(int h:e.patrol)count+=bool(z.trips[h].shops&e.bit(id));
                if(count>=e.g.spots[id].stocks)continue;
                e.insertStop(u[i],{e.g.spots[id].pos,0,e.randomMode()});return;
            }
            e.mutate(u,Insert);
        }
    }


    static WindowTrace solve(const Game& g,const State& s,const vector<int>& load,
            const vector<int>& future,const WindowSeed& warm,const Paths& graph,
            uint64_t salt,int mode,Clock::time_point until,WindowOptions cfg,
            SearchOptions style,WindowStats& stats,const WindowSeed* donor){
        auto start=Clock::now();
        auto cut=[&](double q){return start+chrono::duration_cast<Clock::duration>((until-start)*q);};
        bool pair=cfg.pair && s.day+1<int(g.steps.size());
        style.windowProposal=true;
        // Preserve pure TC2, coverage and TC3 lanes. No fuel at terminal.
        if(mode==0 || mode==4)style.price=cfg.price;
        style.novelty=(mode==2 || (cfg.early&&mode==0) || s.day+1==int(g.steps.size()));
        style.stockRepair=true;
        style.clusterStart=false;
        auto seedPlan=[&](const State& t,const Plan& p,const State& src,const Paths& paths){
            if(p.empty())return Plan{};
            if((src.pos.empty() || (src.pos==t.pos && src.fuel==t.fuel && src.traffic==t.traffic))
               && simulate(g,t,p).valid)return p;
            if(src.pos.size()==t.pos.size() && src.day==t.day && src.kind==t.kind)
                return rebuild(g,src,t,p,paths);
            return Plan{};
        };
        auto wa=seedPlan(s,warm.a,warm.sourceA,graph);
        auto first=search(g,s,salt,salt%8,pair?cut(.18):until,{},[&]{return wa;},style,&graph);
        WindowTrace cur;
        cur.a=move(first.best);cur.profile=mode;
        cur.middle=stepWindow(g,s,simulate(g,s,cur.a),load);
        if(!pair){cur.end=cur.middle;return cur;}
        State morning=cur.middle;
        Paths tomorrow(g,morning);
        auto wb=seedPlan(morning,warm.b,warm.sourceB,tomorrow);
        style.novelty=mode==2 || (cfg.early&&mode==0) || morning.day+1==int(g.steps.size());
        auto second=search(g,morning,salt+17,(salt+3)%8,cut(.36),{},[&]{return wb;},style,&tomorrow);
        cur.b=move(second.best);
        cur.end=stepWindow(g,morning,simulate(g,morning,cur.b),future);
        if(Clock::now()>=until || g.spots.empty())return cur;
        style.novelty=mode==2 || (cfg.early&&mode==0);
        Engine a(g,s,graph,salt+97,salt%8,until,{},{},style);
        Engine b(g,morning,tomorrow,salt+71,(salt+3)%8,until,{},{},style);
        if(a.patrol.empty())return cur;
        Pair current{a.structural(cur.a),b.structural(cur.b)};
        // Re-encoding may change the path. Keep the exact incumbent separately.
        WindowTrace best=cur;
        const int floorScore=cur.end.tc2-s.tc2;
        auto key=[&](auto& w){return windowKey(g,s,w,floorScore,cfg);};
        Pair incoming;
        if(donor){
            incoming={import(a,donor->a,donor->sourceA),import(b,donor->b,donor->sourceB)};
            if(incoming[0].empty()||incoming[1].empty())donor=nullptr;
        }
        // Within this job, use the initial tomorrow tree as a proposal guide.
        // Actual times, fuel, stocks and road loads always use the new morning.
        auto bind=[&](const State& next){
            morning=next;b.baseline.clear();
            for(int p:g.roads)b.duration[p]=g.duration(p,morning.traffic);
        };
        auto evaluate=[&](Pair& x,int op,bool sameA){
            WindowTrace trial;trial.profile=mode;trial.op=op;
            if(sameA){trial.a=cur.a;trial.middle=cur.middle;}
            else trial.middle=decode(a,x[0],trial.a,load);
            bind(trial.middle);
            if(op==17)b.repair(x[1],2,b.randn(2));
            if(cfg.schedule && (op==16 || (op==17 && a.randn(2))))schedule(b,x[1],false,stats);
            trial.end=decode(b,x[1],trial.b,future);
            return trial;
        };
        cur=evaluate(current,-1,false);
        if(key(cur)>key(best))best=cur;
        auto record=current;
        auto localBest=cur;
        array<WKey,48> history;
        history.fill(key(cur));
        array<double,21> use{},pay{};
        vector<double> losses;
        double initial=1;
        auto begin=Clock::now();
        int epoch=0,iter=0;
        while(!a.expired()){
            auto stamp=Clock::now();
            double progress=double((stamp-begin).count())/max<double>(1,(until-begin).count());
            double phase=progress*4;
            if(int(phase)>epoch){
                current=record;cur=localBest;epoch=int(phase);history.fill(key(cur));
            }
            bind(cur.middle);sync(a,current[0]);sync(b,current[1]);
            int side=a.randn(2);
            auto& e=side?b:a;
            int op=0;
            if(a.randn(2))op=e.selectMove();
            else{
                double maxRank=-1;
                for(int i=12;i<21;++i){
                    if((i==18 && (!cfg.schedule||a.supply.empty()))||(i==19&&!donor)||(i==16&&a.supply.empty()))continue;
                    double rank=pay[i]/(1+use[i])+sqrt(log(2.+iter)/(1+use[i]))+a.uniform()*.1;
                    if(rank>maxRank){maxRank=rank;op=i;}
                }
            }
            Pair x=current;
            alter(x,a,b,op,side,stats,donor?&incoming:nullptr);
            for(auto& day:x)for(auto& route:day)if(route.size()>40)route.resize(40);
            auto trial=evaluate(x,op,x[0]==current[0]);
            auto p=key(cur), q=key(trial);
            double gain=get<0>(q)-get<0>(p);
            // Once the set of served brands is stable, cool on TC2 instead
            // of performing an unconstrained random walk in the last window.
            if(gain==0 && (trial.end.day==int(g.steps.size()) || mode==2))
                gain=get<1>(q)-get<1>(p);
            if(gain<0 && losses.size()<63){
                losses.push_back(-gain);
                auto mid=losses.begin()+losses.size()/2;
                nth_element(losses.begin(),mid,losses.end());
                initial=-*mid/log(.25);
            }
            auto& past=history[iter%history.size()];
            double temp=initial*pow(.01,phase-floor(phase));
            bool accept=q>=p || (style.sa && progress<.95 &&
                ((salt%4==3)?q>=past:(gain>=0||a.uniform()<exp(gain/temp))));
            bool improved=q>key(best);
            auto& z=stats.ops[op]; ++z.attempts;++iter;++stats.iterations;
            if(improved){best=trial;++z.best;}
            if(q>key(localBest)){localBest=trial;record=x;}
            if(accept){
                current=move(x);cur=move(trial);++z.accepted;++stats.accepted;
            }
            past=key(cur);
            auto ns=chrono::duration_cast<chrono::nanoseconds>(Clock::now()-stamp).count();
            z.nanoseconds+=ns;
            double reward=(improved?3.:q>p?1.:0.)*min(1.,50000./max<int64_t>(1,ns));
            use[op]=.99*use[op]+1;pay[op]=.99*pay[op]+reward;
            if(op<12){
                e.trials[op]=use[op];e.reward[op]=pay[op];e.result.stats.iterations++;
                e.stagnant=improved?0:e.stagnant+1;
            }
        }
        return best;
    }
};

