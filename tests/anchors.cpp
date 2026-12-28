#include "anchors.hpp"
#include <cassert>
#include <iostream>
using namespace orbit;
Chain path(int a,int b){return {Plan{{a}},Plan{{b}}};}
int main(){
    AnchorBank bank;
    bank.offer({}, {10,20,3},2);
    bank.offer(path(1,1),{10,20,3},1);
    assert(bank.entries.empty());
    for(int i=0;i<5;i++)bank.offer(path(1,i),{10,20,i},2);
    bank.offer(path(1,4),{10,20,4},2);
    assert(bank.entries.size()==2 && bank.entries.back().path==path(1,3));
    bank.offer(path(2,0),{10,19,0},2);
    auto a=bank.pick(path(1,4),4);
    assert(a.size()==3 && a[1]==path(2,0) && a[2]==path(1,3));
    for(int i=3;i<=30;++i)bank.offer(path(i,0),{9,i,0},2);
    assert(bank.entries.size()==20 && bank.pick(path(5,1),5).size()==5);
    assert(bank.pick(path(5,1),1)[0]==path(5,1));
    assert(bank.pick(path(1,3),2)[1]==path(1,4));
    assert(bank.pick(path(1,4),0).empty());
    std::cout<<"anchor bank OK\n";
}
