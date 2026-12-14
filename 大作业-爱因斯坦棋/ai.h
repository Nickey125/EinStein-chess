#pragma once
#include "game.h"
struct Put {
	int x1;
	int y1;
	int x2;
	int y2;
	int grade;
};

int monteCarloJudge(const GameState& gamestate,const Put& putchess,int times);
int winnextstep(const Put& putchess, const GameState& gamestate);
int simulation(GameState gamestate);
Put ai(const GameState& gamestate);
int easyjudge(const GameState& gamestate, const Put& putchess);