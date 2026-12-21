//#include "save.h"
//#include <fstream>
//#include <string>
//using namespace std;
//
////兼容多存档
//// 根据存档编号生成文件名***
//string getSaveName(int id) {
//    if (id == 1) {
//        return "save.txt";
//    }
//
//    return "save" + to_string(id) + ".txt";
//}
//
//// 检查存档文件是否能够打开***
//bool saveExists(int id) {
//    if (id < 1 || id > SAVE_COUNT) {
//        return false;
//    }
//
//    ifstream fin(getSaveName(id));
//
//    return fin.is_open();
//}
//
////第一版的存档格式;
////EINSTEIN_V1 存档格式版本
////0 4 12 行动方、骰点、回合数
////0 1 1 红方控制方式、蓝方控制方式、自动输入
////1 2 3 0 0 棋盘
////4 5 0 0 0
////6 0 0 0 - 1
////0 0 0 - 2 - 3
////0 0 - 4 - 5 - 6
//
//bool loadGame(GameState& gamestate, int id) {
//
//    //ifstream fin("save.txt");
//
//    //多存档兼容
//    // 检查存档编号
//    if (id < 1 || id > SAVE_COUNT) {
//        return false;
//    }
//
//    ifstream fin(getSaveName(id));
//    if (!fin.is_open()) {
//        return false;
//    }
//    GameState temp;
//    // 检查存档版本
//    string version;
//    if (!(fin >> version)) {
//        return false;
//    }
//    if (version != "EINSTEIN_V1") {
//        return false;
//    }
//    // 读取游戏状态
//    if (!(fin >> temp.whoPut
//        >> temp.randomNum
//        >> temp.roundnum)) {
//        return false;
//    }
//    // 读取双方控制方式
//    if (!(fin >> temp.aiSide[0]
//        >> temp.aiSide[1]
//        >> temp.autoInput)) {
//        return false;
//    }
//    // 检查行动方
//    if (temp.whoPut != 0 && temp.whoPut != 1) {
//        return false;
//    }
//    // 检查骰点
//    if (temp.randomNum < 0 || temp.randomNum > 6) {
//        return false;
//    }
//    // 检查回合数
//    if (temp.roundnum < 0) {
//        return false;
//    }
//    // 检查AI类型
//    for (int i = 0; i < 2; i++) {
//        if (temp.aiSide[i] < 0 || temp.aiSide[i] > 5) {
//            return false;
//        }
//    }
//    // 检查输入模式
//    if (temp.autoInput != 0 && temp.autoInput != 1) {
//        return false;
//    }
//    // 读取棋盘
//    for (int i = 0; i < 5; i++) {
//        for (int j = 0; j < 5; j++) {
//            if (!(fin >> temp.board[i][j])) {
//                return false;
//            }
//        }
//    }
//    // 检查是否存在多余数据
//    string extra;
//    if (fin >> extra) {
//        return false;
//    }
//    if (fin.bad()) {
//        return false;
//    }
//    // 重建存活信息
//    if (!rebuildIfOnBoard(temp)) {
//        return false;
//    }
//    // 排除已经结束的游戏
//    if (haswin(temp) != 0) {
//        return false;
//    }
//    // 所有检查通过后再替换当前游戏
//    gamestate = temp;
//    return true;
//}
//
//bool saveGame(const GameState& gamestate, int id) {
//	//向save.txt
//    
//	//ofstream fout("save.txt");
//    
//    //多存档兼容
//    // 检查存档编号
//    if (id < 1 || id > SAVE_COUNT) {
//        return false;
//    }
//
//    ofstream fout(getSaveName(id));
//	// 判断文件是否成功打开
//	if (!fout.is_open()) {
//		return false;
//	}
//
//	// 保存存档版本
//	fout << "EINSTEIN_V1" << '\n';
//
//	// 保存当前游戏状态
//	fout << gamestate.whoPut << " "
//		<< gamestate.randomNum << " "
//		<< gamestate.roundnum << '\n';
//
//	// 保存双方控制方式
//	fout << gamestate.aiSide[0] << " "
//		<< gamestate.aiSide[1] << " "
//		<< gamestate.autoInput << '\n';
//
//	// 保存棋盘
//	for (int i = 0; i < 5; i++) {
//		for (int j = 0; j < 5; j++) {
//			fout << gamestate.board[i][j] << " ";
//		}
//		fout << '\n';
//	}
//
//	fout.close();
//
//	return !fout.fail();
//}

