#include<iostream>
#include<math.h>
#include<stdlib.h>
#include <random>
#include<sstream>
#include <conio.h>
#include<algorithm>
#include<string>
#include "game.h"
#include "ai.h"
#include"save.h"
#include"replay.h"
using namespace std;

//一些函数声明
void playGame();
int showMenu();
void showInstructions();
int chooseSave(bool isSave);
bool confirmOverwrite();
// ***
int chooseMovie(bool saving);
void browseMovies();
bool endMenu(const Replay& r);

// 是否重新开始一局
bool replayRestart = false;

const string playerName[6] = {
	"人类玩家",
	"简单AI(会走而已)",
	"平坦蒙特卡洛模拟",
	"蒙特卡洛树搜索",
	"Expectiminimax",
	"Neural MCTS"
};

const string wrongInf[5] = {
	"",
	"数据格式错误",
	"超出棋盘范围",
	"起点无棋子或棋子不可移动",
	"移动不合规"
};

int rollDice() {
	static std::mt19937 engine{ std::random_device{}() };
	std::uniform_int_distribution<int> dice(1, 6);
	return dice(engine);
}

//存放棋盘；
/*
在此我将用1-6 -1- -6来分别指代红方和蓝方棋子以便于打印
在此先使用0-4，对外进行转化
*/
//int board[5][5] = { {1,2,3,0,0},
//					{4,5,0,0,0},
//					{6,0,0,0,-1},
//					{0,0,0,-2,-3},
//					{0,0,-4,-5,-6} };
//int ifOnBoard[2][7] = { {6,1,1,1,1,1,1},{6,1,1,1,1,1,1} };//储存在盘上的棋子的状态 0-红 1-蓝；二维第一个存放存货棋子个数
//int roundnum = 1;//局数量；
//int whoPut = 0;//落子方 0-红 1-蓝；
//int randomNum = 0;//随机数 0为没有随机；

//GameState gamestate = {
//	{
//		{1,2,3,0,0},
//		{4,5,0,0,0},
//		{6,0,0,0,-1},
//		{0,0,0,-2,-3},
//		{0,0,-4,-5,-6}
//	},
//	{{6,1,1,1,1,1,1},{6,1,1,1,1,1,1}},
//	0,//whoPut
//	0,//randomNum
//	0,//roundnum
//	{1,2},//aiSide[2]
//	1 //autoInput
//};//游戏数据，详见game.h定义

bool hasGame = 0;//在全局记录是否有游戏正在进行;

bool confirmNew() { //是否覆盖现有存档，它可能会永久消失？？？
	while (true) {
		system("cls");

		cout << "=====================================" << endl;
		cout << "             开始新游戏" << endl;
		cout << "=====================================" << endl;
		cout << endl;
		cout << "当前有一场尚未结束的游戏！" << endl;
		cout << "开始新游戏将丢失当前未保存的进度。" << endl;
		cout << endl;
		cout << "是否继续？(Y/N)：";

		string input;
		if (!getline(cin, input)) {
			return false;
		}

		if (input == "Y" || input == "y") {
			return true;
		}
		else if (input == "N" || input == "n") {
			return false;
		}
		else {
			cout << "输入错误，请输入 Y 或 N！" << endl;
			system("pause");
		}
	}
}

GameState gamestate;
Replay currentReplay;//录像记录位置

