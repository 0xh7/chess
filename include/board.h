#ifndef BOARD_H
#define BOARD_H

#include "pieces.h"

#define BOARD_SIZE 8

typedef struct {
    Piece squares[BOARD_SIZE][BOARD_SIZE];
} Board;

void board_init(Board *b);
void board_print(Board *b);
Piece board_get(Board *b, int row, int col);
void board_set(Board *b, int row, int col, Piece p);
int board_in_bounds(int row, int col);
Piece make_piece(PieceType type, Color color);
Piece empty_piece(void);

#endif
