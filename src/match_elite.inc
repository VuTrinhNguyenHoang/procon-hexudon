// Local to this morning. Input lines have been validated on the central forecast.
struct MatchElite {
    using Signature=vector<tuple<uint64_t,int,int>>;
    struct Item {WindowLine line; Score gain; Signature sig; pair<int,Score> stress;};
    vector<Item> pool;
    void offer(const WindowLine& x,const State& from,int days){
        if(days<=0 || int(x.actions.size())!=days)return;
        Score gain{popcount(x.state.brands)-popcount(from.brands),x.state.tc2-from.tc2,x.state.tc3-from.tc3};
        for(auto& e:pool)if(e.line.actions==x.actions){e.gain=max(gain,e.gain);return;}
        pool.push_back({x,gain,{},{}});
    }
    // Record credited brands, overnight cell and first contact tick per car-day.
    static void trace(const Game& g,const State& s,const Plan& a,Signature& sig){
        int n=a.size(),steps=g.steps[s.day];
        vector<vector<int>> suppliers(steps+1);
        vector<int> visits(g.spots.size());
        sig.resize(sig.size()+n);
        for(int kind:{1,0})for(int i=0;i<n;i++)if(s.kind[i]==kind){
            int p=s.pos[i],t=0,meet=0;
            uint64_t seen=0,labels=0;
            for(int move:a[i]){
                int end=t+(move<0?-move:g.duration(p,s.traffic));
                while(t<end){
                    if(++t==end && move>=0)p=g.adj[p][move];
                    auto& cars=suppliers[t];
                    if(kind){cars.push_back(p);continue;}
                    int j=g.shop[p];
                    if(j>=0 && !(seen>>j&1)){
                        seen|=1ULL<<j;
                        if(visits[j]++<g.spots[j].stocks)labels|=1ULL<<g.spots[j].brand;
                    }
                    if(!meet && find(cars.begin(),cars.end(),p)!=cars.end())meet=t;
                }
            }
            sig[sig.size()-n+i]={labels,p,meet};
        }
    }
    static int distance(const Signature& a,const Signature& b){
        int d=0;
        for(size_t i=0;i<a.size();i++){
            auto [u,p,t]=a[i];auto [v,q,r]=b[i];
            d+=(u!=v)+(p!=q)+(t!=r);
        }
        return d;
    }
    vector<WindowLine> pick(const Game& g,const State& root,const array<vector<Load>,7>& loads,int limit){
        vector<WindowLine> out;
        stable_sort(pool.begin(),pool.end(),[](auto& a,auto& b){return betterLine(a.line,b.line);});
        int cap=min<int>(pool.size(),max(limit,int(pool.size()+1)/2));
        vector<Item*> live;
        for(int j=0;j<cap;j++){
            auto& e=pool[j];
            if(popcount(e.line.state.brands)!=popcount(pool.front().line.state.brands))break;
            e.sig.clear();
            bool valid=true;
            for(int q=0;q<3;q++){
                State s=root;
                for(auto& a:e.line.actions){
                    auto r=simulate(g,s,a);
                    if(!r.valid)break;
                    if(!q)trace(g,s,a,e.sig);
                    s=stepWindow(g,s,r,loads[q][s.day]);
                }
                if(!q && (s.day!=int(g.steps.size()) || score(s)!=score(e.line.state))){valid=false;break;}
                auto result=make_pair(s.day,score(s));
                e.stress=q?min(e.stress,result):result;
            }
            if(valid)live.push_back(&e);
        }
        vector<Item*> used;
        while(!live.empty() && int(out.size())<limit){
            auto rank=[&](Item* e){
                int d=1000000;
                for(auto x:used)d=min(d,distance(e->sig,x->sig));
                int lane=out.size()%5;
                return tuple{lane==1 || lane==4?d:0,lane==2?e->gain:Score{},
                    lane==3?e->stress:pair<int,Score>{},score(e->line.state),d};
            };
            auto it=max_element(live.begin(),live.end(),[&](auto a,auto b){return rank(a)<rank(b);});
            used.push_back(*it);out.push_back((*it)->line);live.erase(it);
        }
        return out;
    }
};