bool newGame() { //用于初始化;
	/*gamestate = GameState{};
	gamestate.aiSide[0] = 0;
	gamestate.aiSide[1] = 4;
	gamestate.autoInput = 1;*/
	GameState temp;
	//有游戏先询问
	if (hasGame) {
		if (!confirmNew()) {
			return false;
		}
	}
	system("cls");

	// 选择双方控制方式
	cout << "=====================================" << endl;
	cout << "             新游戏设置" << endl;
	cout << "=====================================" << endl;

	for (int i = 0; i <= 5; i++) {
		cout <<"       " << i << ". " << playerName[i] << endl;
	}

	cout << "       " << "Q. 返回主菜单" << endl;
	cout << endl;

	for (int side = 0; side < 2; side++) {

		if (side == 0) {
			cout << "请选择红方控制方式：";
		}
		else {
			cout << "请选择蓝方控制方式：";
		}

		int choice = readOption(5);

		if (choice == -1) {
			return false;
		}

		temp.aiSide[side] = choice;
	}

	// 选择输入模式
	if (temp.aiSide[0] == 0 ||
		temp.aiSide[1] == 0) {

		//ADD 统一格式
		system("cls");
		cout << "=====================================" << endl;
		cout << "             新游戏设置" << endl;
		cout << "=====================================" << endl;


		cout << endl;
		cout << "       " << "0. 手动输入起点和终点" << endl;
		cout << "       " << "1. 自动确定起点" << endl;
		cout << "       " << "Q. 返回主菜单" << endl;
		cout << endl;
		cout << "请选择操作模式：";

		int choice = readOption(1);

		if (choice == -1) {
			return false;
		}

		temp.autoInput = choice;
	}

	// 确认本局配置
	system("cls");

	cout << "=====================================" << endl;
	cout << "             本局游戏设置" << endl;
	cout << "=====================================" << endl;
	cout << endl;
	cout << "       " << "红方：" << playerName[temp.aiSide[0]] << endl;
	cout << "       " << "蓝方：" << playerName[temp.aiSide[1]] << endl;
	cout << "       先手方：红方" << endl;

	if (temp.aiSide[0] == 0 ||
		temp.aiSide[1] == 0) {

		if (temp.autoInput == 0) {
			cout << "       " << "操作模式：手动输入起点和终点" << endl;
		}
		else {
			cout << "       " << "操作模式：自动确定起点" << endl;
		}
	}

	cout << endl;

	if (hasGame) {
		cout << "注意：开始新游戏将放弃当前对局！" << endl;
	}

	cout << "1. 确认开始" << endl;
	cout << "0. 取消并返回主菜单" << endl;

	int confirm = readOption(1);

	if (confirm != 1) {
		return false;
	}

	//询问布局相关
	system("cls");

	int layoutMode = 3;

	if (temp.aiSide[0] == 0 || temp.aiSide[1] == 0) {
		system("cls");

		cout << "=====================================" << endl;
		cout << "             棋子布局设置" << endl;
		cout << "=====================================" << endl;
		cout << endl;

		cout << "       1. 手动布局" << endl;
		cout << "       2. 自动随机布局" << endl;
		cout << "       3. 预设推荐布局" << endl;
		cout << "       Q. 返回主菜单" << endl;

		cout << endl;
		cout << "=====================================" << endl;

		while (true) {
			cout << "请选择布局方式：";

			layoutMode = readOption(3);

			if (layoutMode == -1) {
				return false;
			}

			if (layoutMode == 0) {
				cout << "请输入1~3之间的数字！" << endl;
				continue;
			}

			break;
		}
	}

	//进行布局
	if (!setupLayout(temp, layoutMode)) {
		return false;
	}

	// 确认后正式替换游戏状态
	gamestate = temp;

	// 初始化完整录像
	beginReplay(currentReplay, gamestate, true);

	return true;
}


int main() {
	while (true) {
		int choice = replayRestart ? 1 : showMenu();
		//在replayRestart=1时候直接选择choice1,否则展示菜单;

		replayRestart = false;

		switch (choice) {
		case 1:
			if (newGame()) {
				hasGame = true;
				playGame();
			}
			break;

		case 2:
			if (hasGame) {
				playGame();
			}
			else {
				cout << "当前没有可以继续的游戏。" << endl;
				system("pause");
			}
			break;

		case 3: {
			if (!hasGame) {
				cout << "当前没有可以保存的游戏。" << endl;
				system("pause");
				break;
			}

			// 选择存档位置
			int id = chooseSave(true);

			// 取消保存
			if (id == -1) {
				break;
			}

			// 已有存档时询问是否覆盖
			if (saveExists(id)) {
				if (!confirmOverwrite()) {
					break;
				}
			}

			// 正式保存
			if (saveGame(gamestate, id, currentReplay)) {
				cout << "游戏已成功保存至存档"
					<< id << "！" << endl;
			}
			else {
				cout << "游戏保存失败！" << endl;
			}

			system("pause");
			break;
		}
		case 4: {

			// 选择存档位置
			int id = chooseSave(false);

			// 取消读取
			if (id == -1) {

				break;
			}

			// 临时游戏状态
			GameState temp;

			// 临时历史录像
			Replay loadedReplay;

			// 同时读取游戏及录像
			if (!loadGame(
				temp,
				id,
				&loadedReplay
			)) {

				cout << "存档不存在或存档已损坏！" << endl;

				system("pause");

				break;
			}


			// 防止当前游戏进度丢失
			if (hasGame) {

				cout << "读取存档将放弃当前未保存的进度！" << endl;

				cout << "是否继续？(Y/N)：";

				string input;

				if (!getline(cin, input) ||
					(input != "Y" && input != "y")) {

					break;
				}
			}


			// 正式替换游戏状态
			gamestate = temp;

			// 正式替换历史录像
			currentReplay = loadedReplay;

			hasGame = true;


			cout << "成功读取存档"
				<< id << "！" << endl;

			// 旧版存档提示
			if (!currentReplay.fromStart) {

				cout << "该存档的录像从中途开始记录。"
					<< endl;
			}

			system("pause");

			playGame();

			break;
		}
		case 5:
			showInstructions();
			break;

		case 6:
			browseMovies();
			break;

		case 0:
			return 0;
		}
	}
}


