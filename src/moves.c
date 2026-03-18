#include "moves.h"
#include <stdlib.h>

static int line_clear(Board *b, int r1, int c1, int r2, int c2) {
    if (!board_in_bounds(r1, c1) || !board_in_bounds(r2, c2))
        return 0;

    if (r1 == r2 && c1 == c2)
        return 0;

    if (r1 != r2 && c1 != c2 && abs(r2 - r1) != abs(c2 - c1))
        return 0;

    int dr = 0, dc = 0;
    if (r2 > r1) dr = 1;
    else if (r2 < r1) dr = -1;
    if (c2 > c1) dc = 1;
    else if (c2 < c1) dc = -1;

    int r = r1 + dr;
    int c = c1 + dc;
    while (r != r2 || c != c2) {
        if (!board_in_bounds(r, c))
            return 0;
        if (board_get(b, r, c).type != EMPTY)
            return 0;
        r += dr;
        c += dc;
    }
    return 1;
}

static int pawn_ok(Board *b, Move m, Color c) {
    int dir = (c == WHITE) ? -1 : 1;
    int start_row = (c == WHITE) ? 6 : 1;
    int dr = m.to_row - m.from_row;
    int dc = m.to_col - m.from_col;
    Piece target = board_get(b, m.to_row, m.to_col);

    if (dc == 0 && dr == dir && target.type == EMPTY)
        return 1;

    if (dc == 0 && dr == 2 * dir && m.from_row == start_row && target.type == EMPTY) {
        if (board_get(b, m.from_row + dir, m.from_col).type == EMPTY)
            return 1;
    }

    // diagonal capture (en passant is handled by classify_move)
    if (abs(dc) == 1 && dr == dir && target.type != EMPTY && target.color != c)
        return 1;

    return 0;
}

static int rook_ok(Board *b, Move m) {
    if (m.from_row != m.to_row && m.from_col != m.to_col)
        return 0;
    return line_clear(b, m.from_row, m.from_col, m.to_row, m.to_col);
}

static int knight_ok(Move m) {
    int dr = abs(m.to_row - m.from_row);
    int dc = abs(m.to_col - m.from_col);
    return (dr == 2 && dc == 1) || (dr == 1 && dc == 2);
}

static int bishop_ok(Board *b, Move m) {
    int dr = abs(m.to_row - m.from_row);
    int dc = abs(m.to_col - m.from_col);
    if (dr != dc || dr == 0)
        return 0;
    return line_clear(b, m.from_row, m.from_col, m.to_row, m.to_col);
}

static int queen_ok(Board *b, Move m) {
    return rook_ok(b, m) || bishop_ok(b, m);
}

static int king_ok(Move m) {
    int dr = abs(m.to_row - m.from_row);
    int dc = abs(m.to_col - m.from_col);

    return dr <= 1 && dc <= 1 && (dr + dc) > 0;
}

static int kings_touching(Board *b, int row, int col, Color turn) {
    for (int dr = -1; dr <= 1; dr++) {
        for (int dc = -1; dc <= 1; dc++) {
            int nr, nc;

            if (dr == 0 && dc == 0)
                continue;

            nr = row + dr;
            nc = col + dc;
            if (!board_in_bounds(nr, nc))
                continue;

            Piece p = board_get(b, nr, nc);
            if (p.type == KING && p.color != turn)
                return 1;
        }
    }

    return 0;
}

int is_valid_move(Board *b, Move m, Color turn) {
    if (!board_in_bounds(m.from_row, m.from_col) || !board_in_bounds(m.to_row, m.to_col))
        return 0;

    Piece piece = board_get(b, m.from_row, m.from_col);
    Piece target = board_get(b, m.to_row, m.to_col);

    if (piece.type == EMPTY || piece.color != turn)
        return 0;

    if (target.type == KING)
        return 0;

    if (target.type != EMPTY && target.color == turn)
        return 0;

    if (m.from_row == m.to_row && m.from_col == m.to_col)
        return 0;

    // castling is handled by classify_move(), not here 
    if (piece.type == KING && abs(m.to_col - m.from_col) == 2)
        return 0;

    int valid = 0;
    switch (piece.type) {
        case PAWN: valid = pawn_ok(b, m, turn); break;
        case ROOK: valid = rook_ok(b, m); break;
        case KNIGHT: valid = knight_ok(m); break;
        case BISHOP: valid = bishop_ok(b, m); break;
        case QUEEN: valid = queen_ok(b, m); break;
        case KING:
            valid = king_ok(m) && !kings_touching(b, m.to_row, m.to_col, turn);
            break;
        default: return 0;
    }

    return valid;
}

int is_square_attacked(Board *b, int row, int col, Color attacker) {
    for (int attack_row = 0; attack_row < BOARD_SIZE; attack_row++) {
        for (int attack_col = 0; attack_col < BOARD_SIZE; attack_col++) {
            Piece p = board_get(b, attack_row, attack_col);
            if (p.type == EMPTY || p.color != attacker)
                continue;

            Move m = {attack_row, attack_col, row, col};

            int attacks = 0;
            switch (p.type) {
                case PAWN: {
                    int dir = (attacker == WHITE) ? -1 : 1;
                    if (m.to_row - m.from_row == dir && abs(m.to_col - m.from_col) == 1)
                        attacks = 1;
                    break;
                }
                case ROOK: attacks = rook_ok(b, m); break;
                case KNIGHT: attacks = knight_ok(m); break;
                case BISHOP: attacks = bishop_ok(b, m); break;
                case QUEEN: attacks = queen_ok(b, m); break;
                case KING: {
                    int dr = abs(m.to_row - m.from_row);
                    int dc = abs(m.to_col - m.from_col);
                    attacks = (dr <= 1 && dc <= 1 && (dr + dc) > 0);
                    break;
                }
                default: break;
            }
            if (attacks) return 1;
        }
    }
    return 0;
}
