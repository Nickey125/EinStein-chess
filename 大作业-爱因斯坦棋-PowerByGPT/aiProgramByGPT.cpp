#include "ai.h"
#include <algorithm>
#include <chrono>
#include <cmath>

// 复用 ai.cpp 的合法走法和模拟函数。坐标从 1 开始，board 按 [y][x] 访问。
int generateAllPut(const GameState&, Put[]);
void generatePut(int, int, const GameState&, Put[], int&);
int simulateMove(GameState&, const Put&);

namespace {
using Clock = std::chrono::steady_clock;
constexpr double WIN = 1.0;

// 每个骰点只算一次。对应棋子已被吃时，在上下两个可选编号中取较优值。
double diceMean(const GameState& s, int side, const double value[7]) {
    double sum = 0;
    for (int d = 1; d <= 6; ++d) {
        if (s.ifOnBoard[side][d]) sum += value[d];
        else {
            int lo = maxNear(d, side, s), hi = minNear(d, side, s);
            if (!lo || !hi) sum += value[lo + hi];
            else sum += std::max(value[lo], value[hi]);
        }
    }
    return sum / 6;
}

// 只评价尚未结束的局面。靠近终点时，每缩短一步带来的收益更大。
double evaluate(const GameState& s) {
    const double progress[] = {0, 95, 39, 16, 5};
    double power[2][7] = {}, total[2] = {}, lead[2] = {};
    for (int y = 0; y < 5; ++y) {
        for (int x = 0; x < 5; ++x) {
            int p = s.board[y][x];
            if (!p) continue;
            int side = p < 0, id = p + 7 * side;
            int dx = side ? x : 4 - x, dy = side ? y : 4 - y;
            double v = progress[std::max(dx, dy)] + (8 - dx - dy);
            total[side] += v;
            lead[side] = std::max(lead[side], v);

            // 棋子有机会出动时，检查能否吃掉对方前锋，以及是否有不吃己子的路线。
            int step = side ? -1 : 1, freeMoves = 0;
            double capture = 0;
            for (int k = 1; k <= 3; ++k) {
                int nx = x + step * (k & 1), ny = y + step * (k >> 1);
                if (nx < 0 || nx >= 5 || ny < 0 || ny >= 5) continue;
                int target = s.board[ny][nx];
                if (target * p <= 0) ++freeMoves;
                if (target * p < 0) {
                    int dist = side ? std::max(4 - nx, 4 - ny) : std::max(nx, ny);
                    capture = std::max(capture, 14 + progress[dist] * 0.8);
                }
            }
            power[side][id] = v + 2 * freeMoves + capture;
        }
    }

    double score[2];
    for (int side = 0; side < 2; ++side) {
        score[side] = 0.22 * total[side] + 0.38 * lead[side]
            + 1.6 * diceMean(s, side, power[side]) + 3 * s.ifOnBoard[side][0];
    }
    // 从即将掷骰的一方看，保留先手优势。静态估值始终低于确定胜局。
    return 0.97 * std::tanh((score[s.whoPut] - score[1 - s.whoPut] + 12) / 90);
}

struct Search {
    Clock::time_point deadline = Clock::now() + std::chrono::milliseconds(650);
    unsigned nodes = 0;
    bool stopped = false;

    // 掷骰前的期望值。先求每颗棋子的最佳走法，再按六个骰点合并，避免重复搜索。
    double expected(const GameState& s, int depth) {
        if ((++nodes & 255) == 0 && Clock::now() >= deadline) {
            stopped = true;
            return 0;
        }
        if (depth == 0) return evaluate(s);
        double best[7] = {};
        for (int id = 1; id <= 6; ++id) {
            if (!s.ifOnBoard[s.whoPut][id]) continue;
            int x = 0, y = 0, count = 0;
            findChess(id, s.whoPut, x, y, s);
            Put moves[3] = {};
            generatePut(x, y, s, moves, count);
            best[id] = -WIN;
            for (int i = count - 1; i >= 0; --i) {
                GameState next = s;
                if (simulateMove(next, moves[i])) {
                    best[id] = WIN;
                    break;
                }
                // simulateMove 已经交换行动方，所以对子局面的分数取负。
                best[id] = std::max(best[id], -expected(next, depth - 1));
                if (stopped) return 0;
            }
        }
        return diceMean(s, s.whoPut, best);
    }
};
}

Put aiProgramByGPT(const GameState& s) {
    if (s.randomNum < 1 || s.randomNum > 6 || haswin(s)) return {};
    Put moves[6] = {};
    int count = generateAllPut(s, moves);
    GameState children[6];
    for (int i = 0; i < count; ++i) {
        children[i] = s;
        // 到达终点或吃掉最后一子，直接获胜，无需参与评分。
        if (simulateMove(children[i], moves[i])) {
            moves[i].grade = 10000;
            return moves[i];
        }
    }
    if (count <= 1) return moves[0];

    Search search;
    Put answer = moves[0];
    // 包含当前一步，常规最多搜 5 层，残局最多 9 层。超时只采用上次完整结果。
    int limit = s.ifOnBoard[0][0] + s.ifOnBoard[1][0] <= 4 ? 9 : 5;
    for (int depth = 1; depth <= limit; ++depth) {
        double best = -2;
        int choice = 0;
        for (int i = 0; i < count; ++i) {
            double value = -search.expected(children[i], depth - 1);
            if (search.stopped) return answer;
            if (value > best) {
                best = value;
                choice = i;
            }
        }
        answer = moves[choice];
        answer.grade = static_cast<int>(std::round(10000 * best));
        if (best == WIN) break;
    }
    return answer;
}