//打印棋盘
/*
	 1    2    3    4    5   
  +----+----+----+----+----+ 
1 |    |    |    |    |    | 
  +----+----+----+----+----+ 
2 |    |    |    |    |    | 
  +----+----+----+----+----+ 
3 |    |    |    |    |    | 
  +----+----+----+----+----+ 
4 |    |    |    |    |    | 
  +----+----+----+----+----+ 
5 |    |    |    |    |    | 
  +----+----+----+----+----+ 
  round1 State:Blue Rondom:
*/
int showMenu() { //展示菜单;
	while (true) {
		system("cls");

		cout << "=====================================" << endl;
		cout << "             爱因斯坦棋" << endl;
		cout << "=====================================" << endl;
		cout << endl;

		cout << "          1. 开始新游戏" << endl;
		cout << "          2. 继续游戏" << endl;
		cout << "          3. 保存游戏" << endl;
		cout << "          4. 读取存档" << endl;
		cout << "          5. 操作说明" << endl;
		cout << "          6. 对局录像" << endl;
		cout << "          0. 退出游戏" << endl;

		cout << endl;
		cout << "=====================================" << endl;
		cout << "请选择：";

		string input;

		if (!getline(cin, input)) { //读取失败则返回0;***
			return 0;
		}

		if (input.length() == 1 &&
			input[0] >= '0' && input[0] <= '6') {
			return input[0] - '0';
		}

		cout << "输入不合法，请重新选择。" << endl;
		system("pause"); //暂停等待阅读
	}
}

void showboard() {
	string out[13] = { "B1","B2","B3","B4","B5","B6","  ","R1","R2","R3","R4","R5","R6" };
	string who[2] = { "red ","blue" };

	system("cls");//清屏

	cout << "     1    2    3    4    5" << endl;
	cout << "  +----+----+----+----+----+" << endl;
	for (int i = 1; i <= 5; i++) {
		cout << i << ' ';
		for (int k = 1; k <= 5; k++) {
			cout << "| " << out[gamestate.board[i - 1][k - 1] + 6] << ' ';
		}
		cout << '|' << endl;
		cout << "  +----+----+----+----+----+" << endl;
	}
	cout << " Round:" << gamestate.roundnum << " State:" << who[gamestate.whoPut] << " Random:" << gamestate.randomNum << endl << endl;;
}

bool showAiMove(int x1, int y1, int x2, int y2,int killchess) {
	string name[13] = {
		"B1","B2","B3","B4","B5","B6",
		"  ",
		"R1","R2","R3","R4","R5","R6"
	};

	string who[2] = { "红方", "蓝方" };

	// 获取移动后的棋子编号
	int chess = gamestate.board[y2 - 1][x2 - 1];

	// 打印移动后的棋盘
	showboard();

	// 打印行动信息
	cout << who[gamestate.whoPut]
		<< "将" << name[chess + 6]
		<< "从(" << x1 << "," << y1 << ")"
		<< "移动到(" << x2 << "," << y2 << ")";


	if (killchess) {
		//被吃掉的是谁的？
		int whokilled = 1;
		if (killchess > 0)whokilled = 0;

		cout << ",吃掉了" <<who[whokilled]<<"的"<< name[killchess + 6];
	}

	cout << endl;

	//胜利即不再询问
	if (haswin(gamestate)) {
		return true;
	}

	// 等待玩家操作
	string input;

	while (true) {
		cout << "按Enter继续游戏，输入Q返回主菜单：";

		if (!getline(cin, input)) {
			return false;
		}

		if (input.empty()) {
			return true;
		}

		if (input == "q" || input == "Q") {
			return false;
		}

		cout << "输入不合法，请重新输入！" << endl;
	}

	//等待玩家操作
	//cout << "按任意键继续……" << flush;

	//int key = _getch();

	//// 处理方向键、功能键等扩展按键
	//if (key == 0 || key == 224) {
	//	_getch();
	//}
}

