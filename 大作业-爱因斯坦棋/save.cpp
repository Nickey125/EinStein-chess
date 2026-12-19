#include "save.h"
#include <fstream>
#include <string>
using namespace std;

//兼容多存档
// 根据存档编号生成文件名***
string getSaveName(int id) {
    if (id == 1) {
        return "save.txt";
    }

    return "save" + to_string(id) + ".txt";
}

// 检查存档文件是否能够打开***
bool saveExists(int id) {
    if (id < 1 || id > SAVE_COUNT) {
        return false;
    }

    ifstream fin(getSaveName(id));

    return fin.is_open();
}

//第一版的存档格式;
//EINSTEIN_V1 存档格式版本
//0 4 12 行动方、骰点、回合数
//0 1 1 红方控制方式、蓝方控制方式、自动输入
//1 2 3 0 0 棋盘
//4 5 0 0 0
//6 0 0 0 - 1
//0 0 0 - 2 - 3
//0 0 - 4 - 5 - 6

bool loadGame(GameState& gamestate, int id) {

    //ifstream fin("save.txt");

    //多存档兼容
    // 检查存档编号
    if (id < 1 || id > SAVE_COUNT) {
        return false;
    }

    ifstream fin(getSaveName(id));
    if (!fin.is_open()) {
        return false;
    }
    GameState temp;
    // 检查存档版本
    string version;
    if (!(fin >> version)) {
        return false;
    }
    if (version != "EINSTEIN_V1") {
        return false;
    }
    // 读取游戏状态
    if (!(fin >> temp.whoPut
        >> temp.randomNum
        >> temp.roundnum)) {
        return false;
    }
    // 读取双方控制方式
    if (!(fin >> temp.aiSide[0]
        >> temp.aiSide[1]
        >> temp.autoInput)) {
        return false;
    }
    // 检查行动方
    if (temp.whoPut != 0 && temp.whoPut != 1) {
        return false;
    }
    // 检查骰点
    if (temp.randomNum < 0 || temp.randomNum > 6) {
        return false;
    }
    // 检查回合数
    if (temp.roundnum < 0) {
        return false;
    }
    // 检查AI类型
    for (int i = 0; i < 2; i++) {
        if (temp.aiSide[i] < 0 || temp.aiSide[i] > 5) {
            return false;
        }
    }
    // 检查输入模式
    if (temp.autoInput != 0 && temp.autoInput != 1) {
        return false;
    }
    // 读取棋盘
    for (int i = 0; i < 5; i++) {
        for (int j = 0; j < 5; j++) {
            if (!(fin >> temp.board[i][j])) {
                return false;
            }
        }
    }
    // 检查是否存在多余数据
    string extra;
    if (fin >> extra) {
        return false;
    }
    if (fin.bad()) {
        return false;
    }
    // 重建存活信息
    if (!rebuildIfOnBoard(temp)) {
        return false;
    }
    // 排除已经结束的游戏
    if (haswin(temp) != 0) {
        return false;
    }
    // 所有检查通过后再替换当前游戏
    gamestate = temp;
    return true;
}

bool saveGame(const GameState& gamestate, int id) {
	//向save.txt
    
	//ofstream fout("save.txt");
    
    //多存档兼容
    // 检查存档编号
    if (id < 1 || id > SAVE_COUNT) {
        return false;
    }

    ofstream fout(getSaveName(id));
	// 判断文件是否成功打开
	if (!fout.is_open()) {
		return false;
	}

	// 保存存档版本
	fout << "EINSTEIN_V1" << '\n';

	// 保存当前游戏状态
	fout << gamestate.whoPut << " "
		<< gamestate.randomNum << " "
		<< gamestate.roundnum << '\n';

	// 保存双方控制方式
	fout << gamestate.aiSide[0] << " "
		<< gamestate.aiSide[1] << " "
		<< gamestate.autoInput << '\n';

	// 保存棋盘
	for (int i = 0; i < 5; i++) {
		for (int j = 0; j < 5; j++) {
			fout << gamestate.board[i][j] << " ";
		}
		fout << '\n';
	}

	fout.close();

	return !fout.fail();
}