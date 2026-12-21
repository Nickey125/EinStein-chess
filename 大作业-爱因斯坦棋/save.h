#pragma once

#include "replay.h"
#include <string>


// 存档数量
const int SAVE_COUNT = 5;


//---------------- 游戏存档 ----------------

// 获取游戏存档文件名
std::string getSaveName(int id);

// 检查游戏存档是否存在
bool saveExists(int id);

// 保存游戏及录像
bool saveGame(
    const GameState& s,
    int id,
    const Replay& history
);

// 读取游戏及录像
bool loadGame(
    GameState& s,
    int id,
    Replay* history = nullptr
);


//---------------- 独立录像 ----------------

// 检查录像是否存在
bool movieExists(int id);

// 保存终局录像
bool saveMovie(
    const Replay& r,
    int id
);

// 读取录像
bool loadMovie(
    Replay& r,
    int id
);