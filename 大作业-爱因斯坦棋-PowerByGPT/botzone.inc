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
        out["response"]["code"]=s.whoPut?602:0;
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
        Put m=aiProgramByGPT2(s);
        if(!m.x1)return 1;
        auto& a=out["response"];
        a["x0"]=m.y1-1; a["y0"]=m.x1-1;
        a["x1"]=m.y2-1; a["y1"]=m.x2-1;
    }else return 1;
    std::cout<<Json::FastWriter().write(out);
}

