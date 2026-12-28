#include "planner.hpp"
#include <algorithm>
#include <iostream>
#include <cmath>
#include <sched.h>

using namespace orbit;
using namespace std;

static void dump(ostream& o,int x) {o<<x;}
template<class T> static void dump(ostream& o,const vector<T>& v) {
    o<<'[';
    bool first=true;
    for(const auto& x:v) {if(!first)o<<','; first=false; dump(o,x);}
    o<<']';
}
static Plan parsePlan(const Json& j) {
    if(j.t!=Json::Arr) throw invalid_argument("plan");
    Plan p;
    for(auto& row:j.a) {
        if(row.t!=Json::Arr) throw invalid_argument("actions");
        p.emplace_back();
        for(auto& a:row.a) {
            if(a.t!=Json::Num || !(a.n>=-256 && a.n<=5) || trunc(a.n)!=a.n)
                throw invalid_argument("action");
            p.back().push_back(int(a.n));
        }
    }
    return p;
}
static string check(const Json& req) {
    auto g=readGame(req["problem"]);
    auto obs=req["state"];
    auto s=readState(g,obs);
    Load today(g.n);
    if(req["plans"].size()!=size_t(g.players)) throw invalid_argument("players");
    ostringstream out;
    out<<R"({"valid":true,"results":[)";
    for(int i=0;i<g.players;i++) {
        if(i) {
            out<<',';
            for(auto& [key,v]:obs.o) if(key=="agents")
                v=obs["others"][i-1]["agents"];
            s=readState(g,obs);
        }
        auto r=simulate(g,s,parsePlan(req["plans"][i]));
        if(!r.valid) return R"({"valid":false})";
        for(int c:g.roads) today[c]+=r.stays[c];
        vector<int> brands;
        for(int b=0;b<64;b++) if(r.brands>>b&1) brands.push_back(b);
        out<<R"({"pos":)"; dump(out,r.pos);
        out<<R"(,"fuel":)"; dump(out,r.fuel);
        out<<R"(,"stays":)"; dump(out,r.stays);
        out<<R"(,"brands":)"; dump(out,brands);
        out<<R"(,"servings":)"<<r.servings<<'}';
    }
    out<<R"(],"traffic":)"; dump(out,traffic(g,s.prev,today));
    out<<'}';
    return out.str();
}

