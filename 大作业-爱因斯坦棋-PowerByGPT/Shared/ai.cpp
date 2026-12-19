#include<math.h>
#include <algorithm>
#include <random>
#include "game.h"
#include "ai.h"
using namespace std;



//为投色子与随机选择准备的通用随机数生成***
int randomInt(int left, int right) {

	static std::mt19937 engine{
		std::random_device{}()
	};

	std::uniform_int_distribution<int>
		distribution(left, right);

	return distribution(engine);
}

//根据传入的棋子生成其所有合法移动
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

int generateAllPut(const GameState& gamestate, Put putchess[]) { //此函数将合法移动储存在Putchess中，将方案数量返回.
	int numofput = 0;
	//将传入的gamestate中的信息转化为候选走子方案；
	if (gamestate.ifOnBoard[gamestate.whoPut][gamestate.randomNum] == 1) {
		int x1 = -1;
		int y1 = -1;
		findChess(gamestate.randomNum, gamestate.whoPut, x1, y1, gamestate);//确认存活棋子及其位置；
		generatePut(x1, y1, gamestate, putchess, numofput);
	}
	else {
		int choice1 = maxNear(gamestate.randomNum, gamestate.whoPut, gamestate);
		int choice2 = minNear(gamestate.randomNum, gamestate.whoPut, gamestate);
		if (choice1 == 0 || choice2 == 0) {
			int chessNum = max(choice1, choice2);
			int x1 = -1;
			int y1 = -1;
			findChess(chessNum, gamestate.whoPut, x1, y1, gamestate);
			generatePut(x1, y1, gamestate, putchess, numofput);
		}
		else {
			int x1 = -1;
			int y1 = -1;
			findChess(choice1, gamestate.whoPut, x1, y1, gamestate);
			generatePut(x1, y1, gamestate, putchess, numofput);
			findChess(choice2, gamestate.whoPut, x1, y1, gamestate);
			generatePut(x1, y1, gamestate, putchess, numofput);
		}
	}
	return numofput;
}

//再次为接下来为实现蒙特卡洛，将主函数的规则判定移植一份;***
int simulateMove(
	GameState& gamestate,
	const Put& putchess
) { //此函数会直接改变Gamestate到下一盘等待移动棋子前的状态
	moveChess(
		putchess.x1, putchess.y1,
		putchess.x2, putchess.y2,
		gamestate
	);

	int result = haswin(gamestate);

	if (result != 0)
		return result;

	gamestate.whoPut = 1 - gamestate.whoPut;
	gamestate.randomNum = 0;//初始化？
	gamestate.roundnum++;

	return 0;
}

//蒙特卡洛重要函数，旨在没有干预的情况下独立行棋，直到游戏结束,返回胜利信息;
int simulation(GameState gamestate) { 
	int destination[2] = { 5,1 };
	while (haswin(gamestate) == 0) {
		//出去首次输入，应该先投点
		if (gamestate.randomNum == 0) {
			gamestate.randomNum = randomInt(1, 6);
		}
		//合法行棋
		Put putchess[6] = {};
		int numofput = generateAllPut(gamestate, putchess);
		//选择其中一步;
		int stepchoice = -1;
		//1.有直接胜利的行动时直接进行
		int i = 0;
		for (; i <= numofput - 1; i++) {
			if (winnextstep(putchess[i],gamestate)) {
				stepchoice = i;
				break;
			}
		}
		//此处待补充,全部模拟可能产生大量冗余,否则只能判定由到达终点引起的胜利
		//若没有，则应该随便走一步;
		if(i== numofput)stepchoice = randomInt(0, numofput - 1);
		simulateMove(gamestate, putchess[stepchoice]);
	}
	return haswin(gamestate);
}

// [PowerByGPT] Modes 3 and 4 use search engines, mode 5 uses UCT.
#ifdef POWER_BY_GPT
Put aiProgramByGPT(const GameState&);
Put aiProgramByGPT2(const GameState&);
// [PowerByGPT] Mode 5: independent UCT with dice chance nodes.
Put aiMCTS(const GameState&);
#endif