#include "save.h"

#include <fstream>
#include <sstream>
#include <cstdio>
#include <climits>

#define NOMINMAX
#include <windows.h>

using namespace std;


// 判断存档编号是否合法
static bool validId(int id) {

    return id >= 1 && id <= SAVE_COUNT;
}


// 游戏存档文件名
string getSaveName(int id) {

    if (id == 1) {
        return "save.txt";
    }

    return "save" + to_string(id) + ".txt";
}


// 录像文件名
static string movieName(int id) {

    return "replay" + to_string(id) + ".txt";
}


// 检查文件是否已经存在
static bool occupied(const string& path) {

    if (GetFileAttributesA(path.c_str())
        != INVALID_FILE_ATTRIBUTES) {

        return true;
    }

    return GetLastError() != ERROR_FILE_NOT_FOUND;
}


// 判断游戏存档是否存在
bool saveExists(int id) {

    return validId(id) &&
        occupied(getSaveName(id));
}


// 判断录像文件是否存在
bool movieExists(int id) {

    return validId(id) &&
        occupied(movieName(id));
}

// 写入一个完整游戏状态
static void writeState(
    ostream& out,
    const GameState& s
) {

    // 行动方、骰点、回合数
    out << s.whoPut << " "
        << s.randomNum << " "
        << s.roundnum << '\n';

    // 红方控制方式、蓝方控制方式、输入模式
    out << s.aiSide[0] << " "
        << s.aiSide[1] << " "
        << s.autoInput << '\n';

    // 保存完整棋盘
    for (int i = 0; i < 5; i++) {

        for (int j = 0; j < 5; j++) {

            out << s.board[i][j] << " ";
        }

        out << '\n';
    }
}


// 读取一个完整游戏状态
static bool readState(
    istream& in,
    GameState& s
) {

    // 读取基本信息
    if (!(in >> s.whoPut
        >> s.randomNum
        >> s.roundnum
        >> s.aiSide[0]
        >> s.aiSide[1]
        >> s.autoInput)) {

        return false;
    }

    // 检查行动方
    if (s.whoPut < 0 || s.whoPut > 1) {

        return false;
    }

    // 检查骰点
    if (s.randomNum < 0 || s.randomNum > 6) {

        return false;
    }

    // 检查回合数，并为后续递增留出空间
    if (s.roundnum < 0 ||
        s.roundnum > INT_MAX - MAX_FRAMES) {

        return false;
    }

    // 检查AI类型
    for (int i = 0; i < 2; i++) {

        if (s.aiSide[i] < 0 ||
            s.aiSide[i] > 5) {

            return false;
        }
    }

    // 检查输入模式
    if (s.autoInput < 0 || s.autoInput > 1) {

        return false;
    }

    // 读取棋盘
    for (int i = 0; i < 5; i++) {

        for (int j = 0; j < 5; j++) {

            if (!(in >> s.board[i][j])) {

                return false;
            }
        }
    }

    // 重建棋子存活信息
    if (!rebuildIfOnBoard(s)) {

        return false;
    }

    return true;
}

// 比较棋盘及双方设置
static bool samePosition(
    const GameState& a,
    const GameState& b
) {

    // 检查双方控制方式
    if (a.aiSide[0] != b.aiSide[0] ||
        a.aiSide[1] != b.aiSide[1] ||
        a.autoInput != b.autoInput) {

        return false;
    }

    // 检查棋盘
    for (int i = 0; i < 5; i++) {

        for (int j = 0; j < 5; j++) {

            if (a.board[i][j] != b.board[i][j]) {

                return false;
            }
        }
    }

    return true;
}


// 写入完整录像
static void writeHistory(
    ostream& out,
    const Replay& r
) {

    // 写入录像基本信息
    out << r.count << " "
        << r.fromStart << " "
        << r.winner << '\n';

    // 依次写入每一帧
    for (int i = 0; i < r.count; i++) {

        const ReplayFrame& f = r.frames[i];

        // 写入移动信息
        out << f.x1 << " "
            << f.y1 << " "
            << f.x2 << " "
            << f.y2 << " "
            << f.captured << '\n';

        // 写入完整棋局
        writeState(out, f.state);
    }
}

