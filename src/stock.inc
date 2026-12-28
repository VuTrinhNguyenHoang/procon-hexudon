// Strict descent on unclaimed servings. Only runs after restoring a complete
// incumbent. A quick travel estimate orders insertions, never decides feasibility.
void stockPass(Clock::time_point end){
    struct Move {int day,car,at,id,detour;};
    auto before=score();
    int offset=rng.below(days());
    for(int h=0;h<days() && Clock::now()<end;h++){
        int k=(h+offset)%days();
        auto& day=cur[k];
        for(int pass=0;pass<3 && Clock::now()<end;pass++){
            vector<Move> moves;
            int count[64]={};
            for(int i:patrol)for(Mask mask=day.trips[i].shops;mask;mask&=mask-1)
                ++count[countr_zero(mask)];
            for(int i:patrol){
                auto& path=*day.paths;
                const auto& r=day.routes[i];
                if(r.size()>=64)continue;
                for(int j=0;j<m;j++){
                    if(count[j]>=g.spots[j].stocks || (day.trips[i].shops>>j&1))continue;
                    if(Clock::now()>=end)return;
                    int p=g.spots[j].pos,from=startOf(k,i);
                    for(int q=0;q<=int(r.size());++q){
                        int dt=path.dist(from,p);
                        if(q<int(r.size())){
                            int dest=cellOf(k,r[q]);
                            dt+=path.dist(p,dest)-path.dist(from,dest);
                            from=dest;
                        }
                        moves.push_back({k,i,q,j,dt});
                    }
                }
            }
            sort(moves.begin(),moves.end(),[](auto& a,auto& b){return a.detour<b.detour;});
            bool changed=false;
            for(auto z:moves){
                if(Clock::now()>=end)return;
                // The first pass uses the fastest path, later probes can use
                // a fuel-saving path to preserve tomorrow's starting tank.
                for(int mode=0;mode<2;++mode){
                    auto& r=edit(z.day,z.car);
                    r.insert(r.begin()+z.at,Stop{int16_t(g.spots[z.id].pos),0,int8_t(mode)});
                    evaluate(false);++stats.stockTrials;
                    auto result=score();
                    if(get<0>(result)>=get<0>(before) && get<1>(result)>=get<1>(before)
                            && get<2>(result)>get<2>(before)){
                        accept();value=total();before=result;changed=true;++stats.stockWins;
                        break;
                    }
                    reject();
                }
                if(changed)break;
            }
            if(!changed)break;
        }
    }
}
