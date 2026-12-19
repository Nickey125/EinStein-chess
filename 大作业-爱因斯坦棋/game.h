#pragma once

//struct GameState { //由AI建议,用于存储整个棋局的信息；
//	int board[5][5] = { {1,2,3,0,0},
//					{4,5,0,0,0},
//					{6,0,0,0,-1},
//					{0,0,0,-2,-3},
//					{0,0,-4,-5,-6} };
//	int ifOnBoard[2][7] = { {6,1,1,1,1,1,1},{6,1,1,1,1,1,1} };// 由棋盘初始化，走棋时同步更新
//
//	int whoPut = 0; // 0 红，1 蓝
//	int randomNum = 0;// 0 尚未掷骰，1～6 已掷骰
//	int roundnum = 0;
//	int aiSide[2] = {0,0}; //用于人机对战时的数据存储0-red 1-blue;
//	int autoInput = 0;//是否自动填充候选棋子（和朋友玩较为方便）

struct GameState { //由AI建议,用于存储整个棋局的信息；
	int board[5][5] = { {1,2,3,0,0},
					{4,5,0,0,0},
					{6,0,0,0,-1},
					{0,0,0,-2,-3},
					{0,0,-4,-5,-6} };
	int ifOnBoard[2][7] = { {6,1,1,1,1,1,1},{6,1,1,1,1,1,1} };// 由棋盘初始化，走棋时同步更新

	int whoPut = 0; // 0 红，1 蓝
	int randomNum = 0;// 0 尚未掷骰，1～6 已掷骰
	int roundnum = 0;
	int aiSide[2] = { 4,4 }; //用于人机对战时的数据存储0-人 1-机;
	int autoInput = 0;//是否自动填充候选棋子（和朋友玩较为方便）
};

int readOption(int high);
bool rebuildIfOnBoard(GameState& state);
void getChoices(const GameState& gamestate, int& choice1, int& choice2, int& aboutToMove);
bool ifMoveAllowed(int x1, int y1, int x2, int y2, int who,const GameState& gamestate,int c1,int c2,int & wrongtype);
void findChess(int num, int who, int& x, int& y, const GameState& gamestate);
void moveChess(int x1, int y1, int x2, int y2, GameState& gamestate);
int maxNear(int i, int who, const GameState& gamestate);
int minNear(int i, int who, const GameState& gamestate);
int haswin(const GameState& gamestate);
bool setupLayout(GameState& state, int mode);