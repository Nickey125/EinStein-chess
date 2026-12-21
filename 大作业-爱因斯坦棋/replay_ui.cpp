#include "replay.h"

#include <iostream>
#include <sstream>
#include <string>

#include <conio.h>
#include <chrono>
#include <thread>
#include <cstdlib>

using namespace std;


//--------------------------------------------------
// 1. 输入录像播放间隔
//--------------------------------------------------

static int readDelay() {

    string line;
    string extra;

    while (true) {

        cout << endl;
        cout << "请输入每一步的播放间隔（毫秒）：" << endl;
        cout << "  0          手动播放" << endl;
        cout << "  1~60000    自动播放" << endl;
        cout << "  Q          取消" << endl;
        cout << "请输入：" << flush;

        if (!getline(cin, line)) {
            return -1;
        }

        if (line == "Q" || line == "q") {
            return -1;
        }

        stringstream ss(line);

        int n;

        if ((ss >> n) &&
            !(ss >> extra) &&
            n >= 0 &&
            n <= 60000) {

            return n;
        }

        cout << "输入不合法，请重新输入！" << endl;
    }
}


//--------------------------------------------------
// 2. 将棋子编号转换为显示字符串
//--------------------------------------------------

static string piece(int n) {

    if (n == 0) {
        return "  ";
    }

    if (n > 0) {
        return "R" + to_string(n);
    }

    return "B" + to_string(n + 7);
}


//--------------------------------------------------
// 3. 绘制指定录像帧
//--------------------------------------------------

static void drawFrame(
    const Replay& r,
    int i,
    int ms,
    const string names[]
) {

    // 获取当前帧
    const ReplayFrame& f = r.frames[i];

    // 获取当前棋局
    const GameState& s = f.state;

    system("cls");

    cout << "==================================================" << endl;
    cout << "                    对局回放" << endl;
    cout << "==================================================" << endl;
    cout << endl;

    // 显示双方控制方式
    cout << "红方：" << names[s.aiSide[0]]
        << "    VS    "
        << "蓝方：" << names[s.aiSide[1]]
        << endl;

    // 是否为旧存档续局
    if (!r.fromStart) {

        cout << "录像类型：读档续局" << endl;

        cout << "起始回合："
            << r.frames[0].state.roundnum
            << endl;
    }

    cout << endl;

    // 绘制棋盘
    cout << "     1    2    3    4    5" << endl;

    for (int y = 0; y < 5; y++) {

        cout << "  +----+----+----+----+----+" << endl;

        cout << y + 1 << " |";

        for (int x = 0; x < 5; x++) {

            cout << " "
                << piece(s.board[y][x])
                << " |";
        }

        cout << endl;
    }

    cout << "  +----+----+----+----+----+" << endl;
    cout << endl;


    // 总步数
    int steps = r.count - 1;

    // 进度条长度为20
    int bars = 0;
    int percent = 0;

    if (steps > 0) {
        bars = i * 20 / steps;
        percent = i * 100 / steps;
    }

    cout << "回放进度：第 "
        << i << " / " << steps
        << " 步" << endl;

    cout << "["
        << string(bars, '#')
        << string(20 - bars, '-')
        << "] "
        << percent << "%"
        << endl;

    cout << endl;


    // 第0帧
    if (i == 0) {

        if (r.fromStart) {
            cout << "当前为初始布局。" << endl;
        }
        else {
            cout << "当前为读取存档时的棋局。" << endl;
        }
    }

    // 展示本次移动信息
    else {

        cout << "行动方："
            << (s.whoPut == 0 ? "红方" : "蓝方")
            << endl;

        cout << "骰子点数："
            << s.randomNum
            << endl;

        cout << "移动棋子："
            << piece(s.board[f.y2 - 1][f.x2 - 1])
            << endl;

        cout << "移动路径：("
            << f.x1 << "," << f.y1
            << ") -> ("
            << f.x2 << "," << f.y2
            << ")" << endl;

        cout << "吃子情况：";

        if (f.captured == 0) {
            cout << "无" << endl;
        }
        else {
            cout << piece(f.captured) << endl;
        }
    }


    // 最后一帧
    if (i == steps) {

        cout << endl;

        if (r.winner == 1) {
            cout << "红方获胜！" << endl;
        }
        else if (r.winner == -1) {
            cout << "蓝方获胜！" << endl;
        }
        else {
            cout << "录像播放结束。" << endl;
        }

        cout << "按R可以重新播放。" << endl;
    }

    cout << endl;


    // 显示当前播放模式
    if (ms == 0) {

        cout << "播放模式：手动播放" << endl;
    }
    else {

        cout << "播放间隔："
            << ms << " ms";

        if (i == steps) {
            cout << "（已停止）";
        }

        cout << endl;
    }

    cout << endl;

    cout << "==================================================" << endl;
    cout << "Enter/D. 下一步    A. 上一步" << endl;
    cout << "R. 返回开局        E. 跳转终局" << endl;
    cout << "S. 修改间隔        空格. 暂停/恢复" << endl;
    cout << "Q. 退出录像" << endl;
    cout << "==================================================" << endl;

    cout << flush;
}