static Options options(const Json& cfg) {
    Options o;
    auto read=[&](const char* k,bool& flag){
        if(!cfg.has(k))return;
        if(cfg[k].t!=Json::Bool)throw invalid_argument(k);
        flag=cfg[k].b;
    };
    read("window_capacity",o.window.capacity); read("window_anchor",o.window.anchor);
    read("window_scenarios",o.window.scenarios);
    read("window",o.window.enabled);read("window_pair",o.window.pair);
    read("window_schedule",o.window.schedule);read("window_early",o.window.early);
    read("window_fuel",o.window.fuel);read("window_rollout",o.window.rollout);
    read("sa",o.local.sa); read("alns",o.local.alns); read("beam_repair",o.local.beam);
    read("joint",o.local.joint); read("elite",o.elite); read("diversity",o.diversity);
    read("forecast",o.forecast); read("adaptive",o.adaptive); read("robust",o.robust);
    read("rival",o.rival); read("frontier",o.frontier);
    read("two_day",o.twoDay);
    read("matched_fleet",o.matchedFleet); read("fleet_rivals",o.fleetRivals);
    read("triple",o.triple); read("endgame",o.endgame); read("multi",o.multi);
    read("polish",o.polish); read("joint_root",o.jointRoot);
    read("race",o.race); read("mix_rival",o.mixRival); read("omit_rival",o.omitRival);
    read("replay_seed",o.replaySeed); read("replicas",o.replicas);
    read("learn_value",o.learnValue); read("credit",o.credit); read("cluster",o.local.cluster);
    auto number=[&](const char* key,double& dest,double hi) {
        if(!cfg.has(key))return;
        auto& v=cfg[key];
        if(v.t!=Json::Num || !isfinite(v.d()) || v.d()<0 || v.d()>hi)throw invalid_argument(key);
        dest=v.d();
    };
    number("local_novelty",o.local.novelty,128);
    number("local_serving",o.local.serving,1);
    number("last_serving",o.local.lastServing,1);
    number("stranded",o.local.stranded,10);
    number("global_serving",o.globalServing,1);
    number("global_novelty",o.globalNovelty,128);
    number("mobility",o.mobility,5);
    number("fleet_serving",o.fleetServing,1);
    number("next_coverage",o.nextCoverage,1);
    number("risk",o.risk,1);
    double fuelMode=0;
    number("fuel_mode",fuelMode,4);
    if(fuelMode!=floor(fuelMode))throw invalid_argument("fuel_mode");
    o.window.fuelMode=int(fuelMode);
    // Full-horizon search, off unless chain_share is set. See chain.hpp for units.
    auto& w=o.window;
    read("multi_anchor",w.multiAnchor);
    read("match_elite",w.matchElite);
    read("chain_relay",w.relay);read("stock_pass",w.stock);
    read("carry_chain",w.carryChain);read("chain_race",w.chainRace);
    number("chain_share",w.chain,1);
    number("chain_hot",w.chainHot,10);number("chain_cold",w.chainCold,10);
    number("chain_serving",w.chainServing,1);number("chain_polish",w.chainPolish,1);
    number("chain_slack",w.chainSlack,10);number("chain_learn",w.chainLearn,1);
    number("chain_margin",w.chainMargin,1000);number("chain_ruin",w.chainRuin,100);
    double rounds=w.chainRounds,force=w.chainForce;
    number("chain_rounds",rounds,64);number("chain_force",force,100);
    w.chainRounds=int(rounds);w.chainForce=int(force);
    double roots=0;
    number("roots",roots,32);
    if(roots!=floor(roots))throw invalid_argument("roots");
    o.roots=int(roots);
    o.local.adaptive=o.adaptive;
    o.width=clamp<int>(cfg["width"].i(),0,80);
    o.horizon=clamp<int>(cfg["horizon"].i(),0,10);

    return o;
}

int main(int argc,char** argv) try {
    ios::sync_with_stdio(false);
    cpu_set_t cpus;
    if(sched_getaffinity(0,sizeof(cpus),&cpus))throw runtime_error("affinity");
    int threads=CPU_COUNT(&cpus);
    uint64_t seed=0;
    Options opt;
    for(int i=1;i<argc;i+=2) {
        string a=argv[i];
        if(i+1==argc)throw invalid_argument(a);
        if(a=="--threads")threads=clamp(stoi(argv[i+1]),1,CPU_COUNT(&cpus));
        else if(a=="--seed")seed=stoull(argv[i+1]);
        else if(a=="--config")opt=options(js::parseFile(argv[i+1]));
        else throw invalid_argument(a);
    }
    Pool pool(threads);
    unique_ptr<Planner> solver;
    cerr<<"ORBIT local threads="<<threads<<" seed="<<seed<<'\n';
    string line;
    while(getline(cin,line)) {
        const auto start=Clock::now();
        try {
            auto req=js::parse(line);
            auto phase=req["phase"].s;
            if(phase=="simulate"){cout<<check(req)<<endl; continue;}
            auto ms=clamp<long long>(req["timeLimitMs"].i(),1,3600000);
            Time stop=start+chrono::milliseconds(ms-min<long long>(450,ms/8));
            ostringstream out;
            out<<R"({"requestId":)"<<req["requestId"].i()<<R"(,"answer":)";
            if(phase=="select") {
                solver=make_unique<Planner>(readGame(req["problem"]),pool,opt,seed);
                dump(out,solver->select(stop));
            } else if(phase=="plan" && solver) {
                solver->policy.clear();
                for(const auto& a:req["proposals"].a) {
                    try {solver->policy.push_back(parsePlan(a));}
                    catch(const invalid_argument&) {}
                }
                dump(out,solver->plan(req["state"],stop,
                     !req.has("previousAccepted")||req["previousAccepted"].b));
            } else throw invalid_argument("select before plan");
            cout<<out.str()<<"}"<<endl;
        } catch(const exception& e) {
            cerr<<"rejected: "<<e.what()<<'\n';
            cout<<R"({"valid":false})"<<endl;
        }
    }
} catch(const exception& e){cerr<<e.what()<<'\n';return 2;}
