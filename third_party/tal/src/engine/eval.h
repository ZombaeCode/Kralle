// Retro Checkers - static evaluation (hand written), side to move's view,
// in hundredths of a man.
#pragma once
#include "board.h"

enum { MAN_VALUE = 100 };

int evaluate(const Position& pos);
extern bool eval_use_nnue;  // evaluate() = the NNUE (if one is loaded) instead of the hand evaluation
// Progress of `winner` in a position the endgame database calls won but has
// no distance for: men towards the crown, kings onto the enemy, enemy kings
// out of the double corners. Bigger = closer to converting; within +-350.
int win_progress(const Position& pos, int winner);

// The evaluation's weights by name, for self-play tuning.
struct EvalParam {
  const char* name;
  int* value;
};
int eval_param_count();
const EvalParam& eval_param(int i);
bool eval_set_param(const char* name, int value);  // false: no such parameter
