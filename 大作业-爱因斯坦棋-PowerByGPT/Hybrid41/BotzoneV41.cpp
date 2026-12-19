#define EINSTEIN_V32
#define EINSTEIN_V31
// [PowerByGPT] V3.2 keeps the V3.1 evaluator and enables selective search.
#if defined(EINSTEIN_V32) && !defined(EINSTEIN_V31)
#define EINSTEIN_V31
#endif
// [PowerByGPT] Botzone adapter. Platform x=row, y=column, both zero-based.
#include <iostream>
#include <string>
#include "jsoncpp/json.h"
struct GameState { int board[5][5], whoPut, randomNum; };
struct Put { int x1,y1,x2,y2,grade; };
bool haswin(const GameState& s){
    return s.board[0][0]<0 || s.board[4][4]>0;
}
int generateAllPut(const GameState& s,Put moves[]){
    int pos[7]={}, n=0, side=s.whoPut;
    for(int r=0;r<5;r++)for(int c=0;c<5;c++){
        int v=s.board[r][c];
        if(v && (v<0)==side)pos[v+7*side]=5*r+c+1;
    }
    int lo=s.randomNum,hi=lo;
    while(lo && !pos[lo])--lo;
    while(hi<=6 && !pos[hi])++hi;
    for(int i=1;i<=6;i++)if(i==lo || i==hi){
        int x=(pos[i]-1)%5+1,y=(pos[i]-1)/5+1;
        for(int dir=1;dir<=3;dir++){
            int u=x+(1-2*side)*(dir&1),v=y+(1-2*side)*(dir>>1);
            if(u>=1 && u<=5 && v>=1 && v<=5)moves[n++]={x,y,u,v,0};
        }
    }
    return n;
}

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
// [PowerByGPT] V3.1. Normalize both sides to the same corner. Dice are bit sets,
// so two attackers sharing a fallback die never double-count that outcome.
constexpr int width=32, inputs=511;
struct MapV3 {
    unsigned forward[2][26]={},adj[2][26]={};
    int sq[2][26]={},dice[64][6]={},pop[64]={};
    // Indexed by the three adjacent occupancy bits in the original move order.
    struct Contacts { unsigned char n=0,to[3]={}; };
    Contacts contacts[2][26][8]={};
    unsigned char gain[64][6][6]={}, reach[64][6]={},live[64][6]={};
    MapV3(const Tables& t){
        for(int p=1;p<=25;p++){
            int x=(p-1)%5,y=(p-1)/5;
            sq[0][p]=sq[1][26-p]=std::max(x,y)*(std::max(x,y)+1)/2+std::min(x,y);
            for(int s=0;s<2;s++){
                const auto& r=t.moves[s][p];
                for(int j=0;j<r.n;j++)adj[s][p]|=1u<<r.to[j];
                for(int pattern=0;pattern<8;pattern++){
                    auto& c=contacts[s][p][pattern];
                    for(int j=0;j<r.n;j++){
                        int delta=std::abs(p-r.to[j]);
                        int bit=delta==1?1:delta==5?2:4;
                        if(pattern&bit)c.to[c.n++]=static_cast<unsigned char>(r.to[j]);
                    }
                }
                for(int q=1;q<=25;q++)
                    if(((q-1)%5-x)*(1-2*s)>=0 && ((q-1)/5-y)*(1-2*s)>=0)
                        forward[s][p]|=1u<<q;
            }
        }
        for(int m=1;m<64;m++){
            pop[m]=1+pop[m&(m-1)];
            for(int d=0;d<6;d++){
                dice[m][t.dice[m].a[d]]|=1<<d;
                dice[m][t.dice[m].b[d]]|=1<<d;
            }
        }
        for(int m=1;m<64;m++){
            int n=0;
            for(int i=0;i<6;i++)if(m&(1<<i)){
                live[m][n++]=static_cast<unsigned char>(i);
                reach[m][i]=static_cast<unsigned char>(pop[dice[m][i]]-1);
                for(int j=0;j<6;j++)if(i!=j && (m&(1<<j)))
                    gain[m][i][j]=static_cast<unsigned char>(std::min(3,pop[dice[m^(1<<j)][i]]-pop[dice[m][i]]));
            }
        }
    }
};
struct Features {
    // At most 3 global, 4 per piece, 2 per opposing contact,
    // 1 per friendly contact and 2 immediate-win masks.
    int n=0;
    unsigned short index[144];
    float race;
    void add(int i){index[n++]=static_cast<unsigned short>(i);}
    Features(const Board& b,int side,const Tables& t){
        static const MapV3 f(t);
        race=raceValue(t.race[b.code[side]],t.race[b.code[1-side]]);
        unsigned all=b.occ[0]|b.occ[1];
        add(314);
        for(int k=0;k<2;k++){
            int s=side^k,m=b.mask[s],opp=b.mask[1-s],base=k*157,ext=315+98*k;
            int danger[6]={},win=0,threats=0;
            add(base+150+f.pop[m]);
            for(int l=0;l<f.pop[m];l++){
                int i=f.live[m][l],p=b.pos[6*s+i];
                int bits=f.dice[m][i],r=f.reach[m][i],dist=t.dist[s][p]-1;
                add(base+6*f.sq[s][p]+r);
                win|=dist?0:bits;
                index[n]=static_cast<unsigned short>(ext+6*dist+r);
                n+=!(f.forward[s][p]&b.occ[1-s]);
                unsigned hits=f.adj[s][p]&all;
                if(!hits)continue;
                // Extract offsets 1,5,6. A blue hit implies p>=2.
                unsigned u=s?(hits<<(26-p)):(hits>>p);
                unsigned pattern=s?((u>>25)&1)|((u>>20)&2)|((u>>18)&4)
                                  :((u>>1)&1)|((u>>4)&6);
                int targets=0,friends=0;
                auto& route=f.contacts[s][p][pattern];
                for(int j=0;j<route.n;j++){
                    int q=route.to[j],id=int(b.piece[q])-1;

                    int victim=id%6;
                    if(id/6==s){
                        ++friends;
                        // Capturing this ally changes the mover's future dice coverage.
                        int gain=f.gain[m][i][victim];
                        add(ext+24+4*(t.dist[s][q]-1)+std::min(gain,3));
                    }else{
                        ++targets;
                        int d=t.dist[1-s][q];
                        add(base+90+4*d+std::min(r,3));
                        add(base+110+4*d+std::min(3,int(f.reach[opp][victim])));
                        danger[victim]|=bits; threats|=1<<victim;
                        if(f.pop[opp]==1)win|=bits;
                    }
                }
                if(targets>1)add(ext+40+6*(targets-2)+r);
                if(friends==t.moves[s][p].n)add(ext+52+dist);
            }
            for(int l=0;l<f.pop[threats];l++){
                int j=f.live[threats][l];
                int q=b.pos[6*(1-s)+j];
                add(ext+56+6*(t.dist[1-s][q]-1)+f.pop[danger[j]]-1);
            }
            if(win)add(ext+80+f.pop[win]-1);
        }
    }
};
struct Net {
    float w[inputs][width],out[width],skip;
    float forward(const Features& f,float h[])const{
#ifdef EINSTEIN_SIMD
        __m128 acc[8]={};
        for(int i=0;i<f.n;i++){
            const float* row=w[f.index[i]];
            acc[0]=_mm_add_ps(acc[0],_mm_loadu_ps(row+0));
            acc[1]=_mm_add_ps(acc[1],_mm_loadu_ps(row+4));
            acc[2]=_mm_add_ps(acc[2],_mm_loadu_ps(row+8));
            acc[3]=_mm_add_ps(acc[3],_mm_loadu_ps(row+12));
            acc[4]=_mm_add_ps(acc[4],_mm_loadu_ps(row+16));
            acc[5]=_mm_add_ps(acc[5],_mm_loadu_ps(row+20));
            acc[6]=_mm_add_ps(acc[6],_mm_loadu_ps(row+24));
            acc[7]=_mm_add_ps(acc[7],_mm_loadu_ps(row+28));
        }
        // Vectorize activation and product, then keep V3's exact addition order.
        for(int j=0;j<8;j++){
            __m128 relu=_mm_max_ps(acc[j],_mm_setzero_ps());
            _mm_storeu_ps(h+4*j,_mm_mul_ps(_mm_loadu_ps(out+4*j),relu));
        }
#else
        for(int i=0;i<f.n;i++)for(int j=0;j<width;j++)h[j]+=w[f.index[i]][j];
#endif
        float score=skip*f.race;
#ifdef EINSTEIN_SIMD
        for(int j=0;j<width;j++)score+=h[j];
#else
        for(int j=0;j<width;j++)score+=out[j]*std::max(0.f,h[j]);
#endif
        return std::tanh(score);
    }
};

