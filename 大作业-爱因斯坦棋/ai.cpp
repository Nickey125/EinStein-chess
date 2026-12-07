#include<math.h>
#include <algorithm>
#include "game.h"
#include "ai.h"
using namespace std;

void generatePut(int x1, int y1,const GameState& gamestate,Put putchess[],int& numofput) { //生成放置方案；
	int xmove[2][3] = { {1,0,1},{-1,0,-1} };
	int ymove[2][3] = { {0,1,1},{0,-1,-1} };
	for (int i = 0; i < 3; i++) {
		if (x1 + xmove[gamestate.whoPut][i] >= 1 &&
			x1 + xmove[gamestate.whoPut][i] <= 5 &&
			y1 + ymove[gamestate.whoPut][i] >= 1 &&
			y1 + ymove[gamestate.whoPut][i] <= 5) {
			putchess[numofput].x1 = x1;
			putchess[numofput].y1 = y1;
			putchess[numofput].x2 = x1 + xmove[gamestate.whoPut][i];
			putchess[numofput].y2 = y1 + ymove[gamestate.whoPut][i];
			numofput++;
		}
	}
}

Put ai(GameState gamestate) { //ai主程序；
	Put putchess[6] = {};
	int numofput = 0;
	//将传入的gamestate中的信息转化为候选走子方案；
	if (gamestate.ifOnBoard[gamestate.whoPut][gamestate.randomNum] == 1) {
		int x1 = -1;
		int y1 = -1;
		findChess(gamestate.randomNum, gamestate.whoPut, x1, y1, gamestate);//确认存活棋子及其位置；
		generatePut(x1, y1, gamestate,putchess, numofput);
	}
	else {
		int choice1 = maxNear(gamestate.randomNum, gamestate.whoPut, gamestate);
		int choice2 = minNear(gamestate.randomNum, gamestate.whoPut, gamestate);
		if (maxNear(gamestate.randomNum, gamestate.whoPut, gamestate) * minNear(gamestate.randomNum, gamestate.whoPut, gamestate) == 0) {
			int chessNum = max(choice1, choice2);
			int x1 = -1;
			int y1 = -1;
			findChess(chessNum, gamestate.whoPut, x1, y1, gamestate);
			generatePut(x1, y1, gamestate,putchess, numofput);
		}
		else {
			int x1 = -1;
			int y1 = -1;
			findChess(choice1, gamestate.whoPut, x1, y1, gamestate);
			generatePut(x1, y1, gamestate,putchess, numofput);
			findChess(choice2, gamestate.whoPut, x1, y1, gamestate);
			generatePut(x1, y1, gamestate,putchess, numofput);
		}
	}
	//将生成的方案进行打分；
	putchess[0].grade = 1;
	for (int i = 0; i < numofput; i++) {
		GameState temp = gamestate;
		moveChess(putchess[i].x1, putchess[i].y1, putchess[i].x2, putchess[i].y2, temp);
		putchess[i].grade = easyjudge(putchess[i], temp);
	}
	//遍历选取最大的方案返回；
	Put returnPut = {};
	returnPut.grade = INT_MIN;
	for (int i = 0; i < numofput; i++) {
		if (putchess[i].grade >= returnPut.grade) {
			returnPut = putchess[i];
		}
	}
	return returnPut;
}

int easyjudge(Put putchess, GameState gamestate) {
	int grade = 1;
	//对下一步成功给予极大奖励;
	if ((gamestate.board[0][0] <= 0 && gamestate.whoPut == 1)||(gamestate.ifOnBoard[0][0]==0))return 99999;
	else if ((gamestate.board[4][4] >= 0 && gamestate.whoPut == 0)||(gamestate.ifOnBoard[1][0] == 0))return 99999;
	//对吃掉对方棋子给予奖励，杀死己方棋子给予惩罚；
	grade += (gamestate.ifOnBoard[0][0] * (1 - 2 * gamestate.whoPut) - gamestate.ifOnBoard[1][0] * (1 - 2 * gamestate.whoPut))*100;
	//对距离给予激励；
	int destination[2] = { 4,0 };
	for (int i = 1; i <= 6; i++) {
		if (gamestate.ifOnBoard[gamestate.whoPut][i] == 0)continue;
		int success = 0;
		for (int k = 0; k <= 4; k++) {
			for (int l = 0; l <= 4; l++) {
				if (gamestate.board[k][l] = i - 7 * gamestate.whoPut) {
					grade += max(abs(k - destination[gamestate.whoPut]), abs(l - destination[gamestate.whoPut]));
					success = 1;
					break;
				}
			}
			if (success == 1)break;
		}
	}
	return grade;
}