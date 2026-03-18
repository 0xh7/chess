#include "pieces.h"
#include <ctype.h>

char piece_to_char(Piece p) {
    char c;
    switch (p.type) {
        case PAWN: c = 'P'; break;
        case ROOK: c = 'R'; break;
        case KNIGHT: c = 'N'; break;
        case BISHOP: c = 'B'; break;
        case QUEEN: c = 'Q'; break;
        case KING: c = 'K'; break;
        default: return '.';
    }

    if (p.color == BLACK)
        c = (char) tolower((unsigned char) c);
    return c;
}

const char *piece_to_utf8(Piece p) {
    if (p.color == BLACK) {
        switch (p.type) {
            case PAWN: return "♟";
            case ROOK: return "♜";
            case KNIGHT: return "♞";
            case BISHOP: return "♝";
            case QUEEN: return "♛";
            case KING: return "♚";
            default: return " ";
        }
    }

    switch (p.type) {
        case PAWN: return "♙";
        case ROOK: return "♖";
        case KNIGHT: return "♘";
        case BISHOP: return "♗";
        case QUEEN: return "♕";
        case KING: return "♔";
        default: return " ";
    }
}
