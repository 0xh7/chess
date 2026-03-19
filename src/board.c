#include "board.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

static int use_unicode(void) {
    const char *a = getenv("CHESS_ASCII");
    return !a || !*a;
}

static int use_color(void) {
    const char *ascii = getenv("CHESS_ASCII");
    const char *no_color = getenv("NO_COLOR");
    const char *term = getenv("TERM");

    if ((ascii && *ascii) || (no_color && *no_color))
        return 0;

    return term && strcmp(term, "dumb") != 0;
}

static int is_light_sq(int row, int col) {
    return (row + col) % 2 == 0;
}

static void print_ui_color(int on) {
    if (on)
        printf("\033[1;36m");
}

static void print_ui_reset(int on) {
    if (on)
        printf("\033[0m");
}

static void print_files(int color_on) {
    print_ui_color(color_on);
    printf("    a  b  c  d  e  f  g  h");
    print_ui_reset(color_on);
    printf("\n");
}

static void print_rank_num(int rank, int color_on) {
    print_ui_color(color_on);
    printf("%d", rank);
    print_ui_reset(color_on);
}

static void print_cell(Piece p, int row, int col, int colored) {
    const char *glyph = piece_to_utf8(p);

    if (!colored) {
        if (p.type == EMPTY)
            glyph = ".";
        printf(" %s ", glyph);
        return;
    }

    {
        const char *bg = is_light_sq(row, col) ? "\033[48;5;230m" : "\033[48;5;101m";
        const char *fg;

        if (p.type == EMPTY) {
            fg = "\033[38;5;244m";
            glyph = "·";
        } else if (p.color == WHITE) {
            fg = "\033[1;38;5;255m";
        } else {
            fg = "\033[1;38;5;16m";
        }

        printf("%s%s %s \033[0m", bg, fg, glyph);
    }
}

Piece make_piece(PieceType type, Color color) {
    Piece p;
    p.type = type;
    p.color = color;
    p.has_moved = 0;
    return p;
}

Piece empty_piece(void) {
    Piece p;
    p.type = EMPTY;
    p.color = NONE;
    p.has_moved = 0;
    return p;
}

void board_init(Board *b) {
    for (int row = 0; row < BOARD_SIZE; row++)
        for (int col = 0; col < BOARD_SIZE; col++)
            b->squares[row][col] = empty_piece();

    b->squares[0][0] = make_piece(ROOK, BLACK);
    b->squares[0][1] = make_piece(KNIGHT, BLACK);
    b->squares[0][2] = make_piece(BISHOP, BLACK);
    b->squares[0][3] = make_piece(QUEEN, BLACK);
    b->squares[0][4] = make_piece(KING, BLACK);
    b->squares[0][5] = make_piece(BISHOP, BLACK);
    b->squares[0][6] = make_piece(KNIGHT, BLACK);
    b->squares[0][7] = make_piece(ROOK, BLACK);

    for (int c = 0; c < BOARD_SIZE; c++)
        b->squares[1][c] = make_piece(PAWN, BLACK);

    b->squares[7][0] = make_piece(ROOK, WHITE);
    b->squares[7][1] = make_piece(KNIGHT, WHITE);
    b->squares[7][2] = make_piece(BISHOP, WHITE);
    b->squares[7][3] = make_piece(QUEEN, WHITE);
    b->squares[7][4] = make_piece(KING, WHITE);
    b->squares[7][5] = make_piece(BISHOP, WHITE);
    b->squares[7][6] = make_piece(KNIGHT, WHITE);
    b->squares[7][7] = make_piece(ROOK, WHITE);

    for (int c = 0; c < BOARD_SIZE; c++)
        b->squares[6][c] = make_piece(PAWN, WHITE);
}

void board_print(Board *b) {
    int unicode_on = use_unicode();
    int color_on = use_color();

    printf("\n");
    print_files(color_on);

    if (!unicode_on) {
        printf("   ------------------------\n");
        for (int row = 0; row < BOARD_SIZE; row++) {
            printf("%d | ", BOARD_SIZE - row);
            for (int col = 0; col < BOARD_SIZE; col++) {
                printf("%c  ", piece_to_char(b->squares[row][col]));
            }
            printf("| %d\n", BOARD_SIZE - row);
        }
        printf("   ------------------------\n");
    } else {
        for (int row = 0; row < BOARD_SIZE; row++) {
            print_rank_num(BOARD_SIZE - row, color_on);
            printf(" ");

            for (int col = 0; col < BOARD_SIZE; col++)
                print_cell(b->squares[row][col], row, col, color_on);

            printf(" ");
            print_rank_num(BOARD_SIZE - row, color_on);
            printf("\n");
        }
    }

    print_files(color_on);
    printf("\n");
}

Piece board_get(Board *b, int row, int col) {
    if (!board_in_bounds(row, col))
        return empty_piece();
    return b->squares[row][col];
}

void board_set(Board *b, int row, int col, Piece p) {
    if (!board_in_bounds(row, col))
        return;
    b->squares[row][col] = p;
}

int board_in_bounds(int row, int col) {
    return (row >= 0 && row < BOARD_SIZE && col >= 0 && col < BOARD_SIZE);
}
