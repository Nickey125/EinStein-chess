#include <iostream>
#include <string>
#include "jsoncpp/json.h"
#include "game.h"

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

    return 0;
}