//询问选择找最大还是最小的
int askToChoose(int c1, int c2, int who) {
	for (int i = 0;; i = 1) {
		if (i == 1)cout << "请在两个棋子中选择一个输入数字!!!" << endl;
		char name[2] = { 'R','B' };
		//showboard();
		//cout << "请在" << name[who] << c2 << "与" << name[who] << c1 << "中选择一个来移动，输入数字即可:";
		int in;
		//cin >> in;
		//-----------------------------------------------------------------
		string input;
		cout << "请在" << name[who] << c2 << "与" << name[who] << c1 << "中选择一个来移动，输入数字即可,或输入Q来返回";
		if (!getline(cin, input)) {
			return 0;
		}
		if (input == "q" || input == "Q") {
			return 0;
		}
		stringstream ss(input);
		if (!(ss >> in)) {
			continue;
		}
		string extra;
		if (ss >> extra) {
			continue;
		}
		//-----------------------------------------------------------------
		if (in == c1 || in == c2)return in;
	}
}

//胜利播报
void congratulation(int i,bool needprint) {
	if(needprint)showboard();
	string who[3] = { "Blue"," "," Red" };
	cout << "----------------------------" << endl;
	cout << who[i + 1] << " has won! Congratulations!" << endl;
	cout << "----------------------------" << endl;
}

void playGame() {
	int putAllowed = 1;//输入合法性检验；
	int wrongtype = -1;//不合法种类提示;
	int aboutToMove = 0;
	int choice1 = 0;
	int choice2 = 0;
	for (;;) {
		showboard();
		//掷骰子；
		if (gamestate.randomNum == 0) {
			//输入合法性
			if (putAllowed == 0) {
				cout << "输入不合法！" << endl;
				putAllowed = 1;
				wrongtype = -1;
			}
			/*--------------------------------------------*/
			//cout << "请指定骰子(1-6):";
			//cin >> randomNum;
			/*--------------------------------------------*/
			gamestate.randomNum = rollDice();
			//string who[2] = { "Red ","Blue" };
			//cout << who[whoPut] << "掷出了" << randomNum << "点" << endl << "按回车以继续......" << endl;
			//cin.ignore();
			//string line;
			//getline(cin, line);
			/*----------------------------------------------*/

			//输入合法性
			if (gamestate.randomNum >= 1 && gamestate.randomNum <= 6) {
				putAllowed = 1;
			}
			else {
				gamestate.randomNum = 0;
				putAllowed = 0;
			}
			//选定移动棋子；
			/*if (gamestate.ifOnBoard[gamestate.whoPut][gamestate.randomNum] == 1) {
				aboutToMove = gamestate.randomNum;
				choice1 = aboutToMove;
				choice2 = aboutToMove;
			}
			else {
				aboutToMove = 0;
				choice1 = maxNear(gamestate.randomNum, gamestate.whoPut,gamestate);
				choice2 = minNear(gamestate.randomNum, gamestate.whoPut,gamestate);
				if (maxNear(gamestate.randomNum, gamestate.whoPut, gamestate) * minNear(gamestate.randomNum, gamestate.whoPut, gamestate) == 0) {
					aboutToMove = max(maxNear(gamestate.randomNum, gamestate.whoPut, gamestate), minNear(gamestate.randomNum, gamestate.whoPut, gamestate));
				}
				else aboutToMove = askToChoose(choice1, choice2, gamestate.whoPut);
			}*/
		}
		//等待移动；
		else {
			//输入合法性
			if (putAllowed == 0) {
				cout << "输入不合法("<<wrongInf[wrongtype] <<")!" << endl;
				putAllowed = 1;
				wrongtype = -1;
			}

			getChoices(gamestate, choice1, choice2, aboutToMove);
			int x1, y1, x2, y2;
			if (gamestate.aiSide[gamestate.whoPut] != 0) {
				//AI接入
				Put putchess = ai(gamestate);
				x1 = putchess.x1;
				y1 = putchess.y1;
				x2 = putchess.x2;
				y2 = putchess.y2;
			}
			else {
				//手动调试：
				if (gamestate.autoInput == 0) {

					//显示本回合可移动棋子；
					char color = gamestate.whoPut == 0 ? 'R' : 'B';
					cout << "本回合可移动棋子：";
					if (aboutToMove != 0) {
						cout << color << aboutToMove;
					}
					else {
						cout << color << choice1
							<< " 或 "
							<< color << choice2;
					}
					cout << endl;

					//cout << "请按x1 y1 x2 y2格式(x-列，y-行)，输入被棋子位置与落子位置" << endl;
					//cin >> x1 >> y1 >> x2 >> y2;
					//-----------------------------------------------------------------
					string input;
					cout << "请输入 x1 y1 x2 y2，输入q返回菜单：" << endl;
					if (!getline(cin, input)) {
						return;
					}
					if (input == "q" || input == "Q") {
						return;
					}
					stringstream ss(input);
					if (!(ss >> x1 >> y1 >> x2 >> y2)) {
						putAllowed = 0;
						wrongtype = 1;//1:格式错误；
						continue;
					}
					string extra;
					if (ss >> extra) {
						putAllowed = 0;
						wrongtype = 1;//1:格式错误;
						continue;
					}
					//-----------------------------------------------------------------
				}
				//接入随机数：
				//确定移动棋子的位置；
				else {
					x1 = -1;
					y1 = -1;
					if(aboutToMove==0)aboutToMove = askToChoose(choice1, choice2, gamestate.whoPut);
					if (aboutToMove == 0)return;
					findChess(aboutToMove, gamestate.whoPut, x1, y1, gamestate);

					char name[2] = { 'R','B' };
					/*cout << name[gamestate.whoPut] << aboutToMove << "棋子将被移动，请输入落点坐标(x-列 y-行):" << endl;
					cin >> x2 >> y2;*/
					//-----------------------------------------------------------------
					string input;
					cout << name[gamestate.whoPut] << aboutToMove << "棋子将被移动，请输入落点坐标(x-列 y-行)，输入q返回菜单：" << endl;
					if (!getline(cin, input)) {
						return;
					}
					if (input == "q" || input == "Q") {
						return;
					}
					stringstream ss(input);
					if (!(ss >>x2 >> y2)) {
						putAllowed = 0;
						wrongtype = 1;//1:格式错误；
						continue;
					}
					string extra;
					if (ss >> extra) {
						putAllowed = 0;
						wrongtype = 1;//1:格式错误；
						continue;
					}
					//-----------------------------------------------------------------

				}
			}
			if (ifMoveAllowed(x1, y1, x2, y2, gamestate.whoPut,gamestate,choice1,choice2,wrongtype)) {
				//接入一个被吃棋子的功能
				int killchess = gamestate.board[y2-1][x2-1];

				moveChess(x1, y1, x2, y2, gamestate);//行棋

				// 记录一次正式移动
				if (!appendMove(
					currentReplay,
					gamestate,
					x1, y1,
					x2, y2,
					killchess
				)) {
					cout << "录像容量或状态异常，无法继续记录！" << endl;
					system("pause");
				}

				//记录是否继续游戏-防止直接退出后读档依然是蓝方行动
				bool continueGame = true;

				//展示AI移动信息；
				if (gamestate.aiSide[gamestate.whoPut] != 0) {
					continueGame=showAiMove(x1, y1, x2, y2,killchess);
				}


				//判断胜负；
				// 判断游戏是否结束
				if (haswin(gamestate)) {

					// 展示最终棋盘及胜负信息
					congratulation(haswin(gamestate), gamestate.aiSide[gamestate.whoPut]==0);

					// 当前游戏已经结束
					hasGame = false;

					cout << "按Enter进入对局结束菜单：" << flush;

					string line;

					if (getline(cin, line)) {

						// 根据玩家选择决定是否重新开始
						replayRestart = endMenu(currentReplay);
					}

					return;
				}

				//开始下局;
				gamestate.randomNum = 0;
				gamestate.whoPut = 1 - gamestate.whoPut;
				gamestate.roundnum++;

				// 玩家要求暂停游戏
				if (!continueGame) {
					return;
				}
			}
			else {
				putAllowed = 0;
			}
		}
	}
	return;
}