// [PowerByGPT] trainV3.cpp + encodeV3.py. Packed weights, decoded once.
static const Net model=[](){
    static const char rows[][121]={
"8cL75889:8_F8aH7N?7mD7me8L87[]7ZO7>[89K8RF7PM6hM8>`82e80_84c85Y8;87n186F7o[7iC7jQ7hB8>S7n>8FH8?@95:6p@8CI8QM8Ug7^Q7oc7;;",
"8c27eX7K87j48AF8Y<7Wk7OM8?W8G88AA8<]8;B7`m8=H7li7iO7O27on7gF7n88Ei8<H8>h84k7?@7OY8Nf8Vo7iN7k;6Fp9=]73?7cH8Fo8bX8o:7`17Y5",
"7^F84S87o8:I8=27pg7m37m28297d97bY8GL82>81<7lf8917BO6cW7kd7n<8jT8bT7mn7BD9Q27pQ7V:8N18[U9E[8097Dn7j77jp7U=83k87a7i^8:p83I",
"80S7_M80^7fN7dA7nh8=Q7i^7B77F^7]67Z?9YE9Ib8@i86B8[e8^M8808:N85n8pB8A27bS7]?87L7_^7pA7hU7nA7mD85U7kg88h8:980G85p7l58IT85b",
"6Xk7QM9g38e89GJ7n:7c19_A7]67Qo72[8=:9_e7@J6UE8>M86W7gg7j@7g`88^82^80D7h386B7Z97bM8;=7U889l81Z86R8^R7[o8;C8^b8j]7P`7fV87P",
"8Ae7Y:7j97XD8;68HP7I576L7_185D83i8H786A8<M7`S7nK80A8977f085=7ZX7XI7kb7^e98m7YL86B8Ra8iH7c_7c;80[8_n7?A7]M8;?7iS8JT7GT78k",
"7b988E82a7f87c<7h?8H37oV7h48Dg7iC8?^7`h7^g7e37da8dU7X38:U8R88hb8467^M7kW95o7GQ7kI8=R7R68LD7JZ75p8J18@180A7kB7l080H8?n80X",
"7c58C67b:7iH7ma7Rd81B7_581]7:m82^8N`8VK8HM7^M7hI9277]C7S185b81@8O[7R;7:<8<E82o7g]7m486m8KA7k77ia83a8:78508Q_7_[7d>82e7][",
"7Yi7]J7Y>8d58k<8aO82>7m]8oO7JA7Jd7dM8JF8h87^g7V680a7eb8;Z7b98337fp7hf7i_7ip83E7mL7l47oA89h8CN7^_6oX7f^9@99_d9[985?7IN9m]",
"73O6NI7c87S_7oO8kH6N^8dj7f98;a7dJ7gZ80f7o^87o7g<7j`7]g83j88]7jd83E7fM7oF8Q98G@7ML87@8Sd8:h7K]8:h7mU7]^7US7aO7cj88;7]o7j^",
"83K82O7j68287`D7mj8Lg8;j7bD8>08:_7hX8G38AM7o@8>J6i?7pM8:58j68MQ8[N7_>84H8@j7^m7hH7_07ST7m57P>7Rm81=7jk88;7hO7pG7dn7fd7O4",
"7jf8@L81[80_7pP85C7bk87a5m=89g7WZ99O8N]93Z8;87nV8Ho7So7NF8P?7Yo8_=7T67QJ7k17i87_885X8:V7lh7pF7_A7d;8>881O7lD7ff81B8:786?",
"6=27]m8EZ8S78M19NQ8088B]7pc7MX7R18H]83_8o07PL7ga80k7lP7d]8=67^U7X28H<8B782L8968;47j682P83p7kH8Fp6RZ80G9CB8kH8]T8KP7]68Q0",
"7VA9L[8hU8R@9Fa8fg8@X7nJ8Bj7dm7go7gQ85Y85e7o@8=;8>981G7f>7en7g=7dl83`87l5Hb9Ib9iS:D_9@S5_g71d:G852i8jO82k8389K58Ce5^]7[:",
"7ep85[8:48C37kW80L87d8Ck7ke7o27mU7id7n:89@8;A7];8Rd8528U48@>8g07AR7R48EE7<O7k>7XQ7[;8FZ8N]7b475k7e58@?7oO7n@8Ob8A;7hm7ed",
"80p7na84B82Q8Fb7ll80P89B8d28AO8R17Zk8b;7JU7HQ8GK7TY7aZ7LE7_483D8NI7ZX6n@84o7c[86p7mD7li87^8;W7T>8@j7i77_?7]S80@89c8QI7oS",
"8^98Tb8DS7Bh8V27_Q7=08LC7eL78Y7^27?O8248D_7Z:71G8268:Z8OV7p07m[8>Z8;d85a89F8?W84O80I86U8:e89A7l18J79:38VS7XK8Pn7lh70J8E>",
"81I7fF7do7_k7>S86[7[h7:Y7jQ7^>7om81P7pd7pG7aY7j18G87g^7h48Qp86d87Z7k68158Bd9CT8=A7`C8AL80o6p>8@E8;P7fn7D97Np6m27]d7797IJ",
"88K7]37ap7Un7R>7o189N89P86V7hI8<E8>Y7eL86M87b7mK7Um8Gc8OR:028h27a26il9_>7GO6:A7d^7`L7`38`[6Zh8GK82?7`:7b58<R7Zp8688AS8<F",
"86F8LE7lU7h380E81K7ge7m]8AX8TB5XU7[m8Gb7d]7D38D:7TR7o27KI7k17j881D7eB82L7^97eY7h27fo86d88d7o>8;h7eW7kI7bp8;?83V7iC8Ei7j4",
"7?o88p6JM7Y08;k8H47WH8CB7di8<E7NC82V7?k7n77ZF7Z=8@W7g[81o80I7d<7mK8;K7lh7pU8:i8G186N7Z`8<X8228226`?7W]7T98637n88jI80=8:W",
"7[k8;>7Jh7g76cg8037OU7Vb89h7jV7lm8No80U7`P83T85d7o:81h7kU86F7]^8AM7No7h57;[8>17l`8:X7iR96=80;80l7af7hH7DW7hK7WU8EO7_Y7oM",
"87[87F7o57jf89<7kA7dP7nI7pF8Qj7oG7n`7ic8:[7fc8GZ6iR8078[a95Z7^o94V84e8<87Eh98F82e7WT7<J7a=7ag7pZ7bT7cP8:l7ll7lP7o77b88:<",
"81S7X08SL7fK8?i87l8Cl84o7`78EY9Y[9YA91T5fV8U]8E25[I7WN6@V8kn6Im8A46ih7Yb7jh8AA7o68@88?I7o`7n?7fU7cY7fm7e78=A7[<7bK7nP7e2",
"6KF7`?7dA8f480p8R47fk8727ZC7ef7>_8467j57h08Ae7ja7ob7_Q7hj84_89Q8:[7oN7LY8Pd7h67UA8<W7UE83`7Zo8?:6Rd7HQ7Yb9ml89]8jo8IU7iG",
"6fm8276YE7oM87^8EI8QX8FU7`f7oO8?p8K=8787b47g88Mp7Pc86j87U8<c7gn83C8@f8<B6_X7EW8@M:Ia8Fj9;V8ZA7aK6RM8F;6eV7cd8K]70p8`C8F2",
"8@:7o@8==83>83>7nU7oE8>97^;7^^88O80:7o27hg7n`8;:7I97O489D9eB8m68i68kk7`07>58C@7Fj7oP7nP74;8h;8cV8Fp85c7YM7bD7`?8A:7_N7iG",
"8:C7bT8<_86>81N7lJ8QW7l29K26ne7cP9aI8ag9<Z8^a7TB7W@8]36S48K87l@6pH8^58hS8=:84i7eL7pS7gY89P7oR7iN8E88>d7m>89O8E<7eL86I7lE",
"8S57O28Ch8cm:U39Ef8U`8_e6WV87D7lO7nD8Gb7]O8:h:258?G83D7hk7P[87h81X81B83:7e17Xc8GW7dm7bI7XG7nB7gg7bO7ZN8RC8Hg8kl6bR7U28Q>",
"6iV7N[7_e7VE8Bj8YR7f[7Ya7TG8B[7i]7fk7lm7cf7eA7ZD7dI7[R7o:8?27nc8=T83Q8038Sf7X@82=7gY96_6g87WU8U17C_7AX84n8Lg7?_8O]7NX7Ef",
"89Z8<G83O80C8Dp7cU7`27fG7hV8=`7g;7c77l[7f67ZF7nU82U7k@7]88@Q8S66aB76;8Jk77j7VB7oI8YE87a7F57WI7_77jL7h57c27o>8H@8EX7bZ7og",
"8Bd7nL7do80n83C8MK7j:8937mV9A48;U8378H<7;Y7Hp8S37Ff7C17=P7o27[W7Xo7jU80d7j_7p67^P7h484Z7lo85e7g<7nR80f88p7_P86m7nm8567]P",
"88698A7_P7jG8Ne80R7Sl8Aa7HJ7KQ7hH8?d7Nm8?C7Oo7mC7ki7g68?o7nc7`47a;7^X7a18HE7oW7gZ7_K8:28No7l[8837SF8Ca8oI82P8B27Fh7Nj9^c",
"7BY6c67Nh84e8N37?_7V`7OY84P84g7`b7pO8MU88D7lb83I83681<7eF7gN7p@7ln80U7^a8S48@Y7Y^72@8L771A7KF8Li7N77PA7U]7ih7kB89M7`17Rh",
"7T_8FX8757of7j37o17bi7RU83O8<n7nF83<7hO7mF8388FW81084]7`]6al8;m7J?7XP8Wn7_67^Z7mK8D37Lm7XD7Th7>O87g7pF7ec7f=7hG8H58<A83B",
"8Cc7Xg7pg7jG85F7n?7km7T?7dD7C07k=6d77ba7k47_m8XO7]Z7OD7oF7kS7K26]?7RA6_P8=]80A85T8=97eW82B8:g8<G7lh7k87fN8:?8>57[27iR8@b",
"7AV7_J7<077O7IU7i?7fp8KY7hL6gi7Y47To7l96K57c17797lI7iI8;V8M]7_J7jY88a8LS7cc85h85j7n97in86>7cG7[]7iH8S?6dh6eN6n<7g88;o8FP",
"7Na7>o7pa7dM7Li6Yd80d7bC7^f8@V7Oa80J7]l8:37Tk7aV8LC7SC83288U7m67i281N7TW8;E8@A5]17Y36El7:D7j;8Li6al6EF7TP7hJ9987h;7@=7M<",
"8E985R8@S8?W7n;7cj7mJ8O=7]a7`47YU7b97hP7hZ89U8;=8D[8Hj6_=77g7Ye7k`7el8V@7^F6a67p<8aR7XT82m8BL8Hn7L884m89]8AM8<>7gQ8@p831",
"7dP7k386L89[8=^8=o82G7mp7Q67Vl7VF74>79Z8@M8Ja8O_7US7Cf8@g7p]7Ld6oL8:28827gK8FH84U7i67pb7aV8B[7l680[85^7cZ7^m85]8C37TP849",
"7XV7UX8:U6cC6_o8648e58RI7Sh81N7dE84C7Ao7N98I57h47Mn85m8DI84f83b8<:7aB7g]85o7pT88[8>57lp80f8?486e7_A7h78A<6T86NG80X8ig8E3",
"7_e7<68^G7E@7]l6l38ME8JL83H7l682e7hd8Fa7gY7dV7dM8JC87d82T87V81J86V7fY83_8897hR6bX6^^5hF7VC8TX7Te7D38?i96Y8107Y`6m]8Fa94W",
"7i:84?7e]85e8Na7pA7eO83E7mc83L85N7fH8D[7ck7l17_p7iZ8?F6Qf7796^e8^o8>O7KT8l88Zo8Ae7cW8178N18@X8lB7pb7ac7_782S8607g<7kU7oM",
"88L8@R7UW8>F7lF84J8=Y8?57HQ87V7a07N[7>98558So6@`8@;8<28_]7^k81W7g38Qf90Y8>77oj7_j82m8<U7lk7aZ8Cd82L81f82G7`_7dZ84n7he7o[",
"7Xi7GS72e7=I6oM7f18n14SS7dj7QP8Eh7[^7S`7Df9818Q27iK7hn7p=8:d7l>7nD7ja7o=85V80`83_7dS89=7`V81L8Cd8O`8Q27pb6056aF8Ko7m`3gd",
"9Hd77]8Q68S87[;6`G9Pb8TQ7l282f7ZC8GX7jB7gg7jD8;i8Ra8?C7nE7cn8307i57UZ7pE9C97hH7<;5m`6?V9ge8ON5@F9hW7FZ7f@8:J7X`6`::<J8O1",
"86Z7`O7T08@681Q8:L8<S7_g86A8?k7n27mB80R8?n7l68:G9gQ6pp7T25kL6`=9S=88V6:9;E98Eb8fO8O071:7<G;96:D>8907aN7c586D8EP7l_8B^84C",
"7dQ89j83R7VC83Q7pi8=d8789jf78O6Z34i86lG8k38PN3iN;k@=J69p?7Ej7VA86F;Kk8<<7g08B27`Z7k[7cl87`86P8717f_8A]8?`89=8:M7kI8D77jM",
"8eC8IO8Jj9DJ8CC79a7@b9NZ7048347ZZ7Xf82J8@N7Sj87@7cM8N47fO7kZ8>=7iG83Y7jR87Y7l`7g78>281L8:`83C8D085d7M;7d89?386l8437ND7Rb",
"7ne7lh7[`7k17cK8P57^b8@O8:h8798Kp8EI7eV7iG8Di7hi7di7jK80U7no8;27VO8DL7kb85`7XC7`87`Q8Z17Qc7kl7eU7V58;e8N[7VX9:h8S47S>8:S",
"7a^7fH86A8<28;e8AJ8@h7oe8B?7hC8=]7lB7d87gg7eZ8008?Z8=]7Zj86_8NB7Ih8:@8`k7k<7eT7p[8Wb81_8HW7ZA7V982^7j585k7jF7bb8@G88`7Xm",
"8HB7an7e581c7gZ7oQ80B80j7[p7k48@J7hL8IL7fb7Bb8:W8Zo7d87RV88m8@67d=7fG84^8A:7h<8:f8BD7dP8<V7lM7h>86f8>P8=D88:7li86G7pn7mD",
"7Yp7e:8]B8JB7Vg7R77[18en7bZ7_R7i38Q[8Tn8:37@H8Lo7bG8Cf88N7j]86>7Nh7j68KN89>8?I89]7o77aD81k7j97l[7Tc8G`89F7[]8I56[e7e[8gb",
"6ih7lB8=T8iD87h7c87Mm8Ba80h7ah7cZ7b[7eU8Ip7eg7ki7kM7Jh8EO7U;7]K7eD7fl7iN7AE8SS8Gp7TB8<06Vc7]C8?@7Z67mb7og8@c80K7AY7OK769",
"86F8178<083D84<8C]7p=7hY8;A7nl7ib8>>7jj7jL8B37k67dX8EE7`U7JC8N_7EF8B48CA7oT8WX8U78:W8HU7ie7TC6lb7oJ89h8<?7[<83a7Y;8Dl7m9",
"7_k7]b7Wh8947oZ8927pk7^A7fj8I57@?8BJ84m7fW7dU8BL8SW77i7PS8TC7?m7OP7fI7cM7p682Y81T8Ll8CE7d27cH7hG7W88<E7hb8<g80F7kp7ol7m=",
"8Yi8Jc85@7e_8888Ie88n8=O7cf8Cl8Ym8O@8357bl7hP7UH7_b8:U7oZ7oD7m?8:37Zc8Do8EE7l`8;T7i[8L[80j8Td8AD7aA91U7PR97E7U37LO7dV9==",
"7gA6^E7NL8eU8G^7UU7Ud75d85Z7iW7jf86381d7_[7bm7oD86j80X7fV7j`7oG7e_7[b7nR8A<9@e6g>6NE7Q07_27`I8UG8897U584O7hS7P_7<O80M7m[",
"7mZ8K87Yf8=>7mP7hG8;b8367nn7f]7de87g7m986;8<[84N73^7Wd6QW6`27HB88U8X?8f47no7SB8VX7UB7h<7`S7dH88C7Y38:S7k08<A8P987L8;Z7h^",
"8<Z8=`87L8257n>7pW7]Q7d=7657jp7>l65k6dN8358`28``7eI8>284O84=7Ap6e;8C57d?7gd7h68O`7fH86]7e_7Yo7o>8FR7aB7gb7d38A=8;n83p7p5",
"7O`84F7Dm6oQ61e89p8[K8Fe7JP7Gj8_J7dF7if6F58mS7ne82_7pS85E8508G07b`8Ad7dg7h58LR86F7lI8IC84Q85582_84=7lD6Rj7Sk6Mg7X383@7Ug",
"8ST7jC8aW8[07;36mo95a8T`81F7RH7`k85O87k7nF7aY7oj7YB7ib7lR8>Q7n[8A<80_7jh8=V8AG6O>7d96j>89Z7eJ6kS90J7ng88J8Km8Z`81H8527gI",
"7]P7[`7cd7j<7hK8IH7Um7oH8>d7m88:180W7fZ7iZ80F8=17lf8<a6O25[:6gb7aD8Z86he8oo8:<7ZB86]7Am7<[8Qp8D]81e8@285C8?384?7XU7n;81g",
"81F7mH7XA7go85K8@d80Q7p970l7JB7g:4F46EF7RI8JR5e697V80187Z7h`7P=6kA8nS8?17e38DI7nF7eY7i@86H7n48<]8D67`f7mQ7Z@81P80C8:I8=>",
"8:f7Ob7@O4`35HU7hE7hQ5@=9c17PM7W092g7:16Ee9Uf8>385l7ni7`57`D7eF87`7am7Nm8327kY8?S7d08Bk7Lj83P7pd8>a7e07KQ4ga5BY9159TW5PY",
":K68_U9b68n[7mX6Nl90A8CT7iA7`F8;d8@[80T85Y85C8947d27lT8JT7kI7hF7iA7hk7p69:A7K>6ZO4jC6G=8`g8kI5oG<ZN8OL9pQ8_F76F6__;XE8dj",
"7cI89=87c8EW82_7fO7YX7dN82V7pl8He83387G8<Y8707[B;Nb7CF6B>4bf6MD96V7>B3IT=If=<n9Zg7EP7^57pC;md7]`81L7n17fO86J7kb7ij7dO7VP",
"87V87_7XJ83l8<H8<`84>81C7Wm7e>7`27cm8677]E8428Q^82<7Td7cA8O]7Mh7T;82V8g57p38C?8467pC81Y7O886p7fL7id84m86^89X7j@7p17R:85W",
"7gg83:8dJ7le7gA8Q98`;88:7bV8`o7F58<48<_8828Sm81D83Y7oG7iX83j8:b8>P7UY7oS7X286=8HH7h97gS8A17a27R97oj8HY8<;7G^7D08L]76T7AS",
"7lG85@8:>7e:7a?6YT7a[7m27dI8=E8?N87L7[I8;A7eA83`86h88;8<]8AI7Yo7eg7mP89l7Ra7[Y7VW7bm7MO8QM7LH7cm7n38E97i:8<i7FQ7_?7c88;G",
"8@l8NA7oU8=H7e>7h588_83e7_E7b77UN80d8Bn82g7^F83P8Fj7J^7Jh7U58LE7]J8Cn7od7f47g08ZV8>g7X88QZ8CH7Mp7ea7p[7Yf7gh7_k7b58Bp8:o",
"84h7iR7pk86a82X7n`8;o7kD7dL7[k8FA7je7lZ7TP8<78<P8@^8?680D8@17Nj7T48FO8HR7oB7nb7on7cU8:o7f[7`V7iV8<`7]]8=X7o27if7lL85I7fJ",
"7C[7kP7gX7p]7eU7a37fZ89i8@O8;F8Z_7Z^82b7Nb8877R^8;d7nZ7l;7b^8A17gn8;97[U7p47Z47h58=d88N7oA8D97hR8<>8UK7en8058F?8K?7_I8FE",
"7U=7k57W285`8TA8@N7NU7Ue84M87L7`f87a7i^84Q81f8>282;7pJ7b^7dW8E17lD89V8477lI7=N8UN7IR7hZ8Fj7h67Pm8NP7kF7WO8:l8?H8Np7dL7QH",
"7pc7fO7gd8<?7lb89[7fE7oZ89g7ef84a7cR7^D89d83K87A7nj7lW7cG8en8>T7a66dU8Af7ZN8Bc7]C8F=8T57TU82`7Uh7ph7`N7o78?_8=n7jZ83C8>Z",
"7ii7M67[o7iJ7lJ8EV7V`7_W7pg7ed7cN5aX8F97WO7bf82?84;7Z07ag7nI8567^V7MO7@J7n27eN87X7Yd84o7jO7l[8168=G80287686n8M>8>=7dZ8I2",
"7@B82:7Xa4hj8=R8Ad7nj78e8mW7?Q8<c8i?85P74J7j37E;7_a82483<7g48II7i^7l`8?683F7j?89O89?7j384Q8OR7a<7b78h_7^S5Ii7MY9GS7^@6h_",
"9_n7cR7eK9mJ8IE7=n8T^7AB7hY7e47WL7^a8F18337jO8?68>m80<7_I7a?85C7_c89h8=d8Ak70j7jQ6Ao7@97Z77ZW62?:Qk84C8<69Nj7gQ7je9fK8Yd",
"7]o7Fb7i77b:7[V8FX7mV7ia7cF7Xg8<f88?7pR7mG86O7lp7lm7QJ7GL7248Jk7hn7^U7oc82I7]V8<j8??86@88;7lp8?Z7d27M485b85M8RD7Rd8@`7gG",
"7g77pL8?f7b;8;N7m883m8Ma7eW7lI7Hk6c48;:7d=84F7`i7m?8207j27dI7[@7lQ7n388c7`c7O77p=80`7bM7gJ7lh7mY8>B7bE7f77T<80Y8;o7h]7aM",
"7dQ84m8>b6T^7lP8AK7g[7dI7iH8<c7bT8=k83j7[`82A7el85p7jD80U8Gj83Y86C84i89O84N7f[8?I88381>8;L81K8:d7nQ7Dk8I>78:8[m90`7[X6:Q",
"8^J9PI7>97;C8JO80i8AK86:7XF7fG7kY8@X7bW80:8G98:A7]f8Em7ke7W;7o]84N86m8FA8B^7RH8717aa88H8<J7CA7dO84g84d8=N7iY7kJ8CU7of8??",
"7p980S8=086O7fk7i]89G7eh7iY7l67_]7`c7oS7ib7eH7io8617bI85P7dG83g7iY7e^7^h8:P8TW82;7S27h<86l7fn8@?7hX81M8:J8GL7jD7dd7lI88B",
"87?7c;7gd7dW7c=8<;7iZ7cX8<d74l7G27_>7jf7ha81l82D8>k7jQ7`<8A47j:8<e7f080O7l48<T7Zk7ZW7lf7gF7ij87J83T7l]8577ZQ8GG7[W87N7pV",
"7KU70g8H88Yo7^J8Sa8?f7k^84M8T?7Fc7A_75I84K7I]8@386H87A7pA7oX7Ph7ej8177VR83>7kd7bI7o@83;7g>85B8;d7ph7Tn7Ck8KP7lj8DJ7b:7a7",
"88I7mA8>=84E7EE8=[8DR7fi7iO85@8>G7dW7dj7dh7p=7T_7Yl87P7jO8CD7c@7ne8Ba7lp6o;7e]87=8aP7]O8088<p7Yd7O68P`8357UX7no80l83a8Aa",
"7Xn8<@7hl85A7pC7M089E7m]7lc88N85Q8?J83T7kU85R7lP7P_8Bg7RM8Ym7hj85f8=D7o37WE7ZO80W84@80o87I7HR8JV7m`7k?8918OB7mj82T7eY7Vj",
"7OI83788>8?O7iP80K7aA85883E8``8e28BT7ST8_58V98hF7UQ8@F8Ff8Ve8@W7_e7;G8iZ8B:7k97la7eL8?;82789i86U8897oR84p7l07`O85m87@7ne",
"7[m8RI7[@8Aj7CD8<?8@M8<^7c]8CB8Dn8K689o7d^8Dm7l17d_8:^7o_7Z^85O7Zf8;i84b86T8:C8337fe7_582n7gA7cp7^;8;B8D@8?98i78BH7pK8?Y",
"7ai8DA8:C8FT7kF8A[7cB8Ph8@m7mk8687g=7m27U18AY8>67lE80H8<[8>78;`8;a7nS7e38L?8PQ7YP86L8Sf8@T8IB7Zj7_B85e7T`7dB7[C7bP8Qo813",
"82X8@a89]7ch7dm8?l88o7[j7nX8=G86Q7m787i7hL7fS7^:7M38338=J7hJ7LN8?37_D7]V7f?7X:88n8947`a7kn8X^7[U8AN80E85E87=82>7pk7lf7Tn",
"7fM7^J7XD8Db8<i7fX7IC8:<8X381K8I:6FH85p7XA7a]7HA8[f7e189<8MJ8?Y8Jf7i?7<n85;7dn7jc7_Z81:83^7ll80384@7kB7l:7lj84a7oX8:X7l[",
"7lD7F37M?4^P7ig8Cp7bk7SW9HT7P38TK8Xm8Oe7S88fS7Y]7jd7la7p>81c8K]7m37pJ8An80d8Kj7jm7n>7dg7Un7iF7o57EX7Kh82Q5NC7]^88n80F6PE",
"9`[8>f7p;8HC8B^6kN8SH8:E7Uj7f17dm7le7hP7aS7nJ89J7a=83g8;e7^H8>V8348Ho7oB7:B7Z76Ge68H8Hp7jd8TN54`9Mo7]N7_m7R:7@>7<R8Y48Om",
"84]7BE81T8A97p78Ge7h?8EZ8;V7]=7dM8<J81S8?b7QD8>^7f47fd7`@8`b7`48;Y8?i7]>87o7U28E080a8458;E8997lQ7iY89482n7hZ7g37dR82M808",
"8968C77oB85?8JC7oW83B84`8?g7QL7>?8J87da8BJ7gS7VD8Kf7CI7f=88C8748CK8ED8LG7aj82p7k97p@8:I8BX7^28;^80T8=Y8C?7[c81S7mC7mQ7eF",
"85I7_J7Rd6UQ8<n7iE7m>7UA9F_7T?7YU8Gb8Ek8BL80A8NF7ib7ec7ka87f85i8=H7m98=77OU7j_7jR7k47^>7`C7hC7pj8<86p@8915<A8HH8H=7^57:F",
"8i78bh80i8<V7eC7bh7oK88<85[7^f87h8;f7g@7nd7b_8=<86N8;l7[o8En8EH7nH7kg8E97eG7p97]`8777nI8?e8LO7mA88R8E07_67m47U981<82J7hp",
"7i?7i38937o985?8697i@7l68C<8?28Jm7mm7dQ8Q27VU7_e7^C8V>7E08J37fY8Jl7oV7kG8Bl8N67`W8M37Rk7p`8AJ89981R8057fh7Sn7g]89]80@7gO",
"81p8988M;86?89N8:k7XY7l^7Un7L?7UG8VC7cO8<X8TI84D8MG89L7CP8CO7bm7m97Z`7oI80:7lm85E89U7ig7bZ7fg7ea87:81K7oi8Aa86C8=e86S8J]",
"7aI7Il8SL8U28Ff8DX8Y97YI88j8HL7Ra7kU7<T8447jA83l8I:8IE8:47gL7Z>7aZ7c97c`7eU7h]87V83o7T882@7mB7hU82G7Ko7fM82S8;b8928@X7oD",
"89G87d8417p^7eN8?B7Yk89]7^b88C8Vo7]J89I7Y;7]S81Y8308:N80[84V8U:7jm7l;7nf7f<7aW8Hk8Mb8Gn8KN7^B7o]8L687X7pV7g]7X?8;X7cK8>`",
"7h386G8F?8DL7jj8=C7mK7`g7]W7mj8Fd8;H83f7gX8R?83f7oh7oK8_b8A^83V8N@7kF8ML8:87OD7mS7bA8JG89Z7Qo8Wm83I7hM8DC82i80586D7hH8:D",
"8E681J7_B7n37j_82]7iG8FL6d?7ep8pA9?b8GJ8lY80Y8@E7Wh7D@7jW8F68]38IW8=R8SC7`P7o283T8878=c87j8@67fd7o67km7h68GV7hT8157kZ8<U",
"7m[7908E77PU7a57U47Z=80X85l7YR8OV7`m8`A8HM84d7e@7pG7af85n7l08@O7gX7^o87l8777oD7dK84g7l:8027pV88H80I8D87mo8I77ML7lc8He7]2",
"8SU7a38H67hO8217Zo88d7e?7YV8B17ml87i8:L80Z82X83[7nM7ke8>M89[8FB86O89m7l078L87;8KN7KK7dX7fE8AI89V7eA7Lp7d>8?o86O8P:7Sn845",
"85J82G8417bF8557fg8@F7mB8;18>X7p88Jk7eO7jR89Q7o:7cR7h985D8T<8J77Sc8?e7iX7S87oK7k18328=_89c84Q8YV8Ij7kH8D17_>7cc84H7Y78<H",
"8;]83W8LP8888137nT7fe7bA8]C8?X7oi7CA7UI8@A80d7kn8EF8<?8JD7JF7HL7^>8948EL83:8N18La80p7ea7lg8DQ7k284V85l80h80l85p7k380h86E",
"8AJ7Qc7X58;_7Eo8Mi8Rn8BI8A?7hL7kd7RK8Ab7al85P8PA87`8N`8:F80k7p?83k8?;7c_8K38G:87@7p`8Kl88C7ck7JD8:h89>8U>7hM85L7hj7[U7kW",
"82J84b7S;8C<8OM8SA7i`7Q_8J07ZG88]87<7kY7h38:_7di7F=8<=7a>84d7e_88O8D:7Z=7cR8KU8MH8_a7ON7ZL83R8HE7[S7a48CT7Sd8248OS8Yp8Wk",
"8?g8?E81O7nd80S7k:87:7hn7lU8C883>8:P83E8307lG7dg82N7]N85?8:`8SM7cg7]07b[7Ep8BN7``7B_82_8CZ8Km6pF8MF7k`88L87o7lE7Y38=E88Q",
"7h>7``83;7o57fg7n[8A=7^E8Yl8[N8MV7VN8?=8=`8QE7_P7R68>L8Mj7X28<K83g81K7p37b[7c083`85h7nZ7c[83F7kP88S7e68>T7i`7jV7jV7jS7e>",
"7?c7bL7j^7^P8>X8WM7ZI79O7]K83W7]n8:87mA8TS8G]7;K8468HY7jd84n7p785082U7m=7d_7Y`8Me7`<7];81Z8?F7VW7nU7Dl7j=7pM7HF8Zg84n8MI",
"7Ba8;289Y8PN8mh8:_8DZ7Ea7ma81L7]I8@584a7VK80`7mS7_57lR7hC7^^8;A83Z7nD89g8<97>Z8?17iR8?98::7jB85A7pR7d290R81U8KC7lg8=b8Vh",
"7bL7n^7[;8C:8678A=7k68AK87Q7e[8?H7g@7mS7a68;b7b^8I487A8h@8607oc8??7jF85B7kj7U47nI85S8F>7QI8S>8I583e8948LK7hP7p`7gF8:d8B@",
"8907h38AO8=H86W80`88E88k86m7NK7fg7g18>d7iJ7QR8;]8:V7n18?g8BW7mC8137[K76[83^8=g7o@7]`7[T8CH8;W89@87982?88i8Ch7l98=W80Q84]",
"86N7`27p58?_7fR7;;8K68TC7h58>X7>P84:7pK8KN87589X7_Y83a7f57l77gN83^7_^80]8=U7kM7i_7_O85J8DW7d;7pU7kR89Q7bC7U87Zk7g@7]f81]",
"7_07]M78Q8C?8Cc8id7f]84P8Bp8=K7[d8>787C87V8?Z8@Z8?R7i48?c7oX7XC7`X86i8927h?7S370^7SW7pc7o97cZ8@27`X7de7b^7?k7lp7Vm7gJ8fQ",
"7c]8157_@7`X7^780d88Z7n68<e81^7l=7Y47nI8;m7pK82G7Hi8;Q7fc7_L8@I7`f7kg7pR7Og8EZ7hW8:M7p@7h_8=e8228:N85j7p38F`86g7ZR7c58>o",
"80K80681A7`27oL8:U8;08Fb8cn8[<82c7k`7XA7Dl7ZY8D183h8GD7nj7Ve7iP87Q7^i7j77fY7XG7j]8=N7hk7pT7aQ7lJ7XF7jp7if7oQ87R8=M82h7iW",
"88b7Nk82Q8Vd82d7KX7`g8B^7m58IF7fi7eN9=686F8C98Z57fd83`8B07mh7pR7[`7gc7ef84<80[7ob7^C88V7pj7l`8Km9Xd8I29]J:gO7P]7:o8CB:0[",
"8Eh9B@8cp8>>9Gi8>48n<7`f7eo8BK7k^8Hj89a7mG86M8@c7h`7hN8F681280e7`88F>8AR7h98aW8Co9SD9686bQ7`O9027=k7RJ7i76kC8:?9X388C9@e",
"8598Lg8408:98627hO7dQ7mf7[>7Cg7oa7m27b37[b7kh8647@e7n26fS8jY8FT7De8?o8H]8436lG7P?6aS7<]8_F7ck8RV8:Y80S8>H83R7iX8<87nh7jH",
"84>81[8:A7f;8GL81j7oR89Y7717NR6?S8Bi7KI7il8Il7Mn8G?62X7b47Be6_Z7Oo7h`7h<7^@83e85W7b17X88F17dO8D_7jj82M7a17hX85680k8A?7`U",
"77l7cU6b[6`>6]:8Lm8LZ6OT91573M7kR7k17>U6]37j;7Vb7`O88M8=k82A8FP7no7c67lp8JR88N7pE81P7eh7lW8>?7ao96O8Tl7J_3D85eA9?08cZ5gQ",
"81h7oQ7>A82c7:66G88C>7Wf7dO8>O8:S7oU7];7mY81Q7jH7l[7iJ7pK8=M7Ua7_X87W83V6lW76l7KB9Om7Fa8iI78`7l;8pS7b@7QY7kd7W:7D^7i27RF",
"8<j7fO7go7nK7pj7pl7oZ8?R81`7pI87f86f88?8AM87f88X6dJ6jF7DT::R7CT8n46M:88<8d77FL7=P83U8Xa7Bo7U77i[88L7^^7[`7mb8:g8Cn7`K7pi",
"7p[8128Ae85P7i57hY7jD8FC6Rp8Jf7V9:QT7C59G:6CI8;F8_T7jG7JA8Am8X^6pS6E`7j@7p;8>m87R8Ae8787mW89S83a7YS7na86l7ne82@8:[7k[804",
"6ZD8@n7R?:RV7W59Ih6Mn8ZV8k]7LO6RU7k<8aU6mp5[37UW7dm84i7pI8@k8EV8=_7WF85;7p[7jg8B^7mk7Wc7na7lB7`U6Gf9K`7R99b?6p@9`H92a9RH",
"8>Q7P86b;8@<8E@7ML5jl7Wd86Q84n82l7i`7iK81@7oL7dS7oU7a=7_X84Y89F7]G82H8147hZ7jX7Sh71U7iF7_O7E28E38ER7RD86:86f79n8Hk7f38E<",
"8Co7ji85N7iY85386Z7b089L82k8Ec7h^7nV8T58227pF7h?7537d07WH9HQ7QY8iX7Z]7_f8j]8Bd8FK7BM7;c7OQ7ob8:P8588468HU7pA7Ye8>88;e8Gn",
"8567V>84X7n]8GX7pV7ng8;=6nm76l7VN:HK7Wo8c[7V<7]]8f`85Y8bh7SK7hW7N87k;7cT84=82D7dk7eY7c=87B7nf7iT8CL7i47XN89G7en7lP8;n8Eh",
"6Q^7OJ7>W:gc7jM8ck7HN7[P8iE88`97m7SD8V?7Gj7aO7`E86e7]77mR8J88CN7oc7hf7hX8?g81Z8:O7l18C`7eh83T8?56Y77BP6e;:WD8?D8`B7G`7SX",
"9^N8E]7fC7KR8;Z7RJ6Pc89G8AO8;[81`8?F7[^7R_8Qd7dh7nP7]Z7j_8CA8;[7`47co7o76Wl7E283T:5E88@8`=7o385h9S68Rk74`7dc8Eh7ZX7dG7i6",
"7d<8>Z7bU7g_7fJ87K8=p7cf7]18Kg8:V7k`8357Za88K7cE89K8:k7a=7R:7^^8[a8mM6ld8M^7kK7=58BB89P7eK8nN8n17YT7pm84F8>57_@7j]8:H803",
"7UD7oi7eg8=j7gZ7e88;h82V8<57a=8]J8T<7MF8L;7eK7fS8R=7S_8I>7Ln6gO8@68=N8>J8<57oE8Dn7kS7Xd81W7iH80=8;J8?^7b:86e80Q8NP8Cc8>9",
"8CA7d]8f]8i_8H48G;7c[7`a9497H48e87E37>k8HX7np8@f7eh8187`O7ld80d7]E82W8:A7f^7cd7mI7bW7oI8;288M8=W8Gm7l`9BA8X:8kA8PM7MQ7bZ",
"9ST7K59N[7jV72`8RJ7g:8L98B?8FQ84A80T88Y7lp7fe80o7ce7UG80886S7nG7j>7oB7n07QM7?j9lg9TS9908ad7GQ83D9Kb7C<9FO8Y<6d38R=8hF8P0",
"7cK87o8998BM81`88j7Z77n;80`86K80Y8;]8447aV8<M87o6Nn85A:K`92@9Sl9Rk74_8?Z9_c7Lg9Bf8aM6UG8NG8DX92387]83H7pe7ej85o7h;7mS8@:",
"8:m7gg85[88o82d81e83?8JA6i>8<m:T67?D7>G:Fc72=6hH:=37[Z8>58mD7k[6n;9CV8ig7dF7cJ8?88<D7l]7eR7^98027no88H8>d8;Y7ZN82:85j7i<",
"7JH7eJ7pV7h36pB8bC7oc7[48d395<7e07VZ6Ra83l8[@8AX7oX80J7_K7ae7Xh7lL7dF88E7lF82X8>p8=Q8Hj8AG86G7]?7F07b[8818B[6oW8bf8<X7Tp",
"8BH99F7`M7XR7Fe88R8X;8Jf8:I7`l7cb81^7i28>H8Bp7gi7ln7jX7[_8Mh87W7cp7j47jQ7BB7OZ84G8Vb70g8Y^8F>7Q@7oJ9<i7_Q7fZ7ee8F[8YN8Ub",
"7l27``7]P7YL85`7]a8Fn7nO89E8?h7_J8;e7m37`;85`8?j7JC7b:8F<8`d6nL8SG8_:7R[7K@9FI7oX7487ic8OB8bW89f7`77_j7Ug8C;80d7mB8E:7ca",
"8?17jW7p:7o;7o@7Zi7fh84J7Wm7cU7g_7L@6ef8>:8OE7`U8?38n87AX7o]8R`8O_8S`8]58<S83484J8Fd7m:82a80Z8758668T;7mF7YI7T]83N7oi80@",
"7dN7Zf8@`73X7oJ9MZ8KL70F9047nA8@L7?`8CX7E^8E[8`>7cj7^?8If83l7e^89m7lG8C97iA85c7c`8<17m180G7o17aL8:J83f8797]F7FT7`P8<37[=",
"7cL7Jo8?D7Jl8228Q[8SD82G82p7h_7bi8297nX7m<8;D8CP7mD83h7e`7hK84k8197ho87o8Mm7X88A@7_Y8=R7`g8Fl7RB83f7@<8=E7DH8Pl8_n8E;8Ag",
"7YK85l86O7gC89Q8DF7gh8<o82?7m582j7dl88;82i7j380C8e_7WH8XB7T<8Ye7]48997UL8>37[C8JH76X92c92m8G68=:7i>7pl8D080T84;7o08=G7nU",
"7mk86S8=K8H[86O7hP7m^84B91<7YP8di7fE8o@7nl8A:7]684577?8IO6L^9;F94=8cP84B7jO8De8;`7gb89@7jZ8;d7_=83Q88J7_68<L8:H8<O85D84B",
"9477hN8kY8709N789E8WC7oP8[76m77cV7QU9RR8ho8FB7pD7jF8?n82V89<7^Q81X88_7]p7hV80D7mA7_O7hH8B?7l37ZD99P8J485X7ZQ7^29W>7d@7NE",
"9B76JG7VL7aB8_P7j584l8GO84M8<Z8Sb7nF7kE8@97m87m27gb8AE7PF84j7`I7iD7YN87R9^L7Sg8jB71g7n>6k27dL7o>8Hf7D;7]48WK8Ff8Ji7m37l<",
"7nB7ng7eF7I`7co8488M27`a7`@7nT7gl7_B80Q89T7d<7bl98I8<E9:O5nG8Qh7FU7Yf8Ic8VY7Z18XS9678Md7pC7pa7TQ8>M7d<81C81A8BY7J_8;982O",
"8C784W88I7mN7aV7i684V8@N8VH7lk94:4V^8i;80c82E8Wh8`I7`@8Tf8Oi8di7VL7^^7MM8AM8=27ZN7m;85n7oe7J=7_o7cJ81k7o=7Tc7mc84`7Z47_W",
"7JV8hc99Q64V8n88<H8MW8_>8XS6jm86k7Xj8An7eL7o97N>7ga7hM8?H8E38BG83i8Eb80h7n17o57nY7kK7dD8<683h7]n8>29X79R76p48n`8V98dE8bj",
"8<@7HH7`c8:P7hX7c47[m70d7nA82E7hA7ma8GI7o57lL8:S8;S87<7bc8G^7oI84>7_c8<i7Tl8pN5g;7L=7:`8^?8QW86=8pS98K8987NP7T97Vc6Y37Bo",
"8@W7b@89m7o;7e87gp84=8BC8AE8?T7g58DQ85=82D7V18BF7VR7gZ7=a6YG6e]8dA7d47Fd8h>8nY7Y<87O8K07`_8oI8Nn7bd8=j84M7de8?47od7dP81W",
"7m>7gR7o67g77bW8:Q87g7VV7Pd9167;A7NL6mS8g<8Yl7A=8>=8]f7X`7Sf7MK7hk8]Z7d`80:7eM83<8BD7ko7l67kG8448>O7Yk7n57j08>R82I8AF8?3",
"8aa7lK7FM7g[7;E8GD8g`7FS87E8ZL85M7X48O87kX8T@8SG7oD8@^8:N8@e8D`7j?8Ie84Y8458;W7b:81P7gP83]8;e81p8W@8F07:Z7GF7Z=8:p8Jd6G0",
"8SD9<180l8cJ7Ll7fh7o:88T8>O7]27pD7m585T7m38757hb8118@`8=X7p37hF7Z[8<N7aC8][7kl7d@7EY7Wg8GL8cX7YX8:G7T28PB80U7o`8Hh8M`8C:",
"86U7nj7mF8@n8=182=80d82n7ln7eZ80k7lO7gM7aX7fT7jb8eX7g17KS7Z:8:A8b58@27;Q8lc9868pM7[S7e:80V8Ne9<L8:C81D8;<7cT7jD83J7aP84W",
"8747j58<R8<N83m7ip7kS7nm7SA7`j6n<7Qh7:M7Ua8RZ7SD7Hc7Y982l8:27b[85D8^d8<Y83981L8I@85p8317a;7hW7eg7h^80e8Ca85h7k^89X7oQ7nN",
"7jJ7ST7IS7mF7dW7Q]96M7M;6bV8=<7hg7WH7SV7p@8H;8:T7cU8657_`7^B8=n7Y37lI7oF7ig7e88567nK8FX8357p=7o@8CG7^N7897QM84L6n78U?7Xe",
"6R58UI88E7lL8GL8L98_@84j88c7ZC81o81T8928>L8MF7Yn7lS7YV83J7kN7dN8<H7b68;I8Wh7Yg6eW7Ta8Ah6WP8[V7hn6Ha8Po7eh8Q68Gm8ag8lS87]",
"7aG8777iE7dB83L8208857W@7l:7W?7m]85G7eG8N_7c185:95a7XP7RW7p08;a6`R8Kj8Ci6E78EH8E48Gc7eh87d9:E73g7d27YY86380[8:k7Y[7Pl81R",
"83j7j^7be7fH7d57mf8:L8?O9oH8Jf7?^6Jn7T^83S7V=7^i7iQ8c27jB8NB7OY85]8U]7`I7a48?57gf7hW80f7cI7ck7id7bS7Y77ia7ab7dW83k7p87lp",
"8NN7`Q80k7Mg86B5lT8:O7hC75c7Nf7hB83n8@k83N8?A85Y7T=85G8;?7ag7m67YO8>H8>T7iJ89n7gb7cT89<86083h8>68MD7O48=Z7648c?6Ne85k88J",
"6a47`d80d7b^7g:7G77ii7Vl7_H7VY7`d7nd8AE7a38718AN7b^7XS7ab7gI8BE7[p81=7oY8S?7Lj7dR6l<8gp6Ic7dc8La6H67U@85M7I<7mK7Jk7hZ7MM",
"7gi7hf7pA82L84h7l:7n889F8L?7cB7hS7j=7dU7^97oQ7ji8M87mj7^97KV9;X6SD7gF8V96M;6TW8:c7j283o7p78@n7Di8Dl8217dN8;;7j@85780=80;",
"8@h7V97b<8=<8?W7kg8077cd7_U7nP7V@7PK8_06S_7Wm8IL6ib7B18S=7c38Z37Wc7B56ao7pf8<U8AY7c37ZH85?81P7o_7a:8=H7f07kL7oD8>Q8?J7]B",
"7bS8J[6hN8SS6me7:N7eP7`T6hj90V7n17mM8:N84N77P7b@8=<7f<7kJ7h;7mM8C38?V84i8488H58577dO7b87[N7ip7f:7Sd7]W7XS7`@8^n6X@7RK85X",
"7Q96aW7]B8Y]8JH7oh7ML7@b8?_7U_7pG82l84389Y8;17f=8Gp8FW7lY7eR7c^84E8EU7R`83E8_47Xb8KD8aR6Jd7Z=86;71E6<X7BC8fZ7gE7Y673T6^6",
"8KE7jm86l80W87U7le86;8=k8F07hg8>L7]c7a68@j8;H8;a7d]8Ja7157oV93?67P7YM9555b_6_V8P08Sp7_L8=B6al6hi80^8>F7p980F83U84d88K85E",
"81P8C>81I7ml83Y87[7`X8?D8Q18Cj7]27bj8iF5ml76e:<X5PK6[N80_7pU7M?8[p66b6Kd7W;85g8617g=8H182W7j?8927bg89g7o?8<G7dW8Ld88<7pm",
"7f38Pd7VW94;8W;5Cc7@5;A=5oY6^F7U38?R7H18SQ6DZ6U<83V8;h80g8;m8267f68Di7NS7d?7gF8<L7Y08<o7pK88f7Rc77[8p]8fo:Zl8BG6HH7a<;8U",
"5]e6c67=b7T[7ND7jp6`S6[@7=V7gG8047g?8:@7fN7kb7mN86m8;J7h57f?81:7hU7kP7`A8GH7]O70:7D>7:V9_j7]n79b8]f9BB8387Q37c[7Lc8@?8LD",
"7d984Q82l8;77a_8BL85I84n7lV8DQ84_7me81P8<48307^b7S88fG7JJ7^d7bE86m81G7gp8f:87p7dN7lg8O47mY8gJ8:G83`7cZ8=:8A;7kP7mF8007l?",
"7l187O8258<`7g>85n7g884O8UN7mY7jZ7Dh7^f7RO7`D7pF8WP8C]8U57cG80R7i`82b8XN84b7p;7iE8?a7[h7bC82285N7l@86c82D7_H7cN7f;7mA8AJ",
"7Ri8@=8?T7^R7Q98@Q8IV7:B7^X7fT7n=8>`7lI8<B8C188J7SE7h:8=47fP7me7dE7gX8928>E84;7d987F7oI86I7mj7dC8aE86T7nY9Cc86L8NC88F7O2",
"8fC8Eb86h7>]7YL86f8>A8D;7Zj88D7Xa7ol8:;7n@86e7pS7je81Q7p>87c7hW80M8>U80A84O7`B8YB87p7Hj8f=8GK7F78GY7n:88B7b>8HZ84U91?7X3",
"8117jF80E7hX7M@7n`7o_7X=83B8I:83E83E7mg7][8197c984m8;P75J6lU7Zi83Z97e7:=88^8Op8>47k<8G^7Em7MX8ap80580O7^481V7]o8@e7ke7k`",
"8<k7T>8868928=E7ip7DP80_8Op8Fj74a74p7FS82Z7i_6E07=i8hG7p88008Np8JE8F?8B>87A7eT8Gk7WH8Ih8678:a7iW8:Y8517kZ8@p7hj86J8797We",
"7h98Ej7aj7YC7c;7=H8Dk7<S7=G9;d83Y8;g8LF7m=88d8Oe87c7^E7g48>@7kT8137_J7nV7lf8<@7h77p@7e47l^7dB7lD8;m8017d78fW8PF7Q;8L`7^P",
"7i>8YA8BO7Lb8L[8Em7fT8LQ8:67a@7_`7n=7l;81^7mX88?7Xi81o8:;80585j7ko87E84j8FQ7X`85B88`8Wo7Qn8Ph8nS8:d8Kn8VG7cU89m8El8H^7gX",
"8047eg7[X7^A8>97Xf7]o7c@80E83;7d:7h08G97mZ8F18>]9>G87B7Y87[X8JE8Ym7pI7eR9JN8PI8SI85n8Jg7]D8Pk8L<7oH7e87k08VO7k@89c8?l8:d",
"86680b7ki7jb87]8A17nF7lA7oJ8=67]>8E;8E>6Li8T07GU6YH7Sl8Eh8cf7mf8608A484i87P8817jD86D8;m7io8:<8118638=`8:E7p>7`S86S81G7jL",
"87n7bF80c7RD93O5=08ZE7_h6MM7iS7h;7pp7[J7aF7m;6nU7Te85U8LP7lc7h?7Y:8C08007_J82[85D85N7hd7Zp7pg8AN8NX8N>7UF6iK9Dl5AJ8HJ7nH",
"5iE78;8O<81<7`P7OW7c07MY8687dE8;i7]:8;68J:7`D89;8=77l^8:07o>7jP89G82R8>k8T@8Fk7BF78B9IO5RJ8CU8LB66m6UE8Ro8247^_7LM7[[7<i",
"8;08488;m8@P85c81A8C]7mA80N83<7pB8:Y88:7kC8@@7k58Xl87k8?N7`V8k75[G88]8JA6BW6`K7Kl7TT7Pl8Gb7MQ7<T7Oc7f87im80J80p81]7p;7P3",
"81Z7e^88E7je80585:89k7hL8GY8cb82P8R^8Qp6Q58JF7RB71:8jF86n7lJ8;o8@e7d[7QW7d^8:>80E7W[81P7ol8587o18=_7kD7eo7k^7`d8E@8@V7YI",
"7fM7Q06o`8`?99>5Sc7WR8?;6LO7E88AV98^8F87EF7UR7dB8;O7Th7oO8Pe8IO8;L7ck7jn7gH7dc7bf8>H7pU84A7m=85a7_78M[7KH8kh94>5D87V189K",
"5YT6SH7WX9<K7@<7[B7QI77b7XB7kZ7oI8388=@88g7a[7ld7n[8:X7bb7Sf88e8B782S80l7mU8;27?27go9DZ5JU7MK92Z4Z^6mE7o38aQ7Pd8<m77V6c3",
"8B17`R80K7`L7_?8AS7gO7jC7N^8=F83c8F68HB8M>7fk8D27I67e`7jl8Z78gL5J=6_09YC4@67?L7]n8NB6o[8UP6Lo6`W7mT8:U7kd7eD7mY8Mp8Ej8=M",
"8?=8I^7a983N7Z87b67k48LR7[o8:27eb8oa8TT4af76X;>D4[m6j]7=P86G7<<7fX66O75883F87K8@m7oI8=C8C@7gE7l;7nl84n8FD89?7k57YA87Q8:]",
"6X_94k7QK97N89M5RN7Fd;Lj54N7;G7^o7f_8QE8696d@6eZ8<>8;<7lb7p:7Z[8GB7gG83G7_V7WG80Y7e]8<787<7bX8@`8<d8R<7P07pP7j_8Tc8Ho8Rg",
"7iK81G8CQ8XW7k981386a7YX7_b8:47n98;g7nM7nb7iE7jf7dM7k=8407m<80U7a@8LO7e08KA7fP7kY7=K7^Q7R=8=i8Y>7WH7NE7YG8;I8A48;Q80N7X3",
"7IB87K87B7^m80O85e87e7`G7jk7b07oX7k081L8917O68>N7pj8UC81]8dU7ib8QO7SV7[>7Q67Zf7eK7Wm8L;8:i7cQ7mc7mN84:7pK80R7`885684_82W",
"7`H8<27pN81i7jR7gf7^S7i<8>_81o8A27`=7Q_8WF7QB8A07T[7aS7T87B;7d07c_8X[8:_7m>8IQ8:67f77ZV7pX7j?84c7gk7g_7ak8J>89I7dm7e<8AB",
"8?A8bU85O7;`7pF7^N8527i?8;F7]18La7nE7p[8PX7Jo7Tl7kS8<L88Y86=84j8F^7XC7][81c83481W8GQ7^P7gp7h?7aa7b[7Nm87?8<j7kE7bM8T:7i_",
"8Bo8Rl7m688:8=o7U285m7DK84a7l17Y<8:D87C80E85[8=B8:N8:n7a77i97pU81C7eL7li8C<7O`8Fp7^i87U8=F8K>8>[7VN7oK8@?7j57c581C7MK8FY",
"7p97dV7ml7i`7iS87]7fJ7Zk83k84O87X7`08:N83:8DV8AN7eU7mN8?o8;W7XM8Zf7aa7]B8C67Ke7ko8GQ7h97iR8IF7i;7QN85@8907XD83c7i_7n37[U",
"7b=84^8<p7m;7eU7ol7LP89:7JM7Q?95J7`n8Nm8Z>7_38N57Z?89K7W`7i^7mo8Je7iG7n886Z7YV7_?7p07b27[M7km7n>8EG8;Y84p8Ej7pf7f^81K7mJ",
"7Q`7oh8Te7eA86@7cT7Ta8847g[8HJ7gb8g081V7J<7al8ZE8I18:>7n=8<m88>7[P7gP84E7me7k;7pV87M7g48807l:88U7KY7X`8Ha76p7_F7UR89`7cT",
"86Q84j7fW8778A<79c7pM7A67gC7ha8<l7kd82:83n7o?7V67od7lS7iP8458:J7k]80;8787Bp7p`7X;79Q7^R7MU8f57?i7A<81N7X@7i@80H7fo7K;8KJ",
"7h08=D7iA89P7eE7jP87<7d_84d8>N83D7pR7oP8;C7`l82U7cn7fl8?48<f7o97m28[L6U67=W7[S7PI7A185J70o7Hb8:U8KQ7_b83c82286<87Y7^:7oJ",
"7md8?c89Q7a<8>@7J^86>8486_@7bU7a=7Wd7jg7AI8bR73P7Nd8D=7oC7G^7_79LT79]8^b89P8197jm81W87B7gU7i;7n[7Y=85n86H82Y85@7j_7j2886",
"7HS7FM7hA8LW8C>8EL86l85P7Vd7P685G80E7Gp7;K8=a7fD8Cp8<a7h886F82Z7n97m[7m27oC82I7XI7oO8267_d7k;7Um7R=7UV7I17hj89n8;k8Vk8=M",
"7@@7>I7h57p>7lR78W87S7^h8K]82j7lN7YZ8EJ8XG7l07hR8<J87F7pC8:O88b8@48>b8T^7_d8Ue7SM7pD8=T8D88Dm7fg7:584b7d889V84`7518S67gm",
"83p7oM8237o88@R88986?7_c8?V8Bn7o`88I89f8Ga82S7mb8;c7QA6LA73a7c^7e17jY82A82k7cD7XI8?h8DK6o37k]7ZG89n8:n8FW7^T8718557h:87Z",
"80n84]7m189a85<7Wf7hD7To7]k87e7I78:E8H;7iS7pJ8A=85b7L<7b47dX7hY7mg8>88407an8BS8ES7k77]W8PF7ok7cQ87h7m`7jQ7_082h7fZ7h^88X",
"7UU81Y7nl8078Q77^X8Lj87O7ge7lm7mb7Lb7la7ij80k7bZ8@@7g585R7k[7l97bk82Q7_P83h83G7WH8>i7V48>I8708:O7W07b^85X7lo8_J8:j8B97p1",
"7S?7b78DJ7i^7Wg7g>8BR7d_89_8097hi8;08=^88U7nL8=N7YX7gh84B7g<7pl7hM7f`7[m7ZY8:Y7IT6`d8W07cT8:i8O98]P7gU8778B<8Ff7cm7598L6",
"7J>8;98?J7lJ8:o87T7k]7i67oY7eT82V8DN8?e7d98OC8OM8@T8?>7fC8Ah8>Z7pf80=8E082G8AZ7[47ig7KS7gp8057hh85o8>]7lB7kD8D<7_M8H]8F:",
"7mX7oZ8:^84884G7dk7h:7ok8<h86]82E7>=8U87gc8?V8A?8A=7`487P8HD8G^8:P8?S7Yb7dE82G7p^84f8?K7me7ok7jg8<H8Dn89Z8:58:=8<187P7_:",
"7kV8^n8JI7JE8f`8U;8>I7a>8687IE7g18LF8H47dE8X985<7L87mh7ip7f]7e^7_Q8098?D8IZ8CV7c=8CR7aE85L86O7cI7ee7Yk8Kn7C^8U58gn7]`8:P",
"8@Y7a@7Z68]68RW7Ij8ZS8a77_[7fp8<]8=B8<d7`F8AC7n684W7i=7c67h@8?d87]7fn8:G80S7Fc89a8OP81p87`8Bk8>o8:b92e7e37bF7aH88Z8B=8CC",
"7XM82D82K85?7pI7^Y85g7lW7_=7pA7lh87P8Ra81G7nc7i57Mj8DQ7hM7[m6`^7TW8OO8Re7;N8;H7Kn7gR8?;81G8?E8BM8>E7cB81b87W84V7pe8C:7RE",
"8C781j7lI7Jk84M8397Uk8H:8EU7i]86X8Qi7hi7`S88j8C68Eg8dE8EL7_U8Ed8F18D388k7g=84H7Z67lF8937eh7oJ8BO86g7dI7j=7gp7_m7i>80g87f",
"7gc7p@8<e7op8O@8AD8Ca86d77X8:?7KT7eD7g17Em8QS7m580O80F7co7e`8DM7nL7ZW7e18;o87^89h8EE7ll83a7pW7nF67a7Oj8JE9A[8?281l7MR6Ch",
"7@781U7a77g=7^m7mk7_@91a7^W7_j80F85e7fd7mL7XB8Ke7`27mJ7g67pO85O85?7YW7hk7ZQ8IF7ZI8Yl8P37jM89`71F6QB7:G7C^7RD7Ep8Ue7P78a7",
"8:17O98;47ld8:o7of8;383O7i787J81D88D8?68<d88g7iG7Wg7Fa7i074d8LI78D8798CR78k7`g7So7XM8;[7247i?7pP89m8CH84Y88P86=7km7fR8D]",
"86l8@f7h[7g=80l8N_7o<7oG8?k8>X7G25bQ7`O72p7m;6;m8B18h380N7i57^d7S57[:7KG7lA7if7pG89<7hG86V7l<8087aB7o=8407bl88<8=e8II8DQ",
"8:Y6j77MZ7`W7db7D98:l8>g8F=7^Q88W7ek8LQ8V57bT7oi7m?7p[7o87m77]=8=H7mG87j7f[7pJ8;H8Bm7Vl85:8967nm7Lo88e7Vp7Uh7lM7_p8208I]",
"8:k7oQ80@8C87j^8M37c37dA81b7_T88A86;85i8Gk7g18FN8F]7oB82G7aV82m85U88;7p^7P>7[27jm7g68@^7nB8Hc82K7]A8G18Bm7g47lF7:d7^`83f",
"7mf7`m7b@8<:8A;7al7gM84386N8;I7iG7eh7mV86b7e07];92_8dL79c8=W8C_7f28e?7Yj6cO8hN8549B07N<7:@8FX7BO8317d27Ck81M8?f8?I7lP7Wl",
"8:?7fX8IB86c7oX7n888A7f083i8MU6VL81T7XJ7pX8?M82:7`@8;K8518Dg82:7^M7jZ7^C7_G7X]81g7gX7l?7do89287Y8;E7po8QN80284C82_7hM7Z5",
"7pD7>R86G7h87iS8<j7b^8;A7pF7J_83j8T`8LR7pL7mF7k?7el7ah7ni8AM7]88AG82:7^a8Jm83T83A8;N7X28<D7[l7iX7lp7J]8Mc7c38?=8@97h<7i[",
"82d7R]7KZ7^<85n7iH7eY8<c7jW7bm7b:8H37km7`k86k7^m8@a82^88Y7WB8AP8Rh7mU7]06ec93P8Fd7BX8T67ek8H?7iQ7fc7_57@I8`C6km7D17hH7S<",
"8<T7Yb8Ba7nL8E07ha7lA7fT7PR8@N85788X7_O82T8>;7Vh81?8AA8Uj7]@81>7nH8JU8>N8818F^7eZ7[b7^47a87eW8E]7Y08337k=8:D7hO8>P7oi7l@",
"7nR8EC8M^88P87<81D81k7kj85]7P78US7]?88U8NJ7kD8>l8@@7cU7fo85L83[86W7m08NV7lm83<8Ad80b8FB7p18:l84`85I8:D7jQ8558=k7[F7j@8:e",
"7cV7pS86d7Rb8O78K`7kG7_S8EK7Kg87;8RA7pR8AU85X8`b8Gn7[67o=8E17lU7_98:G7_c8Kd8@Y8B@7bc89l8ES86N80g7N<7gI8BN6TF96I7lO7np8>L",
"8WW7c]6mW9b47hR7d=8S=89K7g;7oG81J7lZ8;S8<k8XU7o<7eD7dm7hW87C8727l`8@78979:G82^9018C?7dd80:8RI8T47fh7gl7_B7^G7UW8U^8<88:I",
"8BR81h8?[84B7h28F08@l7`48HL8;L7ij89L7eR7hF7pW82Z8ES7io7k77eD7o_7M28Bk8?L8Q47Ub8Fe8KP7jK8Ep8;R8XI8?588F8417^C84l8;h7d87j4",
"84e8<J8:985M8587mQ88o8@m7o87il8CP8;k7]Y7Mh7na7cP86J8^g78]75S79M7_@8C=7^27e87hV85`8T`7o?7]R7`?86Z84h7nS8@57`K7Pl7nM7p57Z9",
"7OC89f7p?8G@8G98>W7eb7`R7`W7^G7Df8VH8?c83Q7_Q8JP7pK80J7mp8A584883A7kJ7lB83884386<8268AT7lQ7nM80E8OB7Y37mb7c=83b7167J47hh",
"7lc7ed8@O7[c7l07jP8[n8167jb7kI7eD7pb84n7ca8G`7Zm7Xp83d7p77lQ7g<7gj7j47Wc8CU7^b8;L7TR7[p7WJ8O187V80B7_a84C7p17ko8:78>87_Y",
"7iD7dn7hQ7h;7o:7me85T7gT7dZ8:N7cH7j:7`A87I82C8:G7MD8:e87f7<=7FJ8jR7l?7;A87f7of84>8<f8Hc8nn7nZ89T8:A80<80D81^7eZ87k7pU7mH",
"8<f7l<8JH7i17m?7Xn7hl7QV8?O8I88?`7d`8An7kW8Ic8C27cO8=o7l288a8<482^7]I8>d81V7kZ7[S7l07k07l982V8Ff8937mP8A=7nW8>48287c38BZ",
"8QS84C80[7mb8Bn7oC80[8PL7kn7kD7]i7Ln8P:8NM7ml77;80>7pT7e?8PZ7n]83B85d7hJ7o[89A7p;7]J88`8<67nG7c]7pU8?C7W<81G8J=8617`o7cm",
"7cU8WM8JK86`7]A7iQ7Y?7`;7kS7[B7hm7ob7MN8R07co8G07lf7bU8?N8A`7^=8R;85N7gV7`V8O>7ZS89:87g8E87n?7]^8[<8IU72:7kQ7bB7aJ8B`7SJ",
"7eL8AX7oM7p=8;^7[^86l7il82:82488p8<77d58>l8127oY7e48IC8J>7oh7aJ7_^8;Q8Un81M91_7YX7[37kE7gX80X7SN8?d7lO86J8:I7]L7gK80U8<U",
"7k47im7o=7ZX8?a85g7b684g7bd8Jb7hC8JO8Ca8Al8;H82F7pO8W;82W7Me7fV7_F83D7nh88a8EV7lk7a17h[7c581Z7p386G8<h88F7l=87J7fM7`^8:0",
"8=@7eW7QG7kj7j=81n8C57lY83h8?F82f9487Lj7M;7VZ8Bk7oo8>>87p7GE7cK7hi84A7h]82m81N7jC8F07m^7[L7pj8?;7Qj8<G8BY7bG81281?7d18eG",
"8LM8Rh8l[7X07j77Je8go87c7lK84`88G8<N84F7hG87M7jm8ER8<F7dA7VI83C8L<83Z8>98S67_F7d77Xc86Z7eX7EB8O77aN8LS83<8OQ7[585187m8JC",
"8;L7ME7l681H8TA83R7kX80988f81?7om8=E8?U8347eF88:7V27_@7aK89C8<L7Wp7lg7_]8CD7h>85F8XN8AL8IH7bQ7d67gR7hH7cD7mT7Qi7mQ8::7V?",
"85b8:17hW8;P8:b7f;7pP83f8Kj8;I81l8Tj7kG7WM83?7k[83g7pR80l75k7bG8DC8B<7of8788457mW83o7`H8Bg89n8Kd7d:7k;7bU7lg85K8<V7m97TO",
"8NE8OP7Vj7V?7hk7bF7ef8Na85p7Zg7_A7697c@8mp8237[F84V8:982^82V8=77j@8<X8:V8T67_G7L^8<78;T86186Y7h@84W7ko7]H7Z]7S07Ga7lY7KW",
"7cm8>g85=8T]7c;7p78XE7V07fO7pK83U7oW8<b7nR7nG7k57o97mf8<M82[7kT87Z89881E7XK8Qb8L@7Z_8M`7ej7JU8N88KU85k7I=8>d8FO7`p80B8AE",
"85[8C^83>7mY7YT8AG80:82n7dU88N7lc87_7TJ7`_80:7kj7lO9?D7<?7aV5Bo:>F7`58Un;9e8c]6oS7eD7MV7;T8N>90H8>H7f687V80B7pB84N84^7oX",
"8138Mb7[k86W7on87m89X87R8SX8Bc7`R7HL70B9]I7hX7n`8mA8o_8LM8OB7mQ7a59HE8EZ87@8AZ89C84[7h77g47kM7mp7dA8NJ8?[7ph8>E7i;7H37cU",
"7o[72S82c7AZ7TI7dk88J89S8U37pB8?k84G8;77fe8g;7Yh7iN86S7dZ7lI82F87e7kO82]7_Z84^87J89c8E183h7m>8AB8756Zb8=R7b=8JX6Z78FH8AD",
"7l@78=8@P7F87hl85n7gY7BH8:k7Zk8>A7nd89V7`m7O07_`8?A7^m8;a83n8?B80h8<G7oL8CG7368X98LW8n>5cX8Cf8IK6`Q6lV8F>75]8?B8B87AM77b",
"7nH7Z^8;68<X8637mO8AG8D_7hm8<28>K83J80N7fF8;G8?B7b47kV7e`9KJ9AQ5:T8HX8Q;5QT7Jg8=F7U57c688662C7lI7WP81O8Bi83G7`=7j38;Z81i",
"7mb86H80Q7]S80N8;K8DF8057j07`k5_l8BK71V7A=8Eb7^H8Cd6Vo8Kp6p17K<6cX8Pj7JA84c8BV86K8Pl8:g8=g7m[8@`7lJ7j`7pm8>e8@=7a081h7aG",
"7lj7jb81j7Xp7^:82m7cj7GN8>k7mT84G7bM7iN7[e7lp81E89=8638Fj89T7Y67lW7om8?f8ED8<07fi7p67Ui8:p83H8F086]7mO7j27c`7bX7nS7m[75]",
"8Be7iI8397iN7f17^P81M7mI7mV7h47m_7g[7cK80p8?p7eZ8<[7pD7_?83F8?R8:_7m:7kG7n78<a7nh7`>7Z]7Sh8Q67LZ8@p7oY8:d8CC7iG7de85L7h6",
"7lL7hY83]81E81[8;L7lg7h[81U7i]8?07hS7O`7jc83Q80`8;b7hW7mQ7Y:7MF7DG88j7BS8J27Rf8<T8PU7bZ7hP8B87eh7pG7dm7n97nI7m48497o]807",
"8;E7mG8807T47WN84A8Si87i8A385=7lm7kR7K<7i>88788N8787`C8:g7kd7iY82b8MG8878?G7Yb8>>7aV7mj8178;@7hn7g=82j7[K7g87fo7hT7kg8I3",
"8<87m^7pg7kY7nd81T86H7i08?G8cc8847na7j[7nc8?<80A7dO7p382X83N80V7kG7og7pT7kJ82O7Y28617n[8=k7W68;_8;^7in7`p8;_7pZ7oe7id8?2",
"7jE87;86C8517ml7e^7eE89R7]f7ff7jh89K7mj7pQ7MT7gF7nf81>8>Z7d57k:8568?e8468EM8=I7hi7Vj7Rf7k=7eo88486F89n8Ck8Lf7gU7Bp7o57dQ",
"80]8RO88J7`C88H84@88c8238?[7oS8:p7T<88687R7h07fC8637ng7[c7_m7FT7p57U?7fN8>07dn8=n7i<7kF7Z=7mG80a8;K7e`8448?@7^o87B7m^7bB",
"7kZ7c[84j8@F7hG7i`7jN7hn87P80[7Y87WX7Nb7b07jf7Sg8Jl7iP8897no7bF7YU7mj7b57ng7ca7j>8Hb8J@85k7nI8=h82187^7ap8@I8@^8;K84O8@L",
"8<789p7_S7Y27;h8AD7n=7[b8?n7gK8B?84C7^17Cc8?E7]77]48<D7V_7oH7GK88o7lB8ES7iP7gp7g;7h483=7_b8Eb7YG8FI7nL7lS7fR7TX8RE8Q67I?",
"8`L8N28F285P7278E;8I78[=7mk7]T7al7[p8498877Z77iT7c_7im7kn7YJ8@47ko7Qb7dk83B7dS88h81Y8BV7cO86W81[7hP85T83A85k83H8AW7pk7a^",
"7c97pF8?B7^78?o7^885a7i37^K7];85n86W7jp7cX84C84G88S82J80I7pj8@`7cZ7kb7l87g17j681d82L81P88=89J8?k7h37dQ7f77lF7[O81X8@h7^7",
"84I83i7j?8877n58;b81c7ii84Q83Y7lW7jM88`7[A7i583>7eP7pb81^7lN7j=7a`8847oL7n^8>S7p[8Cg87:82R7iS81m8Ba88Z7a77fK7b=80784m7m@",
"88<8517n_7md82V7^J83p7kA7lj7nD83Z7hG7kS7i188K7]_8:57f682:85U7e98H48287mK82g8417^77]F7nS8:X7`n7ok83G8:n7bH81B7eX88U85Q7pO",
"89a7Cp84i7p27[R7]<85A7bK7]K8;W84982k7hV7o[84]89N86e7_b8947ob85]7ik7kf83<87>8;67di7pO7j@7c>8:U7cZ7lD7QZ8:p7e77]L7lj8Hc823",
"7]m8IC8A?7kT8=h7o@7`]8>G8;47`_7ZM8<h7o57eX7l`7`k88V7jA7p_7kb80E7lE7on7g57h<83C80l82e83O85=7lI8<j8I17kd7hJ7k^7n77bm84`83m",
"7nH86^81I7YX7hT88>86`82782f7oY80O80E88a7jh7mF7fS7e:80]7o37op80B87_82F8:685j7h086[8628578@V7iV7^U8<o7f281c8367Rf8:K7jG7Vf",
"82`7p481@81J87G7lL7lF7pd7k=7n@7pX7pS81c84782380l81F8698:S7kM8;P7o980i8;K7cY8@a7e:7QM82]7pA7jo8EF80U7kW81N80G88F7o@7lp7mL",
"7pQ80^80381183281C82p83F83_7Nj7R380B8387p^86^7dn8Dp85K7_580g8=>7i`7e08@?81Z7ph83K80?8447m<7nY7m681H7lG80n7ol82@85683U7lY",
"7mc7UB7`O7mk7ho7eU7fa82:8>07e87e]7]Y80p7jK83Q8DR7iZ89U87S87E83R7m37mN8?I7k[7el7m98278:?7pK7iV7nn7cF7Tg8;;7mf7nF7lc87d84f",
"8KQ80T7j17Xl87f7oS8<889D85a83L7pZ88382[7T57`d7fP8127pG82D7g17p580N7ja7_<85m85:8CX7dU7`>8Ij7^V7fP8I57nJ82=8>38F_81B7nm7pQ",
"7fn8ED8007k^7aD7lX7nG8B]86n8077fH8337o<7n17]Q7`J7n=7fY84S82g82H7dZ8;n83M88a7gd8PC7fS81R80P89P7op7m18:08007pE7lD82880h8:R",
"7pA80j7lQ7o57oB7oJ7fY7k:8627p?7o98808<J7l68<j7`c7pl7hE7[S7pL82R7nb7k:7gH85<81i7pp7pm7k=7j?86=8=Q82881A82b7j97pG7p^85183Q",
"8BL7Db7^I8B87_`7fV8Jo8>`86V88h8;;88]7c:8;68=M7nh8?b7p^80>8Ob8A77VS80[88A8=I80@80d7fa80<8IF7o385T89N7fI81D8FP7p97ma7l<7nl",
"86E85K7_T8=g8457ic7oJ81n84B8D480M7Ol81C7io80f8IT8A[7K57jQ80S83D7eQ87]81D80J7_27l^7hi7mE8?N7n>8828457ck7eY7kP82]7p_83m8DX",
"81W85o8067aP83B7k286Q8KM8LA84?7o<7o<81[7da8;U7_I7lm7aF7WZ83P8=d7`m7oo85P8DC7dO7nn85483?7bh7ke89R8?U8417pi7gS80d8:W8;c8=k",
"8Fp8:P80>7iZ8127fJ8>87g@8958@?7Sg87?7bL81685L85X8:D7h>82j7k27aA8:]8BB7k@86R7pP89f84p84I7jS8;e8:e8:67cg8:a7`D7n_8A[81@8>R",
"87e7ke8<W8:V80m8968KN7W_7`[82Y8<_7c[8=j86=8AQ84V81989O8=J7j082680288I8:V8<47m<7m_7eN7m183Y8057pO84B8?E8MT83m7l27pR84@7Y0",
"84G86]8?E81p80A88N8>j7^b7pY8;b8A@88j81B81p86B8AD8<U7ZZ7n88<p8BR89<7m?7`J8;f82189U87c8?O7`A7e57^H7W78727pm87]88Y7XX84`7`C",
"7]A8;l8BZ86N81<85O8478FG8>A8M]7[p85g8PV8B?7lO7W07cd83[7pO7l>7mC81>7iZ7TK7SI81a8A28FY80I7Xo88:8D085k7p97fD7fP7lR85V81J7o[",
"80m7pN85<7mV7ck84H89>86b7i18AO7mW7m484A83b7ih7`K7RD89884J86:81a8:F89;87g8:07i67n]7l57mW80T7n97lZ85K81Y84Z80H7eX81g87D7ho",
"81d8FV7pc82_86Q85X7g?7jF87A84I7_O8A080Q86Y85F7p284f81X7jk82l7lb85?7oS81c80h8077pf8377oe81Z80;7pf7o47^_7KE89Y8FP7mR8Cp85F",
"7de85D80D7hS7`a7p@7hI8NT8<;7l27nk7lo7pe8757pM7p^80280o82Z7o982D7pk7n[86N80F8EK7`H8@T7ki80l8127lX8Kc8<37[`7oO8>:8>m7^J883",
"88p7j>7pM7n67jW85I82T7ob7n887p7pH7l;7j37p47nH8557l27jT8:W7`o7i^8447oc80I7^L7ib7U>7hA82H7^a7k07oP8Al80F8087kc85Z81a8<D840",
"80E82c7oQ7oV80B7pi7oS7j:7b?8Q77l:8Fh84l8557h:86l87o7^67a38G686D7hQ8:X7cW83J7on8CC7ln8>N7oQ8Dd85p7he7j584187m87M85T80b7f:",
"7fh88^81n7Y@7Z;8=C87`7k48=J7hl7mW7[>7k?83d7`081a7j87jU7nH7c`8BS7eS8;A8>]7ed7N]7o584584Y81<80F7mX87N7kL83T7eY7lH8FJ7j<8;@",
"82;8JS8AH8DI8537d58>47bY7n;86B8:27m28=^7Za8;Y7oj7WC7Nn86k8<O8;07jT82V7Y<7mB83X82N8;?7oR7ZL80i7]D83O84U7nI88>81F7mk7mX88N",
"7hh8HZ8D`7p98=C83983<7oo7MQ7Ui7mc88U8?57nB83g7hj8;I7jn7i;7[m7fU7hP7hB85e8=484J7l:7h?84j8117j;7p:84N80F8007l^7fb7p782B82F",
"88d80f80G7oI80]7dd82Y82J7nY82T7gI83o7Zn81Y80O8<;7ia7iY7oO80J7cV8G27`m7f880`8008007kO7o:7pT7pi7pR88m80082J7pG7pH81f80:7ph",
"7g>85i7oE7mE8C<7jG7ai7nA8=f89K7mo7mn89i7_48388M180880080082;7pa83p81m7on84>8057pm7pm80Q80<7oO80R87O8FY8Y[8E[7_N7Xe8>U8:d",
"89T7l?7XB82J8F?7jh7hp89M8087p]7lg84@85>7h97m<81U82^8217p380G80080E7pn81>85o8?m7o97c@7mN86J7c585f7j_89187686384I87P8A=8BV",
"81181O7mg82E7oY80R80L82581>8217p=81@7po82>80^80E8=g7]e8Dh8:87YL88W7[<87e7lQ7^H7O88>;82=7d37^c8D37og80o80O82880V7o<7oR82?",
"8027ln7p]7pj7pa8007p[8008@a81e7i;7pD8?185I8>S8;T8:c7[[7aP7hM7ee8:g8;N8Ci800800800800800800800800800800800800800800800800",
"8;=7ck7bp7o:85V88f7en7if82882D8B17cE7h77oo83_84N7nA81m80080e8547mg7f87p07bJ7p;7lp82b7po8007fd7m^7ng8=K7mi7`180I89Z8;O7m>",
"87A7i[87c80N7o@87S8E78@a7p680W8007p87mP81D80[84@82180080N7pl7pm7pV8107pY86U7[F8>^7d77`D84F7`D7mZ7g98Fh8207n67og7jI7gF7lO",
"8B=81R7o_8;b7ne7gA7`=7lV7eX80080a80B80^7if86G8008:f8Bj7gL8AL8>i8?18307jD8828248:]7_M82B7o187:8C;8:E7o17i77bK83^7pn87o81d",
"7g580o7hK8547mA7da7lk83_7[j7Zc7iI7g@86G8L27dD8?18De7b]80C83J7go8MM82Q8<]7md7k`7lp7ap7pG8>=87a7pC8<68007i[8A;7n[81F89Y7o7",
"82Y7iS7pT7k@80@8087`17pL7gO8?[7fb7pL7oT8OA86j7VM84J7j:7pK7f57cb8An83e7je8:180083K86o7nH7p`7pb7hF7bM8JK7a:7^68F@8FR7on7nS",
"7kA8:Y7dO7bD81O86T83[7ZP81Y7o;7p685O7jo80N7h37m885C7pI7kb88[83;7pG7gT7oA7hj7gG7jC7j88=p8B97oV7h_7n@7j67h=88G7aE7aI8858@W",
"80_7k[7pS7mp8788197oX88i84984_7iH85L7eA7Qe8438<K85h83N7nn87[8728;j7hk8A:80J8<<7j>7ed7jl7`H8:m8NN84m7pe81J7oZ7p`80081b7g:",
"80V8007ok7nP7g@80c81687J7p67lm7jj7kd81>84m7gK7je8>a7`o87M80I7]P8;l7dK8><84G86Z8=O7aj8;g7aa8?@8427lk7^:7i^7nK82L8@e84p7Y]",
"8AI7Oj8Da7aj8237pX83Z7kn8>h83n7i:7eV84O7ki85F7nn7j]85N85H7ad85j81f80h86d7n`7]381J7bl87?8>O8<]7a27[Q7g^7nK8:k7aB83B7h<7mf",
"8A=8777j486=8RX7gP7`k7bd7jD80f8UC82e7mP84Q7gT8=D7lH7hA86f7o080R87@8IC7]o7_D7_M7o582l7mL88M7bV83T8718?A8AM7o;7fM7h[7^38:5",
"8=l8>B8[E8;V7fR81N7kW8<b81C8@98>j83h7p081L8>@7Rd7o@7`h8F98G<83d8E681`8>X82l8??8=48:a7eW7bi7Om7[?83P8Mb7p37oX7oH83Z7k=8BN",
"88G87A89a89_7l07dQ8=57^U82U7cg8=g8I>7l]88j8;c8>d8:Y8>67nM7c38Aj7eW89^8=185B7O67VI85_8588YT84j7Yh7lL8:D7p181O85=80L7jb8X8",
"7gM8A880D8Og7Yb7Y38=b7pi8AR8=b8EN7mK7]e8887WR7pd7il84k7jX8648147lg83n81380C7oe88N81N87j7pP7c47mm8>l8?e7d67cN80a81l7h]7n;",
"7[47eI7n=8<788P7`K7mo7]Y7lA86>7p]8=V7iK7mV7k?7o<7nF7iE83Z7m588g7ep7iH7mN7ph81S88E7oa7a68BD8397e>7hb7NF7d77cK7pZ7nT8:W7]h",
"7id82[89I8=67gX7lF7mU7h285P7k:82W7oS8<27dH7m?7fP80?86A8<P85n8=K7Ye8<h7l?81M8FO82F8;E7g28AC7hK8<S7pA7ok7e27mU7j47fj7ch7jO",
"8;Z7oO7pn7Y^7o[8<V7gX84N89U7d[7i:82a7h:7ee7l@84c7HB7n@8;H7o=7RH80b88E7hi88e80k7gQ7cf81?80_7kT7jV7aA7o?8>98=C80a86P81O8G9",
"83C82a7lA7j^7n`7kp81T8>]8Ih7id8>c87;7eE8<97]@7g586^84p8SY7ib8C17pO8>`7hO7b38;A7kj7pR7ZH85A85<7_C8C88C@7[b80@7RV87c84i8?I",
"82I80I80E87>7hi7Yo7jo8=a7oH80i7pA7l086j7b`7pa7p57hg8;G83?81K82380L7kQ80H7l[89d7[o8M881P7mV7cG8B086M8:M7nO7aC7fC8518<b80?",
"7kj85b7m[7fO8<97lY83e80b8AS83i7n77k?7lm8797fn84m7p@83X7pf7nd7g07hZ7e=7jL7^p7gE7jk85N83X7_08B585c7iJ8197n87nJ7m<80?83?7p9",
"89V7n<7kO89_83P8:C89o84H8E:8<J7nS89h7Xk7nO7mV7f87`487887h7^D7iP7i:85D8>X7mj7e[7d488K89?82;7`W7YI88c7iK7oZ7d?7lR80:8CG7me",
"7`V7WA8887iJ83Y8508748ED81n87E8Hi80m8@W7lj8@C7d>8<m7[:88j82a83`88G85481m87B7jN8408327oF81e8;[84f7mQ7kR7OE83[7k78]B7mI7f:",
"80L8;I88d7om7k07ec84O7O;83^8E<8<C80J7jL7j280d86V80i8JF80>83L8@k80W7al7[^7aK8A58:R7m37jY7mS7oM80681Z8Bg7Sl7fH8E=7pW88g7gg",
"7oW7]U81c7SD7kX7ie7dk7[W8?j7ZP7pN7`h7h@7_A7j[7JQ8Dp7jo7ko7kP8677f:7hh7pV8077i77ke7h_7j77^U7g07p]7m581Y7jO7ga7co82e7ge7BT",
"8UJ7YE7fD7kW7iG7U87eN7^n8=c7o^7_M7i687U7g77og7n`7iM80^7]e7ea7gY7j38B08:=7dJ7_57mJ7X57aa7lE88V7G=8O>7ge7hU7mM7j67f17kU86R",
"7gL7g:7Zo89X7nl7mW7mF84k8<`7fi8D584L83S7en7ji7aF7o67_>7kp7[@7Pc7^K89775=8G47pb80M8Xk7e07en84i8FV8307oo8718<=7mD85g7lO8=L",
"8=V7X`8F[7W=7jO7]M85i8HJ8E47g?7id7cR7FL82M8I27i;8Ep86B8@b7p07h_7pa8OO8Ge8:P88]8?@80185]83f7`Q80G83G8@181683G8747mI7mi87X",
"8OK7Kk7`B7cL7kT8Te8]E7UA8o69p48FX7^N7b;7n38g[99=7op8037jL81o7lf8;p8Ad8@?7R:86S89P83X7We82:8537m>800800800800800800800800",
"8008008008008008008008007jL7YU80]8:n8:l85c7[j7mc7p[8I27hU8:]7mk7aO87[8Ce800800800800800800800800800800800800800800800800",
"81b8BM8847pe89686B86S7b=7h_8=18FA80O7oS7k287J8438008008008008008008008008008008008008008008008007SD88;8DY7mQ7Ph7UQ8GO82;",
"84p8648BQ8<l7lm84<7mo7jb8008008008008008008008008008008008008008008008008GZ8@Q7e27ai7lb7lo85p8=j86j82=8=k7To7]e7bl7pU89U",
"8008008008008008008008008008008008008008008008007ob7e38668<N8<G87n81a7b07cI7mX7TC87K85J89W87?8:]800800800800800800800800",
"8008008008008008008008007kL89O7l77mA7fT7`X7aU7oN81Z7am89D7VB7o289H7e17dp800800800800800800800800800800800800800800800800",
"8@>8548B]84e7pp7Z58?17pG7kO8187kD84V7_J8=M82j7po8008008008008008008008008008008008008008008008007cC7lk7le8487mK8:L7je7fU",
"8Lb8G<8?T82X8Ce7jP83_85I8008008008008008008008008008008008008008008008008107_a7YQ86^7gZ7op89[7pR8<78Am8HC7k^7o?7oR86A8==",
"8008008008008008008008008008008008008008008008008?X88P86@8G48168=k7pO8;H7kh7m;86384_80m7ph7^_86h800800800800800800800800",
"8008008008008008008008008Ck88h83C8Dg7_m7ih7pX87L8<U7ZK7jX80H7p_7iH7`V7gJ800800800800800800800800800800800800800800800800",
"80c8<[84>85X7np7mY8?D89]8237p17QI7e97fY7nY8A08<07nf8707k08>o7c:7`R7o17fJ7WD7^`81f7pF7j`7lL84f7jp8>@85h8947p_87089g8KS88i",
"82j7fS7oF85984]83R8;67gi7cB7im7Z78;589S7_F85c7e_7=17cJ8727k?86f8?d7f77ad8<k84N7lk7ih87d7Xg8>f7o?7mb7cG7gj89U7hh8498:A84Z",
"7p^8537ol8427jJ7XT7_@7_<70i7AL83@8007in8I77XI7Q;8BX82?8798:]88`7lK7eW7f`84^7p=7ik8097dU8FI8<K7f08@782p7gk7fm84O7Wm7bm7jf",
"78T7U`84F7kZ7g@8>N7m[7T?8=77k^80T8?B7pJ7bS7cR82g8GN8A`7f_80W89F8FL7nJ8Ci7n97l885I8Ai8Db7`V7RQ8HN7JG7dO8427nQ7lU87h80K7_c",
"84g7iL8=K88P7hL8?D8637UI7fi7gU80:7gh7p<7_^7l17oQ7]68Lh8808KD8047n27Q28X48E]7Yj7gV80j87e80V81O7d@7o=7eA8=P7og8@J7`C7`j7an",
"7ap82a7kV8917jN7fB7WP7dp86b85R7jK7fg7nf7hX89683`8378An84Z7k784E80:7np85d7]E7o]88O7lf7gH81H7oj7aG7gO83480a7j67h:88E7gO7fo",
"8:185N7al8;_7od7dT8A080g7ai8:489Q7iK83e84p7i[8N?8Wn7lQ7hF7oU7`[83186Q7fF7i^89l7nD8:K7b47]l7gM87O8?Z7eV7cV8O>8Fp7Y18=l7pW",
"7j088V7oR7oQ81R7l388:7nQ8D67dd82P7jX7na8=08IH7U37d17lF7hZ8;b7jY88d8Fg8;F8Dj7W77YO8<38GW7>f83L8257MZ8JE88]7Pd7jH7op7lm7kR",
"8<181182=8=O7p37k18D>81V7i_7e27f97om7po7pZ7kk82D8Ji7j<7lS8148X@7:Z7o^7nR7L88>_8;I7Wf7g18>P7c77Tc7_e7[?88R7jp7]Y8<i8QP8?R",
"8SI87g7jb82S7]]81:7iD7YX7lS8W983a86H7pZ7[:7YN7`I7?@7]J80W80L8>i83S7bb88J87>8Ii8HS7mJ8<R7hm7jl7i=81I7Yi7^_86e7ij8:583<7f5",
"7pc7kf84j7la8;787g7b`81^89n8Nc7m27jA7o?80=7kg85n7p67ec7ip7fU7iA7^h88E8:D8CR7jn82S7lF86H7bO7m@7dZ7pM7n^81T81^7fb89G7lH8>E",
"8B88<d7m;89i7eK7pl7jH88B85f8688Hn7hR7cS84Y8E^7bB7WR84`8?I7o<7il7i07_b8Bh7pc7pb7]J82L7k_7oB82e87Y83:80=7lK84:7_O80T7k:8:3",
"7iF7iV7kQ82p7l77ij7`c7M`7L989_7ml7h47jO85Y7eD88g82588l7e>7iK7j_7p=87m81U86Y8DD81>84L7eL7oU82S83B88b8?:8327fS7dd8548;n7kG",
"8Nf86f7p=89B7Yi89S84_7pD8:T82]7l@7kH7m_7bD8:j7n184C8?d82I7iW7[=81C85f8617lK8G@7oc81o88m85@7pW80K7k;8=e7o[8;a7pa7oK7bi8L>",
"84X85k80f8418007^B7pb8;;7gV8D^82=7oe7oj8027jG7im7me8CY7`N8H88<l7nF7e47T@82e7bp7`U8?`7dd7gi7aQ84F81188S7oE7ld7k:83N83;7p_",
"7le7lN7o980B7k081?7h`7mi7lP8:h7iH7_97TX88p89Q7Y>8F;7gl7p;80_7oC8467m67^383F84Q7l97lH7nF86V7nB7o]85^7gE81382[7d27pl82782k",
"8D487>8?n87L7nP82f86088I7]f7jO8:O7eK85X8F57kJ8:[82e84_7p_7o07hp86=7lF7o;86D7_a80L81T7kA7oo82C84U80m7kS7i081D7kZ7bh8<P88b",
"83O7^F7m>8:N7UB7mZ85V8;P7pi80@7mp7mV7mC85L7oc7ph85D7f27pn83V7h>7od80Z82]87H8:]82D7b182@83p7pX86P8747aP8?j7kQ89^83^86[7VY",
"81X80e7m67nZ7l@87e83a7nK81A7nE81J7oG7kU80d83G85`7n_8=`8:J7oI83A86e82F7f^8=K7hn7Xb82Q7lo81D87d7np8177n48007oD80084[82U7mG",
"83?83=80M8008007pi82l84p7a68E[8117`p81X8328<V7ol7ZC7oV85?7lY7di8F07ll8;F81C7o;7_d80[7Pb7oo86g7nD8=C8AJ7p_7jB7gE7nd88R86D",
"87?8HN8B@8<N88m80k8G=8?l7m08=e7pU8=881M7nV7ab8=N8RG7k_8E]7c]8VY7aK8C;7W`74m8298?38D]85]81d7gI7nR84V7iW7^=8:67jc7]37bZ7do",
"7kJ7cR86b7o?85D7ic88m84A8A77kC8<@7[Q8P@7i?84Y7YD78Q83P86]8I587Q86U7]h7pF7R587X7[Y7^N7n281F7m37oP8=l7hj84M7j@7ll7pF8AJ8=N",
"8>:7hc84m7eO8XY7n<7d47ek7:o83g87@8GN80384p7Ym7ee7e<81Y7fo8<m89G8BA8IV7c>7j<7eJ7p883e83i8@T7hJ7c67[47gg7[28S[7cM8<i7iF7gl",
"8Nb8Z_7^F87E7h[7i88?B7SM8Pc7j27n:7V97k=8;O7b_7lj7l`7m37kZ89>7Rm8P[7iH8=A8K588b85@89f8Gd7NH8O^7ne7Ed7=A8O57jD7l87hB7aC8Ej",
"7m>7hR7e67]W8>07bH81T7J87j38:E85p8=C7n>7fE85e7d^8K]7l?8Em8R:8Kb7S38QM7h@7E=7WC8Fd81086E7pL7WK8J]7N_7HL83p83`7jQ8207g[7VC",
"8>08258?J80T88I87:88m85M8VN8<Z8`H7SO8SG7Kd8fN7ni7CQ7P:8HI7o08?U89B7I;8bV7SN7f:7^G7fW7e[8;Y89C84R82E8?T85L7bh8G37hi8578:=",
"86A7ki7fh7ce8738;W7l`82683[7`?7nF8DU88]7ji84i7g38AB8:f84?7ko7h17pg8DQ7k=7gU8;T7Q98;97mM7kb86]7po83h7no86I88:83J7nA7nb7hR",
"82m8747oM82:7XV7oX8017hX8Gp8AV7kf82B8218207b?87:7R>7^m7iA87_8;^82p82c7o<7nD7gd8;K8>C8:H7j>7l17_M86388S8KB7hD7gm7kC7lk84n",
"89f87Q82f88c8Fa83c8@U8C57od7Z284O8CO7nl7nP8HT8447c`7eQ85E8?<8;l7e`7a57Y283Q7[l8Z57jl7YF7j988P89:7nW8G583N8;87k<7kP81=82G",
"86483o89J7p_7oM8>I8:J7nM8D]8>=83G7aL7o67fd7l08:M7g^7b97m`7nf7j087e89Q7Z986280Y7d]7Xg7lc8Ff8JI8=>7^27kE8:X89f8:O7iB81<7k6",
"8B284[88H7hV7lo7on7e]85n7oK7ob7ki8=57iM87F8=d7pS8KZ85C8:c7nI7k57^J8@O84V85G8>;7jg85@7OA7f37np7lC87Y83T83@80S7mR7nH7hW8<Q",
"82]86L7f286686I8538;c8228;F84g82;7l27g27oi8=;8EH87785N87:7b983b7WT7ln8;>80684`81[8097pS7hF7oU86X87H8<B7mh80n7o77oM8:X7pB",
"7pZ7ke7nX7mi7ne8;W7p[8;o8DR8>_84F8:@7m]7n]7oS7fl8697n57i881D7oJ8377p784e7p089i7mV7n07pG88H7lA80Y7p_82F7n88>L7_B7gX7n47c5",
"85O7fT88g7ma7gF8:L81c7Te81m7no7j=88G7mb83287G82G7lS8F67mG7k680>8127_k82l8<:8727j`8107jX81183O8=97o^7Ro7ek8EL7jK7kS7gD7l9",
"7nd80G7^F7j27lC7f87jR80c87g7`Y81K88U7kE7m77l88<I8IB8Bd8;=8@B82U83D7]h7Xb8?283f7jK8F78In8AO7kK7jA82Z7mi82B80;7pf7pY8=N86^",
"7]77T085P7mX7p_7lY8?:7g?82=80a8=C7YZ7nO8K;7^^7aJ7c486Y8AO89J83[8A_7k683=7kb7c775N7pc7be81L7k78DC87V8CT80Z8447j?81Q7gY8<Z",
"8G@7g_7l17]488M7c37mD7lR7f[83L89n7m08QH7dk84i7[O7p>83N7pp7lL7po85d87>7kG84U7oc7p_7o]80080086B8;M8HS7k>80H7oF8057hO7e>7lE",
"7mT7n;7gg7fh7cg8?C7ej7i087X7pm80_84a8087db7gn84l80880X7nY7mL7pn81[7k<82T7g:8JZ81N81M7m;8BD7gV84Z8;F81>86Z7kC7[p7^h8EB8G8",
"84j7pQ80087k7pW7mQ81H82j7n?80Q80o7oj7m=7b97l<80N84j7oX7oE7gS8D08MA7j77ag7ZR8?P8:b86284D7oT7e@81M7pE7pP80U7p=80D7lc7n17n6",
"7pH7pm85n84Y81e7j27lD83o7p38K>7bi7`g80D8147gd7]Q7kb7RV7W28@88>27mk7gh7cL80b80080380Q89V7aL7oi7nR7go7_T80080=8027p37pG853",
"7kA86<7eL7b585J7kc89c7ml85=82I7k680o7jj7kO89>7`67pU7pQ7pj7pc7pJ80K7on81Y80G7nS7pU81L80B80I7p683>7aC8E^8=]81B8HK8:I82M7h^",
"7pa8@I8@W7X08Dl8457d?82:7pj7pp8008008047pC7pm8007pS7o880080:80080080;7pB7eQ7n]7hb7kl7Pd7hc8478AL7oL86G82=8@27a]8>>8AU7kQ",
"80080080080080080080080080080080080080080080080085C83;8237`S8J488i8DC81R81X86883F7f?7SG8>b7jG85Z81h8007on7jU7`^80088S7gC",
"85M82b81S7kZ80R7mb89o82R8@l8@e8;_8:K87e8B_7k`8777mE86_7mS7bE88B7WJ86P8;c8227oi7eK7ng81D7j?7p]7l07pi80M82>7pp80c83C7nh81]",
"7ZC8Cd8BZ8988DN81;81_84M80W8>T8;]7i=7mf7lo85H80>8:480I8057kc7fl7jE85[85Q7jj7pL83n7o_80088e84m7on7f]83B7m^8@Q7WU7eC7m;7gp",
"87f8?:8>B85Z81g7k_8;C7oV7o984P7pn83f7oX7j08;e85j83F7i97i[80b80K7mJ81=7mj7e;88@7jH88I7_38?07Sk7cY7hU7iS83<84;7dY7oD7Yn85U",
"7pS82k80?7lJ8817lb8=e85i7mC7mG7go7l680>7pd80n7nm7gm8JJ7ld7lb7VX85M7nQ7pp82S7Q088M80k7kj7[;7b07n<7la7n;7p67hL88n80_8Ap7pB",
"80I80k7oM7k<84]7p=7jJ8Ca83[89a7eM84J84I8898117dI85G83]7oR8G185<7dp7e^7YU7pU7nA7p17f27m97j880V7i87n>82O81X7n=7pD7l]7pA85f",
"8I589W7`j88W82:7i784B7_T7R682P8>38A88Cd7ff81Q7gc7pa7lp8087oe80o7h;7nn7lE7pX7p:80N80h7pT81a7k47lK87=7cT7m`7lJ7om89D7`[7B@",
"7nI7bI8;68;`7m>7`28;G7G280080C8007pi8007pf7pj8007pi8008008008007pp7ph7pe7iR8A67M[8:M7i;8Di8397eZ8278;=7lU87L7Zj86D81d84g",
"83g83_7n47nU80m81b83685V7lO80E86T83580O7j27hc7nh7ga7lE7oh7iG7pK7m;8:n8<C85Q85D7hX7XX8AA7YH86e81085g7oh7o>82;85g7pi8487pi",
"80X8237m[81a81[7kL7l97n^86g88Z7po7np81P80C7i?7oO88Z85N7oF8BK7aO81F7m57m281e7mk7mA8;b87j83686D82C7k47mB84e85@7e87n@80>7f_",
"7aG85L7V`8JJ80J85T7mR8;57h180K7d>7fV8:j8?18<;7cE8167pI7kH80V88e85g80_7ng7e982`86J86X7h27go7om88Q8377k?87j8588@d7[a7eN7_g",
"8C38;_83<7^384R8:D7bB7_58Ch7lg80>7lY7o37kL7_47bZ7e47b47mO86[7`Y7nU85j82O7jG88487M7ne7VI8>n86989I7[k8I=8:n8=T8GP7kS7ji8:X",
"7k282R7gK87S7pH7Ve7gk8G38?>7po81=7hf89l89>7j=7`o8Ce8GA7nS7`k7eS7e67kE8;`8QS7pV7lj8827fj85<7`A8HP81`82l7pj7pf7pg8407j97l2",
"8>D87D8:]7pn7nC83]7nR8=K81J7l@7pk7lh7]Q84S8:n8:H82I88h8>D7bX7gJ83^7d986483i7da7j`7kJ7hG7oY7iT80T8@a7cB7kK82D7nQ88K7pX888",
"7n]82;7__88F85L85g7k?7lY7la8<J83;7l787U8Bb7Rf7Sp85d86p7bD8227eD82e7_T83B8:^89R7kp7lk7g^8878:k87R88H7fY8>`82^8:f83_7YR7he",
"7k77k18;483X7fT7oZ8K184489380C7lg8A<7XR8=k7]17op7fO8>E7oN82l7nZ8;U8Se7fG8Bo7bA7k@7ol84f7`U7n@82I7k:86n7g[80U8548107hc8:9",
"7m87l@7WV7lk7];80U7Q47nK8:a8>_7oh7bA7iO8098==7iI82M7E?7fE8227dH85X7ZA8;W7eT7lZ7fh7g:8U<8?37p17lC85I80F8@P7iD8M=8>:8=R7fp",
"7id8;]86O8AM8567_>7ca8;57k=7hR81f87<7o_8?A7gW7ke83g8057gK7fn7aX8A588E7h483o87483_7l[7eR85e7p?7dH84A86K8:<7nF88N82h7pP89H",
"7[R7f=8>27[H8A18:c8JH8J=8B[82C7g<8=087M7m=7oL85>7f980Q88Z88<7g:8987cT7fc8208=C86A7dI7aG7nU83W8247m87iO7hj8=>83<7cn85L86X",
"89e83>7nL7_B8;57oN84[8:Z8:K7b87pP87J7mg80W7c@7o[8<385Y8:B7oZ7jT84C7kL7oK80]7hc81M7g?8=M80p7m78UB88R8578437ei7`g89L86f8<X",
"7bF85:7iF83m7j67n<8@W85:8>S8<381L7m=8;M81g7f@7gH7_[80`7c:8;U8AZ7[E7oF7pK7k588^7jV7an7ej7l[7fm7n07hZ87f8<J7k^7nC8:V84285`",
"81m7`17kU8607m17hK7m=8Aa87[7ih8;I8=P88]85>84k8577aV8M27hm88^7p;8K38K58@a89[7]=7p_7ma82c7j37VO7l07dW8Bl80;87T7oh7ph7hl7i<",
"7jO89;8;:8@L7iA8<K8C:7pP7gT7gL8258FF89>7mF7pV8Q186M7pk7n<8H=8<`7k@8?V80=7YW7hF7jm89J80E7gH7^H7PB8B27i^7Zn7el7p]7lS84A8=[",
"7cS8E>81k85@8C87h68028BO7`o82P7]f8KV89^7m07k;80Y7Q;80=7aj87e7aV87=7a17Z^8BG7[^7mI87Q8?98HA7O385=7i68<N7nJ7lK7jN86087g86E",
"7hF7na7[n84^7oO81o7`U8J^7a:7pg7`L7lF7^H8Ae7md7U;82b8?<7mR7cP7_O8JU7pR7o68Xh82m7]87`g7`Y8=57kE7nL8=182_7T47kK85a7l?7eM8O_",
"7dV7ie7`h89S7`Q8E17if7TG7mg8F07iD81K84K8@m7bS7^X81m88`7k^8827j885h7^h7dF7i782I7f97oj81;7nC7TO8F>7Tf8@W7n>7dk7]m7pG7YM7RA",
"7in87@7cb85h7n:7e78Ah85R7kJ80=7iB7db8?07Jg85`8=B7j18Ag8h88Ae8;]7_C7<:7^]7YU7`G80788T8@B7oX83V7a_87j7pJ7n?8=E7hl7i77l67ck",
"7lB88V7hm8:S7^W8=R89g8?k80080080080080080080080080080080080080080080080083_7XE7i<8@78:27mY7]c7cZ80p89U7cp8DO8E77Y97eK8I]",
"80080080080080080080080080080080080080080080080085B7^L7kR7oK7__7d17l@87Y7^o7nB7iW7h:8:<7`l8<^8GM800800800800800800800800",
"8008008008008008008008007b>7bX86M7WX8:Z7k48FC89<8<G84a7XU7o37pZ8:O7j27l1800800800800800800800800800800800800800800800800",
"84^7h97dn8GY7gJ7Pm8007hn8?d8078?97oP7T_7gU84N7]L8008008008008008008008008008008008008008008008007Wk7o<81S7hd84l8>g7gG7n4",
"7bD7aV8;X7p07e782U7fm8;=8008008008008008008008008008008008008008008008008=X8?V7g585_7j]82I8:_7m486b8577_@80O7eU7^d83`7iN",
"80080080080080080080080080080080080080080080080080k7[]7jZ7mM7el7oT7iQ7ko8BW7_H7b<7l17ge7n?7ng88p800800800800800800800800",
"80080080080080080080080086S89a88Z7p_7hQ8:<7op7e;7e57OP89:82L7jM80j7XR7hL800800800800800800800800800800800800800800800800",
"7mD8?V89f7c@7cU7fB7U`7`48:786P85H7]f7ni7Pg8@;7og8008008008008008008008008008008008008008008008007m<8EU8;g7j<85P7le7h[7i6",
"7hp7p885O8Fk7bU82@7QN7nF80080080080080080080080080080080080080080080080082K7iO7pg7nA83k7dU8407Y58=m81i7jD7^X8KB8E589484p",
"8008008008008008008008008008008008008008008008008EA7nR7P_80H8:V8G97kW7ie7cO8D?7o48D481m7g584c86?9`l5Cn1^C6A^4h6;dO:aX3o=",
":f<?pp9TG5DR3oe4ci:UK<^e7LS77O7d38>[7M07[_7Ef8[?7WH7OA8H981C7li7C97fP8BP<LQ",
    };
    int pos=0;
    auto next=[&](){
        int v=0;
        for(int j=0;j<3;j++){
            int c=rows[pos/120][pos%120];
            ++pos;
            v=64*v+c-48-(c>92);
        }
        return (v-32768)*4.2756210551e-05f;
    };
    Net net={};
    for(auto& row:net.w)for(auto& x:row)x=next();
    for(auto& x:net.out)x=next();
    net.skip=next();
    return net;
}();

