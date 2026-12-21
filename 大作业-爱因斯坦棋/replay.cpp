#include "replay.h"


// 初始化录像
void beginReplay(
    Replay& r,
    const GameState& s,
    bool fromStart
) {
    // 初始布局作为第0帧
    r.count = 1;

    // 是否为完整录像
    r.fromStart = fromStart;

    // 游戏尚未结束
    r.winner = 0;

    // 清空第0帧原有信息
    r.frames[0] = ReplayFrame{};

    // 保存初始棋局
    r.frames[0].state = s;
}


// 添加一帧录像
bool appendMove(
    Replay& r,
    const GameState& s,
    int x1,
    int y1,
    int x2,
    int y2,
    int captured
) {
    // 防止数组越界或重复记录终局
    if (r.count < 1 ||
        r.count >= MAX_FRAMES ||
        r.winner != 0) {
        return false;
    }

    // 获取下一帧的引用
    ReplayFrame& f = r.frames[r.count];

    // 保存完整棋局
    f.state = s;

    // 保存移动信息
    f.x1 = x1;
    f.y1 = y1;
    f.x2 = x2;
    f.y2 = y2;

    // 保存吃子信息
    f.captured = captured;

    // 帧数增加
    r.count++;

    // 判断游戏是否已经结束
    r.winner = haswin(s);

    return true;
}