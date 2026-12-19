#pragma once

#include "game.h"
#include <string>

const int SAVE_COUNT = 5; //存档数量

// 获取存档文件名
std::string getSaveName(int id);

// 检查存档是否存在
bool saveExists(int id);

// 保存游戏
bool saveGame(const GameState& gamestate, int id);

// 读取游戏
bool loadGame(GameState& gamestate, int id);