//--------------------------------------------------
// 4. 等待按键或自动播放时间结束
//--------------------------------------------------

static int nextKey(int delay) {

    using namespace chrono;

    // 计算当前帧的结束时刻
    auto end = steady_clock::now()
        + milliseconds(delay);

    while (true) {

        // 手动播放，或检测到键盘输入
        if (delay == 0 || _kbhit()) {

            int key = _getch();

            // 忽略方向键等扩展按键
            if (key == 0 || key == 224) {

                _getch();

                continue;
            }

            return key;
        }

        // 计算剩余等待时间
        auto left = end - steady_clock::now();

        // 时间结束，视为按下回车
        if (left <= steady_clock::duration::zero()) {

            return '\r';
        }

        // 每次最多休眠10毫秒
        if (left > milliseconds(10)) {

            this_thread::sleep_for(
                milliseconds(10)
            );
        }
        else {

            this_thread::sleep_for(left);
        }
    }
}


//--------------------------------------------------
// 5. 录像播放主函数
//--------------------------------------------------

void playReplay(
    const Replay& r,
    const string names[]
) {

    // 检查录像帧数
    if (r.count < 1 || r.count > MAX_FRAMES) {
        return;
    }

    // 输入播放间隔
    int ms = readDelay();

    // 取消播放
    if (ms < 0) {
        return;
    }

    // 记录上一次的自动播放速度
    int last = ms ? ms : 500;

    // 当前帧编号
    int i = 0;


    while (true) {

        // 显示当前帧
        drawFrame(r, i, ms, names);

        int key;

        // 最后一帧停止自动前进
        if (i == r.count - 1) {
            key = nextKey(0);
        }
        else {
            key = nextKey(ms);
        }


        // Q：退出录像
        if (key == 'q' || key == 'Q') {
            return;
        }


        // S：重新设置播放间隔
        else if (key == 's' || key == 'S') {

            int value = readDelay();

            // 输入Q时保持原来的速度
            if (value >= 0) {
                ms = value;
            }

            // 记住最近一次自动播放速度
            if (ms > 0) {
                last = ms;
            }
        }


        // 空格：暂停或恢复播放
        else if (key == ' ') {

            if (ms > 0) {
                ms = 0;
            }
            else {
                ms = last;
            }
        }


        // R：返回初始布局
        else if (key == 'r' || key == 'R') {

            i = 0;
        }


        // E：跳转到最后一帧
        else if (key == 'e' || key == 'E') {

            i = r.count - 1;
        }


        // A：后退一步
        else if (key == 'a' || key == 'A') {

            if (i > 0) {
                i--;
            }

            // 后退后暂停自动播放
            ms = 0;
        }


        // 回车或D：前进一步
        else if (key == '\r' ||
            key == 'd' ||
            key == 'D') {

            if (i + 1 < r.count) {
                i++;
            }
        }
    }
}