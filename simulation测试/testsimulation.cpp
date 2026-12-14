#include<iostream>
#include"ai.h"
#include"game.h"
using namespace std;
int main() {
	GameState gamestate;
	int redWin = 0;
	int blueWin = 0;
	for (int i = 0; i < 10000; i++) {

		int result = simulation(gamestate);

		if (result == 1)
			redWin++;

		else if (result == -1)
			blueWin++;
	}
	cout << "Red:" << redWin << endl;
	cout << "Blue:" << blueWin << endl;
}