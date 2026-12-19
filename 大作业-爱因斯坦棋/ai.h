#pragma once
#include "game.h"
struct Put {
	int x1;
	int y1;
	int x2;
	int y2;
	int grade;
};

struct Node { //定义节点结构体*

    GameState state; //此节点的游戏信息
    int parent = -1; //由哪个父节点而来
    int child[6] = { -1,-1,-1,-1,-1,-1 }; //产生的子节点
    Put moves[6] = {}; //下一步的移动方式
    int numofput = 0; //几种移动方式

    //蒙特卡洛搜索相关
    int visits = 0; //几次搜索?
    int wins = 0;//几次胜利?
};


int monteCarloJudge(const GameState& gamestate,const Put& putchess,int times);
int winnextstep(const Put& putchess, const GameState& gamestate);
int simulation(GameState gamestate);
Put ai(const GameState& gamestate);
int easyjudge(const GameState& gamestate, const Put& putchess);

//接入由AI编写的v3.2与v4
Put aiV32(const GameState& gamestate);
Put aiV41(const GameState& gamestate);