#endif
#ifndef EINSTEIN_CLASSIC
// [PowerByGPT] Exact endgames (up to floating point rounding).
// Rotate so the pair is red. With only one piece its number never matters.
struct Endgames {
    signed char duel[26][26]={};
    unsigned char first[64]={},last[64]={},size[64]={};
    // Pack the 15 possible pairs of numbers into consecutive slots.
    float memo[15][2][25][25][25]={};
    unsigned char ready[15][2][25][25][25]={};
    Endgames(const Tables& t){
        for(int m=1;m<64;++m)for(int i=0;i<6;++i)if(m&(1<<i)){
            if(!size[m])first[m]=i;
            last[m]=i;
            ++size[m];
        }
        // p is our position and q is theirs, seen in the mover's frame.
        // After a move r, the next difference is unchanged up to advancement:
        // (26-q)-(26-r) = r-q > p-q.
        for(int diff=24;diff>=-24;--diff)for(int p=1;p<25;++p){
            int q=p-diff;
            if(q<2 || q>25 || q==p)continue;
            duel[p][q]=-1;
            const Routes& moves=t.moves[0][p];
            for(int i=0;i<moves.n;++i){
                int r=moves.to[i];
                if(r==25 || r==q || duel[26-q][26-r]==-1){duel[p][q]=1;break;}
            }
        }
    }
    float pairValue(int a,int b,int q,int turn,int lo,int hi,const Tables& t){
        int slot=hi*(hi-1)/2+lo;
        auto& hit=ready[slot][turn][a-1][b-1][q-1];
        float& value=memo[slot][turn][a-1][b-1][q-1];
        if(hit)return value;
        float best[2]={-1,-1};
        for(int i=0;i<(turn?1:2);++i){
            int p=turn?q:(i?b:a);
            const Routes& routes=t.moves[turn][p];
            for(int j=0;j<routes.n;++j){
                int r=routes.to[j];
                float v;
                if(turn){
                    if(r==1)v=1;
                    else if(r==a || r==b)v=-static_cast<float>(duel[r==a?b:a][r]);
                    else v=-pairValue(a,b,r,0,lo,hi,t);
                }else{
                    if(r==25 || r==q)v=1;
                    else if(r==(i?a:b))v=-static_cast<float>(duel[26-q][26-r]);
                    else v=-pairValue(i?a:r,i?r:b,q,1,lo,hi,t);
                }
                best[i]=std::max(best[i],v);
                if(v==1)break;
            }
        }
        // Dice between lo and hi may choose either piece.
        value=turn?best[0]:((lo+1)*best[0]+(6-hi)*best[1]+(hi-lo-1)*std::max(best[0],best[1]))/6;
        hit=1;
        return value;
    }
    float lookup(const Board& b,int side,const Tables& t){
        int pair=size[b.mask[1]]==2;
        int mask=b.mask[pair],lo=first[mask],hi=last[mask];
        int a=b.pos[6*pair+lo],c=b.pos[6*pair+hi],q=b.pos[6*(1-pair)+first[b.mask[1-pair]]];
        if(lo==hi)return side?duel[26-q][26-a]:duel[a][q];
        if(pair)return pairValue(26-a,26-c,26-q,1-side,lo,hi,t);
        return pairValue(a,c,q,side,lo,hi,t);
    }
};
Endgames& endings(const Tables& t){
    static thread_local std::unique_ptr<Endgames> data(new Endgames(t));
    return *data;
}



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

