#pragma once
#include "planner.hpp"
#include <algorithm>
namespace orbit {
// Complete schedules are different even if today's action agrees.
struct AnchorBank {
    using Rank=std::tuple<int,int,int>;
    struct Entry {Rank key; Chain path;};
    std::vector<Entry> entries;
    void offer(const Chain& path,Rank key,int days){
        if(days<1 || int(path.size())!=days)return;
        for(auto& z:entries)if(z.path==path)return;
        int siblings=0;
        for(auto& z:entries)if(z.path.front()==path.front())++siblings;
        if(siblings>=2){
            auto it=std::find_if(entries.rbegin(),entries.rend(),[&](auto& z){return z.path.front()==path.front();});
            if(it->key>=key)return;
            entries.erase(std::prev(it.base()));
        }
        auto pos=std::find_if(entries.begin(),entries.end(),[&](auto& z){return z.key<key;});
        entries.insert(pos,{key,path});
        if(entries.size()>20)entries.pop_back();
    }
    std::vector<Chain> pick(const Chain& winner,int limit)const{
        std::vector<Chain> out;
        if(limit<=0)return out;
        if(!winner.empty())out.push_back(winner);
        if(!entries.empty() && int(out.size())<limit && entries.front().path!=winner)
            out.push_back(entries.front().path);
        for(bool distinct:{true,false})for(auto& e:entries){
            if(int(out.size())>=limit)break;
            if(std::find(out.begin(),out.end(),e.path)!=out.end())continue;
            if(distinct && std::any_of(out.begin(),out.end(),[&](auto& x){return x.front()==e.path.front();}))continue;
            out.push_back(e.path);
        }
        return out;
    }
};
}
