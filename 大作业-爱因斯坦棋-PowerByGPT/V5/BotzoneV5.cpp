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
constexpr int width=64, inputs=511;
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
        for(int start=0;start<width;start+=32){
            __m128 acc[8]={};
            for(int i=0;i<f.n;i++){
                const float* row=w[f.index[i]]+start;
                for(int k=0;k<8;k++)acc[k]=_mm_add_ps(acc[k],_mm_loadu_ps(row+4*k));
            }
            for(int k=0;k<8;k++)_mm_storeu_ps(h+start+4*k,
                _mm_mul_ps(_mm_loadu_ps(out+start+4*k),_mm_max_ps(acc[k],_mm_setzero_ps())));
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

// PowerByGPT V5 packed value network. Low bits first, decoded once.
static const Net model=[](){
    static const char rows[][121]={
"YHhjPgX9kMa7pjNghoUNCH8NNRhonPoh2RPmGn^O58nYOj73>P>i3RPjh2BP3812PgWpfO>XnMPp73gPh7pUOeWpUPoGo9PmhpQO1X0JP1X@VL<X:kQZ7mEM",
"68nIOl772RW7gbPFi3oP;80>Pj7m1Om7ojO8i4BQ8i1gPahlMPlGofOmhoUO581ZO3XpIOmhnQO6HnEP18pnO0il5P48nnSjgkYSDXoAOl67NMfW2_QSij1M",
";H6FPD86BP88pMO[hm=Q281FPCX26P98nUO;H0>OmWpbPoG2ZP181NOnGl9Pe72JOBi0_OnhnIO08lQP5iY^Ok88BQ0H`^Skhn^QPH=6N1W2_PZ73cQnG3>P",
"khjMOhGnUPA80>Q5ipEPhhnMOp74FO:i0kO6iojOnhn9O3XpEPph46P8H32PkWoIO38i5Lm72:U1I1ZLX81:O:H42U;8`bN1Xm5PBHo1P2inEP=80FPk75oO",
"khp9Pnho1P481FPnG0gOfG2_O2i0oOm7p1QjG1NP4HoUP1X3BOihoAKW7HgR6jpfNM9nnM9W1VUIG^IP5XoYOih16P0XoAP_GnUPZh16P6ioMPpGpbOeGo^O",
"o7nYOkWn9P78pAOl70:P6H2NOnG0cO4X0kO78oQPO8lfPfX:BN^h3>OlGobN:i7NNWWo1Q3XoIP:HpfNnh2ZO5XlIOlGo5ObhpnO8XpjPn71ZOlWonN0H4kN",
"kWn=Pjh3cNA8pnO4H12P4i3gO6H=ZN4X9NR`GljP9imIOcW02RSGgjO=81NO3i2JPRWnUQpG3:OeW0NOnW0ZOnG2gO680JPlGoEOhW2gO5HpEOphlIP6XpAP",
"780ZO2ioEP_G2_SRG2JRQH06O>i7NOe7njONHi1M684:PlW1:P?HiAOMXoYOn7lMPdWpUPhWobOph06P0H0oO5H1ZOph0NO3ioYP3ioMP88o1P0XnnOnW1RQ",
"O8fUPWH7BQkG4cRl7nQO6i7NM@74_OlWmQP?i4gM0X6BPLXmEN4HjQOkGnAP9Ho=P1H0VO58o^OlG0gN3H1_OiGpAP0i1gP782ZPjh1NP1ilANCH=VQXimjP",
"_XojNYh2:RQhdIPdG3oN58nnOJWoEQ28pnOdh3ZNeG0FP8812Pi70FPiGoUP58o^O<X0kOjhn=Qj73oO4i1VP9i2FP>X1FLh7B2VLY6RLVIh5KPhjIPoiYfR",
"kW3JOj712P68pYO[h0NPlhpQOpG3kO4Hp5P:80NP3H3JPnh0:OeGkMO5X2cOk7pUOihpfO7X02PlWnQPDX2>ORH6NPYG4>OeGn=OmW5_N_WnAPoGoMO5X5kO",
"gG2oOih4oP;X2NN`G06P1H3_O080ROlhljOg7p^O7Xm5PiW4ZO8HlYO>H0oP2i1gO;8j^O98:RQHHmEQ:XmMOcWlEQ]7kQP4i1>Pl7n^QfWnEP1802P4ionO",
"[W1kP1X0cOpWoMP5ip=PmGo=PchpYOdWn^OlhnUO5HnnO0Ho1P58pMIlGn^SMX9kOFH62Oh72ROM8l9N4X3BOAi0VOAikbOpW0cOh7oQPohpAP28p=P280BP",
"882cPfWpUP2ipnOn7pAPmhpnOp7nnOohmEOeh0_OJFoUQ^i;RS985>QehlbPJX5cNUGp^Pd73:PYh26O1HobPlW0:P0i42PfG0BPpWpjOf7pMP;X1oO0H3RP",
"gG26P]71JOoW12P:Xp=OohpbP2HZjOn8<NRlinYP8X>cOR87NPh7kEQ58oYOnG06P5H42P5inQOkh0VPhhpnOm7o5P:8n=P2X2JP38obOFHlnO08p^OiW0>P",
":H1RPjG2NO98o5Gh8I6V<jQ9L;IJ5RbhpARiHUfNbhpQPFinfOpW8_OoW1ZOo72FPh7pMPi7p5PEXo5O3H02Q<83>P7HoAPpW3JP>X2oOoh1_Oeh36PmhpUP",
"GH2FQIH;JN^W6BMj7n1O>H86OQGofPnWofPEHo5O`WpMO3i46P5i0oN1H4FPghp^Pn72_Pmho=OoW2oOfGm5Q8inIO1Xn^O0HoUP1Ho5PgW82QDipURa7lfQ",
"V7o9Ogh2kQ`he=O6H1VO5H2>P^70BOlhl1P7H56P080:Q6in5P8ioQP7XofOeG1:PlWpMP;i16Ph71FO2Hm1PjWpIO180NREH6ZNS8p^NNXnMObGl1PHHljL",
"1i0ZQkWp9P5Hn^Pg7m1P6X3:PohoEP5i1oPmG1kOnG1oNiGpMP4ip1P1i06P`GonOiW1gP?80:PhWoUOQH9JQZW8:PY796Pfhm1OTW2JN>73kN28pYNiGp=O",
"AXoAOLX16QiGn^P?H16P08pYOn7p9Pc72_PlGpfO<822P180cOphnUOk72FP1X1ZO0H5RS=HmQQ<XijQ38nAORh`UO[Wc1Q]7nbNV71VPlW3ROp73JO;82VO",
"oGoMPmhoYO3X0_OnWp1OghpfP3Xm5Pj7pQP3ipnOih3oOg7pnO0XpINFH4oVZinnJU9jMIThm1Oh8VIQ0io=O8XkQPDX2JPAHpUO08pMOnG1gPp7pbOeGpIP",
"7H0:P58pYO;H1RPjGojOeWpQO6X0ZO6H1cO8X0FO<H2BHfG5kOXG6VNjhlnOWG5BOc7k9PihjjO;i2RP0X1RO9X0FP@XoEPi746P=ip=O^W4ROeWo9P^hpQP",
"lWpnP7H1JPoWnAP3X2>P1ipAPk7dYPa6o^P=HmYQnWo^N78ebPf7lIOchpbOkh12Q5i1FO7H1oN<X0VO5HpjPk7n9P181>P0XnMOlW0RPkGo=Pl74kOhWnUO",
"080_P28oIP5H2:K08m9P5H7oOG81VOVh02L?XnMN98mbOGioIP8i0JP4H0JPah4cN583ZOp70oO7H0NOmG0NO6HnAP5HojOmWnjPj7mjO5Ho1P0X0JP381>P",
"7G0cP6ipUR=H5kONhiAPH70JO_h36Om72ZOpWoQP186oOoWobPkh7NQ181oPeGnjOpWp^O5XobO983gOjW1FPi71BPfG3cO68pbOhW1cO1ianOaH8VNcX16Q",
"c79NN08cMNjGoYPa72oO3H2NO>i1gO@8ofP2H52QkGnbOfhpEP78oEPi73>PgGpIOdGl5OfhnEO78pQP3XpUO4H1kP0H0FN=iHcUkHSbQGXXEMWV9oJ_G`jN",
"l73kO>i2oOj7oAOd7o^P`Gl1Pkh2oO2Xm^Pih0RO=H0JP2io9PgG0NO:i3cO@ipjO981JPdhpfPnh1RO=hlEOUH2kPoh3>OmhiAPkW2>P?XpjOjG1VO8X5ZO",
"DHo5P;XkQObG1_Pmh1oOEi0cO4X2BO8XmAP;8mbOnhm=OiGoIOgG2oO8i2:P>XpIPgWfYM_GDBQGX5oP]hpQMnh0VN985cO2X3NQoho=PCHljO4i2VO_736P",
"5HpfPihp9Ph72oOoWpnO:81ZP3H22Pj71RO9XpEP1HpAPiWpEP080gMXW36VQX66R:XjAP<WnYPpg8RQ@imUP88mIPjG5_O_732PohlnO2H2FPc72BP>822P",
"1Hp=P8X1cOk716PlhpnO2HpEO5Ho9Pn7njO28nfOfWjMP>I9NR[80NNe7]nOl7[fSXH5cN_WmMO?XjMQ5XofP5H0:NJimIO4HnQO:X5FP]WpMP3X2RP4806P",
"oWoMO0ip1PBX3:O;Xn=O7X2>PjWDVLf7KFQ29?oKYG9JINX1BJl8>>Q:8n=Pc74RO7i5VO282:Q[73ZO5H2:PbG1oO=832P1X1VP982_O0HpUOkG0>P;Ho1Q",
"oGpYOnh3VP2H1JRSh3VR8:@FQJiX5O38k=RUG3FTB81ZOZWo5PoGpQOQW6JOeGg1Pch1VOihnYO4X46OpW0JO5XpEO8ip1P18oAPn73VO4iojOl70_PnWn=P",
"nhlEQL8=_LWW8:LXhmMNB88_NPWj=QkGnIPhhnnNh7mYO=XpIP4816PpG4:Pd7pQOmhpAP9iofO6ipAPi7nbOm7nfO?81>P_70oOl7pEPl77cN38oQS87kAR",
"?hhAO<XgYQU7f1P@81kO<HnIOj7oIPi7nbOmhl9PlWp9PpG0gOph3_O<imQOl7p1Oh70cO8ipbO7ipIPlGoMOnGo=Pm70FPjGnIPQHbbMXifjNb76RPlhhfM",
"jGoAOn72kPgG2kPj7o5P385VO8i22OlG26P180NP?82gO2ioUP5H0NP;X3BOih2gO8Xn1O8i0FP7H1_O2X?gP1X76MKW8:NP7kUOaGo1OQGojOb7ojOmG1ZO",
"mG0NPbW12P3HmnO5H2gOdWn^OiG2kO6XojO1i0RP<iofP2i0_O1XnQPjG0gO;8ojO>i1:TfhnQQhGj9QR7iQO;HiMPSGk^OhG3gO`hm1Od752PjGmQPIioMP",
"482BP0i0kO7H1NP6inMOp7pfO=i0oOB8p=P3i2RO5XpYO?i06Oi70JNBX<NPAXh5NUjg5KMW1ZQIGjEN5X1:OoG6RPpG0>P1XnQOpWp5PaG1FP0Hp^O480oO",
"0X0FPo716P3806P8HoYOkG0kOpGoIQhG06P08pUO@H4_O8h7kM[78cMo7l5Ohh4>OZheEQ8802OpWo^O380NO3Ho=P6H3>Ooh1oO88pjOfG0VPi7p^OoGpEP",
"jho=Q0io5P2Xn5OoWoMP8X3:PlWlQP`G[5QW7n=Rd70NNl7ibOehh1N;XonOQh2NPn78RO5ioAP:8ofOjh02PnhpIO<HonO88oEP1XnEP3X2JQ6H0:P3H0>O",
"<H26P5X12Pk72JNjWkIJ6HmnOT81NOUGp1N;GmEMkh0ZP48hQOC82>Q:H1RP<i22OnWn1P682:Ojh2JNgW0gP6XpAO1Xo9PA84>O0X1JPahoAPnG1FP2HofP",
"[722MjVmYO<i7JPThlfNZWV=OLWp=O<85gMp73kP383cPoWonPcGlIOjh3NPd7l=PgGmQP680NOb7oQQ<X2gP482NOjGp1P8H2_O1H0NPpG16RggcIMa75RQ",
"98j5OdGhQHp7l=O^WjQOY74gOj77VO6i1gO9ipjMj706Plh32P?X12P781gO@ipEO08o=Peh3ROg72BP9ipEOnh1VPpG3RPKiP^N_6fbOO8bnHhFobS`GlbN",
"HXpjP<8oYO6H7:OhGoAOj7oUP88nAP2ipfOoW3:P2io9Pp72NP8ioAP6HpnO5H06Phh0gO0Xp1PcW16Phh3_KEGmbOmh6>PEGn^PH70ZOIXgIP9H2:Pd71VP",
"3i2ZP8i2FPn70FPm7onN2XknOkWpIP980_P58nbOkhp1P381kObG1RPm70>P:i3VP6HfbNVhaMM3X7VQ98iMPnWhYN2i4:N581kO<Xm=P=i0VP4HmEPC8kMP",
"2HpMOohonOkW3gO0i0cP3ip=Pg72NPj71NOkh2ZO0HpEPFi06P3816MmhpUJig0ZRGi2VORH12NEh52QQhn5Q2i5JP[W42P780cPnW5ZP68njPlG0RO3XnQO",
"8H0>Pl71RO6i1kOoG1:P2XnfOnh1VO0i22Qg72JPIG0VPDFXbO^i2cP0hA_O_W^^Q^X0BO1io9RfGjEP:X2_O6H0kPgh2_OphnIP:HoAP6i0oO3i26PkW2VO",
"8inQP<8nYO18p9PmG1:O2inEOmhpIOpVXnG[7<kOp7nEV[8lIKn8AFOi7nMPWX0VNehnMPihn5QE81:O8XnbOkGpEOlG0NOfGo5P1H0NPo73NO1XpQOjWoEP",
"2806Pm7p1Pp70VOUX]^McF8_QNh3cRii6kOJ86gRjWl5O1H5FObGlnOGifbPmG6cP<X0FPl71:P2HpfN3XpnO:Hn1PdWmYP0H0:PfhpfP6X0ROC80JOhW0JO",
"S726O_GgbOIiVUQ5i2:OkGmIQJi2BPbW0gPlhm1Q<i0:PdWnIPfWp5PAXm5Pj71RP7HmYPh7nnO0H1kO281kO8X2FP4X1NO5XnnO0H06Pphk^N=We^LaG7FD",
"=8lIP^7knLcX4FOohpYPnGp=OA82RO5HnQPaWpfP0Ho1OoG0BPkh4_OmhpMP1H46P`71kO7Xp=OhWpMO0H2JOphofO=HonQ@HpEJi62RPR4A:M=8:RNiFD2R",
"l7obNJ8pIOj72JQ5i1FO38kbN182BP=X0oOhW2BP18p9OmW0kO;X2_Pn73JO1X0NP<HpQPmW3cOdG1VO;90FMB6[YSjXJMULG0_Q_G^fW_i0kNXG4VP9i16O",
"3X3JPn70gOm73>Pi702P=i0:PeWmMO8ipbO1XpbOphpIP:X06QgW3BP7X22Pih2NOl7LJLZWSbK=Y2ZHYk3gRO8dbKfJIoO^hmbP<HoMP;XnjO:ik=PgW2oP",
"oG0oO4Ho1Poh0JOph3gOeG0gO1Xn5P0i2oOkG2:P6i2JO980NO08pIVBG_YE77<gQUDeFc[IhYN5H_ZPiW3:OmGnIP5i1NO>X3RP9io1QlW2JP0HojP0X1RP",
"lG0JO=8oMOo71BO481gO0HpAPiW0kOlW0NP<8pMP[H5NQ7Y4>MIGCZL2XlfN284VN6HnUQhhobPkh0_O68pQO<H0VP3842PkWobOoGpAPlGpQP980BOlWp1P",
"nhpnPnW1gOeWoAP58o1Pm716O7X0JNf7AgPohhfNd7p^NmGnjQ]W1ZP9862QjhoAQh7ojOpWpUP_W4ZOlGpIP482_O7XpYO7i0ZOpG0FO0H1oO6imjOm7pYO",
";82JO0ipQPnG3>P^Wm=OXXjEOmGjYPCik1TPHjEPeGoIP983oP?Hp1QlW2cOfhoMOpG0RO4H0kOhh0FP48nYOph0JP1HnEPpGo5Pfh1>Pj7m1PmGmUO0HpMP",
"<83oN6872N6i:VOghp5R1i5cNYh0ZO5XoEO>82gND8nIO18o1P080VPkhp^OBX3oOj7pUOkGpEO7X16PjWp1Q4H1cOfWpMP3HnUOfhkfO6il^O>XoMQiWg^P",
"SHnMN7i3NOgh0oPkG2oPgh2cOiW1cP;i1gO680cO0ipYO<80RPf7p=Pp71NP1HnQPkhnnO2i2gO181cP2i0VO5H1VO6H1gNgW9NQ]hjjN_8n9Oi77oQ98gQQ",
"eG4NPlW1FNkW5RP=82kOdW0_OmW02O38mAP?80VO0XmQPjh0NOoGp=P0Xp9P0H6cPphpEO2i1gO2iobP[h3NPcW8>LRG<JLk7pQR6ipnM;ipMOghmMOF8o^O",
"lWijPZ7mUOjhoYOohp=PpWpQP5XoIQpGofP8ipbObGp5PlW0NPkGnQPbh02Qj70JP48hUQ@Xi5QogkMRg7pIO<Xp5NNGe9P0X26Poh36PkW2gOl73_OnW3cO",
"lWnAP3H0cPm73_PmG12PlWoQOn722Pnh4kOnhonO1HnAPchoAP4HoAODHmMMAXi=PTX1gQ<H2cP]GjALoW1ZP_70gNBHpAOaGlQPph1oOah0JPhGp9Pd7p9P",
"9H16OpGnMPcW2:P<H0VOcG1BPoGpUO5X0VO5ioEOiG7FM7Xo5Oo76JQB7lfQFWg5OWhpnO2X5kPfhnQO^73ZO;80cOohoAPmh3FOcG3NPkW0VPmW0RO08onP",
"3Xo1P3H06Oo71ZO<80kO5H1NPi79gQfWnIP:X1JQgW1NQLHp9NhGiIO6ipfOlW2>O>X46P:XoQQ0i7gPaWl^Ph7pIOph0_OmW1>Peh1kOfGpUOmW1_Og70>P",
"hh3>P;in=P281BOdHhUSYhiUOlXl=KQ7:kQWGk1M58oYO4Xp9OfG0JPoWn^OphmnNnhn1P9X0gOg72>Pm72VP08oYPnWmjOi70NOl71VO;HoAPnGp9Pmh1kP",
"9X9ZKeVmMOgW8RPUGpjOTGoUO>8l5Q`G3VO^G1:P680NO7Hp^P7Hp=P4XnjO0ioUQcG0cOnW2FPc71:Pm72VP`7mEP3ioEP9HnMP<HpIQ;8a5O^F[MM4H7>R",
"AHjEQ`GjYNmW3:N88p1Q8inEPpG56P1H0kODikbOnGpQO6H0FP181cO1i36Pnhn9PhW16Q:8nQPohn5PnGpUP3X4NOfWo5Ll7e=IkF2gRQi3oO^XpYMog6JP",
"khp^QhW4BO[h1gPphmEO>i5BPnGo^PiWp1P3H0FOkhonOj73RO:ipUO9X1oO;H1NOlG0cOnGpfP@H1RQQW3:M_gW5PeX5cP@GAkPehWnRXX2cO180JQdWoMO",
"h76_OmG5RP1H2VO0Hp^Om7pnO3ioYP88oAPkGpAO4X0JPj71oO18ojOmhpnO<8nnN8ipfOaVhnHXW;_O=XnYUkio^K5j?FP]Wm9PI8pbNcWlAPb73kOH80cO",
"pG3VOkh0ROkhl=Pgh1gOg7pIOkWoYO0H4VPlGn^O7X0VOkWnQP6H0VPBH[nO172:Q=h8VSN87ZS3i0RQahlEOgW0JQYGm^Pm7p5Ph70:P7Xo^O7HoUP;H1BP",
"mG0oObW1ZOdhmAPlWojNpW1>P`G0_OfWpjOlhp9Pj78kJ3V_fOLi[IR2i1ROPhf9RSHnMP4H32PUWmjO6X0>Oj712QlGpfO8H0JP2HonPlGpnOnG1kOoW2NP",
"080ZP383ROjGpnOpG2>P6826O08gIOfW?bIe78NGOXoQQgWk=Lmi62O3HpQOlWpIOmW4VO2Xl5P0i0RPk72oOkW2_PCi26Poh0ZP881NP4H12PchoEO4H02P",
"4XoAP4H0NOkW0gP=8hQD]5o=QGEE:N2i;JMW6DJRohm1Oh7m5P]WmAP0i5FO@HjnO:XpfOfhoQOY7o5O182gP48o9P6i1_P0Xn9P1HoIPkG1gOAioEP480NP",
"88p=NI5I^Q49JjVEHE>Sg7]^RYXoIO9X32P8Xp=PhWpYQlGoAPl70VPkGpYO9HpfPp71ZO7i0FP0XoQP:inMP68p1P5HpUO281>P0i0BOnW?cMjgFYIVX=kH",
"M[6JVa8dbLeZ=_O6i1JQihmUN3X0gOMX0JP?i0BOjG1_O8Xo9P7H1gO481FO:X42PohoUP9Hm5P7X1:O8i0RO4H1VP2Xpj[KGY=E_g>gM;4:;dR9hjNm7h2O",
"0ioMO7XoUOeGlIP4Xl=P:i1:P3X0oOo74cOlWnUP7HoUOkG1JPjGp=OpG1ZO08nQO5HojO480RPihnfO]Wn9OfG12O387:PYGnYQTGk9P^ip1Q3ip5PUW1NO",
"k71JP8XonOWG1>P_W1VOpGp^PghlUO2XpjO7ipQPphoQP9i06P>HnbPkWpbPi71kO68o=P[HpQOLi9NPe7:gM:i2NPNH0>PpWo=P983ZNp7lEPDHoQO>imMN",
"1Ho=Pd7pbP<i0>Poh22P1ioAO1X3>P2Hp^OcW2cO58p5P9H0FP0ipnODX2oMK762MI7pAP8Xn=OigmfOgh2gP6ilUPgh0JP7i2kP_hnfO8ik=OeW0FOf71kO",
"f74cP5H5ROnhpMP481kOl71_O?X2NP2H3kP2io5PXhl^NehibQRGnjOBHo^PNGmAO9X3VQph2JOjh1>Pb7nYN184:Pbh0:P682FOlWpfO8X1NO6X0gO481_O",
"0ioIPo70oOm7p5P2X1gO28pbO0i46NQWkQQaG4oOh7o=R<8lbQ@8jMO0XlQOc7n1Q981ZO0X1:PoW2_OmhmMOeWo9P0Hp=Poho5Pg71:P8io^Ooh1BPfh1cP",
"7HoMO9X1ZO9i1JO`W4_OmGkYP:X3gP0H3FNYh4BQpWpnOfG2NOcWo^Pah2kOk7pAPhWpIP0H0FPhh0ROlG1ZO78o1P1Hp=Pkh2VP2Xm9PnW0VOkG0ZP8ioMO",
"KhoQO0in=Oh72kP9i8kN28jMPXW2kOm7njPiG2oNpWlUO;i1oOAHo1O6H02PoW1FOl7p5P3inAPlG1NP@8p=PjW2ZP0HoIPkG0VO@80cOnW2oQh70:QGHm=Q",
"Zho^N5X7kPTWkAP6imIPk71:P<X02PeWn5Qm72>P8XoUP0Xn9PlG2RQohnUO:i1ZO2Ho9O0i0:P6H1gO:XkjP7X1oO281cOFh72Njh4VOVG6_O]G2gPJXnMN",
"0inQO:8pQPhhpQPh71FOa72>P6Xp^Oj7nEP1i0RPhWp^PmW2JPnhoUP6806PnW0>P481ROpWonOnW3_Oo7pEO]83>O1h3kN@8m9QNHk9PZ70:OoG3cPlh0cP",
"khinNk7p9Q[Wm=P;i1JOkh0>Pa7m1Q6i06PnG4RQ:inYO;i0>P3X06Q:8nIO4HpEPch1BOehTbPaGpMPoWl9P1X2_ObWi=PgG1ZN<XoYOjh1BP9X1RQ:HoUP",
"iW0VP2ip5PcW2FPfGpUPoGpMP5ip5P;ioAPlGpnOi74oO9XoEPjhmEN0ik9F:io^PE7;RM8892PJhpQNaWo9PfG6gO0826PkW3RPkh1cQeG0_Pk7o5PihpAP",
"6XmfO480:P2HpIP3imjP7infO;iobOlWo9OoW5JOeW76OiE0gR3XbAUf7oYV;ih=QShnfN]7m1Q7X0ZP:X0:Od71oN:X1ZOdh1NPfhoAPfGonOhhpjO1Hp1P",
"7XpYP5XnYO0XpEO_7p=P1XnfPiW1NL6XX=O]HijI4Z0>OS90FO499FOK7oAOpG5ZOlGnMO;i12P282cOhW16Pph3JP2io1PoWn5P3X2>O6X12OgG1>Pjh0NO",
"1H2>P3i3FPoG1NOfhiMMC80>Og7n=Po7p5P;io1P_7jIPoW46O78p=PhG3>O9Hn5PCH1cO3Xo9P7HnYOlW0ZP;in^OjW1JP>8o^O38pbOn716Pfhp5P5H2VO",
"d722O@W3ZO1ijYOEXnMOahoMO2inINoG1JPdW1FP6HlQPY706Phho^PnG0:Pmh2oOmhpjO1XojOjW0gP:i2oOIHnQOn71oO380_O0ipMOmGnMP18b9P;XojN",
"081VN;X1cNlhojObh0VQ580JP8iofO<i16P7HpMP6XnYO3XoMP48oMPpW3cO5Xn=PlG12P^70RPmhp5P4ip9OnG1FOlhnbOOW1RM1X7cN:W5NSfhh9QgW0JQ",
"c7ljOAilMO<X16OM80_NpW7BPI80gOi70FP4i0>P=i2RP3ip5P:ilnOoG1VPf71BP8H1cO1innO2HpfP<8lbOjG2_POGn5Pc73BO2X3_O6io9P<83gOaW1BP",
"l7pnNdWpjOnW1ZP0i0:O68pbPhWnIP0H2>P[Gp9Pj702PfGpbOm7pMP980VP3HmYP=H2ZOphmAP4Hn5O3X5RPS7p=PhW1>O6i2_PeWm=P3HpIOfWnEO4Xn^O",
"98pAP>XpYP9XpEO8XpnO3XnjOkhoMP080:Pk70VPohpnOAi0>PphojPTWl9Ohh0NO3X1_P0X2ZOphnbOnh1:ObWp1Plh02PghojNCHkIPnh0>P580>Pl716P",
"180BPbh1BO=H0BP18pfO2Hn1Q=81VP2i1_Oj702P]hf5Q9HnQPoG0oPPX0cM<h3FND84kOpG0oNhWn5O6XnfOph0cN8HofPpGnbO9H1_P:816Pl71FPe722P",
">8k^PoWonO3i4ZOA8pIP6i0RPiGpANL74_O9XoEO<80BP48hYP9Ho1P0X2VOo7oIPcGn9Pl74FO2i2kO9i0VO7i1oNjGn9Pk71JQ6H0VO5ipIPihp9Pp7pIP",
"8HmYO2iofPm7pIMjh0:R`WpMP]WojQoGmMOjh1VP`72RO9X0cN8i1oO7i0gP382oOgW0gOp702P>X2NO48mYOjh0gNoh1BP680kOaG3oO08p9P18onOf7l5P",
"[75RNTXl9P8Xp=ObhobPph36O<Ho9P6X5VP5ionOSG1JP=XojOeGpEPp71gP1X1VP<i0JO<ip=PehpMOnhpfO38p^P0XmAP0X1JP5H0NPoGpjPT82JNIX5ZP",
"YG5cP;81NOP75kPo7p^O1Hp^P8ipQPm7p9O2H1NP38pAP3imYPoh2NOgG5kOphp9P1i1cO:X0>O1XpjNph2:P?81FPhGpnNMilnPKW2kP;Hn1QAX5RPgG4cO",
"gG2oO_G1kN:81FP9i0RObW0ROfG1NO280oO1XpMOiGpMPc7pfOm70VP2X3FOohn9Q7X0_O<XoIPlhnAOaG26Q=i;oP0H3>OAH2>Qlh3FOKX3gO58ofOZh3cP",
"m70_P<X2ZPoWnbOk70gO1XoQO6806P0X06OnG1NOlh0JP480RP4Ho5P580_O2iojOdh5_Q^G1kQ>H5kNbG1VNfhlAOLH0:P>82FOgG3NP`Wp^P5HpMPjhn1O",
"k70oPl71oOgG0gPnG0_O3imEOnG0oOi7nQOe73cOnh0ROkG2VPlhp=N3i2VOS736OahnbN782>OmW8oN>80BP6X02PnWkMOb7l5Q;in1N8H4FP7io1Pd70VO",
"BX0ZP28p9PkWp^Pp7pMO:X1ZPoG2NP58oMP>X06OPHpIQ^612O2HgIRgW3VQ;X3>PFG3_Okhm9Q18p^OohpEPm71ZO9XnYOi72oOiG2JP5ionO08nfO8X0kO",
"lG1VPp7pnO5ipEOchpYP4ipfOohoUMYGHYP?8n5NnHj9QPH6VNXilMOlhpbOHX0gO;Hp=Q3XpIOZWo=OpWpjOphpQP5X2ZO6H06P?80VPhW2NO981ROd70ZO",
"0H1:PpW0NOfW2BNOG0_G4X0gPogEcPfW5kPD74RQ^hjAOo70RO2X16O8H16O<i0JQoWobPoh16OoG1:P1826P2ioAOjWonOoG1NP4ip1PjW1oO:8p9P8806P",
"I7ifJIV86QNHMQT`GoEOLhjEQYi0:M1X2oOEHpjP=Xo=O:H0FQ_W3oOpW3FPdW1oO4H1_PgWoEO1XpjOmWmEP8i1JP;8p=P:H22P;X1cPkGpQOc77>O281:O",
"CHnUPh72>Pnh0oOCH0gOh7oAO0X0oP?H1JQ<i16P28oUP4HpnO:XpIO7Xo9Po7oAP0802Pgh1BPnWpEP3X0kPmWnUOmWn9Pg7hbQbW3>O_78ZNpWpQP7H22Q",
"`736PnW0>Pah1VO=i4oN1HpbOl73cPiG0:P2802PmW1JP8i1_O:HpAP5XoUP0H1gOkh0JP3HmbOnW1>PpGm^NSWnjOoGmfR`7nQP=H1NOEXpfNlW1_PAXpMP",
"XW0RPl7mEOgG2JQhWp1Pm7onO4ilfOj70ROhGo5PiG1VP5Hp^OeGp=PoW2JP08n9O:82_Mk7M5Q9HpEMJi3cOSilAPpG3gOEh1oPo7onOKH3>PRG46QgGmfP",
"7H2oOph2:Pgh2gOg73cO083:P98oIOfG4gO?Xn1PmWpYOXWmjOjh2_O9XnUPp73:QnW2kPlG3NO2H02Po7o^PlW1FPfGp^P7X4kOfG3:OohonOnh2cO2io5O",
"fhoMPch26OoGo5PnW2>P1806P58pfP8in9O5i12Pfh5BNDHpQQ0HpIQDHoMQXhpUP2X1:PjhlfO8iojO3X0>Q5822P_7pUO2H1:O?81JP280gO:ipfPkh3BP",
"48p5Pn7mbOoW2ROgGpEP4i0FO08m1OZh2FO584JPJ826O8Xl1Pchp9P6X1gOi7mQOmG1ZO1i3FP2X1gP4HofOi71:Oc70ZPp70NO8XoEP381kOohlUOkh2JP",
"iGpAQ5H2>O3i36OnW3cQ>H5kQ_GoEQkGkEMkhpEO;X1RP3Xm5Oi7nAO0i1BPYW3VOgW3VPehnIP2XojO084_OihnQP1HmIO48kAPpG16Pn7p9Pdh0RO:8o^P",
"i7jYOlW1kP3ipAPn70gOdh42P<ioQOP8nMP[ho1P;X16P4i7BPehobO:i2_OnW32Pl7ofO4i2ZOo7nfO6H16PmG1cP<XmYOlG0FPcG3ZPg7p1O:i2RPH8mjO",
"IX0gO38mjP384RO3X4kP4H4FP:XmIP>H2>Pgh6ROlG1>Qnho^Onh0oOlG0_PjG1>Poh1oP;i0VPd7p5O0i2cOhGpAO=8pQOcG7ZP883gO;X76Og7onP;HinP",
"kG2oP482NPlW3NP3injOl71VOAip5P;X0kOk70BP0XnEO8HoQOk706Pdh16P2H06P782kNkWp1P6XpfOFGlfS:j3gQpGoUO^7m1PHi3ZPn7n9P1i2JP:X1FP",
"o7pfNDHoEPmh5NOnh0kNhG2BQ6X02PmGpQPjh0VO2Ho5P4H0JPfW0gO48o=P08nAP7Hp9MBXj=OZWl5P5HlYQdh9BQ4XnnOdG1cO>8o5O7X1oOg71cO080NP",
":8oYOiW0JO:H0:P4io^O:X0kO2XpEP6XnjOcW0>P4H3JP5H0JOpGn1PAHpEQS7pEQ`W7>ODHo9P`h1JO^h3gO7H26P2i0kOm73RPBH1RPmGobO8Xp^P1Xn=P",
"i7oUP7ipYP9816OcWpbO680_O`h1RP1Hp5Phh12PBW1NQRWnMO>82JOSGnfP5i6VN381:P38nAPiW3gO983oOFXn^O8Xp=Pjh02Qk73>PkG1gOnWnYOgGo1P",
"180VO5i0>Pi7oAP;H2RPlh0cPmGnUO4X7JQYG3ZOXhp^O3i2RP4i8FQlG46Of71gN:X2>PHi16Po7oAO:H3_Oi716OnWpfO7X0BP583>P5HpAP2Xo=Plh1cO",
"<X0RO6HonO2ioER=ip^MZW36PmW4ZPFHinMa72:Q3H6RQ1infOAioAP5H06P5io5P5X1VOhGpIPj71kO7X0FPk71JP;i02Pm7p5P5H1BP1ip1Pah2oOoWo5P",
">ijbN:HhUQMi3kPj7pMN?imEPKX1ZQ9H0oO3H3FOFi4JP0i5NPfGi9P3HnfP1X1ZNfWo5P0HnfPi70gOk70oOphmYOnhpIO0i0kOi72_OoG2RPOHoEPjhlbO",
"281RN@X6gQkhjIQ_h1JPmGoUPgGhYPd71NO7H4kNlGoIPbG5gO482oOmGojOpGnjO5H0ROfWn5PnG1RO>iobP0HiIP`W0FOG86NRUWl=PDil=O@Hk9PJi86R",
"=H36Po70_O6HobO@i0VP3X0cOgG2:OphnjOe7mYNnWp1PnWoEP6H1JP8H0oOoWoAP3XnnOjWoQP5XnEP28mAP9H7FO`7nfM?XmYM284NQ:76cO7i1cO^h2NP",
"jWm=Po7ojO>HmAPhGpEOEH1NPpGpbO481FPl726PAHonOo72gNAXoMOeWpAPmh0oOfh8BRIikfP;876OW73VQ]W2>P1ipAOeh0FPoGn=Plh1JO<Xo^OlhoIO",
"9X3RO58pEP7H1NOd7nMO:H1gO:Hp5P7ip^Pmh02QmWmAP=i2RPa70RMeho5O<H8kNC7m=Pa72gON85BM385_O4ipAP2HpIO_G6:OaG0gP[74cO2HnAP0XnMP",
"pWo5PmhoQOih2cOohn9O8i02PnG1_Of72ZPpGo=Po7hYO0ihAR486ZM982_QdH26QMGp5PaG3BP[G0gOb7pUObG2>Po72:P:H0:PiW2oP7XpYOgG2ROp7oAO",
"gW0RP4HoYO<81BQ7X3kO1XpnOeW2NM<XofP8XoAP0HnIS1i5gO;88BOohl1Q5X3_O>X1NO=8ofOdW2BO5ioAO8HpMPi7ofOnG0VPc70NO682ZO5X02P2inYO",
"3XnbODXn=Pi7pEQ6X;FPpG3ZO48pYNoG1:QWG7FQ382RQj70RO9i3NPjh3_P5H0NP78mAP0XmUO>H0_Pkh0FPpGo5P0Hm1PmGonP2XoAQ<8p^OeW2gOmG1kO",
"68jQOi73ZOWW2VPoG3oPnG0oN@h0_Pp7mnN@X2RP6X0NP@8p^P081JP9Hp5Pn72ROf74:Peh3JP4X0VO3Xp^OlW16P5i4:P8Xn^Nmh2cOnG1:OpG3NODW5kQ",
"j73NM380NQ682:O3inbOih0:O1i2_OkGmAPAHn1P180RO;82oO2H1cP5H0cOh7pbO=Hn^PlGpbO6ioEP<80gO5HpQOo7p^O88nYN_7o1O1Hm1OB742Q`inAP",
"@i2oN<X1JP=X3gPjG3oO]WmIP7X0NPlWoUOlho^O;H1:P98o^O5i3NO782BOkh0gO88pIPfhpEP88m9Pj7k^LX70kOfG3:Og7nQMnhkQO]Hn5PbWm1O1i1kO",
";H0cO^WpYP0X0oO0inbO4HnIO8in^Pl72:Pl7pIP18p^O3i0kOo7p5P4Hp9P=ilAOj7iYPiGmjPd7p1PUW4VO9ipUO;X0VP5ip=Q6XlAO<802P1XmnO9H2>Q",
"iW1ZOoh0:PgGonP2H1ZOkWo9PkW1NPeW0:Pp71oO<ip1Pd74_OmGpYRTX0cO]7hjNAi0>QohkYO6HmYOh7l^O;Ho1Pd7pbNlWonO6i2:Pk7o^Okh02P58p9P",
"oGoEPj7oMPp71VO4H3BP2X1oOmGn^Oj70_OnGpEP7Hj9PPX0:Nd74gOE8oIO0I12QS8o=P?Hp1P`7oMO3H0oOah12Pmh5_Op7pUPoGl1O5H2:O0HonOpW4FO",
"281ZO9Ho^OoW1oO58njO0XpEPgW@BR@YWJNThnbT>8=JP:iDVQfilQO8ioMQ1XpYO6HmMN@H06PRG5oP6ipAPfhnUP2i0cOgW1>O4X4BP1Xp5O18pjOo7oUP",
"3H2:Olhn9PlW2FONX46UpHdnNOHfnMVW]EQCjmnRMi:>P9H1NO4i2BOdG0gOeGoUOH8pEPnho1Po7p5PoW2FO=80BPoG0>O;i0cO1ipfO0822P>H1JPl7mfO",
"`hpYMS84BM182gNPhl1LPG:ROT8oIQ=Ho9P:XnQP5Ho=Pg756Pph12PmG0_OaWnQOpGo=Plh0FPpGpnO0i32Pn7o^P0Xo9P4ipYOo7pEOlWjfNUgm=N[W6VN",
"=XVMORh_1Ojh4_N5i1JOjh4>O683:Po7oAPo75VOhG1:Poh1cOoW0NOlh2NO4Hp^O3i1JPhWnUOlho1Pp70gOl7oAO7X12Na7^=JeV2kR:W;_Lihp9Lk60_N",
"bhp^P0Xo5Pehn9Q4806PgGpfPdG0gOoG1_P1H2ZPpW0kOaGmAOh7pMP6imMP3H3cO3HoAOpGpIP<H2cO^88oMcDR1S4YY1SeGmMP>WRMPKGkjO8i02OkG1BO",
"oG0oO<Xk9P5HoEPghljP58pfP1ip=O3i2ZOhhoEO1i12Q2Ho5P6ipAOoWp^P0Hp5P4XbQM[W@>NkXg5O4IcbKiGinMfhnfPg7o9Pnho^ODX2cP3H1JP=X1:Q",
"jGmMO28pnO0i1VO2ipfOn70kO=82kOgWo^P7Xo5O4H0ROn73oNjW0cK<hhAWTh=cKaG@oJ@6oAQI7jjNG8ojN580NPbG5VP98pEPjW3>PA81FPgGo=O0X06P",
"<i1RO9Xp^O=ipEP8HpQO98n1PiW2cOdW0cOh70JNe64JM7Zk9TYVn1TaFTbPX8efJh726P385cQj7nEQ]h2FPoW0kP382:P6XmjPp7nUNjG5JPk71BP3i1JP",
":HpnPfG02P4HonO78oEP781gP5iUnPJWXNN=Y[9P9j[5Ih7ANKo5pAP?ipfPUi3FNEX0JO@HpbN181_Oih0RP2io9P3Xo1Ph72gO6i1:PbWo5O=81cOlWnnO",
"o72:PnWoUP080_Ia8jnXjFMNOf8>kO_gm9RN7TQO=H8:Pkh2JP]h2ZOU70BP8HiAP8io9P:HmfO983>Pf7nUPeG0JOoW0JP:HojN4H1cPbGp=Oohm5Q281BP",
"jhoUN<Wo5OLG4:QWG1JPCG5NOBH4_O5XoAP68nQP2X4VOoW7:PpGofOm70kPmW0VO2Xp^P>H12PeWonO5ionOcW06PAX0kO0X1VP7H1:Pj7d^NeG?NOcHl5O",
"291oQVhmjN3i1:Q4X4FO`G2oO3X2:OfGp=Qi71cPp7oQOm7pnOfG1VO4inMPj7p5PaGoUO<XpMP2Ho9O:i2oN4Hm9P782NLFWm=V5X;NN`G@NO[HhMP^Gp9P",
"KH1:OhGjUQ3Xp=QX7jQPhGlIQ>imUPlG26OiGnnOoG3JPkGnEP1im9Pk72BP=H1ZObh26PkhoQO682oOpFiUNAZ6kRM7mnSnW>VMFXkAO5i6:Pg74_N@X3JO",
"H8jfNmG4JN6H3cO0HpnO;8nAOo71kP;i1oO2i1:OoWmfO7ioMOmGoYOmW0oOph3NPpW_5NLWUZSbXhnN591:TLG7RNI73oPAXpQP[ho=QeG42N^74ZPPhpnP",
"pG2>P9ipQNbW0_P<X3:QgW0:P28pMO1Hn1OkW0VOiWpfO3iojO1XnfJAWpYYb8:NMahJVQ_iifQjhhfP086:OkhifP48nEO2X0cO3igYPohnMO8X0>P;HpfO",
"ph1JO7H0ZO8i26P?Hp5P081>PphpnOf74RP0i0>O<io=OZGm^SoH^bRlWfnP8XnITeHl^O3X3oNjG12PXWoMO<8o=O9i0VP:io5PmWpUN0i1_O1ioYObWnjO",
"8Hp^O4X0BP=8p5P4X2JO5i5oPch2NO_i3_NOiofN^Xp1QVGi=Q;H3NP3H56Okh1JO0H1>PlW12PlG4ZPmG1oOm72JPo70JPi7p5Pphn5Pfh2cOnG3ZOoG1kO",
"jWpIP;X2:OkhpAQVW@_R=X7RO]W;oNGijjMC802Q082:O6i1FO_WoIO2Ho=Op7pQP08pEPoWpAPch2JPkWnYPiWpfO2816Qp7p9P081_Ph7pUOfhmEPmG1FP",
"FiibUVi9NRdWkQSQh7NO>G5NO?i0VP4Xo1QhWkYOlho^O5Xp9P1HoYOihmYP0ioQP1Xn^O381_O28oUO1XpEOpG2JOoW0BP<ipEP?HoIP@HofMeY>:S_8m5O",
"i8iAR@8aEQi74cO<H22Q?i1cMphpYO0X2>Pph2kOlGpEOd706P9XofN0i0oO9io^OI83ROihpfOpGnMPp7onO7i12PeG3JKfWORSc8;BOgGC:NJH3JK?HpjP",
"2X32Pe72cOWh2JP_G2NP3ipAP@H0ROkWmEO9HpAPlG02PnG0RO=Xn9PoGn=PgW0JPpW2gO88p^OmhnnOog4VXJhfUVB7b=V`73:SmGcbSfimjO=i1oOkhl1P",
"ph2_P:Xl1P7Xn=PlhnfO6X3:O1H0FOlWljOo7pjO<HojO8H2cO3XpfOmG1JP583VOh7lAPghnIM`XonNeX:6Phhh1PRX5_OnhlYO[Wn1P68m=O;i2BQ2XnbN",
":ioMOnWofQ2i1FP08onOhWmnO7HpjO78mYPphpUO1X2BPm7m5P181RNmhpUPMW:6P^W8cR48mYN389VQ4imQO_WkAP?81oNaG1VQ6HpYO]G02Peh1_OFH1BP",
"2H0FP>83RO9ip5PhGpjO38nEPlh1oOl72JPlG06PWWk5PYihAR=HkMQbi02O]W1BRLH2kNaGkAOe76:PjGmnO:HpUO5XnQPhGpEP083RPgGp5Plh1ZP08nMO",
"1XpYO0ioAP0X12P2HonP7XnMP18mjN<X?kMLH6>N6i=kOKGn^PZH72P_WkYPk706Rm71NO]hpnOlho^O5ip5P2ipbO8HpAP>i1ROCXpIPnh12P`WoUPf73gP",
"pG3NOjh2ZO:8o1P_GoEP1h0VQRh6BSmGlMQQX;VQ9i3>PDinQP781>PGXojNYWk5P7i02P2i26Pmh3BPb70RPAi0_PiWp=P1infOmhpfPkG0_PoWpEP7X4RP",
"hGijPDhp=UIHbYSoW3RM@Hh9QcHnEOE81NO8XpfPiG1JO:Hp^OoGnIO0i2BO781JP3HonO382VP1infOm70NPph2gO`7nYO0Xn9Oehl^Oo72ZO9Xj=Nph0cN",
"D80FP[G3:QJ84ZOkGoYOj7o1Q7inQP5HoAP4HnQOkhobPnhmnO5inYN1XonO;H0FP181NO6H3JPnh2JO;Hn1PlW1BPo7o9QWW6:O38nYPYW2oN8Hh^QF846Q",
"[7oAPeG26P<i0ZO7X1JO782BOmW26P1XpnN3H1RPl71kO282VP4XnjPohpfOoh0RPiW06PeG2VP;XnbOMXlQRUW5gO?8kEPTh2ZMfi5ZPAXmjO@81>Q`G3gO",
"j72oODH1gPkhofP3HoIOcG2cObh0ZPk7nnO<80ZO9i2oO08n9Ol70_O2ioEP1XmQO0H76Ocii9RjG5RNmGh^P4WBZQ;H3BO2H2JPFioIPkhpbPdW2VP>Xp5P",
":X0ROpGn^N0XnnP5Xo1Pl736Q1i0NP0HoYO3i0:PmWo=PnGnAP<Hk5Rj7A2ObH1oQaWnfM3HffT>HpYPmh1>P:8nnO2ijUO1ip9OjG3ROdhmAP7HmfOlhn5P",
"?HoAO3Xk9Q;X1NP4HpIOph1NOp7nbP5Hp=OlG3BOc85FPc7mQT0ifQS]gk=OWipnOV82BQNHp^O?8p5Om73RN4XmAO_h0VOoWpIOe726Q0X1VO:HlMP9XpMO",
"hho=Pk7lQPoWpnO3infOh706P5H<ZNFXffOD71NO9XpAP>i4JP=80cOiWnnMphoEQp7m9P1Hm1P<Xo5PhWoEPlGp=Pp7m1O6ip9P88mUPmGpbP1HpMP2X02P",
"ehnEP`73kOkWpfR7H:6KOifIP4ipIQ<87RQe7pfN48mAPih1cM9ilUPg72cOdW3JP1XnQP9H0gOeh0:OhW0_OjWpEO2i2kO0H0gN8HojP3i2kO6XnYO2Ho1P",
"PH3gR4V9VNAi4NO@83JQT8nIOKh4oO^WoEP1XiMM1XmIPYGp5Q`7l^Oah1:P7HoIP88pMPhWnQO>H0>Pp7n=PAH1cOpW0gOph02Q3ipnOchm9Tk8^QR`78JQ",
"ehp^Pl772OeGbMPp73kPHX06PGW1gN2ioEO7X0FN4H1RPc7oQP68mQOlWoMPk7o1PiWp5PdW0cOoG3ZPd71NOiW0ZO0imUQCjBFMmi1gQMilMQ5X3cO9Xg5L",
"4i0RO0X5_O08mnP]Wl=QpW26O7H2VO=i02P:83NP:Xn5Po7pbP58o5O0Xp1P68pfO3ioYO2H0:P>Xp^OeG>kHRGffQ6HonRei0BNYhk1K5W2_N9Xp=OiG0>P",
"@83FOA81cPYW2BP1HpfOjhp5P=i36QnWn1P5Xp1Pn70NOa71RPc72oO9X1kN:8mbP2ilYOM7dbLUiobN09;kO38p5PY862P3X0FOg7pEO9H06O>8oAO3i0NN",
"884BOgh0BP2X1>PpW0FPjhofO:imIO;ipAP4X2cO780VP2812O381_NP8h9NAh7gPZ7;VR1XlEN4i:NQ6in9P>Ho^Okh0cP_G1ZO<8pbPnW1JO2i1:P=8n=P",
"ehp5P;H2gO=81BPkG2FPfW0VO`G26P0X0:PpWpUO6XpbM`7eIQVijUQbip5O4ipbQOXpEP8i3RPnW4FP5ip^O18oIO98pEQn7pIPlG2kOjGo^OiW1FOkG3gO",
"b7pUPm70:P6XnQPo7oYO7X1oO3H5RPG71kM8H<_M?H?gOEXj=PSX8gP580VO1X0kPjh0NP3ipUOb73RO3inUP881VPoh32PmWp9O2H2JO2HpIOfhp9Pi72ZO",
"jh0VPmWpUP;i3RR[hl=OKhpnRcGpbQ>ioYO=X7kQ384kO<i1NP9ipfOkW0cOiWl^OkGpfO<H0FPjW26Oi7l^PjG1>PkW0>PiW1FO3ip^O1Xo^On7p9PpW0VP",
"eXl9N^G2BSA8fbSlH=oNgh0VRii1oO9inUO1Xn=P4HoQP:i0_OlG02P5i2:PgWpnOl7m5P=io5P@81VOk7p^OaW0ZO;Xo9O:i1>OlG02PnhkbOP7jYMWG3_N",
"985cO8ik9PZH4VOnh4BPeWmjOn7ofO=H1cO1HpfOjh0kP<ipjOm7pQO]G0kPp7o5O1Xm=PHHonO2H0kO=8o9P0X1kPmWpfO_Wi9NghbjQ_7jEQ0ipnN4H9BQ",
"b7oIObW2NO<XobOk74kOCX1>P8HpjOpGo^Pch0NP1HlUPf70kN3i1>OmW2BPc7pMP7i0cOFH26Qj73kO88oENTW0RKV8mfLTX02P1H1:RDHnfO2HpbP6H56N",
"lhkYPmWnjPlh3:PoG0gOk70cO1XpjO;80oOk73BOlhpYOohn9P5H1:O3X2NPlh1RO6i7NNMGl^P]6;FOmV8oO6X1NPKX2:O<XobO<X1NPQW0JNo71JOEHofP",
"3H1_Oph1JP`7p=P;XpIPk71kP1X0>PiG1ZO2i2ZPdWojOh71RO8i1FTchfbN>H]UR0H^1R0X2kO9X7FOc72NPnG1gN]WnEPbWnMOf74RP88oMO;8pIO6ipbO",
"iW2NOpG1ZOdG12P7Xp1P0X0JP6HpIP0Xo1Pdho=PnY7RM]Fk=P]hoUPZ8pEQUG1gR;HmQPihoUOcWn^OdWl^OdWnIP0i0BP6HoUOZGpIPlW06Pm70kN4H2FP",
"3inYO18pQPlW1ZO;8p1Pe70RO285ZOlhgMPQg3kOJWmMPBH22P>80kN482NO2Xn9Q;iobP0HnQP;i0_PoW0oOm70cO8H1BPj70RPohm9O6ip^OohoYO1X1ZP",
"4X16Pi72oOpW1gQdhoELO8[jPAH_IO>i2>P`GpMN`G0FOl75oNDi3ROnhoQO?80:P8io=P2i0_P3Xn5O8i0oO<XpQODHo=P>8pbOpWmUO682JP5infO7X0NP",
"LXmjNg6:6L=H9oIWh4NO:Hl=OF7njO1Xp9Qe70BQ?X1ROlWnUOnh1gP`G1kO@H0cO3Hn1P1HpUPkWofOhG2FO8HobO0Hp9P_71ZNiW0NP1i42Q]GcQR7W2:S",
"7V`fPcW3gNiGb5PhGoUPoh1cPFi1ZPYh2gPkW0JO980NO084>QhW2oOh7m5PkWnjN5X0BPehpAP8Xp9PnG0JPm7n5P7ip=OO8hjMOXcfOkHRbK4X0kPchobK",
"0X12QeGn9P;i6BOIHk^OphmAPe73oO8XnEPmWnAO7HonOd706Q3H32O083ZOnhn5Og7oUO6imIP3H1VP]h7BLHib1MSh0cLmHp5P9H1ZLLW2NOlhoYO@H3FQ",
"2i5BPg7nfMjhpEPlG0gPj7oQO3Xn9P1H0_O2H2kOkWpEP0Xo=P7ioIP9HpQPihpIP2HlbNP7p=RfFn=PDWYUO`83cNX7fEQWWpMP>X1BPjh4JQ4XnEO9X4gN",
"6i1ZP8XpnNjh1ROh7ofO0XpjP38n5Pf7oMO1812P7X12P4H3JO2X3FPPilIQYX[jN6X]9IQG<oN`WeIK?8nIPlW3kO0826Q0i22OdW6VP181NO280VOmh4:P",
"ph1gO1ipMO>Xp1P7i2JO78onO0Hp1P4X0gP1H3ROoh4VLp7>JJR7?kGYF0>Rah4>LoV0gOoGp5P8i1oO2852Pnh02Qb72_OaGnMPiGoIP2X0gOcG1_O=H0FP",
"8ionO8imEOpG1NO0XobO7H1_O286kPfhpjRQVaEWQUY5PC8lbR_gY=O9X1>O8X0BP2XnUPlW2JOJX2gO1H3:Ob71>PpG0BPpGpAPnGp=OlG0BPo7onO4in1P",
"h72kO;i0BP_73kOFik5T`XQbKXJObKW74oMMHYQK2H4:P7X0RO>XiUOkh0gN;H1VPXh0JOoG3FP?HpEPiWm^Oi73VP58oYO<8n5PiWnUPiW0_P680>P482NP",
"A7=gR?J3>JXG[2Hp6ffNThoUJVVfQO0infPi7pQO783ZOhG0oOmGm^Oeh1gOlW0_OhG0_O;XoAP3X06P3H02P1X1:QoGo9PE8o=OaG2oO4X52O<WfjLHYpAM",
"e8AVPWGn=NDX6FOpW0_PbG3:P8iofP7Hp5P4H0>OeWo^PC826Pj70ZOohoUPl71kOkhp^Onhn=P?H3cO0ipMPnW1NP1XoUNZ8inN^G2NP`h;RPj7pQQmG<gP",
"28n^P?XobOpGp^O5i0_Pih0NO4H1JP6XnIP4i0ZO180:P:XpfO3HoIPfW0oO68pUPpW0:PehmIOoh0oONHpUOJ7lfNnhnIRCH7FOpWo^PWi02PkG3oNeW0NP",
"lG1>PbGnIOnh3>Pe7pbPoWp9O1ipEO58n^O?ip^O3X1>P0HnUOhGpYO8HpYOlW0VOiWk^P7Hl9NEi96M28o=P;XoIPOX4NNeW2VOl7nQO;X26PiW1oO18pMO",
"pGjnOfG0cO2H0BP580JOpW0oPf70:P0HpUO8imAP6X0NO7H2ZO8ipQR5XpAT5i6VPVG;BQ6iffN6X3BQ_h1gNp72kO680_O180JPjG0cP0XpEO28o=P4i0:O",
"?Hp=P=80_OmG1FP4Hp1Pd70oO@81ZO8XmUO=Hp^P68l9R58iUSJXfnQoh1>OD812Ta70RO0io9NnWpfN1X4>P3HpnN0XnjO78n=PmGn^Pl70:PhGmjO4il5P",
"iGo=O0XofO8ipUP`W0gP>XlAOAipUP<7cQNoW:>N7X3oOn71BO0i7ZO1Hm9Pdh2kOo722O=i1_P3Hh=PnGoUP<H3NO480FP5H0kPjW0oOj71RO3H2oOphnIO",
"iWpEP6X5cO082gPE8f9MeGkQR7Wl1Qph0oP3X:RQ5Xn=Qbh2FP:ipUPoG0kPj71FPaWoQP2ipYP383oOm7mYO0X2>P@ipAPghp1P?80gO7ipYO780BP481ZP",
"2H4JNcG3NL`8kYLV82_P;H0kQK81BOjW2gO18pUOn702PpWnMPhG0JPn70RPnho1P4HnjOphoAPmG0>PkW1RO3i2:P1X0VOpW2ZP5XonO=H52PS77JQk6:BO",
"<W7RPZh3gOC846PbhmbO4802Pk7m9P980FP@i1:PnG2_O1i0FP3HpfP5H0NP0i0BPnGk1P3imYPeGofP281>PohpfOHH1RQ^GpUOFicQQ7HkfQ?HoAPoh5>O",
"kWo1O_h3cNdGm5P5XoQOCi2FQ3io=P081RO0H0oO682cO5X02P7X0NO<i0cO7i0VOo7onOkhnIPk72cO0j4gNZW5_QpWk1TKX7FPF8mnPUip^Olh7cO8X3gP",
"681cOlW1>Qoho9P381ZP1H1FP5H1RP6Hp^Op70_P6X3ZOiG3>P9i02OnGofOpWpYPi72BPXW0FPAF8_O2WkAPRimjOFHp5P0HofP1inMP0i0FQ>80:Oo7pfP",
"1XojOgGpYOnG0cPlG1kO681oN2ioUP1H1cO5X1ZP882NOd732Pjh0JQlWnfMdXIQR=XW^N9X3gN_ho1NZ7oIQph2VN7HpUO=X1FPjW0kOLH1NPYWmnOkWpUP",
"f7l=P2i16PeG26PiGnnOYGoUO7in1PmG02Pm716POi32O0h?2F_X:cGL75_OfWlUNCGojN9Xn1QDHmjP7H3_PphonO4X5kO8ipAPbG0ZO:HoYO1i1gO1826P",
"08n5O9Xp9PiGonOmhm=PgW0FPjh8>QkG^USL5;FSbE[QPjGn^N`hb1Pch2kP7X0FQ:H0JQoG2NPmW3RO1X3RP184FPiW12PnG4_Pih0NOlh0gOiGpIO;inIP",
"6XofPnho9Pph0JQFX4RM`XK=QgiQ5Kb7n=N1HjfKQ7lbOo7pEP<HnIP:H0_O08pYPm72>Oi71kPjG1JP1HnfPoG0FPnW4ZOk72JO2inQOn72oO2H1NPoG1oO",
"Ci;:PE87ZKAXmYLdi1cO:H4kOFGnAP0XlfO082ZP;HpAOmhmYP>8mQPnhpjOA80kO98pQPmGmjPoG0RPlW1JO4i12P2H0>PiW02P7i3ZP=imfNNh4JS0FofP",
"YgaMPgX2cNO7i5Pc70ZQJ82>Oh7p=Pl732P8HpAPnh1:PiWpEPi70NOh7oUPdWpjO9imbPf7p9P3imMPp726Qmh1BPm7oEOAXkbRf8MUO@iQMI`7>ZMbGdUK",
"^ho1P081ZPcGonO=HnUN7i3:P781BPcWnfO8io^Onho^O=XpUPnW2gOm7l1PjhoMO;X0cP8ioIO080oOiG0NM68@BGJGB2E^63RRX73oLYV3:OpWnjN?8pIO",
"Sh3NPB85JQh74oOk7oUPgW1ZO=H0BP8Ho5P5Xo^OdGnjO3XpQO680BP4H0VP182FP8iiMOpG86Scf_AWgD]jOEHd=RhgXjO3HpMOhG6:Q583FQih0kN1Hp9Q",
"o7p9OmhobPmGpYP?iobNo71FPkGonO9i0oO:H0BP=X1FPk7nYP7X1>OphnQS`XGbK[kBALTh0FMm7X=Kp73oPm746QlGo5P:H3RPlWlIP8Hp9PgW1oOohoYO",
"oWo9QmhnUO880gO2HpnOhWp1OZW0JPlG0ZO7HnjPgFANN392BHGh`_EDhlIOLH1ZKcV3VPo7pQOGXo1PdGm5PhW2_Pgh2oP08n9P4i0BP6HkAPeGojO2X2gO",
"2i0>P080:P0ipjOpWpfOlh0oOph2cQU70_OOH5gQkG02QRio5P6Hl9O8XpYPoWpYOlWn^O3Hp1Pd76JOpGpYO9HpQO0ioEP0io^OlW1>P6XnjOpWojOmGm1P",
"780oO080gPhG1NQh7pIMbhjbPR8lAN^G2kP:80cNPW1JPb70FP6Xm^Oehp^O1i1FN<80kP5X0:Qmho=Pnh2oOjWnEO2XpQO3H1:Q<8pjO^h16P1H0kO0Hm1P",
"0i76P[XobQXhlIN_WnbNGH2FOnGp=P080:O481:PcW22P2ioQObWojOnhp^O3HpIPmG1RO4XpQP08o=P0X1ZO1HonOihp5P9inYPaG1:P=83:P>XmMNQijjP",
"YhmUNJGnEORH2gOE82NO_70ZO48oQOdW5RPgWnjPkh2RPa71>PjW1>OmG2gO6io5P=H2BP3X1VP9H1cP9imIOm70_O2H1gPYH1FMpGmAPkG2oNHXp1PKHiYN",
"lW2NP581>Q]7m5P3H0BQbGoUOdhpMOmGpjO8HoIP0io^OoG2cP0Xp9OmWoYO3X2FPp7pAOmGpjO180_OeGjIP;ioAONXo1QMHpMP<XkEPL71cO^G2JP0H1_P",
"9H2>Oj706PgGp^OpG06O7X2_O7XpfP2H12P?81gOA8oAP782kOj7o5O;i1kO8HpfOh74FNCHmIP;i5cP[hpfPk7n5PSh4oOgGpYOkW1NO_h0BP6XmUP3H4kP",
"j70JPCi3>P68ojOjGoIOjh1_Oo716P88pnOnGpfP9Xo9P<H1ZP281NOnG3ZP]79>Oa74:Nm75VOkG5ZOW71NP]h0ZOohlAO4i2gOhhp=N880BO:XpnOcho9P",
"nhpUO3HpAP`h2FO38pQPi706QA82BP6H4oOphoIOQWjYSdW6>RbG6kN88lYOnW5ZOoW1gNbhpAO`7pjOBX2BPB80NO1HpAPph0cPph1JP5H2FO080:P3inQP",
">i02P2HpQP=81_O0iofO:8nQP=ijnOOXnEPfGkMPi75RO^H06Ndh8FQ8Xp^P7ilQO4Hp^O0X1RO78pMPkWpIP084FPnG2oO181gNeG3NP4ipYOlh0cO1H4ZP",
"pG1_Obhm=O08ojM`W5JMk7kAQh73BP^W2kP@70:OkGpYPnW2ZPl7m5PiW0>P9imnO083NP4H1cOc7oYP9Ho=P3H0kOkhlnO9ilYO0812OhG0oO<XnEPmG2FO",
"CG0cNDW1>NdHg9N4XjIO1HnUN3Ho1Phh2:Pmh0NP0X1FP0ip1PdGpIP5X16P@H26P3H3cO7H26PlG1RP6XoEO4i0_N4H2_O2XoQPfhnMOphl=O=842Qgh;FK",
"7hm^NHW0_LEW2ZPfW0NP:816OB8o5P@imbPJG1RP;i2gO:Hp5QoG0VPl7lQP08pMP481cO983:P8i0ZOkh2NO28o5PnGmbK]hmUNoGdYQ47e1Qg7h1OhHbfQ",
"0inYO8XpIOfW5cNlG3:P4il^OAH1>Pfho^O;Xm^O9X22P8i1NOe71cOnG0JO380FP3Hp1P480gOihp=OSWjEO5X2_Pgh1ROLhnnOWGdbPp74NPoGpIPmG0RO",
"0HpUO0H0JOkGkQO384cOoW1BPnG0VO7inEP48pbO0ioIPph0NP1Hp1Pkh0VOkWpbPbWkQNNhlUP3i3JPXhjMO2ip=M5infP2HpfNB87cOk73kPl72NP:X2>P",
"3i0oOp70JP=HnfO1Xn^P=80>P281gO7io^OmGp=P1H1kO;X3:O1i46OB8jfO>H4cPi7i9PhG1VODW7JO;Xp9PeG5gP3HpYPHH0NP8826Peh4ZOlW0gO6ipMP",
"mG2NP782VOh7nfO2H1cPn7p9Poh0:PoGo=PBH3>O58nUJAGp1P3832Pd7m9Q4ifUPkh2gPBXn1Q>io1P283oN8H1NPlhibP381oOaW22O?H1gOjh02PnGpAP",
"kWpIO8ip1P984gOphnAP7HnfOeGn=P]722Qphp^P5imAPlGn1P=XonO@84>P0H42Pm706PmGm9PiGp5QeW26Qk7oQPhGhQO0HmjO18oYO3i1kO=i0_OiW2RO",
"6ip=P0X2:P381gN0ipMOGimIQ=8n5O6Xl1PpWpUO:H1ZPjGpjO2imfO58nbP[h1VPCHpjP4XoUOghpMPnGp1P<81VOmh2JPphpYPpWo5Pnh1VPlh2FPkGnUP",
"aW12P1X92P?81gNfh2RObhoEPmG12PkG1NP8i1ZOa71NPihpEPhGmIP5Xo^O68pMP@81ROmh0oOhG0FPo716P98nEP6Ho^O5X0kO38pUP2ipIPRGfjQbG3cQ",
"CHn=P:X4_OO74:NjG3:P:ioAPbW0:Oi74gPmh3:Q68o9O3H1kO3X3kO4i1cNhG2>P5HmUO4H4>PnG16PhG2kOfhhEOih3VP=in5Q;H1_O=HpIPmWnYNjW3:O",
"CH3cO1X1JO:X1VOp72BP3HpYOlGpMP0XoMP5X3BOh7pIP5HpjO<XnIO>ioIP58nMPfWnbO0ioIP8XpnO:i1ZP`W4cODH2kOb71RPA80FP`WpMP280RPhW0oO",
"<X3BP8826Q48njNpW0RPjG1:P5H16P<Ho1OlWpjNpG0NO783NOiGpfOn7ofP@8o=Po70>REXljQL82ROiGl=P@H2NOLHoUNl7oUO2Hn1P4H4oPiG4>O7H1FO",
"cGoEO5inYP0X0kO:H2JO7Xp^O7HpUOphp=Pph1NO;8p9P282kOaG0:P182kLFX;VO6X62O0H:cQeW2BQTGhYP:H3>OD83VP;XkUO=80VODXnAP3XpEPoG0NP",
"o7n^OjW1FP0HnbO0i0JOhGpnO18pAQ980>PnW02P0XhQPJX0JP@83VPhXnAOdh1oP@8l9P281oObG1cObhpfO6H76PoGo5P0HoEPp73BO4X16O9ioQPnW0NO",
"8XnIPkGo1P18pjOoGoAQ9i1VPf7j5QjhlfKYW6gQDG2:NiG36P=i3cPfG0JP4802QW74:PmGiAP3XkAQfGoUOohn5PaWnjO5HoYOj7onOohp1P3X0ZO18n=P",
"5HonP5iofPphn9QkG1cQjWmMP@X4_RBXm9QBH4NPi71kNm72NOph3JPgWoUOcWo5P6X1_O4HpYOphnYP0HpjOhhnjP=XpYO:846PoWnMOl71ZP5H3FPlG0gO",
"ihp^PpW6kP@X16M8XiIOiGhbQn702Pfhn5QoWlIO:X1RPBHp=P0XpbO:81FPn70BOn7n=PjG3gP:Hp1P>i0VO7XpAP4i0JP2X0:Pmh2gO5HTMNF8AJP28nYJ",
"O70cOahlnOSG;:OihpIPlhpjNZHonOi70FP@8l^Oe706PpW06Pn70RP:XpUO6il=P6Hn1O482RPjGnYPmGp5P;X0NP?X0ZNFilbQNHp=P<WeAMNGijMBihER",
"5ijQPoW3FP2X7BOih0NP=i1NPdh46PoG0RPaW3JPpW1NO>82ZOnG2>P582RO5i1>P3H1oPoG0JO88pjNV7hUOV7;6M>83cLdhhbN7HcfO;i1VP1i2ZPnGnUQ",
"mh06PiG0_P1HpEPoG1oOn71>PgWpEPmh12P6i4JP3H1oO083ZOi70oOo71NP6HofO184:POWP=Qf6oUIK7=ZN5XmbMaGijNZhp9QnG0ZO<XmIOB8nMP_G5ZQ",
"@XpbO0ip1PoW0oPhh0_O4X2cNAinfO0Hn^P480_O5i0VPl73VO?Xo1Q:hi5PlGmAQ<XoIO6imbQQionObGojOmWn5PoG2RO3862Q[70NPf72_O:X1>Pnho=P",
"hhpbOeWpUO880ZPo70oOmW06P3i2cOhW0BP38p1PiWpQNeh0BO1i3gOpG16Q1i9cOlh0>O880JPHX2BP>XpAPeW0BP08pjP3X02Pm71oOhGpQO8H42PfW0NO",
"?H1kOe7nYOn752Pmho=PoWpEOjWlYOfhk1QdG2gOo74JPmhpEMeG26PfWnUPCX06P5X22QhhnfO?Xn=N8XonO8HmYP;Xp=P1H0JPoGo5P<82oO;H0RP;81FP",
"k72VO>HmAPmWo=QZ8e=N8ijnP0HpjR0HANL?W3NN:XnfMlW5cPT7oUP1i0FPpW2gPUG1:PmWofO8XoYOhG0>P3X0ROmWoEPoh0NPlhoAPhG1_OpGn^N781ZO",
"0i5JK1HljO=X0BO9XnUPp7mbOkWnMO4ipjOkho1P>Xo5Q0i06PiWlbOgh5gO5H1:PaWm5QmhoQPWh0JP1Ho^O6H42P3XpAP@X0kO18mIO082_NBH0RO;8pQP",
"d7kMOJi2ZOmGoQOgWp^P681VPhG4oO8H2cN5Xl=P0i1gO7H1RPjG0RO080VOAH0BPmWpAPnh02Pk71NO1HpMO581>OpW2ZO]W7RO<i1oOjhnbNlGp9PmWnAP",
"jGlMOBionN=HmjP6H1cN>i7gO]7oYPpG2cP<80>PiGpEPi7p=P3H0ZP4i32PmWoIPmGpQPfG2VO6HpAPL79_PQG5ZO7i1cOZWk9SLhljOTG3JN=i0NPkG3NN",
"OG8oP7XmEQ;HnYO58pjO4Ho^O;io^O<i2>Oi702Ph71kP1inMP1X12PmGoEP8XojO:i0JQIHnUO^74NP585RO`hnbOnG2:OgGo9PiW4BPpW0ZPCi1JPlh1oO",
"8XobO5X2ZOm71:PpGn1P68o=P2i0:P;H2>P18pEP3i1VO1inEP@81BP^h6BO2H3kO:83ZOi726P9ip9Qm7onP582>P;XoIPG81FP<Xo^OC82>PlW3:PpGoMP",
":HnfOoGp1PpW1_P5X1JPiG3kOpG5_P0ioAP:X1cOnhnbP^h5:QphnEQ^706QiG4kOMi1ZNpG52PaG2NO<H46Pe72RP2X02Ph736O<81cO28pIOn71BP;ipUO",
"1H0JO2H1kOj7oIOnW06OlhnAP8HjEP;8aIRT81JP;HjEOCIn=O3Xp1Q3X0kO?81RQoWoYOgW1JP<i2BPdW0NO08oEP08p=PcG1:PlGoQO0HpAO;H26P<8onO",
"iGoMP<83NP38pjS2H=2Qg70gQN8oQObGmYNOX2VP?X0gP4Ho9Q>XmAQ9XoQPgGo1P2X1FP7i1oO0X1ZOJX0kODHpYO582oO78oIP781oO6Hm5P2iobOoG3RO",
"BXo^Oghp=N@H3_QZh4NQlW4ZPRH3NP38mAP:HnYO4X2RP581gO7X3BPohpjOm7oIQmhlEPnWpjO6X26PmW4NP8X1BPoG2RP<80FP5H1oO4XpYO@X22OTWpEO",
"5X9:M?he5O@8mIOjG1kQp7m9O681kO=XmINohpjNmWnAP@Xo5P1imAP6X06P;816P58pAP:83NO0ipMO6i12Ol7p9PhW0FN8ip=QC83NOcWm5OL78gP3HmIQ",
"080gO>i0>Pl7p=P3H1:P?8pjO0i0oP=81oOkW0FP<H06Ql702Q98oUO:8ojOnGnIOiWpQPlhp^OmWnIPJHlfOfh0cLQGobOhW3oNmhoAR1io^Og70BPf75oN",
"^h0oOm7oQOk7lEP5X0VOn70cPfG0VP:X22Pg71cO`WmQPlhofN3XpQO4i02P`hoQOg746O9HknN]W6JP0XmAPp7pQP<XmYOgGoUOoGpEPiWnUPfWo9O6X0VP",
"1ipYPmG1JPchn^P<XoUPmW2gOi7mfP3X0cOoG2JP5HnIP`hofN6i0>N9X1FMM7<cODW1oO4i2FQdXpQP9802P1inMP0Hp^PmW5VOnGlUOWGpfOpG26P0HojO",
"=X2kNl73FP7im1O4H0JPph2JP5in9P48pIOgh0BP=H5gPgh3cOE84FO<8pMP:X02O<H0cO`7p^OmW0>Q8HpjPo73:Peh3kP6HpAOlho9Pp7ofOmhpbOlhp^N",
"2i2RP880>Oj73:Pkh0:OkG0kN987BP1Hp1QpG0_Qmho1OSh6VQnGe1P0Xn^Qoh0FPjhpQPp7mMP:XpEO=HofOoh1JO6H1gO082oO4H1kOiWonOg716O3X02Q",
"gh22PlW0_Ogho1P=ik5PFH1>OfGn5RFX12OkGl9OlhlUOphibQfh4gOeG3oPa77FPiGp^P680:Phhn5P8X0RP0io1P3X0:PgWoUP1X1cOdGpIP8H1VOn7p=P",
"cW6kN8i1:Qo7mAREHd^Oehm1QXWnnPphpYP`W1ZO2X0NP:HnbP1ipjO:X1ZOlhp9PnGpMP0i0RO;i2BPc73:Pkh0NO1HoIPkh0NP6HoQPpWnEQFip=OcW22R",
"1i=gN`hoQO18kfPmG1VPa7o1P:ioYOpWlfP58nAPA8n=P=X1JO3i3RPlG1>OhWoAP3ip^PfW0ZOnG0ZO<im=PpW0NP7i3BOFHoIQ@i3VP2806R28jMObh0kO",
"7X4gOdGoAO1ipEP;i1cO6in9O8H2JPi70kO2i0NPCin1OgW06P3ionOp70>P8XpEPcGn9P;XoMPpGoIP;inMNmWo9P@8p=P=X0VSShi^N@ipbP7XhEOj71VO",
"2H0ZOBHpnN0H3ZPpGpYOj72_OmW0>P08oAPk72_OnhonP5X2>O:iljO`71cO5X1kOjhjYP?8n5P1Hn^RHH7:S]Wo5N_X1cO4i1ZP4HoIPlW4ZPfhk=PGi0cP",
"181_PfW0gOph0:PbW1NOnW4:Pkhp5P18ojOnWpMOl70cP1ioYO480gQbGnfN6infMJimQQ3X6oN4i1JQ9iibO1X7>Pm70NP1ip^P=i0JO7i0ZP3H4oOnG3_O",
"kWpIOe7pAP3H0VOo73_OMX1RPkhpUO5Xp1P5XojOZGm=O8X2cNnWm1Qj71:R>H5BOf7oUOfGpMNn72_N582VO:H2NO0i0oNmWpAOcWp^OoWpEPjho9OjW0BP",
"jW2RPj71JP0806PmWo9O1H0oO2i5VP2i7_O]h0cO3806P@7n5Q?ipIP3Hp=Pc74RPGHn^OeGpEP:HpUNjWonO28oUP5H0cO3Ho1P88nEO181oO?80>Pj7pMP",
":Ho9Pl73>O4i1VQJik^Nj7nMOJH1kNb7eEOdX0oN482:P2i2ZO:H2kQbhiYP:H1JPj71ZP<X1NP0i0>O>X0oO1X1NPfhn^Pp7p5P1XoAP080>P3X2VP6X02O",
"48p1O_7knMmWiEO<81kQfhp5RZhn1P3ip^PoWp^OoGpYP2ioIP8H0oO2in9P?HpAO_7n9Q6XojN:i1NP18n1P48p5QnW1ROp706Op72NPo7lbQGXlUQhGiUQ",
"GH12N<i4>O0X3FP@i0gO^W32P2XnMPmW1VNc70cOphm1PpG1FO5XoQOeG16Pph2:P181ZOlG3FO8i0RO5inMO0ip^O1i0kP>IfIO`UOcM?X[cR4hn=NOh5VQ",
"7XnIP2XoEP5Xp1PQHlEPpGoQP>81NPpG2gPpWp=Pc72cO<86>Q?Ho^Okh0JOlh0ZPhhp=Pi71:P9innOU80NNi6bAUg7n1UaH7_QlG0ZRNioIQ9X26OgWm9P",
"mG3gP083BPJG2JP0i2cP180oNaG4cOA82ZOCi12P4i0NNfh12P084ZOhG0gOmW0VP7X12NmhdEN1H0>PWi4VQ6i0FPVH0kO2XoUOl716OnG1ZPFi1:Q=HoEP",
"jW02QfWpMP:X1JO881FO48p9P;X12P0inEPf7nfOmhpYOph3BP?io5P2h32P<i_nP@8ljM>ijAPpG1cNmWnIP282:Ofho9P0H0BP=X0oP5HofPoG0cO580oO",
"?X2:P0H02O_h3gO6ip1P:i1VPcGpEP:H06PaWp9O9HcYRV8<FGOH7gJbF0gL;XpYMF7p9O:H1_PoW1kOk7pAP380cO;H0FPf7o=O3ioUOh72kOhG1JOoWojO",
"nW0JPgW0ZO3XojOg72BP_7o=Pa7n9O1HCNUG5=VReUdfOKWo1OQgg^OpG4gOfGp1Q8ioAP:8m1P5i5>PfW4ZOnho9Pkho9O1H0NOoWonOoW06P8XpnO3imMO",
"nh1>Pk7oMOnGojPnGSbO5GafQW75_J3ibMNiV2VMj77JPHXp^PjG2ZPmW1cP=ioIP2ipjO9H0oOfGoAP<HnbOnW0>P080ZO9H06O3H0kO<i2oO4826P2X1VO",
"8H4oOSGiEPhW`=QdW16Ol7kYP5HoQOA83JNaGmjOI832PpWk=Pk74RP3i1BP;i1kOnWojO0ipEP2H0kOkG2ROlWpQP0836O=802PhWpbPl75kQhWkIM2X5JK",
"C8oAPlWoYN8H3FOT7pjOZhm1P^75JPiW0gP;XmfO1ipUN18oIP<H12P`h0ZO480BP8HpfP=HnAO5812Ok7oYP8i1JOjhpbPXipQNHWgUR>G2cOK85VOdWpnP",
"k7m9P6Xo=PhGoEP4H5VOUWonO:H2NPk7pbP;X0BP:XmbOmWo5P<X1:PpWoIOoW0JPph4gO8X0NO6X0cOCX2kO^7d^JCia=QDh5BR[GnbP<80NOnWpjO7ioUO",
";80gPY7lMPNi1BP3H2>PiW06Pih0VO<Xp=PeG2RP4H0gOih2:OpG2JP1X0gO=X0gOh75oOnWp9MgWo9OYhnfP;Xn9PLi3ZQeh2>Ohh0cOjWo9P_7oQO7ioQQ",
"AHo9OpG4kO^hnnO3ip9P0i2>P9H2kO3ipfOB81:P0Xp5O9io1P<HmjPn70ZOoG0ZPjh4kS=XpYOk752PfGp9P4ip^OoG0_O1XlEPoG2_N;iojO582VO>i2RP",
"3i1:PnW02P98oMP2XojOoGmfOe716P0H3NP:XoMOjWoUN1H16P0H2>OHi3_PdWm^OhGknOn716PfhjMO483VPfhoAP;iojOmh1NOn70VPh70ROmG2oPn72>P",
"2H3ZOphn=OkhoIP3X0NOoh2_Oh75NQdGefNk7lAP3H1RPNHlEN0imQO882NO4infOnG5oO4HkMP78nAO4H1JO3il^PmG0ZPiW1FP282cOoW1VQ6HoIPkW0oO",
"m71ROk71NPhhoMP6iibMGGlUNmh56N1852OSWkYO5Xk=P:HpAPfWmnO8XofPjhpYOc71FO`71VO482:P9X0BP4i06Pm71kOBXn9PmWpYPhWpnO6XpAPphpfO",
"E80kMBhc^N_Gn^RQhmARB7iEN^G02NiG5RQ5XlAP1i1FO=X3_Pp74gOp7l5P9Ho1QfG2ZN@in^PnG0kPiWpfO:XnAP4ilEP5X0ZPpGo=Poh0ZO`hd1L;io1P",
"eXo5Pgic1MkGmMO:Xk1P^74FOBionOeGo=P1H5gNh71JOp7nnOnW2:Pph1RP9i2kO1X2VOnGoMPn70oOoGm^Obh0RP280:Q3XonOUG7RQQ7@_SBi6kJ`i3oU",
"4Hm=O`h1NP[GoIOn7pfN=X1NNg7ofO580JPfhp5O5Xo9PoW2_P2H1JPe7oIP38pEO8XpIO2ip^On72FPnGo5Q5i2cOoW0oO1H3:P884gOaGnjO=im^Pah3:P",
"_GoYP6ionO3i1VO8H1_Po7pbP0Ho^OmG42P5H0>PCH0>PoWnnOa72VPbW1_O5H2BPg742P0HpfPlhp=Pf7p1QnG1>Q68pMOkhnnOdho^PkWpIPnh1gO3H06P",
"3X3kOD836Pjh1_OZh0ZO;i1:P:inUO@82cP2XpEPn7oAP2XpQOi73cP:i0BODXnfO78n^OAioIOaG3cOlh02P@H0kO1injP=inMOe71:PkW2RP6in^O5il9O",
"kG0:P5846P:H0ROk70>PphnbPm71>PnW1NPoWo1P983:PhG2FO9H3JP9i3oOeGkMPdh02O3X0BOC83_N4X2BOaWpbPcGpEP=XobOj712Qp70oOoh0>O282BP",
"6XnbO7Xn^O4Hp9O6H0JOkG12PoW1FQSWoUPhW1BPI8iMP6XfEM7Hn5OoG1oOh70gPo72cO<ipEP68p^O5X0ZP2H1oOoG2ZO[7nYOp7p^OmhnbO5X0JP:83gO",
"fGpIP2H22P<8pQP98mYOjGnEQ`G1>N>im1O087BPbG5kPlW2oOdh2VPc7m^PoWofOdho5O78onO6X22P3i0VPiW0_OnhobP4H1JP3X0JPiW1>OlGpjO>XpYO",
"5Xo1PihpnNkWonO1X06P4i1FO285_OjGpYOcW1RPm71FP^GoQP581FP1i1VP682kO<Xo9Og70_P881FOih0VP2XnMPhh02Pm7pEPiW2VQ8XpjO1ip9PehoYO",
"m712PkG0JP2X0BP0H1NP083cOf72JO5i0RN4io1O681FPiWpnO6HpAPpGoUOp7oMPlhofOpGj5Ofh2kO9X42PhW26OhGn1PoW06P8HoUO8Xo9P2io9P680kO",
"1H2VPmh1gO1X3>O>inMN2HpbOBi1kOmGmbOoh0FP;ip^Plhn1P3H3BP1XpbOmGnYO5X0oOAi2cO6iobO2Xo=P482cOo72_O6X1kO3i1>Pnh0RNWG0:P0i1_O",
"A81:O1i2ROhh3_Pm7obO980cO48oAP4inAP2X0FPih0NO1X22P582FO8ipjOfhojO7H0oO480JPn7pfO0Hp5Pph0NP4XofOYWmfOjWnMO183NOh7m5Plh06Q",
"p7oIP9816P9H1VOph1cOd72cNb7mYOiGpbPh71NO0832PpWoMP381ZO881JP3HpjO<8pMOnW0NP0iojOfGkUPnWpbO681NQ1XofN6ipYP8X36Qnh2>O4X0RO",
"jGpfOjG1VO082gPgh0>Pj722P2X0:O:XpnO2ipQO8ip1P8i2>NdWnIPpG3_Op7p^On722P@8oIOFHmAOGXpAP<i4BPpW0JPmho9Phhp1P5HonO3XofOjW1oO",
"oWpnOlh1_O:Xm9PfGoUP682ZP;XlQQ0in9O2io5QA81FN=XpQOTW02Pb71:P2HoUP9H3_OFin5P582kO@X2>P1X2NP:i2FP1i0oOnW1NO=HnUO0Hm^Oph06P",
"^W2cPmW1gOohnQO980_O`70gP:i0>Pg71kOmWlYP58ojO9X1cO78p5PiGmnO2H0ZOkG0NPgG0VOihlIP<81ZO1X12P6i0_O0H2>P281cN?XoYO2HnfP>HoEO",
"2H02P08n=O<X32P3802PpW0VO3i3oMbW3>Oi75cP7H2VP7HnnP<HpUPkWp=OkGp9P1XpjPl7p=P<iojO6806PnW1cP3Hp=Oi736P:i2kOlG6VO0X6_PbGpEP",
"28nMPfG1cPmWo5Q;i0VP8H2VO5H12Pd73>Plh0oO5HmbO;inEPnh0:P28kQO8XoIP7H22PoG1JPmh1ZO5ioYO681gP08pbO@80_N0Xp1P4H5NM4i1kPbGpbO",
"5Xn^OiG1oPCH0gPg7pbO2XpQPlW22P7i0gPf716P88pbOpG0NOph0FO3X02Pn70kO@i4RPnWoAPhWp1P:X22PfW06P3H1JQ0i0:P4Hl5Pe71kN[W0cP0H1kO",
"Hin1P4i06O3XobO3X4FOCi1RO1i0:O:H1>Ph7pbN6io9PiGoQOnW0:P6io1P4X36On78RP0im1Q381NPF8ofOnG02O<HnIPihj1PeW1kPih3cO1io=OdW4NO",
"A816P;XpUP0XojPd7pfOphpEOnh1JPgW2JP4i4cO480>P<8o9P7i1JPnG4:P6Ho9P4X1gO3Hp9P8H0kP:8oEP:H0RP9Hp1OmG0>O;H0FQlG3FP0i2>Pj73kO",
"jho9P680oO0ioUPghobOj70ZP7ip5Pi70FP0i0VOnhmUPj70gO081RPeWpnOlW0BP7i1cOEipAP9H1JObW0:P180cOAinAQl7oAPd7p1P6H1FO1H1FPph0>Q",
"fGo1Pm7oQO]W0>P38p1Omh2RP78pfOE8pEP1i0NP6im1P:83FP28p=P6H22Q8imAPf7kEQ5X1NP]G2oOpWn^P1Hp=Q5iobOl72_OiW3RP1X2:P1XpUP3826P",
"eG1>P7XoQPb7pfO285oO:82NP7H1NPph26Q6H0JObW26P2X2oOk7l5O:84>Q0HlYP=80NO0XpQP0i0>P8XnMP08mIO082FP=ipMP880BP78mAOjh0oO3i2oO",
"5io9OlWpAP281>Pk70gP`h0BPCi1BOlG1JP9X06PL70:P6H02P@836P781RP2ipbO6HoMPpWl^P1ioEP0HmQO:ionPnhpMP9X0oO2HpfOjG2BOh70oOoG0>P",
"8io5P>8o9P1i0_Ph7pEP8i32PpGi1P1i32Pph2oP3H0JP<XnbOnh0_O:H0VP:82ROn7p=Ohh2:PBim9P1HpEPkhpfO;X0cPlhnAP081BP6ip5P283>P7H0gO",
"5Xp5N;i2BP7X1oN18pUOc70oOKilIPmWp=PlW1oOkh1gOpW0cO5X02Q2XpMPn7p^P2Ho1P4Xp=PoGpMP=io^Okh0>P2X1NPnW0:P0i26PphpQPbh3>P281cO",
"BX0>Op73:Pbh3RO=ipbO882VO;HobO38obOk72RO:iofO5H2NOiW0cO1i1RO1X0VOc72oOpG0cO0X1oO3H1kOohojOmGp=P2i1gOmG1:P0Ho9PaGo9P4Xp1P",
"38o5P3XoYOlG1gOjWoMP7inMOnh1VPpGoYO<HnIP:Xp^P8H0oN3H2NQ780JOpGpIP3H0JP2ip9P5ipMOjW3gO=i0>Po70:P3HnAQ5XoQPiGp1P9X2gOgh3RO",
"nh1ZP@8pnOahn1Pi73JPf71oO4io^O88pfOfG2gO>82NQ0X1ZO7H1kOmh1NP9806Pl7oQP2ilEO?H06P5in1P`ho9Pg7p9P480gNn70gOhhp1PhhojOgGoIP",
"nW0oOpW2cO2H3:PkhnbO9Hp1P0HmYO28n5QhG4NPhGkAP<X0:P5XpbOph0NO1i4RO7X1RQ<H4BPah26O3ip^P6X1gO:H1_N=H02O;8p^P8XnfP78ofO3XoMP",
"fW1NP0H1>PihpIO48pUO:ifEQ:XjYO1X3VPnW3kNjG1:P:ip9OpGlAP4H1NP18pfO88ofO3XpUP7H1ROkG2cP080BO5i2gO:H0JO:H0BPmW1BP0802P38oAO",
"f75:QkG1BP@Xn9NeGo5PEip^Pi72ZOj7mYOkhn9P=812Pj71NPkh0>Ph72oO3X0ZP080:Peh0BP^WojP5XpQPo7p5Pn736O6X02P48pAPBi1oO080JOo72VO",
"3H0kOn70ROh70oO28o=Pdh0>P5XobOm70FO?imQOhh2:QjW06Q4XpjNp71BPf7o1PoW0kO3XpAP7H2VPcGoMPn72JO=XpEP080:PnWpIPkG12P3ipnO38pnO",
"mW1oOmW3cOfhpYP4XpfO88n9PHH2JP58pUPihp9PfW1kOh7pnO3ipAPm70>P3HpjO181VPb7n^O:8oQP1802P481oO3ipEP0802P0ip9PnG1:QSH4:O^G3JP",
"7iobN2X4JOjh1ZP5X2>Pl7nYPo70:Pjhn1Qfh0ROnWpQP4inYO08p1P=XoMP:81gOe70oOnG1RPl70BP1X0JPl70NP181FP;ipAOmG1JO6XoUP5H1BP4X3kP",
"6XpbOlhpAP:ipIO`72oO3H0_P2H26PBX1oOfW4oOmW2VP@ip^O7Xo9P1H06P1H0>Pp7pnO3Hp1P280oO<il9Q8ikIPah1_Ob7jbP2Xn5O@8obOgGn=P>XpjO",
"8i1cOk7p9PoWp5PmW2oN<81NO6i0kO881_P`hoMOpW0oO3H0kOoh0kOjhpnO080gOpW36PkhpfP4H3VP98m=OjhnYP:846P3812Plhp5Po71BOkWp9Pc72FP",
"nGp=P7X02P0X06Q5HnIPl71FO:802P0802P0802P0802P0802P080VPf7njO5i1NOkW0:P?HnUOph0BP0i1_O5i2:P8HlMP2Xn5P88pjObW1_OpG0cP8i0FP",
"pG0>PoGlbOB82_O2806P6Hp1OnGknOjW02P0XmbOoG3kObG0VP:8pMPmG12Pph1:Q=80kN;io^OlWo5P0XnMPn712Plh06P=i2>P782>P8io=P9Xo5P4HnQP",
"mW02P380VPiW0ZO0ip1P080ZO0X1:O=8nAO5HnfOih4:PohpbOk7p^PihpMPeW1cPlh0ZO3X1>PcG36Q0X2VOd70NPBX0FP2H0kOpW16O2H46Pn736PcGojO",
"680:P1H0kO3XoMP;infP<H3ZOhh1BP;Xm9P3H1gPohmEP<81JP4inEP`W4>Pf72RO3H2oO1i1FPhG1>Pj7p^OmGp^O0XobPk7ofO380RQ8Hn5Pb756PmWm^O",
"dWnUOfW0RQd72BQh71>PiG7BP38n9Pk72cO5X0ZOkWnYO4X0ZP2H1NOjG1RObhpAPhG0ZPg7oIP2Ho5P6io^Om7o9Q@80NP0il5QlG2FP6XpEOpGo=P1im=P",
"oh22P0ipfQ6HlIPnW0cO0XpfOAX1oOlhp5PpW0VOlG0ZO8ip^O<Xo=On71:P68p=Pi70_N08oUOH8pjO;80ZO7HnEP4H1>O88nnN@i4oO3inQPf7n5Po71_N",
"p7o=OkGpjOlhnbO6i1VO2ilbO4XpMO:80BPp70FP8HpAPoG36P0infOkG0oOl79ROnW42PmhpnOg7lbNhGnUOlh2kPmWo^OjWnMPdhmQP98pnOo7pMPiGpIP",
"8XlAPmW0oOBHp1P:i12Qe7pAPc71gOn70kP5i0JP4Ho=P1H3ZQoG3oP38o1PjWijP^H26PnG2gP<in=Qnh3kOhhofN9i7BPjGpAP=io5Phh2ROjGpUPmhofO",
"]7nMO9XpnOpW0kO08n9P:i2oOpG02P7XpQPph0ROl70VO38pUPl712Pnho^O3H1ZOj73FO7802O<Xn^P482NPkW1BOg71cPnh0:P7H0JP9HoMO8XpAP2i2FP",
"6H02P5iojP3io^O=i1JO18m9P78o^O4HmEP>H32P4Xj5Qhh0JPnhoAQ2i0JO4ipAP181FPeGmbOoWn=Phh1>P?83gO98pEPp7ojO681BP58pUPpWpAPoh2kO",
"oG8NPnGp=Plh1ZO]G26O7i3JQpGn9OoG2kO68p=P;H16P5H7:PkG0VO3HpUOnh0JO280ZP[hn=PgW0:P?X2FPphoYO6i1gP681NO8Xp=Pe70VQD83>OC8nbP",
"gGn^PjhofPNinAO_G0>Pj71NO9H1cP9ipMO1HlEP28o9O2H02OlGpfO?X0>O=Xo1P2i0cO5i3oOl7pQPoG0:PlGpQP2H0VPKX9BQYG6:OCHmAS>inbO8X6JO",
"n7l=QGXn=Pl75kO@H2VPhW02NmW06PlW2_PGXp^OnG2JPoWpEP282NPkhojOdW0cO7XmfO281_OlGmMOp732RBHmfRiW4:PIH3ZPghnAQohoAO=86VO6i2VQ",
"=83ROeh3gO083BOhWp9P0HlnO486RP6i1RO2HofOeW1FP0ioIPhh0ZOoWpnP2i1VPlG0cMeGo=QVHmnNJi6oNjG02P4X:kO9H0ZQ`WlQP3H3gPHHp1O68m5P",
"cGpIObhpAPc70>P3X1oOmWpIO680>Po70oO1XoUP<ionO68oAPm7o^O1Hn5Po7o5P0Xo5P081VPphoEP6i1JO3X1kOphpMOeGoYP7HoEPjG2VOmWmAP7ipUP",
"kWnfO881FP5io5P?HnIPmWpIO0836P5XnYPlWnYPhh3cO;8p^OoWpIOmW02P?8pYO4H1FP78p=P08pfOaWlYOf70RO78n9PkGn^O9ipnOoWoUO0H0_Pfh1VO",
"pG02P5i0kO2Hp9P7XnYO7ipYO7XmEQDX3NOoGo^OeG2FPi72gOkG0FP9X3BP0XmjOkhoIOlG2RO1XpEP;XnbNn716P2ikUO7i0oO1Xm1O0i2ZOn7oMOihojP",
"lh0BP?X3kO;X0BP8i0BPkhonNehmEP=Xl5P2ip9P381_O180NOnG1gNpG1oOXGp1PjWp9PnW1gOgW26OpW0oOahojOj706PpWojO`hnbP6i0JPoW2kP4X02P",
"@80oOc7pAOhhmMOoh4gO0i1kO683cOmGojO081NPD80:Q6Xn^Oehl5Ph70_O5HoUOe702P4XnIP3H0oOfhnYO6XnfOeh3VOiGpAPlh0>PhG3JP9il5Ro73JO",
"0X4>P4HkYO6il1Q:il=PWG2>P3XpUO8X1VOhWpQP1X2JO08o5P7XlUOgh3ZP3X1:P3HnjOeG1oOeho=Q3io9PcW0gOkW1ZPm70_O6XlIOnGnfP8X06PpGnMO",
"ph0kNE836PgW3ZP1ip=Oh7pIPjh36P0X3FO1Ho=P08oAP4ipAOi7pUO9Hp^OfG32P=H3JP9i2>P7Hl^P2H1ZOd73NOpW06P682BPhh02O^GpEP0H0_O2ioEP",
"bhoIO5i0RO:HpbOo74gOohojOn7o1PeG1gO5H3cO0HpMP4H06Q?i3>PmG16P1H2_PpWp=PoGnjOmWojO4802P?H0oP88lUP9Hp=Pih0>P8HmYPo7mYOhG1>P",
"183>P^G2kO58oQOo7mjO3H1ZOlW3kO6H0kOfG0JPn70kO5i1>P;8pnN`GmMP18oQN_74RObhjMP9H2oOiWoMPk70JP485cO8i26P>HpnPc73_O0i0>Pn7p5P",
"0in=OoW2RO8HpYPiG1_OoWnAPphnAOoGnIP4H1ZOAiiQP0H0FPp706PaGo1Pkhp5Q4Xn=OTW2BONi0>P1H3_PphoEO28nQP<81oNnh0_O1X0:P5in^Onhn=P",
"fhojO281:PnWnAPhW0FP_W1kO4i1BQ78pMOiG3BO>X:FP2Hp1P<XjMO8H2cOk7pnOjhp=Q[hn9Q5i1ZOiW0kOo702PaGp^P4X0ROpG2gOahpMO1H46P8inYP",
"0iobO=XojO^W16P3ipnNjGpMOYW5NN[7mMO_7oIO8i0ZOjGp9O`hm5Q1HpUOkhmjNh75VP<ipUPkhpjOoh0kN4H1cO681oODHpAO1H2oOlG1ROe71gO5X0oO",
"1H7ROeWl=PUWcjR]WkAOnhgbO581oOa7p5PaWlYO0ipAOg7o9O5H06PoWofO4H2FPnGp=PoGobOch0>PkW0oOpG0>O@ipUPoh06O984BP480kOoWnIN6XljK",
"OXmnNVhn5OY74RO`hk5QlWn5O2H1ROUi0>PbGn5Pp73ROC8lAPfG0>P4H0FP6HpUO`h1_P@Xp9PnG1cO5Xo5Q1ionOkGp1PlGpAONWoQObV82PjG62OaWo^Q",
"6Hp9PEioEPXh3ZPXG6_Nlhg5PSXo1P`71gOoh0NO3XpfNpG1VPoG1VPkGnMO283>P8X1FOkG2>P:X2gON8i^O`WdbPdXfYPd71RQfWn9QNH1gO:X3FOkhjfQ",
"l7onP3X1>OlG62PeWoEP<H3oOoW0cOgWp9Q:i3BPm7ljP4ipfN9HoIQ3i0FO6X1>PcG<NMcWmYOVHFRNAIWcSS7mUOTYLFObGobPh71JPKiiYOBi0cNb70ZP",
"gWoEPmhnbPhGo1P5HpjObG5kOjh2VOcGpUO380FO7X1gP6X4ZOiG12P0802P0802P0802P0802P0802PlGl5P9H2FP`Gp1PEHoUPnhmIP@XoEOo70gOpGp5P",
"ph2JO0X0oO4H1_O8H16P9iofO7XobO08pnO38pQP0802P0802P0802P0802P0802P0H0oP780RP5H1BOjh2:Q0ip^O6i0_O1XoIP8Ho^O2H2_O0Xp1P2Ho9P",
"6X1oO3i0cOmGmYOhW2JO3X2oOn702P0802P0802P0802P0802P080RN7H4gOVWk=Q281FP?i2gO3Hp^Oph0NP4i3oOcG0cO5H0kO1iobOihn1Po71gOd74JO",
"5iofPnGpUO8in1P0802P0802P0802P0802P0802PDX3JOd7pfO583JP283ZNa7n1P8i4>OpG0VP0HlYP5X0_O5XpEPe7pnO8XpAP4XpQO5i3kO:8pMO282ZO",
"0802P0802P0802P0802P0802P0ipIO5X2ZP7H0BOfGpUN681RP6H2FPo712Pghp^O4XnbPp7ofO[W2RPA8pEOmGpnO=HpfO1Xo1P3i1gPd702P0802P0802P",
"0802P0802P080_O88pfOhWm=OpG0>O8ikjO8XnIOpW02O482VOlhnfO983:O080VPj71VOlhpYOlhpbO281FP:i0gOihp1P0802P0802P0802P0802P0802P",
"=812Q480kN<ip^O1ioAPbh2:P080>Pmh0FPah1JOih1oO580JP1XpQPlGnUOnh3BO;82JP6i1>P3io^P0802P0802P0802P0802P0802P0HnfOnh0gO9ioMO",
"Hi4gP284_O381JPo72kO>XpAP7i0VO1X0>Pb70kO8HpQPeG0VO<imnOoG1kO5X26P8802P0802P0802P0802P0802P0806PcGlIPihpQP0X2oPD8pnOpG1_P",
"nWp9PAi2:PehmEPnG2_O0HnbPd7nUP2XoMO38nMP9X0oOkW2oOf702P0802P0802P0802P0802P0802P=i1FPCH0cP0H2cOnG1BP1806O681kOo7pfO3X3VP",
"3ioYP1i06P3i3cOlhlfPnW2JO:in5O1Hp1O1H3_O0802P0802P0802P0802P0802P0H4NP3H4:Ok70JP:Xl^O080ZOc7onOgW2>PkG0BPnh1:P<H2RO2806P",
"kGp1P0HpfO0X16P4ipYO181VPp702P0802P0802P0802P0802P0806P;81FPoGpfP8X0oOWWnMOoW3ZPnhoUPo70VOfW1RO7H1FPf71VP5i7JP4io5OcW1gO",
"7816P@ip=PpGn^O<H0kOaGm5Ql7f1L3Xp^N58o1N6H0RP2X2JP@82JP4i0BP483VPpGoIP3H0>Peh0BO:i1kOhhn1Pl74oNihnfOdW1BO9Xo^Ogh2FP7X0oO",
"mGmEOeG0kN9X16L:75gO1X4>ND72kOpWnUP_h2JOpW12O8Ho9Q983RP7Hp=P=8pEOjhp5OpG0oN3HlfOg73VOp70gOfW0ZP0i1FP183RP1H0_On746OWhfQO",
"l6[nP1Hp9Qm7`jP0X1RPnGpYOYG1FPn70JOL82>O=i06PmW1:Plh46P681:Pnh2RP08oAPpGpYPeG0cO3Ho9Ol70:P4i0kP3ip9Pl7jnLfGZ5KFX06P=82RK",
"BHp=P8XmEOi7lIQ<in1P8i9oO1X0NOAHpnOoG1VOmG1:Phho1P2Xp1P7iofNjW0RPo7p^P180FO1X1VP5inEPM8<kN777NKeG46PnG2:P3W0gP=H0BP?83FN",
"lW0NOihpEOoGpYP1XoYOnG4VO180NPlW0gOgWmIPoGo^P2H2_O[GmbO5ipQOnW1_O8XmER7i72Pn7iMS@XlEO2X16P3il9Pg73cOGHnAOaGnMP082_O08lEO",
"lWpfO2Hp5PhG16PkGp5Pe7ojO3Xn=P6ip^O7XoEPpG3cPp7p=PoW0FO2HnQO1Xm5PoWp9Rnh0ROoW0FPfGnAP28o5PmWnIO6i1ZOj7oUOm7mEOkG2BPlGpQP",
"38nnO7ilnOjWojO0HoIOoh2kP4ipUPmG1:P1i1cPp73:O8Hp^Nl7onNKi1VPm72:P<85ROihp^O380cOnh2oO98nnOkh3RO38oMO5i1:P88o1Pp7p=P5Hp9P",
"=in1PkW1kOoW0BPlh1_O?Xn5QpG4:P286JPQWobNV7:VP6HpYPj70FPkh0gOlh1:QahlAPiW2_OE85>Q1H0oNmG1oPm7p5P4866Q680>OnhpjOh7pEPiWpYP",
"4HpMP1ioAP08pAR_Wp^P?idUOeGd^TKXkfN;XmIO7X1FP7H1cOGHpQO2iknO086oO683:P@ip=P1XpjOih12P3X0kObW2VPo7oYO0XnAPg70:PpW0:P3X1FP",
"Uij9P7H:JLfW32K1X7JNiW9JPXGlMO8Xn5O<i7JQNX1:O28mjOlGlnO583RPpW4VOiWpIP_W0FP3X1:Ok70kOj7n1Pg7mfO6X1VO2Xn=Ph7p1R3X12P^WgMO",
"I7m=P183RPmh1:PF85oO5HonOpG0kNcW1ZO<i0_O6X0gO7XpUO5XmQOlGn1QfhonN9XpfO;80oO:X0cOiG2gO?8pfOnG0kO1i1BO4H2FO6H2RQjh1VOi7m^P",
"nWmUOihp5O2i1oPohpbO5iojOf7obOohn=PoGl1OfWpnO4H12QoW2NP0X16P181ZOlhmAP?83kN1H0JPjh0oOjW0BOgG02QGXo=Qb7nnN:816PDHoQO5X3ZO",
"^h1NPpWo9Pdh3oOnGmbN>H1gO7HpjOhhmfO882cN4ipjOl7njOp7mfN48pIPkW3NPo71FPiWpIPc70FP2i1ZOAihUOfG1_OlWonOo7pEOXGjUPoGo^O7HoUP",
"lG3BP9X36Ol71JOmG16PgW1gOlW12P08oMOlW1RO6i0kO=83cOoW1ZP8HoEO;8j=PoGljP583_Mi71:P6i2>PeGpQP<Ho^Q>XpQP_73BPoGpnOiG0:PiWpIO",
"oGoAPX71:P1inbPghnIOphonO<i0FPmG1_P^G3VO=80VO2i2:M2X1BN>80oO`70_O?ipYQ080NP8i0cOmW4oO:80gOgh4_Pg72:PjhpjOjG2_P8i2cO18nfN",
"0X32PpW2cO@X1JPnh4NP283cPmW0BQ1822PDGpfPSG46Pphp1P`WlnOFim5Q;80_OYG1cOcG3JOn7n=PkWo1Pnh1oO2i1NPoG0_O4HoQP2H2gOm74BP3i1FP",
"4in9PohoAPk71:P8H0VOnW0RPm7pMO3X02P4Hm5PkW1VObhkIP5Xm9QhWp5Pp71cOc7p9Pj7njO;81ZOo73FPi706PpW2ZPl70gOp70:PpWp9PchnQPgGoUO",
"481_Oj70RP0ioMPjGpIPdW0gO3H4JP=X12P2X0RPaGoUPgG1:QlG2kO2X2NO^Gn^O:8nQP0ipQO680oO7ip^PjG0ROo7n=Pm70gNo70oPpW0JPnhoQO7ionO",
"8imbO58n9Pmhp5PoGo5PnGnQP681:OoG2ZN3H1ZPkh2:Q2HpAOoW1ZO1HofPjhmbP5H0ZO6imfOo72BOpW1BPhGoYOhG0kO1inbOlW2kO483RNlG1:O1HpAP",
"8X2:PdG1FPpG1NPeG3_O8H1JP[WnbO;H0>P4H2gOEipnN38pbP4H2NPe7pAQ2XpfOn71oOj70_Ophp5P0X0cOo7p^P2X0:P68p1Pm706P7ipfP9XpAP7X0JO",
"<XofN2Hp=P7Hp1PhWm^O3X02OlG0BP0HpjO?H2_P38oUP0i16Qkh0oO8i1oOlh02QlG0cO0Xp1P681cO5i02P0802P4X1>OBH0>O1X0ZPpWljO58pIOB8pYP",
"j71kOc7pYOp70>PkG0RPeWpUPdG0kOh7pfP9Xn9PlG3:P5X32PnGonO1XmIPXG1>PjW5JPphoAO6i3kP=X4oP>H12PA83cO;i0_P1XoAO?ik^PkGnfPX72>P",
";Xp1P6X1oOmW0RO1HmIPfGpnOkhn=P381RPeG1:PT8oMQd762NHX0:MdG2oPAi0_OoW0>Oa72NPb7oYNk7ofPp71gP:i0RQnWp5OiG02Pih0VO@i5BP0iofO",
"jhnfO8H0NP0Ho=PjGobO:Hn^Ooh6JO@XlnQ_h5:P@W0RPCi1VPjWpUN2il=O2X06PiG2ZO:XofO984cPp72gOph2gPmG1cO5X2RO582RO1H3NP58mnOo7pMO",
"nh1_Oh70FOghnIQk72:OXimjP58dEP2X4:P2ioQOdG0RO;i1kPFHmIOfG2>P384ROgW0BPgGmMO0XpIO5H0ROihp5PlWpEPm72gP6i0RPn71ROlhp9P481FO",
"0Ho1OS8ofPehpMQAi0cOkh0_P184ROo7nfO0XkjOkWp=P78kYPn71:PihoYOnhn5PpW2gNhGnAOm70_O4Hp=O<H22PoG22P4Xn=PdW02PpG5NQ1X36PZG4BP",
"[hkAPa7nMPdG4_Obhn=Oh7mjO1XoMP6i2kO;i2FO0XlYO281JO5XnUOD84gO0X1NP6X2RO`h1>P^W0NOk7pfO8X22PlW0_QE826R:XlQQ2Hk=O5inbO:ijnP",
"_7j=Pohm5P`7oIP2X02P7H5RPoh1>Pnh1_NoGoQOkh5VOmh2BPkW2ZP58k^OnG0gO3Xo=P0Hp=O7Xm=PT88ZQZG4:N]H3ZMS73BN783>MCHmbNb7nAOAH0oN",
"2i2ROeh4oO3in=Q2X6VPpW12P38mMP>H0BPAXlYOkG02O<8pnOpG12Pp7ojOeGmEP3H1BObWm5P9806P4HnnOEH0oO<81RP5i0oO080kP1H0>P`h1cO18pQO",
"482ROf71NO1Hp1P0in1PcW2:PpG1oOkhp=Pg71cMeGoMPph0>P8i1gOmhobP1XpjOpG0NO5HpANph1RP<H22P680gOkh2BOehlIP:X0ZP9i1_OlG1NOeWpYO",
"981cOiWm=P0XonOo7ofO1H0cOWWmEPkG0RP38pjP28nYOC816PmhpjOgW2BO]WpEP9H2:P4H5:PnhpjPoWlQO@XpfOHX1JOn7l=O=8o9PohoAPiWmIO8HnfO",
"1ioEPnG3:P2il5Poh0VN0XmjO6ipAOnh7NPlGn1PmWnnP`7kjO382BP6X0RP0imIOFH1gN880oOnh3ZP^WpjN7H0>P?i02P9X0NP881NP08pbOiGmUP8in^O",
"9HnYO2ipUP3H2BQAH0gNh7ojO1X0VNoW06O981ZO1XpUOhGp5Q6i0:O;H1VP880BPjWpIO@i1NPiGpQP5Hn=PjWljO4H06P9Xp5Po702PkhmfOcGnUPmGoEP",
"Di02PlhmMPm70BPbWpQP`G2FP0826P78o1Poh1:PpG2JP4Hj5P78pEPm732PnWo1PpW1oNaGmEO^h2BPo72_O1Xp5P983gOe70>OgW2BPfh3BPmWp9O08o1P",
"5i02P580RP7ip=P3i0RO3X0RP2X0FP38n=PoG06P0ioQP6X1VPo712Pg7p^N4ioQPpGpUOjhnnOiG0ZPo71RO6H2BPjW06P5HpUPeG0NO0X3NPp70_O5X3>P",
"3H0kOoG0_P082gP7H1RPnGp5Pmh0NP:ioMO1i0>P3HoEQ;Hl5O1Ho5QjG12Qmho=PlW0JOp702P=H0cO5HpjO3X0FO381gOeGpYO0i0gOoW06Poh2:PlGoUO",
"pWoYPn7ofO38mjOlG2_OoG0ZO9H0oO080cOB836P4H0gO68ojOY70BP@81oO?X2>On70_O1X0NPg71BPoh0kOmWpfOiGpMP88pjO580kOmhpIOdW4_OnGobO",
"ohm9P0HnUO9i26Poh0RO4H0kP68p^O5H2VPfh0oO;ipbO481RP4XpbOnGlbO3HnMP4i0FO380gO28o9P@H2VP9ipMPo7oYP5Xp9QEi0ROfG0kOiW12Pgh1kO",
"9io1P9ipfPp70cP<HpMP48pQO3XpjOpGpbO8HpfPmhnQN7H0BO>i2gORW0>Q6i0ZOpW16P;XlnOEioIOch2:Q8i0ZPm7pMP1HmQOfWofPmW0BO?XnbO6H2cO",
"=H16Q3ioMPn71kO1HpnO<H0VO3HpYNlgmbObW1kP:XpMPAHpQOY71>Qf7pjN=iljOj7o9P8HpbQ1H0kNn71cO0ipQOlh06Pohm=P;8pUOoh1cPjhnMPo71BP",
"j70ZO6H1_Od7nUO>80ZO1H0VPhG0BP0Xo1P0H3oP?8o1Po71VOgG0gOo7oQOfh2ROiGpYPmhobOk7pAOn712Pm72:PdGn9P3X0oO;82JOAi12O8Xn5OfhpUP",
"3Xp5P2X1BOmhpbO1HojO0ip^OnhoQQ1H0VO?8oYO880JPlhl5OCH3cOpG1>PehoUOoGoUOgh0BPlGpfOmG0BP4H2_OpG1VO6i3>OpW0:P;81oO0836Pg7pEP",
"l70_OoGpUO`7oEP2ipQO>X6gOfGl^P9H1BPlGn5P0H0VOmh0BPp702OjW12P1i0JQe73oO0ipjO0XpUOiWojO38n1QjWo=PpG02P0iknO4H02P?X16PfhkfO",
"4i5BOdhp9PiWlfOZ7lfP<X0NOfhmMO5H0kOfWpEPgWnbO4Xp=P781oOe7oAOn70cPbGofP580BO680NO7ip1P081ZN9ipjOYG2oO1Xo5PnhoIPg7n9Pmh1kO",
"3ip^O1iojO78nQOo7njO4HobP;83RP6XpQO180kOoW0JP8XnnO2X2gO8HojO<X2gOjG0oO080:PgW0oOl7k9P8802PmGp=OA836PF82BPg70kP=8l5Q4Xn5P",
"i7p=P>8n5OkWoYO5HpMP^72cP1Hp^O_G26P@XmYOmhpQO0ipbP7X26P0802Poh1FPoW1kO0Xp1P0H0JPg7pUOnWjUO384kO5X0gPdW2kPmh0gO1ipAPmhpbO",
"5i1>P3ip9P5Xo^OmG0ZOn706O2i2ZOcW06PnW02P0802P0802P0802P0802P0802P081>P2XmIQ7H46P1H1>Ph7kbPkG1JPg72BOl73NP6X16P2io5OcGnAO",
"2i1ZO0Ho9P98oAOpG0gO181VO7ip=PpGoQN0X0BO<80ZOkG0gO9X0oP>X2RP684_O7HpMPn7nMP^W1RP?ipMOjG1cP8in9P68mnOk71NPfGpMP8X2FO180ZO",
"6X2gOmGpEO88p=PoGmbO38ojOjW0:P5806P;XoYO]74oP7X46P2X16P;H2ZOnGpEP0ipjOo70kNohoMOaGo9Pb72gO2H1>Pmhp1P<XpbO3HoYOmG2NP>X06P",
";H0kOmhm1OkG1oOp70_O082:PoGmAPn73gNh7pbO7X2JQ5X0kO98pAP3ioYO783RPBXnUOh72:P78oAPd7p5PpWp=P8HlQO8Xm9PihoMPohoIP1X3oOih5NP",
"ghonNo70cO3i22O:HoUPfh2BN2in1ODi0JOfWkUPo73kOph0oOf70:PeG16P4imEO=X1ROcG4NOmWpMOhho1Pl74gPnGoQO380_PPiofP58lnOehn1PpW1_O",
"fG4_Op7oMPlW2oOU736Pm7kEOkh32PpG12P1HpbO=8p1PphoIOn7oUPn70>PmGoUP5i0gOp7o5P=io^OgGo1P688NO<ip=O58p^O2ip9OpWobPfh1_P6X0NP",
"pWnEPC81gNiWl9PiWpUO:8oQO8HnfOjG0RP8X3oO0X1gP5XpIPj73JPdG0RP2X2BO580_Ophm5Ql70ROeW0JOn7p1Oghp1Q0Xm^P1Ho9Pn7kbO<X32Q^h0cO",
"082cPkGo=P1H0BP0ipEP;X0JO>X2oOn72gO7HoQPnh1oP4ipMOiW1oOh70ZOchlIOe7pnO580:PlhnjO5imfOpWoMPaWjfOb73ZPnGmUPS71ROjho5PpWpnO",
"0XpnOnGpYOp7o^O0H0cO3X02P^G02P1X0FP880:P0H02P080kOn70kO0802P0ipnOmWonPT72ZOBi0JO2X2cO6XlEP281cOohmbPl7o5Pg73VPiW1NO:i1BP",
"4i02PlhnQOfh3>Pn7pQOnhonOpW1RPl7knOiWpAP7H12PE80oOnGo^O>X0_OmhnIP6X3RPcGljP8X1cO0i0kO2802PjG2_NjW0FO5X0NOnW4RP3X1gOkWnEP",
"980:Poh12P5ioAPlGpYNoWnfO481>Pnh1kO1iofOnW1:Pgh0kO081VP48pnPdG2kO^W3FP081NP0Xp1PjWpEP381_OkWn^O88pIPah1VO8imEO;82NOmhoQO",
"7HnUOe70_OmW12P8ipIP^70cOphn=P[h3oO7Xo1PlW02PhG2gP4ilYOl70kOjW0FP5H2ZOcho1Pc70oOl7pbO<HnMP`GpfNf7pfOi72ZOiG1JPkho^OoGnMP",
"oG2kO88l5P4i06PpW1JP;8ojO184cP08mAP=XnjN<ioQO9i0VPn7o5OphoYPhG0FPpGpjO5i0:P2Ho1Pm74gO5XoMP1i0:QkWpQOo7pEO6HofOlG1:O0H06P",
"pGpIP0HpbPmWo^NKi1_PDH3gO1ipAP`G1kO;X2NOBXofP18nIP5H1RP4X1gN[7p5P[WpAOb72:PmGp=Peh2ROAi1:NhW4ZP_W2VO9812P_W3VQoGm9OhGoIP",
"Mi0FO78oMOb75:P682>Pe7o9PHX3gOk7nMOn7l9Pj7pbOghlQOjG1_OC80NP48oEP0X1VO1ip=P6i02P7inAP1H12PiW2_PjhpjO480BP6ioIP18nQO38onO",
"0XoMPm70oO6in^OdG36P7HoYO2HpAPmG0VOnWpMPAXpbO783kOfh1ZPfGoMPpG2ZO0i2FO3H2VO2H0VP5HoIO8H2gP3X2kO8H1_O6X1_Nh7nIPjWoAPmh0JO",
"?X0:P4X16P3XpUP5i0ROhGoAP;8pYO2ip5P0X0cO;ipEO78p5Qc70gP5H1cOi71gP:i1>O=H0:PjWpEPmh0RP3inEPDH1gO1HpbO8H0NPoWobPdh0FO9ioQP",
"khoIPmGmnO4i2_OiG1FP3ipYPmG0oOl762OIii9P9XpEPhGpIPOi1>QbWojO1XobO78n=Pm70BP1inIPk72VO7H26Pn70>P;8pjPohnQP3X1gO5HpbO685cP",
"mG0kO4X0BO383FOoWpIOWh5RM2i2:P;innO4i9VPjhkUO4Hn^Oi71ROp7oQOOH1kOpW02PlhmbO6i16OAi1:O08o1Q9816PmG0gPhW0_OphpMP1io1P2826P",
"DH36Pg73ZP6HpUP>in=QnWl5O7infN0i2gO88lEO6HmIOhhm=Q0XoIPnWpQPjWo^Ob7p9PohofP?H2gObW0gP2injO:H2>PaWmAPmG1ZO780NP3i0BO6HpUO",
"7XoQPoG4oOmh0oOkh2>On72_P<i12Plh2JP380kOph1ZPhGpjOh7nMP0ioEPehpjO3X0JP381_O=Xp5Pjh2FOph0:P1XnEO3H2FQkG3:Omh0ZP58k=OiWoEP",
"5XnbO6ipbN683NPpWn5O9H02P9ipIP4HoAPkGn=PkWnYO884VP1io=P`hpMP4H3RP2X2oO6X02P98pEP08n9PEHoUPcGpQPBX3FOhW0ROpG3JOphnIQ5ipAQ",
"2i0:Phhm=P4X2NPk7pIO28pjO@HnIO2XoYO881BPnhofO1HobO1i1BP7XoYO5XoUPoWnnP5ip=OlW02P4X1VP383JPhhnnNp7n^PCXnUO<Xo1Qj7nMOk70JP",
"j7o1PpG2ZO1i12P18o9P5XpIO280VPoG1cO3Ho=P580ROj7o9Ooh1NO;XmMOc72JPoG1cO980:O6XonOlGmYP;ipfO7X2cOH8nMPp766QC8njPpGpYOjG1ZO",
"180:PphpMPih1BO:8mYP1H02P1in1Pj71oO2X3>PEil1Pm71ZP^Gp^O8XpbPpG0kN08oYO9X3>P>H5kOjG02PC82_OpG7_Pj72_O38jUO6injO28o1P78pMO",
"]72:O4XofOB8n5Pgh16P68p5Pfh0kOjW5BPlG16P_hpEOAXlEPXGbMQkhlQO8XobO5imMQ6812QmG0kPc71JOk7nnO0XpfNohp1PiG12P:Hp=PoG2ZOnG1NP",
"hh0cPnW4oOo71ZOfWm=QpW0VO2Hl9PfW0kMKHjnL@XnnOlGpMQQhoQO6HnbOlW1NP2imbOn71RP3X02P:80ZO08pYO9Hn5ODHojO8HpbPp736P4ip=Pm72kO",
"jhjEO;ipAQUG1FOn7mjOTh7kOVh1:Pm7nQNJipQOPH1kNdWm^PkhojO7H0BPf70RP4802P2ipbPnGm^O58p9Pkh2RP=X1cPjh0FP3HnAP4H0gObGpjPF8l5Q",
"kG0oN2Xi5QFXjEP;iojO]G4cOYW1ZPlh1ZO:infNoWk=P2H0>PmhpjO8H2BOoh1:P0HoIOnW1kO=i2oOgWp^Pnho9PjG1>P>Xl1P5i6kNMHfIPnWnnO5H3cL",
"bW4ROnG1RO:Ho5P<imIO<HnEP88p5Pkh26Q380NP4Xo1OmGojO:85cO;i2NPiGpbOp7nEPb73oO68oUP3X4JRGi1oN:WobM^h2oO=in5PBG1ROoh2VPm7pjN",
"nh2FP9Hm=Q:84_O2XnYOn71kO3802P4in9P2XnEOlWo9P;ioEP1X3gOhG1:P281NO3802P0802P0802P0802P0802P080>P]WofP8Hp1OfG0RPfG4:Q^WnEQ",
"l71FP8X0:PpG1kOoG1kO6i3FP5ioQP6X1VPk7pAP1H02P08pMP7Xm1P0802P0802P0802P0802P0802P4Hm^OpWmEOmW16OoWoUO8im^PC8nnO0X1>Ppho9P",
"nh4NO1X0ROGHmEP2HoQO0H56P38oIP7ilbOoWnYO0802P0802P0802P0802P0802P08nAO58lUPlh4RP:81gNo70VPk7pIO4H06P08pbO0i0BPe7pjO0X02P",
"5iobP5802O2Hp9Pjh2JP2ip5Ph702P0802P0802P0802P0802P080BPjWnAQiWj1PjG32P=ipUNi712O>H06Ppho^OkW02O48onOnGpUO8i0ROpWonN<X02P",
"mhpjO:i16Pkh12P0802P0802P0802P0802P0802P]Wp5Pj71cPiWpAOdW2oOgW0RO9H1ZO7HpfO]G2cOl7p9O:X0RP4HpQPphn1P?H2>P28nIOk71ZPoh0:P",
"0802P0802P0802P0802P0802P0i2gPiG1_O2H2gO6816O0in5O3XofO48obQg70ROlGoMPfG1NPpWojO3i2FPeG2>P6X2gO0822P0i1:On702P0802P0802P",
"0802P0802P0806P`hofOhhpYOmh36Oe7pQOoWpMPfW4JP5i06PpWoYPnG2ZPoWp1OlG0JOp71ZPiGnEPnWo=P1H3FPnGp1P0802P0802P0802P0802P0802P",
"582NP0HoQPpWnIOU72:PlG0gNjhojN>XpAQ:i0kOg7ojOih02Qj72NO1HpnOb7p5Plh1:P3X1RODX1kO0802P0802P0802P0802P0802P0HpfP8HnEOhWk9O",
"8H1BPaWpIN=ipMOn71kO0X2kO1X2RO38p9P083RP382BPphp1Paho^PoGoAPjG0oOo702P0802P0802P0802P0802P080gOBX2ZO5HpUOjGonO5i4BO2ijjO",
"<X06P0HnYOoWoAPohojOk71gOnW1NPgG0FP;HpfO=H1oO:H0cOoG32P0802P0802P0802P0802P0802P2Xo1Poh0JO3HlbP2Xo5OGH4RP481oO;H0:Pnhp5O",
"=ipjOjG12P5i1gO0X4NO?HpEPjW02P7i1BOiW0JP0802P0802P0802P0802P0802P0X4kOV70VPC8pYOfG4kOAX0RO4H1kOmG1VP5iobOhhobOpWpjO3X2JP",
"8i0BO7iojOchp9P0ipQOp73>PiGCgGo2Y5FQ;e:@Alph[dE79BUJJGKH6nMROFf5K`IeIK6YonO9FhbSc81BLiWi5ROXk9RoV72QYH?6R<X8kLjHhAQ@87JT",
"BHnQPJH9gNiGmA[",
    };
    unsigned pos=0,acc=0,n=0;
    auto next=[&](){
        while(n<10){
            unsigned c=rows[pos/120][pos%120];++pos;
            acc|=(c-48-(c>92))<<n;n+=6;
        }
        int q=int(acc&((1u<<10)-1))-(1<<(10-1));
        acc>>=10;n-=10;
        return q*3.2966657161e-03f;
    };
    Net net={};
    for(auto& row:net.w)for(auto& v:row)v=next();
    for(auto& v:net.out)v=next();
    net.skip=next();return net;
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
    float x[32];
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
            float value=1,latent[width]={};
            if(win){
                out[0]={id,q,{1},true,true};
                return 1;
            }
            if(exact)value=-endings(t).lookup(c,1-side,t);
            else{
                Features f(c,1-side,t);
                value=-.985f*model.forward(f,latent);
#ifndef EINSTEIN_SIMD
                for(int k=0;k<16;k++)latent[k]=model.out[k]*std::max(0.f,latent[k]);
#endif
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
            for(int k=0;k<16;k++)out[n-1].x[k+12]=latent[k];
            out[n-1].x[28]=float(exact);
            out[n-1].x[29]=float(d.a[die]!=d.b[die]);
        }
    }
    float top=-2,mean=0;
    for(int i=0;i<n;i++){top=std::max(top,out[i].x[0]);mean+=out[i].x[0];}
    for(int i=0;i<n;i++){
        out[i].x[30]=std::max(-3.f,8*(out[i].x[0]-top));
        out[i].x[31]=mean/n;
    }
    return n;
}
static const auto policy=[](){
    static const char rows[][121]={
"747_p=nKWIG@pjiAD;9FFkOMF3G2cQlLbVGo1_]P1]W`ZRlKQA8OcfhPfYjYnn[FfSJPM96IG^iA::IQ2YIo1kXMN98Z1kTM5:imV5]N^1881N0Q6SHY2oBO",
"FEX=S:ZO4pVJ:NRQ0DH5hj9KaBiD223QYXWR7g4TF5Xck5BN=68G6BhM117M1:XPRGHc7RdP=CiF2cEQ59HIjYdQ8AHD2_MO^kWY4Z8LN78@oM:O>Ei11>NP",
":l7T3>7NciGYmA@O3Cibm1TSO:iJ[1DOV@8532gP;NH1m^9P:mhB<VTPgFiVpjnN0jFDi^QNk28I6:7NdE882_9MhgWZ5RPP@4Hh1kaOHSGj4khOAGHmoQ9S",
"HK8R7_]QQ>8i5ZFKM;70mQ0Po58i8cTNH@H@72aPCe73nY]PK1XY1J=ON1H]12RO^_ip7RUOiKi@0kCS4@XO2NRQQfW:7gJNhYhCkUhOYNiH1V2RipW2eb9P",
"XnG=;VWN4=GG2BCQY;h62g@L^bhQ8:WQcnG8nMFOoZiFa^WPFE847VZQ]bhDER9SA1iPRbVRc;iVn1OQ@OH3jI^NThXg0gDVAMid5k=RCaG?jIlLo@I;iUEQ",
"=]Wf96BQ?AWohb]RQSHlp9<TCKii160N`X8b8>QN[9hV<c:Jb4h05R5SkoG3eIoQmMiOhYJQ`ehAj5TV1kH10JePf]h45J:RSpW]fY;R7>8XoMDP6FXOeUaO",
":1XTlQ5P<I8L3V4Q2ahd0:5OHcGT2>jNBp7h0BBR2S7E1_gTO?GefEGN=D8ff9XOgb7o5BTN9^Gd1cION[gR5VcN?QH:=N`NVWX?GfPN>_jVkbYM1lWckION",
"Y9iD:NBM>EWom=9P;aWHcfJQk:ij3kWRcgiX5kUTh]hK4onN0RHkpAHQNIij2cmPHU6_jjKNjF7S7BiPlaW3lb:OA7Xpg14NO<8_5>_OB?hH02:Q4pW?gQDP",
"@UWHjMYOHPH:oU_G_9X6ob_OnDGOaQ1SfO7^4FGN>KHc9chOCLXH8Z]QKUWJfA1QVTX[j9TWpm:^f1jV<IXBpb_Sh2JjIFIV0mW;hj:R`FiT1ZCP]U9noj6M",
"Kj8_oIILOFiE_=0XRVZ6W5pN2D9`Ck<QgchojFOY`Sk4^>OZG;81lYTLQW8_:_KMOJ49cA=TgoDhiAVVinJL3NUWjbV`;=XO]iXJQkYN9jk2mIniC:fddYlQ",
"hQI7nJTNeC<pGkUORgW>8JDN3KijDQ?R@eWYRY8IL^W<NB<_anGcpNIL:oZNm9[fU>IWm6OPhJHGibWVk<X872?SB8gAeQ9K=nGUi1aRb?Z1>gTRf2I_<><H",
"?1H5D:CP^9lp4ogO1^FhnngQ]MWb1VoQOb;4kIHPP2Gb6oOQY8H?NJBUbiWdZG?ZGWWW=NMNi0XE2>7KFUXD5JdTM98M=6DYS;hW2FpK]]X^pEjKJXXTDg^Y",
"mbWE7Nh[LJ8G3JENcleQ>BSTIXFbMIQPQ3I:6;jRLK9bHfQV@UT7P00SAS8NRRNHiX78lTTFo?5ken8GfXfQ9gJPZPWLNAbRG7WVlEiSb5ZO8RWQ_h7HlQaR",
"IJ9j9kSQK:X?7chF49J6mfgRf]Yi4ZBOlYGJoIJNg484n5:O<K7FZA@QG[Hf06hH8VHg3_nWE_X=aCKLHYW06_1J8VXQnbRP;HiSl=^MRlWp1NXSl>Yg6oVS",
"7D8[6F:LGiVHgBfP4FGm6cYN`2IFE2IMKaHn:g^MY1IalnYO=JXO<VNOB4X38k_N`ZWfT=YQckWS3:]UX4H2g^8JhVg?6R2Q5TW=2ZgNVCW@gQjQa28@e5_P",
"n]i>O=HO55h_0:CQE=I422fNH0VZ1BAR?=i?4o1OM09R0>dPFJ4MCfYDlGXWE=RQYf7Lh^XO[TWiYEjQ>S7?ob@Ugcjf1ZbLNgHQeYFU:8W<5gaP@QiWMAm^",
"MLFehfNThlVSff<NF?i]]Y9UR;HBOZMQaS8Min1S2YjZ9Z9N^>8YGlC]^[[U_2nOh19J]b7UjNXG^b4Eo^76;nGOYSXE0FiWE;8G@KAC5n48dAkb_7hn9F5V",
"I;iEgo<X6Ki7pb8a:Z^[I=Nha4GQ5ZiNkFHM9ZdOJ<7Z6B7P4EYB_bDP^XjWmkMP<U]Y12=Il48dn_;X^:m>Y:SNk[[PgYLR8YHh=:cR][Whej@NlW7K8o<T",
"F6j;4R?J@Vjcc=`Q:EH7I>TRN^hA8J4CMiXE1F`MGPHXe=P^J^W`8opp:Sl[<cGNQ_fE^j^MpTIahn6PZVW:H2<QbnWN^9BONEVjnACP>ehTJ6kMgLGJ:=_M",
"pjUjA2WOPf713_OPSOheSYBNmGG@p=TEpSHWInUTKh7H<VaRLd9o:cbQ`78?8_^=eNgK6o9QlF9hi5dPLW2:PnbI3=X8P=ZJmlF=AUAPGa6e6J@VV0HL@6HV",
"cR7m>JgKRN6Zl9_IAT8_pj2QjKGMeMRNO`731_GOaKiKjjPNEmGpdQ3Q<P6<5JAGMV7A1o9QPCio7cON1lGR0ocPY3id7g[QMW8TkMHRe:i<2:^NipGC0VQO",
"l68_kE9P=Z7XijfOQ2XH2oPQmjWR0FdPY>H50RCWiJWOo1fNTZi_06WMX3ihlICMYUX8iInN@h7apA5RbfWLnM9O<jhTk^2PURX9BgFP1RhLm=jN9CX=@N?P",
"m0XR0ZCQ?AiaLcIRNR8mK2GK;0iB<JEIhI8g36FSF58ET2EQZ^FQ;JMO4`8c2NcJQmGKQo<KL?J4<cRM0Mi3lbpLkc8VfjJOCDG9CJZL];h1?gnRSlVcaM7N",
"<DWN_=@T`h6JdfYYA:G;?>pJb?X[D_ALR]gjAggHfgF5GN5RXXGV?JmM",
    };
    unsigned pos=0,acc=0,n=0;
    std::array<float,1056> p;
    for(float& v:p){
        while(n<16){
            unsigned c=rows[pos/120][pos%120];++pos;
            acc|=(c-48-(c>92))<<n;n+=6;
        }
        v=(int(acc&65535)-32768)*1.5584590194e-04f;
        acc>>=16;n-=16;
    }
    return p;
}();
}
namespace {
float logit(const Action& a){
    float h[32]={};
    for(int k=0;k<32;k++)for(int j=0;j<32;j++)h[j]+=a.x[k]*policy[k*32+j];
    float z=0;
    for(int j=0;j<32;j++)z+=std::max(0.f,h[j])*policy[1024+j];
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
Put aiV5(const GameState& s){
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
        // PowerByGPT V5 + Opening V1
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
        Put m=aiV5(s);
        if(!m.x1)return 1;
        auto& a=out["response"];
        a["x0"]=m.y1-1; a["y0"]=m.x1-1;
        a["x1"]=m.y2-1; a["y1"]=m.x2-1;
    }else return 1;
    std::cout<<Json::FastWriter().write(out);
}

