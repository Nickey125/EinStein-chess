#pragma once
#include<string>
#include "game.h"

const int MAX_FRAMES = 100;
struct ReplayFrame { //记录每一帧
    GameState state;
    int x1 = 0;
    int y1 = 0;
    int x2 = 0;
    int y2 = 0;
    int captured = 0;
};

// 整局录像
struct Replay {

    // 存储所有历史帧-0是布局，后续每一步对应一个round
    ReplayFrame frames[MAX_FRAMES];

    // 已经记录的帧数，包括初始布局
    int count = 0; //是已经有记录的角标-1;

    // 是否从游戏开始时记录
    bool fromStart = true;

    // 获胜方：1红方，-1蓝方，0尚未结束
    int winner = 0;
};


// 初始化录像
void beginReplay(
    Replay& r,
    const GameState& s,
    bool fromStart
);


// 添加一帧录像
bool appendMove(
    Replay& r,
    const GameState& s,
    int x1,
    int y1,
    int x2,
    int y2,
    int captured
);

// 播放录像
void playReplay(
    const Replay& r,
    const std::string names[]
);