// 操作说明***
void showInstructions() {

	int page = 1;

	while (true) {
		system("cls");

		cout << "==================================================" << endl;
		cout << "                 爱因斯坦棋操作说明" << endl;
		cout << "==================================================" << endl;
		cout << endl;

		switch (page) {

		case 1:
			cout << "【一、游戏规则】                          (1/4)" << endl;
			cout << endl;

			cout << "1. 棋盘与棋子" << endl;
			cout << "   游戏使用5×5棋盘，双方各有6枚棋子。" << endl;
			cout << "   R1~R6代表红方棋子，B1~B6代表蓝方棋子。" << endl;
			cout << "   红方从左上角出发，蓝方从右下角出发。" << endl;
			cout << "   红方先手，双方轮流行动。" << endl;
			cout << endl;

			cout << "2. 骰子与棋子选择" << endl;
			cout << "   每次行动前，系统自动投掷一次六面骰子。" << endl;
			cout << "   若对应编号的棋子存活，则必须移动该棋子。" << endl;
			cout << "   若该棋子已被吃掉，则可以选择编号比骰点" << endl;
			cout << "   小的最大存活棋子或比骰点大的最小存活棋子。" << endl;
			cout << "   若只有一种选择，则必须移动该棋子。" << endl;
			cout << endl;

			cout << "3. 移动与吃子" << endl;
			cout << "   红方可以向右、向下、向右下移动一格。" << endl;
			cout << "   蓝方可以向左、向上、向左上移动一格。" << endl;
			cout << "   若目标位置已有棋子，无论敌我均会被吃掉。" << endl;
			cout << endl;

			cout << "4. 胜利条件（满足任意一项即可）" << endl;
			cout << "   红方任意棋子到达右下角(5,5)。" << endl;
			cout << "   蓝方任意棋子到达左上角(1,1)。" << endl;
			cout << "   吃掉对方全部棋子。" << endl;

			break;

		case 2:
			cout << "【二、游戏设置与走棋操作】                (2/4)" << endl;
			cout << endl;

			cout << "1. 开始新游戏" << endl;
			cout << "   在主菜单输入1，依次选择红蓝双方的控制方式。" << endl;
			cout << "   输入0选择人类玩家，输入1~5选择不同的AI。" << endl;
			cout << "   支持双人对战、人机对战及AI对战。" << endl;
			cout << endl;

			cout << "2. 棋子布局" << endl;
			cout << "   1. 手动布局：依次输入各棋子的放置位置编号。" << endl;
			cout << "   2. 随机布局：由系统随机排列棋子。" << endl;
			cout << "   3. 推荐布局：使用系统预设的棋子排列。" << endl;
			cout << "   AI自动采用推荐布局，无需玩家操作。" << endl;
			cout << endl;

			cout << "3. 坐标说明" << endl;
			cout << "   x表示列，y表示行，坐标范围均为1~5。" << endl;
			cout << "   左上角为(1,1)，右下角为(5,5)。" << endl;
			cout << "   输入时使用空格分隔数字，无需输入括号和逗号。" << endl;
			cout << endl;

			cout << "4. 手动输入起点与终点" << endl;
			cout << "   输入格式：x1 y1 x2 y2" << endl;
			cout << "   例如输入：2 1 3 2" << endl;
			cout << "   表示将(2,1)处的棋子移动至(3,2)。" << endl;
			cout << endl;

			cout << "5. 自动确定起点" << endl;
			cout << "   系统自动确定待移动棋子，玩家只需输入终点。" << endl;
			cout << "   若有两枚可选棋子，则先输入棋子编号。" << endl;
			cout << "   输入格式：x2 y2    例如：3 2" << endl;

			break;

		case 3:
			cout << "【三、AI对战与存档管理】                  (3/4)" << endl;
			cout << endl;

			cout << "1. AI类型" << endl;

			for (int i = 1; i <= 5; i++) {
				cout << "   " << i << ". " << playerName[i] << endl;
			}

			cout << endl;

			cout << "2. AI对战" << endl;
			cout << "   AI将自动计算并执行走棋操作。" << endl;
			cout << "   每次AI行动后，系统将展示移动及吃子信息。" << endl;
			cout << "   AI行动后，按Enter继续游戏。" << endl;
			cout << "   输入Q并按回车可暂停游戏并返回主菜单。" << endl;
			cout << "   暂停后可通过主菜单保存当前游戏。" << endl;
			cout << "   部分AI需要一定的计算时间，请耐心等待。" << endl;
			cout << endl;

			cout << "3. 返回主菜单" << endl;
			cout << "   在人类玩家走棋输入时，输入Q或q返回主菜单。" << endl;
			cout << "   返回菜单后，当前游戏进度将暂时保留。" << endl;
			cout << "   在主菜单输入2即可继续游戏。" << endl;
			cout << endl;

			cout << "4. 保存与读取" << endl;
			cout << "   在主菜单输入3，选择存档位置并保存游戏。" << endl;
			cout << "   在主菜单输入4，选择已有存档并继续游戏。" << endl;
			cout << "   系统提供" << SAVE_COUNT<< "个独立存档位置。" << endl;
			cout << "   保存游戏时将同时保存本局历史录像。" << endl;
			cout << "   读取存档后可以继续原有录像记录。" << endl;
			cout << "   旧版存档的录像从读取位置开始记录。" << endl;
			cout << endl;

			cout << "5. 注意事项" << endl;
			cout << "   输入不合法时，请根据提示重新输入。" << endl;
			cout << "   非法移动不会改变当前骰点及行动方。" << endl;
			cout << "   退出程序前请及时保存游戏，以免进度丢失。" << endl;

			break;

		case 4:

			cout << "【四、录像回放】                          (4/4)" << endl;
			cout << endl;

			cout << "1. 查看录像" << endl;
			cout << "   每局游戏结束后，可以查看或保存本局录像。" << endl;
			cout << "   在主菜单输入6，可以观看已保存的历史录像。" << endl;
			cout << endl;

			cout << "2. 播放间隔" << endl;
			cout << "   播放前需要输入每一步的播放间隔。" << endl;
			cout << "   输入0，使用手动播放模式。" << endl;
			cout << "   输入1~60000，使用自动播放模式，单位为毫秒。" << endl;
			cout << "   例如输入1000，表示每秒前进一步。" << endl;
			cout << endl;

			cout << "3. 播放控制" << endl;
			cout << "   Enter/D    前进一步" << endl;
			cout << "   A          后退一步并暂停" << endl;
			cout << "   R          返回初始布局" << endl;
			cout << "   E          跳转至最终棋局" << endl;
			cout << "   S          重新设置播放间隔" << endl;
			cout << "   空格       暂停或恢复自动播放" << endl;
			cout << "   Q          退出录像" << endl;
			cout << endl;

			cout << "4. 保存录像" << endl;
			cout << "   游戏结束后可以选择独立保存本局录像。" << endl;
			cout << "   游戏存档和独立录像分别管理。" << endl;
			cout << "   覆盖已有录像前，系统将要求确认。" << endl;
			cout << endl;

			break;

		}

		cout << endl;
		cout << "==================================================" << endl;

		if (page > 1) {
			cout << "    A. 上一页";
		}

		if (page < 4) {
			cout << "    D. 下一页";
		}

		cout << "    Q. 返回主菜单" << endl;
		cout << "==================================================" << endl;
		cout << "请选择：";

		string input;

		if (!getline(cin, input)) {
			return;
		}

		if (input == "q" || input == "Q") {
			return;
		}

		if ((input == "a" || input == "A") && page > 1) {
			page--;
		}
		else if ((input == "d" || input == "D") && page < 4) {
			page++;
		}
		else {
			cout << "输入不合法，请重新选择！" << endl;
			system("pause");
		}
	}
}