// 检查录像中的一步是否合法
static bool checkMove(
    const ReplayFrame& f,
    GameState expected
) {

    const GameState& s = f.state;

    // 检查行动方与回合数
    if (s.whoPut != expected.whoPut ||
        s.roundnum != expected.roundnum) {

        return false;
    }

    // 正式移动必须有骰点
    if (s.randomNum == 0) {

        return false;
    }

    // 若上一状态已经投骰，骰点必须一致
    if (expected.randomNum != 0 &&
        expected.randomNum != s.randomNum) {

        return false;
    }

    expected.randomNum = s.randomNum;

    // 获取合法候选棋子
    int a = 0;
    int b = 0;
    int n = 0;

    getChoices(expected, a, b, n);

    int error = 0;

    // 检查移动是否合法
    if (!ifMoveAllowed(
        f.x1, f.y1,
        f.x2, f.y2,
        s.whoPut,
        expected,
        a, b,
        error
    )) {

        return false;
    }

    // 检查吃子信息
    if (expected.board[f.y2 - 1][f.x2 - 1]
        != f.captured) {

        return false;
    }

    // 模拟这一步
    moveChess(
        f.x1, f.y1,
        f.x2, f.y2,
        expected
    );

    // 检查移动后的棋盘是否与录像一致
    return samePosition(expected, s);
}

// 读取并检查录像
static bool readHistory(
    istream& in,
    Replay& r,
    GameState* live
) {

    // 读取录像基本信息
    if (!(in >> r.count
        >> r.fromStart
        >> r.winner)) {

        return false;
    }

    // 防止帧数异常和数组越界
    if (r.count < 1 ||
        r.count > MAX_FRAMES) {

        return false;
    }

    // 保存预期的下一步行动状态
    GameState next;


    for (int i = 0; i < r.count; i++) {

        ReplayFrame& f = r.frames[i];

        // 读取移动信息
        if (!(in >> f.x1
            >> f.y1
            >> f.x2
            >> f.y2
            >> f.captured)) {

            return false;
        }

        // 读取完整棋盘
        if (!readState(in, f.state)) {

            return false;
        }


        // 第0帧特殊检查
        if (i == 0) {

            // 初始帧没有移动信息
            if (f.x1 != 0 ||
                f.y1 != 0 ||
                f.x2 != 0 ||
                f.y2 != 0 ||
                f.captured != 0) {

                return false;
            }

            // 初始帧不能已经结束
            if (haswin(f.state) != 0) {

                return false;
            }

            // 从开局开始的完整录像
            if (r.fromStart) {

                if (f.state.roundnum != 0 ||
                    f.state.whoPut != 0 ||
                    f.state.randomNum != 0 ||
                    f.state.ifOnBoard[0][0] != 6 ||
                    f.state.ifOnBoard[1][0] != 6) {

                    return false;
                }
            }
        }

        // 从第1帧开始检查移动
        else {

            if (!checkMove(f, next)) {

                return false;
            }
        }


        // 获取当前帧状态
        next = f.state;

        int win = haswin(next);

        // 游戏结束后不能继续出现新的移动
        if (i + 1 < r.count && win != 0) {

            return false;
        }

        // 最后一帧的获胜方必须正确
        if (i + 1 == r.count &&
            win != r.winner) {

            return false;
        }

        // 推算下一步游戏状态
        if (i > 0 && win == 0) {

            next.whoPut = 1 - next.whoPut;

            next.randomNum = 0;

            next.roundnum++;
        }
    }


    // 独立终局录像必须已经产生胜负
    if (live == nullptr) {

        return r.winner != 0;
    }


    // 游戏存档必须尚未结束
    if (r.winner != 0) {

        return false;
    }

    // 比较存档中的当前棋盘
    if (!samePosition(next, *live)) {

        return false;
    }

    // 比较行动方及回合数
    if (next.whoPut != live->whoPut ||
        next.roundnum != live->roundnum) {

        return false;
    }

    // 若已经产生了确定骰点，需保证一致
    if (next.randomNum != 0 &&
        next.randomNum != live->randomNum) {

        return false;
    }

    return true;
}

