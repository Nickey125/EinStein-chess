#include<algorithm>
#include<string>
#include<iostream>
#include <random>
#include "game.h"

using namespace std;

int readOption(int high) { //通用数字选择器***
	string input;
	while (getline(cin, input)) {
		if (input == "q" || input == "Q") {
			return -1;
		}
		if (input.length() == 1 &&
			input[0] >= '0' &&
			input[0] <= '0' + high) {

			return input[0] - '0';
		}
		cout << "输入不合法，请输入0到"
			<< high << "之间的数字，或Q返回：";
	}
	return -1;
}


//检测移动合理性；
bool ifMoveAllowed(int x1, int y1, int x2, int y2, int who,const GameState& gamestate,int c1,int c2,int&wrongtype) {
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
					else wrongtype = 4;//4：移动方式不合规
				}
				else wrongtype = 3;//3：无可移动棋子
			}
			else { //who=1;蓝色；
				if (gamestate.board[y1 - 1][x1 - 1] < 0) {
					if ((x2 - x1) >= -1 && (x2 - x1) <= 0 &&
						(y2 - y1) >= -1 && (y2 - y1) <= 0 &&
						(x2 - x1) + (y2 - y1) != 0) {
						return 1;
					}
					else wrongtype = 4;//4：移动方式不合规
				}
				else wrongtype = 3;//3：无可移动棋子
			}
		}
		else wrongtype = 3;//3：无可移动棋子
	}
	else wrongtype = 2;//2：超出棋盘范围！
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
	return true;
}

/*--------------------------以下是布局阶段函数------------------------------*/
const int rowOf[7] = { 0, 0,0,0,1,1,2 };
const int colOf[7] = { 0, 0,1,2,0,1,0 };

//1.手动布局
int& slot(GameState& state, int side, int pos) { //位置查询函数，返回一个布局编号对应的位置;
	int r = rowOf[pos];
	int c = colOf[pos];

	if (side == 1) {
		return state.board[4 - r][4 - c];
	}

	return state.board[r][c];
}

void showLayout(const GameState& state, int side) { 
	string cell[5][5];//这里的棋盘要存储编号和棋子两种类型的数据，弃用gamestate中的board;

	// 将实际棋盘转换为显示字符串
	for (int r = 0; r < 5; r++) {
		for (int c = 0; c < 5; c++) {

			int value = state.board[r][c];

			if (value > 0) {
				cell[r][c] = "R" + to_string(value);
			}
			else if (value < 0) {
				cell[r][c] = "B" + to_string(value + 7);
			}
			else {
				cell[r][c] = "  ";
			}
		}
	}

	// 对当前阵营尚未放置棋子的格子进行编号
	for (int pos = 1; pos <= 6; pos++) {

		int r = rowOf[pos];
		int c = colOf[pos];

		if (side == 1) { //蓝方在此对称;
			r = 4 - r;
			c = 4 - c;
		}

		if (state.board[r][c] == 0) {
			cell[r][c] = " " + to_string(pos);
		}
	}

	// 打印棋盘
	system("cls");

	cout << "=====================================" << endl;
	cout << "             开局布局" << endl;
	cout << "=====================================" << endl;

	cout << endl;

	cout << "     1    2    3    4    5" << endl;
	cout << "  +----+----+----+----+----+" << endl;

	for (int i = 0; i < 5; i++) {
		cout << i + 1 << " ";

		for (int j = 0; j < 5; j++) {
			cout << "| " << cell[i][j] << " ";
		}

		cout << "|" << endl;
		cout << "  +----+----+----+----+----+" << endl;
	}

	cout << endl;
}

//布局函数;
bool setupLayout(GameState& state, int mode) {

	// 随机数引擎
	static mt19937 rng(random_device{}());

	// 推荐布局
	const int preset[2][6] = {
		{ 1,2,3,4,5,6 },
		{ 6,1,2,4,3,5 }
	};

	// 第一步：清空原有棋盘
	for (int i = 0; i < 5; i++) {
		for (int j = 0; j < 5; j++) {
			state.board[i][j] = 0;
		}
	}

	// 第二步：先红方，后蓝方
	for (int side = 0; side < 2; side++) {

		// 手动布局且当前方为人类玩家
		if (mode == 1 && state.aiSide[side] == 0) {

			// 依次放置1~6号棋子
			for (int num = 1; num <= 6; num++) {

				showLayout(state, side);

				while (true) {

					if (side == 0) {
						cout << "当前为红方布局" << endl;
						cout << "请选择R" << num;
					}
					else {
						cout << "当前为蓝方布局" << endl;
						cout << "请选择B" << num;
					}

					cout << "的放置位置（1~6）"
						<< "，输入Q取消：" << endl;

					int pos = readOption(6);

					// 取消布局
					if (pos == -1) {
						return false;
					}

					// 检查位置编号
					if (pos == 0) {
						cout << "请输入1~6之间的数字！" << endl;
						continue;
					}

					// 检查是否已经放置棋子
					if (slot(state, side, pos) != 0) {
						cout << "该位置已经被占用！" << endl;
						continue;
					}

					// 放置棋子
					slot(state, side, pos) = num - 7 * side;

					break;
				}
			}
		}

		// 自动布局
		else {

			int order[6] = { 1,2,3,4,5,6 };

			// 随机布局
			if (mode == 2 && state.aiSide[side] == 0) {
				shuffle(order, order + 6, rng);
			}

			// 推荐布局
			else {
				for (int i = 0; i < 6; i++) {
					order[i] = preset[side][i];
				}
			}

			// 将棋子写入棋盘
			for (int pos = 1; pos <= 6; pos++) {
				slot(state, side, pos)
					= order[pos - 1] - 7 * side;
			}
		}
	}

	// 第三步：重建棋子存活信息
	if (!rebuildIfOnBoard(state)) {
		return false;
	}

	// 第四步：检查双方棋子数量
	if (state.ifOnBoard[0][0] != 6 ||
		state.ifOnBoard[1][0] != 6) {
		return false;
	}

	return true;
}