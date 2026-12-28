// DC (04/12/2026): brand-assignment decomposition of today's team problem, used as a start plan.
// On the TC3 maps a spot's stock never runs out, so today's servings are the sum over patrols of the distinct spots each
// visits, and the patrols are coupled only by brand cover, the refueler and traffic. Per patrol: orienteering SA (most
// distinct spots within the day's steps on the fastest legs, free fuel) with a set of brands it must collect. H = brands the
// unconstrained routes miss; every assignment of H to patrols is scored by DP over subsets, and H grows by the brands the
// chosen routes still miss. On kh_02 day 3 this reaches the exact optimum (124, MILP-proven) in ~1.5 s; alpha's SA reached 120.
// Fuel is ignored here: the caller adds refuel meetings with the searcher's own tools.
#pragma once
#include "planner.hpp"

namespace alpha {

struct DcOP {
    int n = 0, S = 0;
    vector<int> d0;                 // patrol dawn key -> spot
    const vector<vector<int>>* d;   // spot -> spot
    vector<char> skip;              // the dawn spot (collected at tick 0) and spots without stock
    const vector<int>* brandOf;
    vector<char> reqB;
    int nReq = 0, startBrand = -1;
    int fcap = -1;                  // no refueler in the team: fuel along the fastest legs <= dawn fuel (-1 = free fuel)
    vector<int> f0;
    const vector<vector<int>>* f = nullptr;
    int fuel(const vector<int>& r) const {
        if (r.empty()) return 0;
        int u = f0[r[0]];
        for (size_t k = 1; k < r.size(); ++k) u += (*f)[r[k - 1]][r[k]];
        return u;
    }
    bool fuelOK(const vector<int>& r) const { return fcap < 0 || fuel(r) <= fcap; }
    int len(const vector<int>& r) const {
        if (r.empty()) return 0;
        int t = d0[r[0]];
        for (size_t k = 1; k < r.size(); ++k) t += (*d)[r[k - 1]][r[k]];
        return t;
    }
    int insCost(const vector<int>& r, int pos, int s) const {
        int prevTo = pos == 0 ? d0[s] : (*d)[r[pos - 1]][s];
        if (pos == (int)r.size()) return prevTo;
        int old = pos == 0 ? d0[r[0]] : (*d)[r[pos - 1]][r[pos]];
        return prevTo + (*d)[s][r[pos]] - old;
    }
    int reqCov(const vector<int>& r) const {
        if (!nReq) return 0;
        thread_local vector<char> got;
        got.assign(reqB.size(), 0);
        int c = 0;
        if (startBrand >= 0 && reqB[startBrand]) { got[startBrand] = 1; ++c; }
        for (int s : r) { int b = (*brandOf)[s]; if (reqB[b] && !got[b]) { got[b] = 1; ++c; } }
        return c;
    }
};

struct DcRes { int cnt = -1, len = 0; vector<int> route; };

// restarts of greedy fill + SA (value 1e6 x required brands + 1000 x spots - steps) until tEnd (at least one restart)
inline DcRes dcSolveOP(const DcOP& op, double tEnd, uint32_t seed) {
    std::mt19937 rng(seed);
    std::uniform_real_distribution<double> U(0, 1);
    DcRes R;
    const long ITER = 100000;
    auto val = [&](const vector<int>& x, int l) { return 1e6 * op.reqCov(x) + 1000.0 * x.size() - l; };
    do {
        vector<int> r; vector<char> in(op.n, 0); int L = 0;
        for (int b = 0; b < (int)op.reqB.size(); ++b) {
            if (!op.reqB[b] || b == op.startBrand) continue;
            int bs = -1, bp = -1, bc = 1 << 29;
            for (int s = 0; s < op.n; ++s) if ((*op.brandOf)[s] == b && !op.skip[s])
                for (int p = 0; p <= (int)r.size(); ++p) {
                    int c = op.insCost(r, p, s);
                    if (c >= bc) continue;
                    if (op.fcap >= 0) { vector<int> t = r; t.insert(t.begin() + p, s); if (!op.fuelOK(t)) continue; }
                    bc = c; bs = s; bp = p;
                }
            if (bs >= 0 && L + bc <= op.S) { r.insert(r.begin() + bp, bs); in[bs] = 1; L += bc; }
        }
        while (true) {
            int bs = -1, bp = -1, bc = 1 << 29, ties = 0;
            for (int s = 0; s < op.n; ++s) {
                if (in[s] || op.skip[s]) continue;
                for (int p = 0; p <= (int)r.size(); ++p) {
                    int c = op.insCost(r, p, s);
                    if (L + c > op.S || c > bc) continue;
                    if (op.fcap >= 0) { vector<int> t = r; t.insert(t.begin() + p, s); if (!op.fuelOK(t)) continue; }
                    if (c < bc) { bc = c; bs = s; bp = p; ties = 1; }
                    else if (c == bc && (int)(rng() % ++ties) == 0) { bs = s; bp = p; }
                }
            }
            if (bs < 0) break;
            r.insert(r.begin() + bp, bs); in[bs] = 1; L += bc;
        }
        double cv = val(r, L);
        auto keep = [&] {
            if (op.reqCov(r) < op.nReq || !op.fuelOK(r)) return;
            if ((int)r.size() > R.cnt || ((int)r.size() == R.cnt && L < R.len)) { R.cnt = r.size(); R.len = L; R.route = r; }
        };
        keep();
        vector<int> t; t.reserve(op.n);
        for (long it = 0; it < ITER; ++it) {
            double T = 400.0 * std::pow(0.3 / 400.0, (double)it / ITER);
            t = r;
            int m = t.size(), mv = rng() % 6, add = -1, rem = -1;
            if (mv == 0) { int s = rng() % op.n; if (in[s] || op.skip[s]) continue; t.insert(t.begin() + rng() % (m + 1), s); add = s; }
            else if (mv == 1) { if (!m) continue; int a = rng() % m; rem = t[a]; t.erase(t.begin() + a); }
            else if (mv == 2) { if (!m) continue; int s = rng() % op.n; if (in[s] || op.skip[s]) continue; int a = rng() % m; rem = t[a]; t[a] = s; add = s; }
            else if (mv == 3) {
                if (m < 2) continue;
                int k = 1 + rng() % std::min(3, m - 1), a = rng() % (m - k + 1);
                vector<int> seg(t.begin() + a, t.begin() + a + k);
                t.erase(t.begin() + a, t.begin() + a + k);
                t.insert(t.begin() + rng() % (t.size() + 1), seg.begin(), seg.end());
            } else if (mv == 4) { if (m < 2) continue; int a = rng() % m, b = rng() % m; if (a > b) std::swap(a, b); if (a == b) continue; std::reverse(t.begin() + a, t.begin() + b + 1); }
            else { if (m < 2) continue; int a = rng() % m, b = rng() % m; if (a == b) continue; std::swap(t[a], t[b]); }
            int tl = op.len(t);
            if (tl > op.S || !op.fuelOK(t)) continue;
            double tv = val(t, tl);
            if (tv >= cv || U(rng) < std::exp((tv - cv) / T)) {
                r.swap(t); L = tl; cv = tv;
                if (add >= 0) in[add] = 1;
                if (rem >= 0) in[rem] = 0;
                keep();
            }
        }
    } while (nowSec() < tEnd);
    return R;
}

// Day-0 spot order per patrol (spot keys) for the best brand assignment found by tEnd. total = servings of the plan with
// free fuel; missing = coverable brands it does not collect. False when nothing is usable.
inline bool decompOrders(const Ctx& C, double tEnd, uint32_t seed, int maxH, double opSec,
                         vector<vector<int>>& orders, int& total, int& missing) {
    const Board& b = *C.B;
    const int nP = C.nP, nS = C.nS, nB = std::max(1, b.nBrands);
    if (nP == 0 || nS == 0) return false;
    vector<vector<int>> dsp(nS, vector<int>(nS)), fsp(nS, vector<int>(nS));
    for (int s = 0; s < nS; ++s) for (int t = 0; t < nS; ++t) { dsp[s][t] = C.L(0, s, t).t; fsp[s][t] = C.L(0, s, t).f; }
    const bool capF = C.nR == 0;
    vector<int> brandOf(nS);
    for (int s = 0; s < nS; ++s) brandOf[s] = b.spots[s].brand;
    std::map<std::pair<int, int>, int> gOf; vector<int> gKey, gCap;
    auto gk = [&](int i) { return std::make_pair(C.pStartKey[i], capF ? C.pStartFuel[i] : -1); };
    for (int i = 0; i < nP; ++i) if (!gOf.count(gk(i))) { gOf[gk(i)] = gKey.size(); gKey.push_back(C.pStartKey[i]); gCap.push_back(gk(i).second); }
    vector<DcOP> base(gKey.size());
    std::set<int> allB;  // brands some patrol can reach today
    for (size_t g = 0; g < gKey.size(); ++g) {
        DcOP& op = base[g];
        op.n = nS; op.S = C.S; op.d = &dsp; op.brandOf = &brandOf; op.skip.assign(nS, 0); op.reqB.assign(nB, 0);
        op.d0.resize(nS); op.f0.resize(nS); op.f = &fsp; op.fcap = gCap[g];
        for (int t = 0; t < nS; ++t) { op.d0[t] = C.L(0, gKey[g], t).t; op.f0[t] = C.L(0, gKey[g], t).f; }
        for (int t = 0; t < nS; ++t) if (b.spots[t].stock <= 0) op.skip[t] = 1;
        int k = b.spotAt[C.keyCell[gKey[g]]];
        if (k >= 0) { op.skip[k] = 1; if (b.spots[k].stock > 0) { op.startBrand = brandOf[k]; allB.insert(brandOf[k]); } }
        for (int t = 0; t < nS; ++t) if (!op.skip[t] && op.d0[t] <= C.S) allB.insert(brandOf[t]);
    }
    std::map<std::pair<int, vector<int>>, DcRes> memo;
    uint32_t jobSeed = seed;
    {   // quick screen (0.15 s per dawn cell): a brand-heavy day (TC2 maps) misses more than maxH brands; stop at once
        std::set<int> cov;
        for (size_t g = 0; g < gKey.size(); ++g) {
            DcRes r = dcSolveOP(base[g], nowSec() + std::min(0.15, opSec), jobSeed = jobSeed * 1664525u + 1013904223u);
            for (int s : r.route) cov.insert(brandOf[s]);
            if (base[g].startBrand >= 0) cov.insert(base[g].startBrand);
        }
        int miss0 = 0;
        for (int br : allB) if (!cov.count(br)) ++miss0;
        if (miss0 > maxH) return false;
    }
    vector<int> H;
    vector<vector<int>> bestOrd; int bestTot = -1, bestMiss = 1 << 20;
    for (int round = 0; round < 8; ++round) {
        const int m = H.size(), full = (1 << m) - 1;
        vector<std::pair<int, vector<int>>> jobs;
        for (size_t g = 0; g < gKey.size(); ++g)
            for (int sub = 0; sub <= full; ++sub) {
                vector<int> R;
                for (int i = 0; i < m; ++i) if (sub >> i & 1) R.push_back(H[i]);
                if (!memo.count({(int)g, R})) jobs.push_back({(int)g, R});
            }
        bool late = false;
        for (size_t j = 0; j < jobs.size(); ++j) {
            double left = tEnd - nowSec();
            if (left <= 0 && round > 0) { late = true; break; }
            double slot = std::min(opSec, std::max(0.0, left) / (jobs.size() - j));
            DcOP op = base[jobs[j].first];
            for (int br : jobs[j].second) if (!op.reqB[br]) { op.reqB[br] = 1; ++op.nReq; }
            memo[jobs[j]] = dcSolveOP(op, nowSec() + slot, jobSeed = jobSeed * 1664525u + 1013904223u);
        }
        if (late) break;  // out of time inside a round: keep the best complete round
        auto val = [&](int i, int sub) {
            vector<int> R;
            for (int q = 0; q < m; ++q) if (sub >> q & 1) R.push_back(H[q]);
            int g = gOf[gk(i)];
            const DcRes& r = memo[{g, R}];
            return r.cnt < 0 ? -1 : r.cnt + (base[g].startBrand >= 0 ? 1 : 0);
        };
        vector<int> bv(full + 1, -1); vector<vector<int>> ba(full + 1);
        bv[0] = 0;
        for (int i = 0; i < nP; ++i) {
            vector<int> nv(full + 1, -1); vector<vector<int>> na(full + 1);
            for (int mask = 0; mask <= full; ++mask) {
                if (bv[mask] < 0) continue;
                int rest = full & ~mask;
                for (int sub = rest;; sub = (sub - 1) & rest) {
                    int v = val(i, sub);
                    if (v >= 0 && bv[mask] + v > nv[mask | sub]) { nv[mask | sub] = bv[mask] + v; na[mask | sub] = ba[mask]; na[mask | sub].push_back(sub); }
                    if (!sub) break;
                }
            }
            bv.swap(nv); ba.swap(na);
        }
        if (bv[full] < 0) break;  // H cannot be split among the patrols: keep the previous round
        vector<vector<int>> ord(nP);
        std::set<int> cov;
        for (int i = 0; i < nP; ++i) {
            vector<int> R;
            for (int q = 0; q < m; ++q) if (ba[full][i] >> q & 1) R.push_back(H[q]);
            int g = gOf[gk(i)];
            ord[i] = memo[{g, R}].route;
            for (int s : ord[i]) cov.insert(brandOf[s]);
            if (base[g].startBrand >= 0) cov.insert(base[g].startBrand);
        }
        vector<int> miss;
        for (int br : allB) if (!cov.count(br)) miss.push_back(br);
        if ((int)miss.size() < bestMiss || ((int)miss.size() == bestMiss && bv[full] > bestTot)) { bestMiss = miss.size(); bestTot = bv[full]; bestOrd = ord; }
        if (miss.empty() || m + (int)miss.size() > maxH || nowSec() >= tEnd) break;
        H.insert(H.end(), miss.begin(), miss.end());
    }
    if (bestTot < 0) return false;
    orders = bestOrd; total = bestTot; missing = bestMiss;
    return true;
}

}  // namespace alpha