Put ai(const GameState& gamestate) { //ai主程序；
// [PowerByGPT] Modes 3 and 4 use search engines, mode 5 uses UCT.
#ifdef POWER_BY_GPT
	if (gamestate.aiSide[gamestate.whoPut] == 3) return aiProgramByGPT(gamestate);
	if (gamestate.aiSide[gamestate.whoPut] == 4) return aiProgramByGPT2(gamestate);
	if (gamestate.aiSide[gamestate.whoPut] == 5) return aiMCTS(gamestate);
#endif
	Put putchess[6] = {};
	int numofput = generateAllPut(gamestate,putchess);

	//将生成的方案进行打分；
	putchess[0].grade = 1;
	for (int i = 0; i < numofput; i++) {
		if(gamestate.aiSide[gamestate.whoPut]==2)putchess[i].grade = monteCarloJudge(gamestate, putchess[i], 1000);
		else if (gamestate.aiSide[gamestate.whoPut] == 1)putchess[i].grade = easyjudge(gamestate, putchess[i]);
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

int monteCarloJudge(const GameState& gamestate, const Put& putchess, int times) {
	int win = 0;
	int aiSide = gamestate.whoPut;;
	GameState temp = gamestate;
	//走一步再看胜率
	simulateMove(temp, putchess);
	for (int i = 0; i < times; i++) {
		int result = simulation(temp);
		if (result == 1-aiSide*2) {
			win++;
		}
	}
	return win;
}

int winnextstep(const Put& putchess,const GameState& gamestate) {
	int destination[2] = { 5,1 };
	//1.到达终点
	if (putchess.x2 == destination[gamestate.whoPut] && putchess.y2 == destination[gamestate.whoPut]) {
		return 1;
	}
	//2.吃子获胜;
	//2-1如果对方棋子超过1,停止计算
	if (gamestate.ifOnBoard[1 - gamestate.whoPut][0] != 1) {
		return 0;
	}
	//2-2对方棋子为1，继续
	if (gamestate.whoPut == 0 && gamestate.board[putchess.y2 - 1][putchess.x2 - 1] < 0) {
		return 1;
	}
	if (gamestate.whoPut == 1 && gamestate.board[putchess.y2 - 1][putchess.x2 - 1] > 0) {
		return 1;
	}
	return 0;
}

int easyjudge(const GameState& gamestate, const Put& putchess) {
	int grade = 1;
	GameState temp = gamestate;
	moveChess(putchess.x1, putchess.y1, putchess.x2, putchess.y2, temp);
	//对下一步成功给予极大奖励;
	if ((gamestate.board[0][0] < 0 && gamestate.whoPut == 1)||(gamestate.ifOnBoard[0][0]==0))return 99999;
	else if ((gamestate.board[4][4] > 0 && gamestate.whoPut == 0)||(gamestate.ifOnBoard[1][0] == 0))return 99999;
	//对吃掉对方棋子给予奖励，杀死己方棋子给予惩罚；
	grade += (gamestate.ifOnBoard[0][0] * (1 - 2 * gamestate.whoPut) - gamestate.ifOnBoard[1][0] * (1 - 2 * gamestate.whoPut))*100;
	//对距离给予激励；
	int destination[2] = { 4,0 };
	for (int i = 1; i <= 6; i++) {
		if (gamestate.ifOnBoard[gamestate.whoPut][i] == 0)continue;
		int success = 0;
		for (int k = 0; k <= 4; k++) {
			for (int l = 0; l <= 4; l++) {
				if (gamestate.board[k][l] == i - 7 * gamestate.whoPut) {
					grade -= max(abs(k - destination[gamestate.whoPut]), abs(l - destination[gamestate.whoPut]));
					success = 1;
					break;
				}
			}
			if (success == 1)break;
		}
	}
	return grade;
}