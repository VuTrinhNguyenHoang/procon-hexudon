// Solo-only postprocessing: reroute a single supplier without changing patrol commands.
// At fixed time / cell each label contains patrol fuel after this step's refill.
// A bounded label set limits computation. If no feasible path survives, keep the input.
static void improveSupply(const Problem &P, vector<vector<int>>& acts, int mode) {
    const int S=P.steps[0],N=P.N,n=P.n;
    if(!mode || P.players!=1 || n>8 || n-(int)P.patrols.size()!=1 || S>200 || P.fuelLimit>30000) return;
    int ref=find(P.type.begin(),P.type.end(),1)-P.type.begin();
    vector<int> dt(N),df(N);
    for(int c=0;c<N;c++) cellCost(P.terr[c],P.roadIdx[c]<0?0:P.status0[P.roadIdx[c]],dt[c],df[c]);
    using Fuel=array<short,8>;
    vector<Fuel> spend(S+1),remain(S+1);
    vector<unsigned char> active((S+1)*N);
    vector<int> pressure(N),last(n);
    for(int i:P.patrols){
        int pos=P.pos0[i],t=0;
        for(int a:acts[i]){
            int d=a<0?-a:dt[pos];
            if(t+d>S) return;
            for(int j=1;j<=d;j++){
                ++t;
                if(j==d && a>=0){
                    spend[t][i]=df[pos]; pos=P.nb[pos][a];
                    if(pos<0) return;
                }
                active[t*N+pos]|=(1<<i);
                ++pressure[pos];
            }
        }
        if(t!=S) return;
        last[i]=pos;
        for(int t=S-1;t>=0;--t) remain[t][i]=remain[t+1][i]+spend[t+1][i];
    }
    struct Label { Fuel f{}; int pred=-1,act=-1,loss=0,merit=0; };
    constexpr int L=3;
    struct Layer { int size=0; Label v[L]; };
    vector<Layer> dp((S+1)*N);
    auto& origin=dp[P.pos0[ref]];
    origin.size=1;
    for(int i:P.patrols) origin.v[0].f[i]=P.fuel0[i];
    auto rank=[&](Label& x,int t){
        int merit=-x.loss;
        for(int i:P.patrols){
            int f=x.f[i]-remain[t][i];
            merit+=min(f,72)*2+min(f,42)+min(f,18)*2+min(f,0)*4;
        }
        x.merit=merit;
    };
    vector<int> penalty(N);
    for(int p:P.roads){
        int prev=(int)P.ourPrev[P.roadIdx[p]];
        penalty[p]=mode*(pressure[p]>=2?1:(pressure[p]+prev==1?5:3));
    }
    auto step=[&](Label& x,int t,int pos){
        int mask=active[t*N+pos];
        for(int i:P.patrols){
            x.f[i]-=spend[t][i];
            if(x.f[i]<0) return false;
            if(mask&(1<<i)) x.f[i]=P.fuelLimit;
        }
        x.loss+=penalty[pos];
        return true;
    };
    auto insert=[&](int t,int pos,Label& x){
        auto& layer=dp[t*N+pos];
        int worst=0;
        for(int j=0;j<layer.size;++j){
            if(layer.v[j].f==x.f){
                if(layer.v[j].loss>x.loss){ rank(x,t); layer.v[j]=x; }
                return;
            }
            if(layer.v[j].merit<layer.v[worst].merit) worst=j;
        }
        rank(x,t);
        if(layer.size<L) layer.v[layer.size++]=x;
        else if(x.merit>layer.v[worst].merit) layer.v[worst]=x;
    };
    for(int t=0;t<S;t++) for(int c=0;c<N;c++){
        auto &layer=dp[t*N+c];
        for(int j=0;j<layer.size;j++){
            Label x=layer.v[j];
            x.pred=(t*N+c)*L+j; x.act=-1;
            if(step(x,t+1,c)) insert(t+1,c,x);
            if(t+dt[c]>S) continue;
            x=layer.v[j]; x.pred=(t*N+c)*L+j;
            bool ok=true;
            for(int z=1;z<dt[c];z++) if(!step(x,t+z,c)){ok=false;break;}
            if(!ok) continue;
            for(int a=0;a<6;a++){
                int p=P.nb[c][a]; if(p<0)continue;
                Label y=x; y.act=a;
                if(step(y,t+dt[c],p)) insert(t+dt[c],p,y);
            }
        }
    }
    int best=INT_MIN,id=-1;
    for(int c=0;c<N;c++) for(int j=0;j<dp[S*N+c].size;j++){
        auto& label=dp[S*N+c].v[j];
        int merit=label.merit;
        for(int i:P.patrols){
            int dist=max(abs(c%P.W-last[i]%P.W),abs(c/P.W-last[i]/P.W));
            merit-=max(0,2*dist-label.f[i])*4;
        }
        if(merit>best){best=merit;id=(S*N+c)*L+j;}
    }
    if(id<0)return;
    vector<int> plan;
    while(id/L>=N){
        auto &x=dp[id/L].v[id%L];
        plan.push_back(x.act); id=x.pred;
    }
    reverse(plan.begin(),plan.end());
    acts[ref]=move(plan);
}
