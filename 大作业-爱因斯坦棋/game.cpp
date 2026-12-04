#include "game.h"

//检测移动合理性；
bool ifMoveAllowed(int x1, int y1, int x2, int y2, int who,const GameState& gamestate,int c1,int c2) {
	if (gamestate.board[y1 - 1][x1 - 1] == c1 - 7 * who || gamestate.board[y1 - 1][x1 - 1] == c2 - 7 * who) {
		if ((x1 >= 1 && x1 <= 5) &&
			(x2 >= 1 && x2 <= 5) &&
			(y1 >= 1 && y1 <= 5) &&
			(y2 >= 1 && y2 <= 5)) {
			/*if (board[x1][y1] != 0) {
				if (abs(x1 - x2) + abs(y1 - y2) == 1) {
					return 1;
				}
			}*/
			if (who == 0) { //红
				if (gamestate.board[y1 - 1][x1 - 1] > 0) {
					if ((x2 - x1) >= 0 && (x2 - x1) <= 1 &&
						(y2 - y1) >= 0 && (y2 - y1) <= 1 &&
						(x2 - x1) + (y2 - y1) != 0) {
						return 1;
					}
				}
			}
			else { //who=1;蓝色；
				if (gamestate.board[y1 - 1][x1 - 1] < 0) {
					if ((x2 - x1) >= -1 && (x2 - x1) <= 0 &&
						(y2 - y1) >= -1 && (y2 - y1) <= 0 &&
						(x2 - x1) + (y2 - y1) != 0) {
						return 1;
					}
				}
			}
		}
	}
	return 0;
}

//寻找并返回特定棋子的位置；
void findChess(int num, int who, int& x, int& y, const GameState& gamestate) {
	for (int i = 1; i <= 5; i++) {
		for (int k = 1; k <= 5; k++) {
			if (gamestate.board[i - 1][k - 1] == num - 7 * who) {
				y = i;
				x = k;
				return;
			}
		}
	}
	return;
}

//寻找最大最小数
int maxNear(int i, int who, const GameState& gamestate) {
	i--;
	for (; i >= 1; i--) {
		if (gamestate.ifOnBoard[who][i] == 1)return i;
	}
	return 0;
}
int minNear(int i, int who, const GameState& gamestate) {
	i++;
	for (; i <= 6; i++) {
		if (gamestate.ifOnBoard[who][i] == 1)return i;
	}
	return 0;
}

//进行移动
void moveChess(int x1, int y1, int x2, int y2, GameState& gamestate) {
	//也许应该先经行吃子判断，改变相应棋子状态？
	if (gamestate.board[y2 - 1][x2 - 1] > 0) {
		gamestate.ifOnBoard[0][0]--;
		gamestate.ifOnBoard[0][gamestate.board[y2 - 1][x2 - 1]] = 0;
	}
	else if (gamestate.board[y2 - 1][x2 - 1] < 0) {
		gamestate.ifOnBoard[1][0]--;
		gamestate.ifOnBoard[1][gamestate.board[y2 - 1][x2 - 1] + 7] = 0;
	}
	//移动棋子;
	gamestate.board[y2 - 1][x2 - 1] = gamestate.board[y1 - 1][x1 - 1];
	gamestate.board[y1 - 1][x1 - 1] = 0;
}

//胜利判定
int haswin(const GameState& gamestate) {
	if (gamestate.board[0][0] < 0 || gamestate.ifOnBoard[0][0] == 0) return -1;//蓝方win
	else if (gamestate.board[4][4] > 0 || gamestate.ifOnBoard[1][0] == 0) return 1;
	else return 0;
}