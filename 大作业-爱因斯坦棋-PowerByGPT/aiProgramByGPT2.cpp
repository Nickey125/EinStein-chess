// [PowerByGPT] V3.2 keeps the V3.1 evaluator and enables selective search.
#if defined(EINSTEIN_V32) && !defined(EINSTEIN_V31)
#define EINSTEIN_V31
#endif
#include "ai.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <vector>
#include <memory>
#if (defined(__SSE2__) || defined(_M_X64)) && !defined(EINSTEIN_SCALAR)
#include <emmintrin.h>
#define EINSTEIN_SIMD
#endif

int generateAllPut(const GameState&, Put[]);

namespace {
using Clock = std::chrono::steady_clock;
using Key = std::uint64_t;
#ifndef EINSTEIN_MS
#define EINSTEIN_MS 700
#endif
#ifndef EINSTEIN_BITS
#define EINSTEIN_BITS 22
#endif

// 编号 0..5 为红，6..11 为蓝。棋盘格 1..25，0 表示被吃。
struct Routes {
    int n = 0, to[3] = {};
};
struct Dice {
    int a[6], b[6];
    float mean(const float v[]) const {
        float sum = 0;
        for (int d = 0; d < 6; ++d) sum += std::max(v[a[d]], v[b[d]]);
        return sum / 6;
    }
};
constexpr int weight[] = {1,5,25,125,625,3125};
constexpr int horizon = 19; // 六颗子各走三次，第十九次必有一子走满四步
struct Race {
    float by[horizon+1] = {};
};
struct Tables {
    Dice dice[64] = {};
    Routes moves[2][26];
    int dist[2][26] = {};
    Race race[15625]; // 六位五进制数，每位为 0(阵亡) 或 1..4(剩余步数)
    Tables() {
        for (int side = 0; side < 2; ++side) {
            for (int p = 1; p <= 25; ++p) {
                int x = (p-1)%5, y = (p-1)/5;
                int dx = side ? x : 4-x, dy = side ? y : 4-y;
                dist[side][p] = std::max(dx,dy);
                Routes& r = moves[side][p];
                int step = side ? -1 : 1;
                if (dx && dy) r.to[r.n++] = p + step*6;
                if (dx) r.to[r.n++] = p + step;
                if (dy) r.to[r.n++] = p + step*5;
            }
        }
        for (int mask = 1; mask < 64; ++mask) {
            for (int d = 0; d < 6; ++d) {
                int a = d, b = d;
                while (a >= 0 && !(mask & (1<<a))) --a;
                while (b < 6 && !(mask & (1<<b))) ++b;
                dice[mask].a[d] = a < 0 ? b : a;
                dice[mask].b[d] = b > 5 ? a : b;
            }
        }
        // 假设双方互不干扰，每次都能缩短一步。按限期 t 分别求最优到达概率。
        // 这是叶节点的近似模型，实际搜索中仍然允许吃己子、吃对方和横向调整。
        for (int code = 1; code < 15625; ++code) {
            int mask = 0, distance[6];
            for (int i = 0; i < 6; ++i) {
                distance[i] = code / weight[i] % 5;
                if (distance[i]) mask |= 1<<i;
            }
            for (int t = 1; t <= horizon; ++t) {
                float v[6] = {};
                for (int i = 0; i < 6; ++i) {
                    if (distance[i]) v[i] = distance[i] == 1 ? 1.f :
                        race[code-weight[i]].by[t-1];
                }
                race[code].by[t] = dice[mask].mean(v);
            }
        }
    }
};
const Tables& tables() {
    static const Tables data;
    return data;
}

struct Board {
    Key key = 0;
#ifdef EINSTEIN_V31
    // [PowerByGPT] A race code is at most 15624, a live mask at most 63.
    // Keep both occupancy bitboards in the original 64-byte Board.
    unsigned occ[2]={};
    std::uint16_t code[2]={}, mask[2]={};
#else
    int code[2] = {}, mask[2] = {};
#endif
    unsigned char pos[12] = {}, piece[26] = {}; // piece 存编号加一
    void place(int id, int p, const Tables& t) {
        int old = pos[id], side = id/6;
        key ^= Key(old ^ p) << (5*id);
#ifdef EINSTEIN_V31
        occ[side]^=((1u<<old)^(1u<<p))&~1u;
        code[side]=static_cast<std::uint16_t>(code[side]+(t.dist[side][p]-t.dist[side][old])*weight[id%6]);
#else
        code[side] += (t.dist[side][p]-t.dist[side][old])*weight[id%6];
#endif
        if (old) piece[old] = 0;
        pos[id] = static_cast<unsigned char>(p);
        if (p) piece[p] = static_cast<unsigned char>(id+1);
        if (!old || !p) mask[side] ^= 1<<(id%6);
    }
    bool play(int id, int p, const Tables& t) {
        if (piece[p]) place(piece[p]-1,0,t);
        place(id,p,t);
        return !t.dist[id/6][p] || !mask[1-id/6];
    }
};

// 同一次数抵达时，先掷骰的一方先赢。返回值域为 [-1,1]。
float raceValue(const Race& us, const Race& them) {
    float win = 0;
    for (int t = 1; t <= horizon; ++t) {
        win += (us.by[t]-us.by[t-1]) * (1-them.by[t-1]);
        if (us.by[t] >= 1 || them.by[t] >= 1) break;
    }
    return 2*win-1;
}

// [PowerByGPT] Embedded self-play evaluator. Keep the original for A/B tests.
#ifndef EINSTEIN_BASELINE
#if defined(EINSTEIN_V31)
#include "featuresV31.inc"
#include "weightsV3.inc"
#elif defined(EINSTEIN_V3) && !defined(EINSTEIN_V1) && !defined(EINSTEIN_V2)
#include "featuresV3.inc"
#include "weightsV3.inc"
#else
#include "features.inc"
#ifdef EINSTEIN_V1
#include "weightsV1.inc"
#elif defined(EINSTEIN_V2)
#include "weightsV2.inc"
#else
#include "weights.inc"
#endif
#endif
#endif
#ifndef EINSTEIN_CLASSIC
#include "endgames.inc"
bool small(const Board& b){
    int a=b.mask[0],c=b.mask[1];
    a&=a-1;c&=c-1;
    return !(a && c) && !(a&(a-1)) && !(c&(c-1));
}
#endif
struct Entry {
    Key key;
    float value;
    int depth;
};
constexpr int solved = 100;
struct Search {
    Clock::time_point deadline;
    const Tables& t;
    std::vector<Entry>& cache;
    Search(Clock::time_point end, const Tables& data, std::vector<Entry>& entries)
        : deadline(end), t(data), cache(entries) {}
    unsigned nodes = 0;
    bool stopped = false;

