#pragma once

struct Put {
	int x1;
	int y1;
	int x2;
	int y2;
	int grade;
};

Put ai(GameState gamestate);
int easyjudge(Put putchess, GameState gamestate);