Put search32(const GameState& s) {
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












namespace {
// [PowerByGPT] Shared action features for policy training and PUCT.
struct Action {
    int id,to;
    float x[12];
    bool win,exact;
};
int actions(const Board& b,int side,int die,const Tables& t,Action out[]){
    const Dice& d=t.dice[b.mask[side]];
    int n=0;
    for(int k=0;k<2;k++){
        if(k && d.a[die]==d.b[die])break;
        int id=6*side+(k?d.b[die]:d.a[die]),p=b.pos[id];
        const Routes& r=t.moves[side][p];
        for(int j=0;j<r.n;j++){
            int q=r.to[j],victim=b.piece[q]-1;
            Board c=b;
            bool win=c.play(id,q,t), exact=win||small(c);
            float value=1;
            if(win){
                out[0]={id,q,{1},true,true};
                return 1;
            }
            if(exact)value=-endings(t).lookup(c,1-side,t);
            else{
                Features f(c,1-side,t);
                float h[width]={};
                value=-.985f*model.forward(f,h);
            }
            bool enemy=victim>=0 && victim/6!=side;
            const Routes& next=t.moves[side][q];
            int threats=0;
            for(int l=0;l<next.n;l++)threats+=int((c.occ[1-side]>>next.to[l])&1u);
            int dist=t.dist[side][q];
            out[n++]={id,q,{value,1.f,float(std::abs(q-p)==6),float(t.dist[side][p]-dist),
                float(enemy),float(victim>=0&&!enemy),dist*.25f,float(dist==1),
                float(threats),float(enemy)*(4-t.dist[1-side][q])*.25f,
                float(t.moves[side][p].n==1),float(next.n==1)},false,exact};
        }
    }
    return n;
}
constexpr float policy[104]={
7.225849032e-01f,-1.406034231e-01f,2.065798759e+00f,-6.817852259e-01f,1.108766675e+00f,7.673420906e-01f,-2.312407494e+00f,-2.197367191e+00f,
-1.257963926e-01f,5.838964581e-01f,1.293951511e+00f,-6.877167225e-01f,2.984579504e-01f,6.099750400e-01f,2.429098129e+00f,1.372937202e+00f,
2.435243689e-02f,1.646977663e-01f,2.060491145e-01f,1.446516812e-01f,-8.569622785e-02f,-5.653688908e-01f,1.552945077e-01f,4.274472594e-03f,
1.323996544e+00f,-7.347200513e-01f,7.145906687e-01f,-4.546477795e-01f,-5.090624690e-01f,2.631395459e-01f,2.808769345e-01f,1.890223175e-01f,
9.377302602e-03f,1.233633399e+00f,3.618457615e-01f,1.817392260e-01f,2.471299618e-01f,-1.307400782e-02f,2.530254424e-01f,5.697454214e-01f,
-1.677067727e-01f,9.178113937e-02f,3.975451589e-01f,-5.588905215e-01f,4.159820378e-01f,-3.891166151e-01f,7.946959734e-01f,-1.974117756e-01f,
-1.059722304e+00f,3.646394238e-02f,-8.707134426e-02f,1.347259760e+00f,8.762244582e-01f,7.715532184e-01f,-2.140288800e-01f,8.002400994e-01f,
5.479233861e-01f,3.112547696e-01f,6.211550832e-01f,3.261671066e-01f,-3.534459174e-01f,4.751935303e-01f,4.945695102e-01f,2.965787947e-01f,
2.596938908e-01f,-1.032983541e+00f,3.292251825e-01f,-6.722407341e-01f,2.159630805e-01f,2.405117303e-01f,3.666984439e-01f,2.657842338e-01f,
1.131529361e-01f,8.993567824e-01f,6.705298424e-01f,-1.262565732e+00f,1.078639865e+00f,3.429396451e-01f,1.867298961e+00f,-5.989038348e-01f,
1.199674964e+00f,1.210381836e-01f,3.610052168e-01f,1.472803205e-01f,1.282249540e-01f,-3.045842946e-01f,6.595723033e-01f,-3.821035381e-03f,
1.175308943e+00f,1.217219979e-03f,-1.480845064e-01f,-1.049234793e-01f,2.401084900e-01f,7.137385011e-01f,4.091294110e-01f,-7.148704678e-02f,
4.994583726e-01f,2.815515995e-01f,1.676624298e+00f,-1.040016651e+00f,1.151854753e+00f,1.657170355e-01f,-1.466693640e+00f,-1.643026114e+00f
};

}
// [PowerByGPT] Neural MCTS. Values are always relative to the player at this node.
namespace {
float logit(const Action& a){
    float h[8]={};
    for(int k=0;k<12;k++)for(int j=0;j<8;j++)h[j]+=a.x[k]*policy[8*k+j];
    float z=0;
    for(int j=0;j<8;j++)z+=std::max(0.f,h[j])*policy[96+j];
    return z;
}
struct Branch {
    int child[6],visits;
    unsigned char id,to;
    float q,prior;
    bool exact;
};
struct Decision {
    Key key;
    Branch edge[6];
    int n,visits;
    bool exact;
    int best()const{
        int k=0;
        for(int i=1;i<n;i++){
            const auto& a=edge[i];const auto& b=edge[k];
            if(!exact && a.visits!=b.visits ? a.visits>b.visits : a.q>b.q)k=i;
        }
        return k;
    }
    void update(){
        exact=true;
        for(int i=0;i<n;i++){
            if(edge[i].exact && edge[i].q==1){exact=true;return;}
            exact &= edge[i].exact;
        }
    }
};
struct Tree {
    static constexpr int block=1024,limit=496*block;
    static_assert(sizeof(Decision)*limit<=140u*1024*1024,"tree exceeds budget");
    std::unique_ptr<Decision[]> pool[limit/block];
    const Tables& t;
    // Full-key verification. A collision only evicts a lookup, never a live node.
    static constexpr int bits=19;
    std::unique_ptr<int[]> slot{new int[1<<bits]()};
    int used=0,hits=0;
    explicit Tree(const Tables& data):t(data){}
    Decision& at(int i){return pool[i/block][i%block];}
    int expand(const Board& b,int side,int die){
        // Rolls permitting exactly the same moves lead to the same decision.
        const Dice& d=t.dice[b.mask[side]];
        while(die>0 && d.a[die]==d.a[die-1] && d.b[die]==d.b[die-1])--die;
        Key key=b.key|(Key(side)<<60)|(Key(die)<<61);
        int& handle=slot[((key^(key>>31))*0x9e3779b97f4a7c15ULL)>>(64-bits)];
        if(handle && at(handle).key==key){++hits;return handle;}
        if(used%block==0)pool[used/block].reset(new Decision[block]);
        int index=used++;
        Decision& node=at(index);
        node.key=key;handle=index;
        Action a[6];
        node.n=actions(b,side,die,t,a);
        node.visits=0;
        float top=-1e9f,total=0;
        for(int i=0;i<node.n;i++){
            Branch& e=node.edge[i];
            e={{},0,(unsigned char)a[i].id,(unsigned char)a[i].to,a[i].x[0],logit(a[i]),a[i].exact};
            top=std::max(top,e.prior);
        }
        for(int i=0;i<node.n;i++){
            auto& p=node.edge[i].prior;
            p=std::exp(.75f*(p-top));
            total+=p;
        }
        for(int i=0;i<node.n;i++){
            auto& p=node.edge[i].prior;
            p=.9f*p/total+.1f/node.n;
        }
        node.update();
        return index;
    }
    float visit(Decision& node,Board b,int side){
        float scale=1.15f*std::sqrt(1.f+node.visits++),best=-1e9f;
        int k=0;
        for(int i=0;i<node.n;i++){
            const Branch& a=node.edge[i];
            float score=a.q+scale*a.prior/(1+a.visits);
            if(score>best){best=score;k=i;}
        }
        Branch& e=node.edge[k];
        ++e.visits;
        if(e.exact)return e.q;
        b.play(e.id,e.to,t);
        // Balance all six rolls. A solved roll needs no more simulations.
        int d=int(((b.key^(b.key>>29))%6+e.visits)%6);
        // With shared children a sibling may already have solved every roll.
        int skips=0;
        while(skips<6 && e.child[d] && at(e.child[d]).exact){d=(d+1)%6;++skips;}
        float v;
        if(skips==6)v=e.q;
        else if(!e.child[d]){
            e.child[d]=expand(b,1-side,d);
            auto& next=at(e.child[d]);
            v=-next.edge[next.best()].q;
        }else v=-visit(at(e.child[d]),b,1-side);
        // Average per die, retaining the frozen V3 estimate until the first full cycle.
        float sum=0;
        bool solvedAll=true;
        for(int idx:e.child){
            if(!idx){solvedAll=false;break;}
            const auto& c=at(idx);
            solvedAll &= c.exact;
            sum-=c.edge[c.best()].q;
        }
        if(solvedAll){
            e.q=sum/6;e.exact=true;node.update();
        }else if(e.visits>=6)e.q=sum/6;
        else e.q+=(v-e.q)/(e.visits+2);
        return e.q;
    }
};
}
Put search41(const GameState& s){
    if(s.whoPut<0||s.whoPut>1||s.randomNum<1||s.randomNum>6||haswin(s))return {};
    auto end=Clock::now()+std::chrono::milliseconds(EINSTEIN_MS);
    Tree tree(tables());
    Board b;
    for(int p=1;p<=25;p++){
        int v=s.board[(p-1)/5][(p-1)%5];
        if(v)b.place(v>0?v-1:v+12,p,tree.t);
    }
    if(!b.mask[0]||!b.mask[1])return {};
    Decision& root=tree.at(tree.expand(b,s.whoPut,s.randomNum-1));
    while(root.n>1&&!root.exact&&tree.used<Tree::limit){
        if((root.visits&31)==0 && Clock::now()>=end)break;
        tree.visit(root,b,s.whoPut);
    }
#ifdef HYBRID_STATS
    std::cerr<<tree.used<<" "<<tree.hits<<" "<<root.visits<<"\n";
#endif
    const Branch& e=root.edge[root.best()];
    int p=b.pos[e.id]-1,q=e.to-1;
    return {1+p%5,1+p/5,1+q%5,1+q/5,int(std::round(10000*e.q))};
}
// PowerByGPT: four surviving IDs are fixed until a capture. A capture
// permanently transitions to the existing three-piece exact solver.
namespace {
struct FourSolver {
    const Tables& t;
    int ids[4],limit;
    Clock::time_point deadline;
    unsigned calls=0;
    bool stopped=false;
    std::vector<float> memo;
    std::vector<unsigned char> seen;
    FourSolver(const Board& b,const Tables& data,Clock::time_point end)
        :t(data),limit(0),deadline(end),memo(2*25*25*25*25),seen(memo.size()){
        for(int i=0;i<12;i++)if(b.pos[i])ids[limit++]=i;
    }
    float value(const Board& b,int side){
        if(small(b))return endings(t).lookup(b,side,t);
        if((++calls&255)==0 && Clock::now()>=deadline){stopped=true;return 0;}
        int index=side;
        for(int id:ids)index=index*25+b.pos[id]-1;
        if(seen[index])return memo[index];
        float best[6]={-1,-1,-1,-1,-1,-1};
        for(int id:ids)if(id/6==side){
            const Routes& r=t.moves[side][b.pos[id]];
            float& score=best[id%6];
            for(int k=0;k<r.n;k++){
                Board c=b;
                float v=c.play(id,r.to[k],t)?1.f:-value(c,1-side);
                if(stopped)return 0;
                score=std::max(score,v);
                if(score==1.f)break;
            }
        }
        seen[index]=1;
        return memo[index]=t.dice[b.mask[side]].mean(best);
    }
};
Put solveFour(const GameState& s,Clock::time_point end){
    const Tables& t=tables();
    Board b,child[6];
    for(int p=1;p<=25;p++){
        int v=s.board[(p-1)/5][(p-1)%5];
        if(v)b.place(v>0?v-1:v+12,p,t);
    }
    Put moves[6]={};
    int n=generateAllPut(s,moves);
    for(int i=0;i<n;i++){
        Put& m=moves[i];
        child[i]=b;
        if(child[i].play(b.piece[5*(m.y1-1)+m.x1]-1,5*(m.y2-1)+m.x2,t)){
            m.grade=10000;return m;
        }
    }
    if(n<=1)return moves[0];
    FourSolver solver(b,t,end);
    float best=-2;
    Put answer=moves[0];
    for(int i=0;i<n;i++){
        float v=-solver.value(child[i],1-s.whoPut);
        if(solver.stopped)break; // retain only fully evaluated actions
        if(v>best){best=v;answer=moves[i];answer.grade=int(std::round(v*10000));}
    }
    return answer;
}
}
#ifndef HYBRID_SWITCH
#define HYBRID_SWITCH 6
#endif
Put aiV41(const GameState& s){
    if(s.whoPut<0||s.whoPut>1||s.randomNum<1||s.randomNum>6||haswin(s))return {};
    int n=0;
    for(const auto& row:s.board)for(int p:row)n+=(p!=0);
    if(n==4)return solveFour(s,Clock::now()+std::chrono::milliseconds(EINSTEIN_MS));
    if(n<=HYBRID_SWITCH)return search32(s);
    return search41(s);
}

int main(){
    std::string line;
    Json::Reader reader;
    Json::Value input,out;
    if(!std::getline(std::cin,line) || !reader.parse(line,input))return 1;
    const auto turn=input["responses"].size();
    if(input["requests"].size()!=turn+1)return 1;
    const auto& req=input["requests"][turn];
    GameState s={};
    s.whoPut=req["color"].asInt();
    if(s.whoPut<0 || s.whoPut>1)return 1;
    if(req["phase"].asString()=="layout"){
        // PowerByGPT V4.1 + Opening V1
        out["response"]["code"]=s.whoPut?108:604;
    }else if(req["phase"].asString()=="move"){
        s.randomNum=req["dice"].asInt();
        bool seen[13]={};
        int count[2]={};
        for(int r=0;r<5;r++)for(int c=0;c<5;c++){
            auto& cell=req["board"][r][c];
            if(!cell.isInt())return 1;
            int p=cell.asInt();
            if(p < -6 || p>6 || (p && seen[p+6]))return 1;
            seen[p+6]=true;
            if(p)++count[p<0];
            s.board[r][c]=p<0?-7-p:p;
        }
        if(!count[0] || !count[1])return 1;
        Put m=aiV41(s);
        if(!m.x1)return 1;
        auto& a=out["response"];
        a["x0"]=m.y1-1; a["y0"]=m.x1-1;
        a["x1"]=m.y2-1; a["y1"]=m.x2-1;
    }else return 1;
    std::cout<<Json::FastWriter().write(out);
}