    float evaluate(const Board& b, int side) const {
#ifndef EINSTEIN_BASELINE
        Features f(b,side,t);
        float h[width]={};
        return 0.985f*model.forward(f,h);
#else
        int other = 1-side;
        const Race& us = t.race[b.code[side]];
        float base = raceValue(us,t.race[b.code[other]]);
        // 试估下一手吃子对竞速的影响。吃掉落后的子可能反而帮助对手。
        float gain[6] = {};
        for (int i = 0; i < 6; ++i) {
            int p = b.pos[side*6+i];
            const Routes& r = t.moves[side][p];
            for (int j = 0; j < r.n; ++j) {
                int q = r.to[j], victim = int(b.piece[q])-1;
                if (victim < 0 || victim/6 != other) continue;
                int rest = b.code[other]-weight[victim%6]*t.dist[other][q];
                float after = rest ? raceValue(us,t.race[rest]) : 1.f;
                gain[i] = std::max(gain[i], after-base);
            }
        }
        return 0.985f*(base + 0.8f*t.dice[b.mask[side]].mean(gain));
#endif
    }

    // depth 为尚未掷骰的半回合数。只有所有分支均到达终局时，才缓存为精确解。
    float expected(const Board& b, int side, int depth, bool& exact, float beta=2.f) {
        if ((++nodes & 511) == 0 && Clock::now() >= deadline) {
            stopped = true;
            return 0;
        }
#ifndef EINSTEIN_CLASSIC
        if(small(b)){
            exact=true;
            return endings(t).lookup(b,side,t);
        }
#endif
        Key key = b.key | (Key(side)<<60);
        Key hash = (key ^ (key>>31)) * 0x9e3779b97f4a7c15ULL;
        Entry& e = cache[hash >> (64-EINSTEIN_BITS)];
        if (e.key == key && (e.depth == depth || e.depth == solved)) {
            exact = e.depth == solved;
            return e.value;
        }
        if (!depth) {
            exact = false;
            float value = evaluate(b,side);
            if (e.depth == 0) e = {key,value,0};
            return value;
        }
        exact = true;
#if defined(EINSTEIN_V31) && defined(EINSTEIN_SIMD) && !defined(NO_PREFETCH)
        // Warm the leaf cache without changing replacement or traversal order.
        if(depth==1){
            Key base=b.key | (Key(1-side)<<60);
            for(int id=6*side;id<6*side+6;id++){
                int p=b.pos[id];
                const Routes& r=t.moves[side][p];
                for(int j=0;j<r.n;j++){
                    int q=r.to[j],victim=b.piece[q];
                    Key child=base^(Key(p^q)<<(5*id));
                    if(victim)child^=Key(q)<<(5*(victim-1));
                    Key h=(child^(child>>31))*0x9e3779b97f4a7c15ULL;
                    _mm_prefetch(reinterpret_cast<const char*>(&cache[h>>(64-EINSTEIN_BITS)]),_MM_HINT_T0);
                }
            }
        }
#endif
#ifdef EINSTEIN_V32
        // Only compare different destinations of the SAME piece. Never drop
        // dice outcomes. A selective score cannot certify an exact endgame.
        static const auto counts=[](){
            std::array<int,64> a={};
            for(int i=1;i<64;i++)a[i]=1+a[i&(i-1)];
            return a;
        }();
        const bool selective=depth>=2 && counts[b.mask[0]]+counts[b.mask[1]]>=7;
#endif
        float best[6] = {-1,-1,-1,-1,-1,-1};
        for (int i = 0; i < 6; ++i) {
            int id = 6*side+i, p = b.pos[id];
            if (!p) continue;
            const Routes& r = t.moves[side][p];
            best[i] = -1;
            bool done = true;
#ifdef EINSTEIN_V32
            // Read last iteration's entries only when key and depth both match.
            // Unseen moves, captures, one-step threats and close calls get full depth.
            int order[3]={0,1,2};
            float prior[3]={-2,-2,-2};
            if(selective && r.n>1){
                for(int j=0;j<r.n;j++){
                    int q=r.to[j],victim=b.piece[q];
                    Key ck=(b.key^(Key(p^q)<<(5*id))) | (Key(1-side)<<60);
                    if(victim)ck^=Key(q)<<(5*(victim-1));
                    Key h=(ck^(ck>>31))*0x9e3779b97f4a7c15ULL;
                    const Entry& old=cache[h>>(64-EINSTEIN_BITS)];
                    if(old.key==ck && old.depth==depth-2)prior[j]=-old.value;
                    if(prior[j]>prior[order[0]])std::swap(order[0],order[j]);
                }
            }
            for(int k=0;k<r.n;k++){
                int j=order[k],q=r.to[j];
                if(k && prior[j]>=-1 && !b.piece[q] && t.dist[side][q]>1){
                    float margin=depth==2?.085f:(depth==3?.055f:.035f);
                    // If the leader disappoints on re-search, reconsider challengers.
                    if(prior[j]+margin<std::min(best[i],prior[order[0]])){
                        done=false;
                        continue;
                    }
                }
#else
            for (int j = 0; j < r.n; ++j) {
#endif
                Board child = b;
                if (child.play(id,r.to[j],t)) {
                    best[i] = 1;
                    done = true;
                    break;
                }
                bool known = false;
                float v = -expected(child,1-side,depth-1,known,-best[i]);
                if (stopped) return 0;
                best[i] = std::max(best[i],v);
                done &= known;
                if (known && v == 1) { done = true; break; }
            }
            exact &= done;
#ifdef EINSTEIN_PRUNE
            // [PowerByGPT] 未搜索的棋子先按最差值 -1 计。即使如此，
            // 若对手期望已达到 beta，父节点的当前走法也无法改进。
            // 只返回下界，不写入置换表。已解分支继续算完以保留残局证明。
            if (depth >= 2 && !exact && beta < 1.f && (b.mask[side] >> (i+1))) {
                float lower = t.dice[b.mask[side]].mean(best);
                if (lower >= beta) return lower;
            }
#endif
        }
        float value = t.dice[b.mask[side]].mean(best);
        if (e.depth != solved || exact) e = {key,value,exact ? solved : depth};
        return value;
    }
};
}

Put aiProgramByGPT2(const GameState& s) {
    if (s.whoPut < 0 || s.whoPut > 1 || s.randomNum < 1 || s.randomNum > 6 || haswin(s)) return {};
    auto deadline = Clock::now()+std::chrono::milliseconds(EINSTEIN_MS);
    Put moves[6] = {};
    int count = generateAllPut(s,moves);
    const Tables& t = tables();
    Board root, children[6];
    for (int p = 1; p <= 25; ++p) {
        int v = s.board[(p-1)/5][(p-1)%5];
        if (v) root.place(v > 0 ? v-1 : v+12,p,t);
    }
    for (int i = 0; i < count; ++i) {
        const Put& m = moves[i];
        children[i] = root;
        int id = root.piece[5*(m.y1-1)+m.x1]-1;
        if (id < 0 || id/6 != s.whoPut) return {};
        if (children[i].play(id,5*(m.y2-1)+m.x2,t)) {
            moves[i].grade = 10000;
            return moves[i];
        }
    }
    if (count <= 1) return moves[0];
#ifndef EINSTEIN_CLASSIC
    // [PowerByGPT] 三子以内直接求解，避免初始化整张置换表。
    if(small(root)){
        auto& eg=endings(t);
        Put result={};
        float best=-2;
        for(int i=0;i<count;++i){
            float v=-eg.lookup(children[i],1-s.whoPut,t);
            if(v>best){best=v; result=moves[i];}
        }
        result.grade=int(std::round(best*10000));
        return result;
    }
#endif
    // 每个线程独立复用置换表。默认单线程 2^22 项，占 64 MiB。
    static thread_local std::vector<Entry> cache(1u<<EINSTEIN_BITS);
    Search search{deadline,t,cache};
    Put answer = moves[0];
    int order[6]={0,1,2,3,4,5};
    float score[6]={};
#ifndef EINSTEIN_DEPTH
#define EINSTEIN_DEPTH 95
#endif
    for (int depth = 0; depth <= EINSTEIN_DEPTH; ++depth) {
#ifndef EINSTEIN_CLASSIC
        // [PowerByGPT] 优先复核上一轮冠军和最有竞争力的挑战者。
        for(int j=1;j<count;++j){
            int k=j;
            while(k && score[order[k]]>score[order[k-1]]){
                std::swap(order[k],order[k-1]);--k;
            }
        }
#endif
        int choice = 0;
        float best = -2;
        bool complete = true;
        for (int k = 0; k < count; ++k) {
            int i=order[k];
            bool exact = false;
            float value = -search.expected(children[i],1-s.whoPut,depth,exact,-best);
            if (search.stopped) {
#ifndef EINSTEIN_CLASSIC
                // 同深度至少完整比较两步，且包括上一轮冠军，才允许替换。
                if(k>=2 && best>score[order[0]]){
                    answer=moves[choice];
                    answer.grade=int(std::round(best*10000));
                }
#endif
                return answer;
            }
            score[i]=value;
            complete &= exact;
            if (value > best) { best = value; choice = i; }
            if (exact && value == 1) { complete = true; break; }
        }
        answer = moves[choice];
        answer.grade = int(std::round(best*10000));
        if (complete) break;
    }
    return answer;
}