//下列为多存档相关函数***
// 存档选择界面
int chooseSave(bool isSave) {

	while (true) {
		system("cls");

		cout << "==================================================" << endl;

		if (isSave) {
			cout << "                    保存游戏" << endl;
		}
		else {
			cout << "                    读取游戏" << endl;
		}

		cout << "==================================================" << endl;
		cout << endl;

		// 遍历所有存档
		for (int i = 1; i <= SAVE_COUNT; i++) {

			cout << "  存档" << i << "    ";

			// 文件不存在或无法打开
			if (!saveExists(i)) {
				cout << "[空存档或不可访问]" << endl;
				continue;
			}

			// 临时读取存档信息
			GameState temp;

			if (!loadGame(temp, i)) {
				cout << "[存档损坏]" << endl;
				continue;
			}

			// 显示回合数
			cout << "第" << temp.roundnum << "回合    ";

			// 显示行动方
			if (temp.whoPut == 0) {
				cout << "红方行动    ";
			}
			else {
				cout << "蓝方行动    ";
			}

			// 显示双方控制方式
			cout << playerName[temp.aiSide[0]]
				<< " vs "
				<< playerName[temp.aiSide[1]]
				<< endl;
		}

		cout << endl;
		cout << "==================================================" << endl;
		cout << "  Q. 返回主菜单" << endl;
		cout << endl;

		if (isSave) {
			cout << "请选择保存位置：";
		}
		else {
			cout << "请选择读取位置：";
		}

		int choice = readOption(SAVE_COUNT);

		// 取消操作
		if (choice == -1) {
			return -1;
		}

		// 排除0
		if (choice == 0) {
			cout << "存档编号不合法！" << endl;
			system("pause");
			continue;
		}

		// 读取时检查存档是否存在
		if (!isSave && !saveExists(choice)) {
			cout << "该位置没有可读取的存档！" << endl;
			system("pause");
			continue;
		}

		return choice;
	}
}
// 确认是否覆盖存档
bool confirmOverwrite() {

	while (true) {

		cout << endl;
		cout << "该位置已有存档，确认覆盖吗？(Y/N)：";

		string input;

		if (!getline(cin, input)) {
			return false;
		}

		if (input == "Y" || input == "y") {
			return true;
		}

		if (input == "N" || input == "n" ||
			input == "Q" || input == "q") {
			return false;
		}

		cout << "输入不合法，请输入Y或N！" << endl;
	}
}

