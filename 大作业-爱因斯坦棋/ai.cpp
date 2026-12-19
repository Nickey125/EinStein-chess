#include<math.h>
#include <algorithm>
#include <random>
#include<vector>
#include "game.h"
#include "ai.h"
using namespace std;

Put getBestMove(const vector<Node>& tree, int root);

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

		//异常检测***
		if (numofput <= 0 || numofput > 6) {
			throw std::logic_error("合法走法数量异常");
		}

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

//<--------------------此下开始准备完成MCTS ------------------>
//创建节点（将一个gamestate转化为一个节点）
int createNode(vector<Node>& tree, const GameState& gamestate, int parent) {
	Node node;
	node.state = gamestate;
	node.parent = parent;
	
	//在非终点时生成走法
	if (haswin(gamestate) == 0 && gamestate.randomNum != 0) {
		node.numofput = generateAllPut(gamestate, node.moves);
	}
	int index = static_cast<int>(tree.size());//类型转化，为什么不直接return?减少计算；
	tree.push_back(node);
	return index; //返回节点编号
}

//拓展节点
int expand(vector<Node>& tree, int current, int index) { //当前节点编号，与拓展分支编号(调用哪个moves);
	GameState next = tree[current].state;//下一步？
	//扩展决策节点
	if (next.randomNum == 0) {
		next.randomNum = index + 1;
	}
	else { //拓展机会节点
		simulateMove(next, tree[current].moves[index]);
	}
	int newNode = createNode(tree, next, current);
	tree[current].child[index] = newNode;
	return newNode; //返回新节点编号;
}

//UCT计算函数***
double calculateUCT(
	const Node& parent,
	const Node& child,
	int aiSide
) {
	if (child.visits == 0)
		return numeric_limits<double>::infinity();

	double rate =
		1.0 * child.wins / child.visits;

	if (parent.state.whoPut != aiSide) {
		rate = 1.0 - rate;
	}

	double C = sqrt(2.0);

	double exploration =
		C * sqrt(
			log(parent.visits) / child.visits
		);

	return rate + exploration;
}

int selectAndExpand( //选择与拓展函数***
	vector<Node>& tree,
	int root,
	int aiSide
) {
	// 从根节点开始搜索
	int current = root;

	while (true) {

		// 1. 判断是否已经到达终局节点
		if (haswin(tree[current].state) != 0) {
			return current;
		}

		// 2. 机会节点：尚未掷骰
		if (tree[current].state.randomNum == 0) {

			// 等概率选择骰子1~6，对应数组下标0~5
			int index = randomInt(0, 5);

			// 对应骰子结果尚未扩展
			if (tree[current].child[index] == -1) {
				return expand(tree, current, index);
			}

			// 已经扩展，继续向下搜索
			current = tree[current].child[index];

			continue;
		}

		// 3. 决策节点：已经掷骰

		int numofput = tree[current].numofput;

		// 异常检查
		if (numofput <= 0 || numofput > 6) {
			throw logic_error("决策节点合法行动数量异常");
		}

		// 3.1 优先寻找能够直接获胜的行动
		for (int i = 0; i < numofput; i++) {

			if (winnextstep(
				tree[current].moves[i],
				tree[current].state
			)) {

				// 获胜行动尚未扩展
				if (tree[current].child[i] == -1) {
					return expand(tree, current, i);
				}

				// 获胜行动已经扩展，直接返回终局节点
				return tree[current].child[i];
			}
		}

		// 3.2 寻找尚未扩展的行动
		for (int i = 0; i < numofput; i++) {

			if (tree[current].child[i] == -1) {

				return expand(tree, current, i);
			}
		}

		// 3.3 所有行动均已扩展，使用UCT选择子节点
		int bestChild = -1;

		double bestValue =
			-numeric_limits<double>::infinity();

		for (int i = 0; i < numofput; i++) {

			int child = tree[current].child[i];

			double value = calculateUCT(
				tree[current],
				tree[child],
				aiSide
			);

			if (value > bestValue) {

				bestValue = value;

				bestChild = child;
			}
		}

		// 异常检查
		if (bestChild == -1) {
			throw logic_error("UCT未找到有效子节点");
		}

		// 4. 进入选中的子节点，继续向下搜索
		current = bestChild;
	}
}

void backpropagation(//反向传播，将胜利数据同步到父节点***
	vector<Node>& tree,
	int current,
	int result,
	int aiSide
) {
	int winFlag = 1 - 2 * aiSide;

	while (current != -1) {

		tree[current].visits++;

		if (result == winFlag) {
			tree[current].wins++;
		}

		current = tree[current].parent;
	}
}

Put MCTS( //MCTS主函数***
	const GameState& gamestate,
	int times
) {
	int aiSide = gamestate.whoPut;

	vector<Node> tree;

	tree.reserve(times + 1);

	int root = createNode(
		tree, gamestate, -1
	);

	for (int i = 0; i < times; i++) {

		// 1. 选择
		// 2. 扩展
		int current = selectAndExpand(
			tree, root, aiSide
		);

		// 3. 模拟
		int result = simulation(
			tree[current].state
		);

		// 4. 反向传播
		backpropagation(
			tree, current, result, aiSide
		);
	}

	// 最终选择访问次数最多的行动
	return getBestMove(tree, root);
}

Put getBestMove( //决定最终落子***
	const vector<Node>& tree,
	int root
) {
	int bestIndex = -1;
	int maxVisits = -1;

	for (int i = 0;
		i < tree[root].numofput;
		i++) {

		int child = tree[root].child[i];

		if (child == -1)
			continue;

		if (tree[child].visits > maxVisits) {

			maxVisits = tree[child].visits;

			bestIndex = i;
		}
	}

	if (bestIndex == -1) {
		throw logic_error("未找到有效搜索结果");
	}

	return tree[root].moves[bestIndex];
}



Put ai(const GameState& gamestate) { //ai主程序；
	Put putchess[6] = {};
	int numofput = generateAllPut(gamestate,putchess);

	//直接胜利检测***
	for (int i = 0; i < numofput; i++) {
		if (winnextstep(putchess[i], gamestate)) {
			return putchess[i];
		}
	}

	//MCTS蒙特卡洛不支持
	if (gamestate.aiSide[gamestate.whoPut] == 3) {
		return MCTS(gamestate, 6000);
	}
	
	//此处提供由GPT编写并训练的两个神经网络模型
	const int mode = gamestate.aiSide[gamestate.whoPut];
	if (mode == 4) return aiV32(gamestate);
	if (mode == 5) return aiV41(gamestate);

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

int easyjudge(const GameState& gamestateold, const Put& putchess) {
	int grade = 1;
	GameState gamestate = gamestateold;
	moveChess(putchess.x1, putchess.y1, putchess.x2, putchess.y2, gamestate);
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