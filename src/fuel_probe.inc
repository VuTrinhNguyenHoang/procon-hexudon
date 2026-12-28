// A single common future morning per layer. No actions from the actual
// future or from the opponent are consumed. Prices are frozen within a batch.
void probeFuel(const vector<WindowNode>& nodes,Time close){
    auto& s=max_element(nodes.begin(),nodes.end(),[](auto& a,auto& b){
        return score(a.projected)<score(b.projected);
    })->projected;
    probeMorning(s,close);
}
void probeMorning(const State& s,Time close){
    if(seconds(close)<.006 || s.day>=int(g.steps.size()) || book.mode<2)return;
    vector<int> ids;
    for(int i=0;i<int(s.kind.size());++i)if(!s.kind[i])ids.push_back(i);
    if(ids.empty())return;
    if(book.mode==4 && ids.size()>1)ids.push_back(-1);
    int m=ids.size();
    int span=max(1,g.cap/4);
    vector<State> trials(2*m,s);
    vector<int> diff(m);
    for(int j=0;j<m;++j){
        for(int i=0;i<int(s.kind.size());++i)if(!s.kind[i] && (ids[j]==i || ids[j]<0)){
            auto& lo=trials[2*j].fuel[i];auto& hi=trials[2*j+1].fuel[i];
            lo=clamp(lo-span/2,0,g.cap-span);hi=lo+span;
            diff[j]+=hi-lo;
        }
    }
    auto salt=p.rng();
    double sliceSec=seconds(close)/((2*m+n-1)/n);
    if(sliceSec<.003)return;
    auto begin=Clock::now();
    vector<Plan> plans(2*m);
    vector<int> completed(2*m,0);
    p.pool.run(2*m,[&](int j){
        auto deadline=Clock::now()+chrono::duration_cast<Clock::duration>(chrono::duration<double>(sliceSec));
        if(seconds(close)<.9*sliceSec)return;
        SearchOptions clean=p.opt.local;
        clean.price=nullptr;
        clean.windowProposal=true;
        clean.novelty=s.day+1==int(g.steps.size());
        plans[j]=search(g,trials[j],salt,0,min(deadline,close),{},{},clean).best;
        completed[j]=1;
    });
    int valid=0,flip=0,excluded=0,joint=-1;
    auto& model=book.days.at(s.day);
    for(int j=0;j<m;++j){
        if(!completed[2*j]||!completed[2*j+1])continue;
        State& low=trials[2*j];State& high=trials[2*j+1];
        auto& a=plans[2*j];auto& b=plans[2*j+1];
        auto aa=simulate(g,low,a),bb=simulate(g,high,b);
        if(!aa.valid || !bb.valid)throw logic_error("bad probe order");
        auto ab=simulate(g,high,a),ba=simulate(g,low,b);
        auto key=[&](auto& r){return Score{popcount(s.brands|r.brands),popcount(r.brands),r.servings};};
        if(!ab.valid || key(aa)!=key(ab))throw logic_error("nonmonotone fuel replay");
        if(key(ab)>key(bb))++flip;
        // Both constraints see the same pool of orders. Remove search noise
        // when a proposed improvement was already feasible with less fuel.
        auto highScore=max(key(bb),key(ab));
        auto lowScore=ba.valid?max(key(aa),key(ba)):key(aa);
        if(get<0>(highScore)!=get<0>(lowScore)){++excluded;continue;}
        int delta=get<1>(highScore)-get<1>(lowScore);
        if(delta<0)throw logic_error("negative price");
        int i=ids[j];
        if(i<0){
            model.joint.add(delta,diff[j]);joint=delta;
        }else{
            model.team.add(delta,diff[j]);
            model.individual[i].add(delta,diff[j]);
            ++valid;
        }
        // Use ONE feasible joint plan for all thresholds. Multiple patrols
        // cannot assume mutually exclusive rendezvous with the same supplier.
        if(book.mode==4 && (i<0 || m==1)){
            const auto& route=key(ab)>key(bb)?a:b;
            State reduced=high;
            for(int car:ids)if(car>=0){
                int need=requiredFuel(g,high,route,car);
                reduced.fuel[car]=need;
                model.demand[car]={need};
            }
            auto check=simulate(g,reduced,route);
            if(!check.valid || key(check)!=highScore)throw logic_error("incompatible joint thresholds");
            model.supplyPos=s.pos;
        }
    }
    if(book.mode==4 && model.supplyPos!=s.pos){
        model.supplyPos.clear();
        for(auto& x:model.demand)x.clear();
        fill(model.reference.begin(),model.reference.end(),-1);
        fill(model.limit.begin(),model.limit.end(),2*g.cap/3);
    }
    book.refresh(g,s);
    cerr<<"fprobe source="<<root.day<<" future="<<s.day<<" valid="<<valid
        <<" reversed="<<flip<<" excluded="<<excluded<<" joint="<<joint
        <<" elapsed="<<chrono::duration<double>(Clock::now()-begin).count()<<" prices=";
    for(int i:ids)if(i>=0)cerr<<i<<'/'<<model.price[i]<<'/'<<model.limit[i]<<',';
    cerr<<'\n';
}