// 统一解析游戏存档及录像文件
static bool parse(
    istream& in,
    GameState* live,
    Replay& r
) {

    string version;
    string extra;

    // 读取文件版本
    if (!(in >> version)) {

        return false;
    }


    // 读取游戏存档
    if (live != nullptr) {

        // 读取当前游戏状态
        if (!readState(in, *live)) {

            return false;
        }

        // 游戏存档不能已经结束
        if (haswin(*live) != 0) {

            return false;
        }


        // 兼容旧版存档
        if (version == "EINSTEIN_V1") {

            beginReplay(r, *live, false);
        }

        // 新版存档
        else if (version == "EINSTEIN_V2") {

            if (!readHistory(in, r, live)) {

                return false;
            }
        }

        // 未知版本
        else {

            return false;
        }
    }


    // 读取独立录像
    else {

        if (version != "EINSTEIN_REPLAY_V1") {

            return false;
        }

        if (!readHistory(in, r, nullptr)) {

            return false;
        }
    }


    // 检查多余数据
    if (in >> extra) {

        return false;
    }

    return in.eof() && !in.bad();
}


// 统一写入游戏存档或独立录像
static bool storeFile(
    const string& path,
    const GameState* s,
    const Replay& r
) {

    // 检查录像帧数
    if (r.count < 1 ||
        r.count > MAX_FRAMES) {

        return false;
    }


    // 先将所有数据写入字符串流
    ostringstream out;

    // 写入版本信息
    if (s != nullptr) {

        out << "EINSTEIN_V2\n";

        // 写入当前游戏状态
        writeState(out, *s);
    }
    else {

        out << "EINSTEIN_REPLAY_V1\n";
    }

    // 写入历史录像
    writeHistory(out, r);

    if (!out) {

        return false;
    }


    // 在写入文件前进行一次完整校验
    istringstream check(out.str());

    GameState temp;
    Replay history;

    if (!parse(
        check,
        s ? &temp : nullptr,
        history
    )) {

        return false;
    }


    // 创建临时文件
    string tmp = path + ".tmp";

    ofstream file(tmp);

    if (!file.is_open()) {

        return false;
    }

    // 写入数据
    file << out.str();

    file.close();


    // 确保成功写入后再替换原文件
    if (!file ||
        !MoveFileExA(
            tmp.c_str(),
            path.c_str(),
            MOVEFILE_REPLACE_EXISTING |
            MOVEFILE_WRITE_THROUGH
        )) {

        // 写入或替换失败，清理临时文件
        std::remove(tmp.c_str());

        return false;
    }

    return true;
}

//--------------------------------------------------
// 保存游戏
//--------------------------------------------------

bool saveGame(
    const GameState& s,
    int id,
    const Replay& r
) {

    if (!validId(id)) {

        return false;
    }

    return storeFile(
        getSaveName(id),
        &s,
        r
    );
}


//--------------------------------------------------
// 读取游戏
//--------------------------------------------------

bool loadGame(
    GameState& s,
    int id,
    Replay* history
) {

    if (!validId(id)) {

        return false;
    }

    ifstream in(getSaveName(id));

    if (!in.is_open()) {

        return false;
    }

    // 使用临时状态，防止损坏当前游戏
    GameState temp;

    Replay r;

    if (!parse(in, &temp, r)) {

        return false;
    }

    // 全部检查通过后正式赋值
    s = temp;

    // 如果需要，同时返回录像
    if (history != nullptr) {

        *history = r;
    }

    return true;
}


//--------------------------------------------------
// 保存独立录像
//--------------------------------------------------

bool saveMovie(
    const Replay& r,
    int id
) {

    if (!validId(id)) {

        return false;
    }

    return storeFile(
        movieName(id),
        nullptr,
        r
    );
}


//--------------------------------------------------
// 读取独立录像
//--------------------------------------------------

bool loadMovie(
    Replay& r,
    int id
) {

    if (!validId(id)) {

        return false;
    }

    ifstream in(movieName(id));

    if (!in.is_open()) {

        return false;
    }

    Replay temp;

    if (!parse(in, nullptr, temp)) {

        return false;
    }

    r = temp;

    return true;
}