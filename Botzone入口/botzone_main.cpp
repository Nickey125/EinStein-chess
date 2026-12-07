#include <iostream>
#include <string>
#include "jsoncpp/json.h"
#include "game.h"
#include "ai.h"

using namespace std;

int main() {
    string line;
    if (!getline(cin, line)) {
        return 1;
    }

    Json::Reader reader;
    Json::Value input;
    if (!reader.parse(line, input)) {
        return 1;
    }

    const auto turnID = input["responses"].size();
    const Json::Value& request = input["requests"][turnID];

    int phase;
    const string phaseName = request["phase"].asString();
    if (phaseName == "layout") {
        phase = 0;
    }
    else if (phaseName == "move") {
        phase = 1;
    }
    else {
        return 1;
    }

    GameState gamestate;
    if (phase == 1) {
        gamestate.whoPut = request["color"].asInt();
        gamestate.randomNum = request["dice"].asInt();

        const Json::Value& board = request["board"];
        for (int row = 0; row < 5; ++row) {
            for (int col = 0; col < 5; ++col) {
                gamestate.board[row][col] = board[row][col].asInt();
            }
        }
    }

    //一步遍历，矫正蓝方的编号，并重建ifOnBoard;
    for (int i = 0; i <= 4; i++) {
        for (int k = 0; k <= 4; k++) {
            if (gamestate.board[i][k] == 0)continue;
            else if (gamestate.board[i][k] < 0) {
                //blue;
                gamestate.board[i][k] = -7 - gamestate.board[i][k];
                gamestate.ifOnBoard[1][0]++;
                gamestate.ifOnBoard[1][7 + gamestate.board[i][k]] = 1;
            }
            else {
                //red
                gamestate.ifOnBoard[0][0]++;
                gamestate.ifOnBoard[0][gamestate.board[i][k]] = 1;
            }
        }
    }

    //发送AI决策；
    Put output = ai(gamestate);

    //解析并返回决策后的移动方案Put;
    Json::Value result;
    result["response"]["x0"] = output.y1 - 1;
    result["response"]["y0"] = output.x1 - 1;
    result["response"]["x1"] = output.y2 - 1;
    result["response"]["y1"] = output.x2 - 1;

    Json::FastWriter writer;
    cout << writer.write(result);

    return 0;
}