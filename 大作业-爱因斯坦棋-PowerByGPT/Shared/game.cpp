#include<algorithm>
#include "game.h"

using namespace std;

//检测移动合理性；
bool ifMoveAllowed(int x1, int y1, int x2, int y2, int who,const GameState& gamestate,int c1,int c2) {
	if ((x1 >= 1 && x1 <= 5) &&
		(x2 >= 1 && x2 <= 5) &&
		(y1 >= 1 && y1 <= 5) &&
		(y2 >= 1 && y2 <= 5)) {
		/*if (board[x1][y1] != 0) {
			if (abs(x1 - x2) + abs(y1 - y2) == 1) {
				return 1;
			}
		}*/
		if (gamestate.board[y1 - 1][x1 - 1] == c1 - 7 * who || gamestate.board[y1 - 1][x1 - 1] == c2 - 7 * who) {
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

void getChoices(const GameState& gamestate,int& choice1,int& choice2,int& aboutToMove) {
	if (gamestate.ifOnBoard[gamestate.whoPut][gamestate.randomNum] == 1) {
		aboutToMove = gamestate.randomNum;
		choice1 = aboutToMove;
		choice2 = aboutToMove;
	}
	else {
		aboutToMove = 0;
		choice1 = maxNear(gamestate.randomNum, gamestate.whoPut, gamestate);
		choice2 = minNear(gamestate.randomNum, gamestate.whoPut, gamestate);
		if (maxNear(gamestate.randomNum, gamestate.whoPut, gamestate) * minNear(gamestate.randomNum, gamestate.whoPut, gamestate) == 0) {
			aboutToMove = max(maxNear(gamestate.randomNum, gamestate.whoPut, gamestate), minNear(gamestate.randomNum, gamestate.whoPut, gamestate));
		}
	}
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

//检测棋盘数据合理性，并重建ifOnBoard;
bool rebuildIfOnBoard(GameState& gamestate) {
	// 清空原来的存活信息
	for (int i = 0; i < 2; i++) {
		for (int j = 0; j <= 6; j++) {
			gamestate.ifOnBoard[i][j] = 0;
		}
	}
	for (int i = 0; i <= 4; i++) {
		for (int k = 0; k <= 4; k++) {
			if (gamestate.board[i][k] < -6 || gamestate.board[i][k] > 6)return 0;
			if (gamestate.board[i][k] == 0)continue;
			else if (gamestate.board[i][k] < 0) {
				//blue;
				//重复错误检测;
				if (gamestate.ifOnBoard[1][7 + gamestate.board[i][k]] == 1) {
					return false;
				}
				gamestate.ifOnBoard[1][0]++;
				gamestate.ifOnBoard[1][7 + gamestate.board[i][k]] = 1;
			}
			else {
				//red
				if (gamestate.ifOnBoard[0][gamestate.board[i][k]] == 1) {
					return false;
				}
				gamestate.ifOnBoard[0][0]++;
				gamestate.ifOnBoard[0][gamestate.board[i][k]] = 1;
			}
			//重复错误
		}
	}

	// [PowerByGPT] 棋盘检查和存活棋子统计均已完成，显式返回成功，避免 bool 函数缺少返回值。
	return true;
}