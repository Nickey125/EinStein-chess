#include "ai.h"
Put aiV5(const GameState&);
Put aiV41(const GameState&);
Put aiProgramByGPT2(const GameState& s){return aiV5(s);}
Put baseline(const GameState& s){return aiV41(s);}
#include "../arena.cpp"