//以下的代码关于回放功能***

//--------------------------------------------------
// 选择录像位置
//--------------------------------------------------

int chooseMovie(bool saving) {

	while (true) {

		system("cls");

		cout << "==================================================" << endl;

		if (saving) {

			cout << "                  保存本局录像" << endl;
		}
		else {

			cout << "                  查看历史录像" << endl;
		}

		cout << "==================================================" << endl;
		cout << endl;


		// 遍历所有录像位置
		for (int i = 1; i <= SAVE_COUNT; i++) {

			cout << "  录像" << i << "    ";

			Replay preview;

			// 空录像槽
			if (!movieExists(i)) {

				cout << "[空]" << endl;

				continue;
			}

			// 读取失败
			if (!loadMovie(preview, i)) {

				cout << "[录像损坏或不可读取]" << endl;

				continue;
			}


			// 获取初始棋局
			const GameState& s =
				preview.frames[0].state;

			// 显示双方控制方式
			cout << playerName[s.aiSide[0]]
				<< " vs "
				<< playerName[s.aiSide[1]]
				<< "    ";

			// 显示胜负
			if (preview.winner == 1) {

				cout << "红胜    ";
			}
			else {

				cout << "蓝胜    ";
			}

			// 显示完整录像或续局
			if (preview.fromStart) {

				cout << "完整录像    ";
			}
			else {

				cout << "读档续局    ";
			}

			// 显示总步数
			cout << preview.count - 1
				<< "步" << endl;
		}


		cout << endl;
		cout << "==================================================" << endl;

		cout << "  Q. 返回" << endl;
		cout << endl;

		if (saving) {

			cout << "请选择保存位置：";
		}
		else {

			cout << "请选择要观看的录像：";
		}

		int id = readOption(SAVE_COUNT);


		// 取消
		if (id == -1) {

			return -1;
		}

		// 不能选择0
		if (id == 0) {

			cout << "录像编号不合法！" << endl;

			system("pause");

			continue;
		}


		// 读取不存在的录像
		if (!saving && !movieExists(id)) {

			cout << "该位置没有录像！" << endl;

			system("pause");

			continue;
		}


		// 保存时检查覆盖
		if (saving && movieExists(id)) {

			cout << "该位置已有录像，确认覆盖吗？(Y/N)：";

			string answer;

			if (!getline(cin, answer)) {

				return -1;
			}

			if (answer != "Y" && answer != "y") {

				continue;
			}
		}

		return id;
	}
}

