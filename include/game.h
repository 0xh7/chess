#ifndef GAME_H
#define GAME_H

#include "board.h"
#include "moves.h"

#define MAX_HISTORY 600
#define MAX_NOTATION_LEN 24

typedef enum {
    PLAYING,
    CHECK,
    CHECKMATE,
    STALEMATE,
    DRAW_FIFTY_MOVE,
    DRAW_REPETITION,
    DRAW_INSUFFICIENT,
    HISTORY_LIMIT_REACHED
} GameState;

typedef struct {
    Board board;
    Color turn;
    GameState state;
    int ep_row;
    int ep_col;
    int halfmove_clock;
} Snapshot;

typedef struct {
    Board board;
    Color current_turn;
    GameState state;
    int move_count;
    int ep_row;
    int ep_col;
    int halfmove_clock;
    Snapshot history[MAX_HISTORY];
    char notations[MAX_HISTORY][MAX_NOTATION_LEN];
    int needs_promotion;
    int promo_row;
    int promo_col;
} Game;

void game_init(Game *g);
int game_make_move(Game *g, Move m);
void game_update_state(Game *g);
int game_is_in_check(Game *g, Color c);
int game_undo(Game *g);
void game_promote(Game *g, PieceType type);
void game_print_history(Game *g);
int game_is_terminal(Game *g);
int classify_move(Game *g, Move m);
int simulate_legal(Game *g, Move m, int mtype);

#endif
