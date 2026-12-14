#pragma once

#include "game.h"

bool saveGame(const GameState& gamestate);
bool loadGame(GameState& gamestate);