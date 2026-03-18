#ifndef MOVES_H
#define MOVES_H

#include "board.h"

typedef struct {
    int from_row, from_col;
    int to_row, to_col;
} Move;

int is_valid_move(Board *b, Move m, Color turn);
int is_square_attacked(Board *b, int row, int col, Color attacker);

#endif
