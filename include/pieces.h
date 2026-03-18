#ifndef PIECES_H
#define PIECES_H

typedef enum {
    EMPTY = 0,
    PAWN,
    ROOK,
    KNIGHT,
    BISHOP,
    QUEEN,
    KING
} PieceType;

typedef enum {
    NONE = 0,
    WHITE,
    BLACK
} Color;

typedef struct {
    PieceType type;
    Color color;
    int has_moved;
} Piece;

char piece_to_char(Piece p);
const char *piece_to_utf8(Piece p);

#endif
