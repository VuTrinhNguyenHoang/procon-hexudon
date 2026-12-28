// Inside Chain. Attack a missing label without requiring the temporary
// loss of a neighbouring visit to survive an independent Metropolis step.
bool relay(){
    if(patrol.size()<2)return false;
    int count=0;
    for(auto& d:cur)count+=popcount(allBrands&~d.brands);
    if(!count)return false;
    int x=rng.below(count),k=0;
    Mask miss=0;
    for(;k<days();++k){
        miss=allBrands&~cur[k].brands;
        int size=popcount(miss);
        if(x<size)break;
        x-=size;
    }
    while(x--)miss&=miss-1;
    auto& targets=shopsOf[countr_zero(miss)];
    int id=targets[rng.below(targets.size())];
    if(!insertNear(k,id))return false;
    int i=putCar;
    auto& r=cur[k].routes[i];
    int at=-1;
    // Nearest untimed shop on either side. Preserve explicit rendezvous.
    int side=rng.below(2)?1:-1;
    for(int gap=1;gap<int(r.size()) && at<0;++gap){
        for(int dir:{side,-side}){
            int q=putAt+dir*gap;
            if(q<0 || q>=int(r.size()))continue;
            auto s=r[q];
            if(s.t || s.link>=0 || g.shop[s.p]<0)continue;
            int j=g.shop[s.p];
            if(!(cur[k].trips[i].shops>>j&1))continue;
            at=q;break;
        }
    }
    if(at<0)return false;
    int brand=g.spots[g.shop[r[at].p]].brand;
    int to=-1,index=-1,shop=-1;
    double best=1e9;
    for(int j:patrol)if(j!=i && cur[k].routes[j].size()<24){
        for(int b:shopsOf[brand]){
            if(cur[k].trips[j].shops>>b&1)continue;
            int q=0;double extra=place(k,j,g.spots[b].pos,q);
            if(extra<best){best=extra;to=j;index=q;shop=b;}
        }
    }
    if(to<0)return false;
    r.erase(r.begin()+at);
    auto& dst=edit(k,to);
    dst.insert(dst.begin()+index,Stop{int16_t(g.spots[shop].pos),0,int8_t(randomMode())});
    return true;
}