//--------------------------------------------------
// 浏览历史录像
//--------------------------------------------------

void browseMovies() {

	while (true) {

		// 选择录像
		int id = chooseMovie(false);

		// 返回主菜单
		if (id == -1) {

			return;
		}

		// 独立录像变量
		Replay movie;

		// 读取录像
		if (loadMovie(movie, id)) {

			// 播放录像
			playReplay(movie, playerName);
		}
		else {

			cout << "录像损坏或读取失败！" << endl;

			system("pause");
		}
	}
}

//--------------------------------------------------
// 游戏结束菜单
//--------------------------------------------------

bool endMenu(const Replay& r) {

	if (r.count < 1 || r.count > MAX_FRAMES) {

		return false;
	}

	while (true) {

		system("cls");

		// 获取双方信息
		const GameState& s =
			r.frames[0].state;


		cout << "==================================================" << endl;
		cout << "                    对局结束" << endl;
		cout << "==================================================" << endl;
		cout << endl;

		cout << "  红方："
			<< playerName[s.aiSide[0]]
			<< endl;

		cout << "  蓝方："
			<< playerName[s.aiSide[1]]
			<< endl;

		cout << endl;


		// 显示获胜方
		if (r.winner == 1) {

			cout << "  获胜方：红方" << endl;
		}
		else if (r.winner == -1) {

			cout << "  获胜方：蓝方" << endl;
		}


		// 显示记录步数
		if (r.fromStart) {

			cout << "  总步数："
				<< r.count - 1
				<< endl;
		}
		else {

			cout << "  续局记录步数："
				<< r.count - 1
				<< endl;
		}


		cout << endl;
		cout << "==================================================" << endl;
		cout << endl;

		cout << "             1. 查看本局录像" << endl;
		cout << "             2. 保存本局录像" << endl;
		cout << "             3. 再来一局" << endl;
		cout << "             0. 返回主菜单" << endl;

		cout << endl;
		cout << "==================================================" << endl;

		cout << "请选择：";

		int op = readOption(3);


		// 返回主菜单
		if (op == 0 || op == -1) {

			return false;
		}


		// 查看本局录像
		if (op == 1) {

			playReplay(r, playerName);
		}


		// 保存本局录像
		else if (op == 2) {

			int id = chooseMovie(true);

			if (id == -1) {

				continue;
			}

			if (saveMovie(r, id)) {

				cout << "录像已成功保存至录像"
					<< id << "！" << endl;
			}
			else {

				cout << "录像保存失败！" << endl;
			}

			system("pause");
		}


		// 再来一局
		else if (op == 3) {

			return true;
		}
	}
}

