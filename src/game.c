#include "game.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

static int is_move_legal_full(Game *g, Move m);
static void note_add(char *note, const char *suffix);
static int fifty_draw(Game *g);
static int repetition_draw(Game *g);
static int insufficient_mat(Game *g);
static void clear_promo(Game *g);

static Color other(Color color) {
    return color == WHITE ? BLACK : WHITE;
}

static char rank_ch(int row) {
    return (char) ('8' - row);
}

static void note_put(char *out, size_t out_size, int *idx, char ch) {
    if (out_size == 0 || *idx < 0 || (size_t) *idx >= out_size - 1)
        return;

    out[*idx] = ch;
    (*idx)++;
    out[*idx] = '\0';
}

void game_init(Game *g) {
    board_init(&g->board);
    g->current_turn = WHITE;
    g->state = PLAYING;
    g->move_count = 0;
    g->ep_row = -1;
    g->ep_col = -1;
    g->halfmove_clock = 0;
    g->needs_promotion = 0;
    g->promo_row = -1;
    g->promo_col = -1;
    memset(g->history, 0, sizeof(g->history));
    memset(g->notations, 0, sizeof(g->notations));
}

static int find_king(Board *b, Color c, int *kr, int *kc) {
    for (int row = 0; row < BOARD_SIZE; row++) {
        for (int col = 0; col < BOARD_SIZE; col++) {
            Piece p = board_get(b, row, col);
            if (p.type == KING && p.color == c) {
                *kr = row;
                *kc = col;
                return 1;
            }
        }
    }
    return 0;
}

int game_is_in_check(Game *g, Color c) {
    int kr, kc;
    if (!find_king(&g->board, c, &kr, &kc))
        return 1;
    Color enemy = other(c);
    return is_square_attacked(&g->board, kr, kc, enemy);
}

static int king_safe_on(Board *b, Color c) {
    int kr, kc;
    if (!find_king(b, c, &kr, &kc))
        return 0;
    Color enemy = other(c);
    return !is_square_attacked(b, kr, kc, enemy);
}

static int can_castle_ks(Game *g, Color c) {
    int row = (c == WHITE) ? 7 : 0;
    Piece king = board_get(&g->board, row, 4);
    Piece rook = board_get(&g->board, row, 7);

    if (king.type != KING || king.color != c || king.has_moved)
        return 0;
    if (rook.type != ROOK || rook.color != c || rook.has_moved)
        return 0;

    if (board_get(&g->board, row, 5).type != EMPTY)
        return 0;
    if (board_get(&g->board, row, 6).type != EMPTY)
        return 0;

    Color enemy = other(c);
    if (is_square_attacked(&g->board, row, 4, enemy))
        return 0;
    if (is_square_attacked(&g->board, row, 5, enemy))
        return 0;
    if (is_square_attacked(&g->board, row, 6, enemy))
        return 0;

    return 1;
}

static int can_castle_qs(Game *g, Color c) {
    int row = (c == WHITE) ? 7 : 0;
    Piece king = board_get(&g->board, row, 4);
    Piece rook = board_get(&g->board, row, 0);

    if (king.type != KING || king.color != c || king.has_moved)
        return 0;
    if (rook.type != ROOK || rook.color != c || rook.has_moved)
        return 0;

    if (board_get(&g->board, row, 1).type != EMPTY)
        return 0;
    if (board_get(&g->board, row, 2).type != EMPTY)
        return 0;
    if (board_get(&g->board, row, 3).type != EMPTY)
        return 0;

    Color enemy = other(c);
    if (is_square_attacked(&g->board, row, 4, enemy))
        return 0;
    if (is_square_attacked(&g->board, row, 3, enemy))
        return 0;
    if (is_square_attacked(&g->board, row, 2, enemy))
        return 0;

    return 1;
}

static void save_snap(Game *g) {
    if (g->move_count >= MAX_HISTORY) return;
    Snapshot *s = &g->history[g->move_count];
    memcpy(&s->board, &g->board, sizeof(Board));
    s->turn = g->current_turn;
    s->state = g->state;
    s->ep_row = g->ep_row;
    s->ep_col = g->ep_col;
    s->halfmove_clock = g->halfmove_clock;
}

static void apply_basic_move(Board *b, Move m) {
    Piece piece = board_get(b, m.from_row, m.from_col);
    piece.has_moved = 1;
    board_set(b, m.to_row, m.to_col, piece);
    board_set(b, m.from_row, m.from_col, empty_piece());
}

static void apply_move_on(Board *b, Move m, int mtype, Color c) {
    if (mtype == 1) {
        int rook_from = (m.to_col > m.from_col) ? 7 : 0;
        int rook_to = (m.to_col > m.from_col) ? 5 : 3;
        Move rook = {m.from_row, rook_from, m.from_row, rook_to};

        apply_basic_move(b, m);
        apply_basic_move(b, rook);
        return;
    }

    apply_basic_move(b, m);
    if (mtype == 2) {
        int cap_row = (c == WHITE) ? m.to_row + 1 : m.to_row - 1;
        board_set(b, cap_row, m.to_col, empty_piece());
    }
}

static int ep_ok(Board *b, Color turn, int from_row, int from_col, int ep_row, int ep_col) {
    Move move = {from_row, from_col, ep_row, ep_col};
    int cap_row = turn == WHITE ? ep_row + 1 : ep_row - 1;
    Board temp;
    Piece pawn;
    Piece captured;

    if (!board_in_bounds(from_row, from_col) || !board_in_bounds(ep_row, ep_col))
        return 0;
    if (!board_in_bounds(cap_row, ep_col))
        return 0;
    if (abs(ep_col - from_col) != 1 || ep_row - from_row != (turn == WHITE ? -1 : 1))
        return 0;
    if (board_get(b, ep_row, ep_col).type != EMPTY)
        return 0;

    pawn = board_get(b, from_row, from_col);
    captured = board_get(b, cap_row, ep_col);
    if (pawn.type != PAWN || pawn.color != turn)
        return 0;
    if (captured.type != PAWN || captured.color == turn)
        return 0;

    memcpy(&temp, b, sizeof(temp));
    apply_move_on(&temp, move, 2, turn);
    return king_safe_on(&temp, turn);
}

int simulate_legal(Game *g, Move m, int mtype) {
    Color c = g->current_turn;
    Board temp;
    memcpy(&temp, &g->board, sizeof(Board));

    apply_move_on(&temp, m, mtype, c);
    return king_safe_on(&temp, c);
}

static void mark_alt(Game *g, Piece piece, Move m, int row, int col,
                     int *has_other, int *same_file, int *same_rank) {
    if (!board_in_bounds(row, col))
        return;
    if (row == m.from_row && col == m.from_col)
        return;

    Piece alt = board_get(&g->board, row, col);
    if (alt.type != piece.type || alt.color != piece.color)
        return;

    Move test = {row, col, m.to_row, m.to_col};
    if (!is_move_legal_full(g, test))
        return;

    *has_other = 1;
    if (col == m.from_col)
        *same_file = 1;
    if (row == m.from_row)
        *same_rank = 1;
}

static void scan_jump_alts(Game *g, Piece piece, Move m, const int step[][2], int count,
                           int *has_other, int *same_file, int *same_rank) {
    for (int i = 0; i < count; i++) {
        int row = m.to_row + step[i][0];
        int col = m.to_col + step[i][1];
        mark_alt(g, piece, m, row, col, has_other, same_file, same_rank);
    }
}

static void scan_slide_alts(Game *g, Piece piece, Move m, const int dirs[][2], int count,
                            int *has_other, int *same_file, int *same_rank) {
    for (int i = 0; i < count; i++) {
        int row = m.to_row + dirs[i][0];
        int col = m.to_col + dirs[i][1];

        while (board_in_bounds(row, col)) {
            Piece alt = board_get(&g->board, row, col);
            if (alt.type != EMPTY) {
                mark_alt(g, piece, m, row, col, has_other, same_file, same_rank);
                break;
            }
            row += dirs[i][0];
            col += dirs[i][1];
        }
    }
}

static void find_alts(Game *g, Piece piece, Move m, int *has_other, int *same_file, int *same_rank) {
    static const int knight_step[8][2] = {
        {-2, -1}, {-2, 1}, {-1, -2}, {-1, 2},
        {1, -2}, {1, 2}, {2, -1}, {2, 1}
    };
    static const int king_step[8][2] = {
        {-1, -1}, {-1, 0}, {-1, 1}, {0, -1},
        {0, 1}, {1, -1}, {1, 0}, {1, 1}
    };
    static const int rook_dirs[4][2] = {
        {-1, 0}, {1, 0}, {0, -1}, {0, 1}
    };
    static const int bishop_dirs[4][2] = {
        {-1, -1}, {-1, 1}, {1, -1}, {1, 1}
    };
    static const int queen_dirs[8][2] = {
        {-1, 0}, {1, 0}, {0, -1}, {0, 1},
        {-1, -1}, {-1, 1}, {1, -1}, {1, 1}
    };

    *has_other = 0;
    *same_file = 0;
    *same_rank = 0;

    switch (piece.type) {
        case KNIGHT:
            scan_jump_alts(g, piece, m, knight_step, 8, has_other, same_file, same_rank);
            break;
        case KING:
            scan_jump_alts(g, piece, m, king_step, 8, has_other, same_file, same_rank);
            break;
        case ROOK:
            scan_slide_alts(g, piece, m, rook_dirs, 4, has_other, same_file, same_rank);
            break;
        case BISHOP:
            scan_slide_alts(g, piece, m, bishop_dirs, 4, has_other, same_file, same_rank);
            break;
        case QUEEN:
            scan_slide_alts(g, piece, m, queen_dirs, 8, has_other, same_file, same_rank);
            break;
        default:
            break;
    }
}

int classify_move(Game *g, Move m) {
    if (!board_in_bounds(m.from_row, m.from_col) || !board_in_bounds(m.to_row, m.to_col))
        return -1;

    Color c = g->current_turn;
    Piece piece = board_get(&g->board, m.from_row, m.from_col);
    Piece target = board_get(&g->board, m.to_row, m.to_col);

    if (piece.type == EMPTY || piece.color != c)
        return -1;
    if (target.type != EMPTY && target.color == c)
        return -1;

    if (piece.type == KING && abs(m.to_col - m.from_col) == 2 && m.from_row == m.to_row) {
        int ks = (m.to_col > m.from_col);
        if (ks && can_castle_ks(g, c)) return 1;
        if (!ks && can_castle_qs(g, c)) return 1;
        return -1;
    }

    if (piece.type == PAWN && target.type == EMPTY &&
        m.to_row == g->ep_row && m.to_col == g->ep_col &&
        abs(m.to_col - m.from_col) == 1 &&
        m.to_row - m.from_row == ((c == WHITE) ? -1 : 1)) {
        int cap_row = (c == WHITE) ? m.to_row + 1 : m.to_row - 1;
        if (!board_in_bounds(cap_row, m.to_col))
            return -1;
        Piece captured = board_get(&g->board, cap_row, m.to_col);
        if (captured.type == PAWN && captured.color != c)
            return 2;
        return -1;
    }

    if (is_valid_move(&g->board, m, c))
        return 0;

    return -1;
}

static void build_notation(Game *g, Move m, int mtype, char *out, size_t out_size) {
    Piece piece = board_get(&g->board, m.from_row, m.from_col);
    Piece target = board_get(&g->board, m.to_row, m.to_col);
    int idx = 0;

    if (out_size == 0)
        return;

    out[0] = '\0';

    if (mtype == 1) {
        snprintf(out, out_size, "%s", m.to_col > m.from_col ? "O-O" : "O-O-O");
        return;
    }

    if (piece.type == PAWN) {
        if (m.from_col != m.to_col) {
            note_put(out, out_size, &idx, (char) ('a' + m.from_col));
            note_put(out, out_size, &idx, 'x');
        }
        note_put(out, out_size, &idx, (char) ('a' + m.to_col));
        note_put(out, out_size, &idx, rank_ch(m.to_row));
    } else {
        const char names[] = "??RNBQK";
        int has_other;
        int same_file;
        int same_rank;

        note_put(out, out_size, &idx, names[piece.type]);
        find_alts(g, piece, m, &has_other, &same_file, &same_rank);

        if (has_other) {
            if (!same_file)
                note_put(out, out_size, &idx, (char) ('a' + m.from_col));
            else if (!same_rank)
                note_put(out, out_size, &idx, rank_ch(m.from_row));
            else {
                note_put(out, out_size, &idx, (char) ('a' + m.from_col));
                note_put(out, out_size, &idx, rank_ch(m.from_row));
            }
        }

        if (target.type != EMPTY)
            note_put(out, out_size, &idx, 'x');

        note_put(out, out_size, &idx, (char) ('a' + m.to_col));
        note_put(out, out_size, &idx, rank_ch(m.to_row));
    }
}
int game_make_move(Game *g, Move m) {
    if (g->needs_promotion) {
        printf("Finish promotion first.\n");
        return 0;
    }

    if (game_is_terminal(g)) {
        printf("Game is over.\n");
        return 0;
    }

    if (!board_in_bounds(m.from_row, m.from_col) || !board_in_bounds(m.to_row, m.to_col)) {
        printf("Invalid move.\n");
        return 0;
    }

    Color c = g->current_turn;
    Piece piece = board_get(&g->board, m.from_row, m.from_col);

    int mtype = classify_move(g, m);
    if (mtype == -1) {
        printf("Invalid move.\n");
        return 0;
    }

    if (!simulate_legal(g, m, mtype)) {
        printf("Illegal move. Your king is in check.\n");
        return 0;
    }

    if (g->move_count >= MAX_HISTORY) {
        g->state = HISTORY_LIMIT_REACHED;
        printf("History full. Maximum recorded moves: %d. Undo or restart to continue.\n", MAX_HISTORY);
        return 0;
    }

    int nidx = g->move_count;
    char notation[MAX_NOTATION_LEN];
    build_notation(g, m, mtype, notation, sizeof(notation));
    int capture = board_get(&g->board, m.to_row, m.to_col).type != EMPTY || mtype == 2;

    save_snap(g);
    apply_move_on(&g->board, m, mtype, c);

    if (piece.type == PAWN && abs(m.to_row - m.from_row) == 2) {
        g->ep_row = (m.from_row + m.to_row) / 2;
        g->ep_col = m.from_col;
    } else {
        g->ep_row = -1;
        g->ep_col = -1;
    }

    if (piece.type == PAWN || capture)
        g->halfmove_clock = 0;
    else
        g->halfmove_clock++;

    if (piece.type == PAWN && (m.to_row == 0 || m.to_row == 7)) {
        g->needs_promotion = 1;
        g->promo_row = m.to_row;
        g->promo_col = m.to_col;
        snprintf(g->notations[nidx], MAX_NOTATION_LEN, "%s", notation);
        return 2;
    }

    g->current_turn = other(c);
    g->move_count++;

    game_update_state(g);

    if (g->state == CHECKMATE)
            note_add(notation, "#");
    else if (g->state == CHECK)
            note_add(notation, "+");

    snprintf(g->notations[nidx], MAX_NOTATION_LEN, "%s", notation);

    return 1;
}

void game_promote(Game *g, PieceType type) {
    if (!g->needs_promotion) return;

    switch (type) {
        case QUEEN:
        case ROOK:
        case BISHOP:
        case KNIGHT:
            break;
        default:
            printf("Choose Q, R, B, or N.\n");
            return;
    }

    Piece pawn = board_get(&g->board, g->promo_row, g->promo_col);
    if (pawn.type != PAWN || (pawn.color != WHITE && pawn.color != BLACK)) {
        printf("Promotion state invalid.\n");
        clear_promo(g);
        return;
    }

    Piece promoted = make_piece(type, pawn.color);
    promoted.has_moved = 1;
    board_set(&g->board, g->promo_row, g->promo_col, promoted);
    clear_promo(g);

    int idx = g->move_count;
    char suffix[4] = "=Q";
    switch (type) {
        case ROOK: suffix[1] = 'R'; break;
        case BISHOP: suffix[1] = 'B'; break;
        case KNIGHT: suffix[1] = 'N'; break;
        default: suffix[1] = 'Q'; break;
    }
    if (idx >= 0 && idx < MAX_HISTORY)
        note_add(g->notations[idx], suffix);

    Color c = g->current_turn;
    g->current_turn = other(c);
    g->move_count++;

    game_update_state(g);

    if (idx >= 0 && idx < MAX_HISTORY) {
        if (g->state == CHECKMATE)
            note_add(g->notations[idx], "#");
        else if (g->state == CHECK)
            note_add(g->notations[idx], "+");
    }
}

int game_undo(Game *g) {
    if (g->needs_promotion) {
        clear_promo(g);
    } else if (g->move_count > 0) {
        g->move_count--;
    } else {
        printf("Nothing to undo.\n");
        return 0;
    }

    Snapshot *s = &g->history[g->move_count];
    memcpy(&g->board, &s->board, sizeof(Board));
    g->current_turn = s->turn;
    g->state = s->state;
    g->ep_row = s->ep_row;
    g->ep_col = s->ep_col;
    g->halfmove_clock = s->halfmove_clock;
    clear_promo(g);
    return 1;
}

static void clear_promo(Game *g) {
    g->needs_promotion = 0;
    g->promo_row = -1;
    g->promo_col = -1;
}

static int is_move_legal_full(Game *g, Move m) {
    int mtype = classify_move(g, m);
    if (mtype == -1) return 0;
    return simulate_legal(g, m, mtype);
}

static int is_move_legal_for_color(Game *g, Move m, Color c) {
    Color saved = g->current_turn;
    int legal;

    g->current_turn = c;
    legal = is_move_legal_full(g, m);
    g->current_turn = saved;

    return legal;
}

static int has_any_legal_move(Game *g, Color c) {
    for (int row = 0; row < BOARD_SIZE; row++) {
        for (int col = 0; col < BOARD_SIZE; col++) {
            Piece p = board_get(&g->board, row, col);
            if (p.type == EMPTY || p.color != c)
                continue;

            switch (p.type) {
                case EMPTY:
                    break;
                case PAWN: {
                    int dir = (c == WHITE) ? -1 : 1;
                    Move tries[4] = {
                        {row, col, row + dir, col},
                        {row, col, row + 2 * dir, col},
                        {row, col, row + dir, col - 1},
                        {row, col, row + dir, col + 1}
                    };
                    for (int i = 0; i < 4; i++) {
                        if (!board_in_bounds(tries[i].to_row, tries[i].to_col))
                            continue;
                        if (is_move_legal_for_color(g, tries[i], c))
                            return 1;
                    }
                    break;
                }
                case KNIGHT: {
                    int step[8][2] = {
                        {-2, -1}, {-2, 1}, {-1, -2}, {-1, 2},
                        {1, -2}, {1, 2}, {2, -1}, {2, 1}
                    };
                    for (int i = 0; i < 8; i++) {
                        int tr = row + step[i][0];
                        int tc = col + step[i][1];
                        if (!board_in_bounds(tr, tc)) continue;
                        Move mv = {row, col, tr, tc};
                        if (is_move_legal_for_color(g, mv, c))
                            return 1;
                    }
                    break;
                }
                case KING: {
                    for (int dr = -1; dr <= 1; dr++) {
                        for (int dc = -1; dc <= 1; dc++) {
                            if (dr == 0 && dc == 0) continue;
                            int tr = row + dr;
                            int tc = col + dc;
                            if (!board_in_bounds(tr, tc)) continue;
                            Move mv = {row, col, tr, tc};
                            if (is_move_legal_for_color(g, mv, c))
                                return 1;
                        }
                    }
                    Move ks = {row, col, row, col + 2};
                    Move qs = {row, col, row, col - 2};
                    if (board_in_bounds(row, col + 2) && is_move_legal_for_color(g, ks, c))
                        return 1;
                    if (board_in_bounds(row, col - 2) && is_move_legal_for_color(g, qs, c))
                        return 1;
                    break;
                }
                case ROOK:
                case BISHOP:
                case QUEEN: {
                    int dirs[8][2] = {
                        {-1, 0}, {1, 0}, {0, -1}, {0, 1},
                        {-1, -1}, {-1, 1}, {1, -1}, {1, 1}
                    };
                    int start = 0, end = 8;
                    if (p.type == ROOK) end = 4;
                    if (p.type == BISHOP) start = 4;

                    for (int d = start; d < end; d++) {
                        int tr = row + dirs[d][0];
                        int tc = col + dirs[d][1];
                        while (board_in_bounds(tr, tc)) {
                            Move mv = {row, col, tr, tc};
                            if (is_move_legal_for_color(g, mv, c))
                                return 1;
                            if (board_get(&g->board, tr, tc).type != EMPTY)
                                break;
                            tr += dirs[d][0];
                            tc += dirs[d][1];
                        }
                    }
                    break;
                }
                default:
                    break;
            }
        }
    }
    return 0;
}

void game_update_state(Game *g) {
    Color c = g->current_turn;
    int in_check = game_is_in_check(g, c);
    int has_legal = has_any_legal_move(g, c);

    if (in_check && !has_legal) {
        g->state = CHECKMATE;
        printf("%s wins. Checkmate.\n", (c == WHITE) ? "Black" : "White");
    } else if (!in_check && !has_legal) {
        g->state = STALEMATE;
        printf("Draw. Stalemate.\n");
    } else if (insufficient_mat(g)) {
        g->state = DRAW_INSUFFICIENT;
        printf("Draw. Insufficient material.\n");
    } else if (fifty_draw(g)) {
        g->state = DRAW_FIFTY_MOVE;
        printf("Draw. Fifty-move rule.\n");
    } else if (repetition_draw(g)) {
        g->state = DRAW_REPETITION;
        printf("Draw. Threefold repetition.\n");
    } else if (in_check) {
        g->state = CHECK;
        printf("%s in check.\n", (c == WHITE) ? "White" : "Black");
    } else {
        g->state = PLAYING;
    }
}

void game_print_history(Game *g) {
    if (g->move_count == 0) {
        printf("No moves yet.\n");
        return;
    }
    for (int i = 0; i < g->move_count; i++) {
        if (i % 2 == 0)
            printf("%d. ", i / 2 + 1);
        printf("%s ", g->notations[i]);
        if (i % 2 == 1)
            printf("\n");
    }
    if (g->move_count % 2 == 1)
        printf("\n");
}

int game_is_terminal(Game *g) {
    return g->state == CHECKMATE ||
           g->state == STALEMATE ||
           g->state == DRAW_FIFTY_MOVE ||
           g->state == DRAW_REPETITION ||
           g->state == DRAW_INSUFFICIENT ||
           g->state == HISTORY_LIMIT_REACHED;
}

static void note_add(char *note, const char *suffix) {
    size_t len = 0;
    size_t suffix_len = 0;

    while (len < MAX_NOTATION_LEN && note[len] != '\0')
        len++;
    if (len == MAX_NOTATION_LEN) {
        note[MAX_NOTATION_LEN - 1] = '\0';
        return;
    }

    while (suffix[suffix_len] != '\0' &&
           len + suffix_len + 1 < MAX_NOTATION_LEN) {
        note[len + suffix_len] = suffix[suffix_len];
        suffix_len++;
    }

    note[len + suffix_len] = '\0';
}

static int square_color(int row, int col) {
    return (row + col) % 2;
}

static int board_layout_equal(Board *a, Board *b) {
    for (int row = 0; row < BOARD_SIZE; row++) {
        for (int col = 0; col < BOARD_SIZE; col++) {
            Piece pa = board_get(a, row, col);
            Piece pb = board_get(b, row, col);

            if (pa.type != pb.type || pa.color != pb.color)
                return 0;
        }
    }
    return 1;
}

static int castle_right_available(Board *b, Color c, int kingside) {
    int row = (c == WHITE) ? BOARD_SIZE - 1 : 0;
    int rook_col = kingside ? BOARD_SIZE - 1 : 0;
    Piece king = board_get(b, row, 4);
    Piece rook = board_get(b, row, rook_col);

    return king.type == KING &&
           king.color == c &&
           !king.has_moved &&
           rook.type == ROOK &&
           rook.color == c &&
           !rook.has_moved;
}

static int ep_file(Board *b, Color turn, int ep_row, int ep_col) {
    int pawn_row;

    if (ep_row < 0 || ep_col < 0)
        return -1;

    pawn_row = (turn == WHITE) ? ep_row + 1 : ep_row - 1;
    if (!board_in_bounds(pawn_row, ep_col))
        return -1;

    for (int dc = -1; dc <= 1; dc += 2) {
        int from_col = ep_col + dc;
        Piece pawn;

        if (!board_in_bounds(pawn_row, from_col))
            continue;

        pawn = board_get(b, pawn_row, from_col);
        if (pawn.type == PAWN && pawn.color == turn &&
            ep_ok(b, turn, pawn_row, from_col, ep_row, ep_col))
            return ep_col;
    }

    return -1;
}

static int same_pos(Game *g, Snapshot *s) {
    int cur_wks, cur_wqs, cur_bks, cur_bqs;
    int snap_wks, snap_wqs, snap_bks, snap_bqs;

    if (g->current_turn != s->turn)
        return 0;
    if (!board_layout_equal(&g->board, &s->board))
        return 0;

    cur_wks = castle_right_available(&g->board, WHITE, 1);
    cur_wqs = castle_right_available(&g->board, WHITE, 0);
    cur_bks = castle_right_available(&g->board, BLACK, 1);
    cur_bqs = castle_right_available(&g->board, BLACK, 0);

    snap_wks = castle_right_available(&s->board, WHITE, 1);
    snap_wqs = castle_right_available(&s->board, WHITE, 0);
    snap_bks = castle_right_available(&s->board, BLACK, 1);
    snap_bqs = castle_right_available(&s->board, BLACK, 0);

    if (cur_wks != snap_wks || cur_wqs != snap_wqs ||
        cur_bks != snap_bks || cur_bqs != snap_bqs)
        return 0;

    
    return ep_file(&g->board, g->current_turn, g->ep_row, g->ep_col) ==
           ep_file(&s->board, s->turn, s->ep_row, s->ep_col);
}

static int rep_hits(Game *g) {
    int start = g->move_count - g->halfmove_clock;
    int matches = 1;

    if (start < 0)
        start = 0;

    for (int i = start; i < g->move_count; i++) {
        if (same_pos(g, &g->history[i]))
            matches++;
    }

    return matches;
}

static int fifty_draw(Game *g) {
    return g->halfmove_clock >= 100;
}

static int repetition_draw(Game *g) {
    return rep_hits(g) >= 3;
}

static int insufficient_mat(Game *g) {
    int w_kn = 0;
    int b_kn = 0;
    int w_light = 0;
    int w_dark = 0;
    int b_light = 0;
    int b_dark = 0;

    for (int row = 0; row < BOARD_SIZE; row++) {
        for (int col = 0; col < BOARD_SIZE; col++) {
            Piece p = board_get(&g->board, row, col);
            if (p.type == EMPTY || p.type == KING)
                continue;

            if (p.type == PAWN || p.type == ROOK || p.type == QUEEN)
                return 0;

            if (p.type == KNIGHT) {
                if (p.color == WHITE)
                    w_kn++;
                else
                    b_kn++;
                continue;
            }

            if (p.type == BISHOP) {
                int light = square_color(row, col) == 0;
                if (p.color == WHITE) {
                    if (light) w_light++;
                    else w_dark++;
                } else {
                    if (light) b_light++;
                    else b_dark++;
                }
                continue;
            }

            return 0;
        }
    }

    {
        int w_bi = w_light + w_dark;
        int b_bi = b_light + b_dark;
        int w_minor = w_kn + w_bi;
        int b_minor = b_kn + b_bi;
        int total_minor = w_minor + b_minor;

        if (total_minor == 0)
            return 1;

        if (total_minor == 1)
            return 1;

        if (w_kn == 0 && b_kn == 0 &&
            w_bi == 1 && b_bi == 1 &&
            ((w_light == 1 && b_light == 1) ||
             (w_dark == 1 && b_dark == 1)))
            return 1;
    }

    return 0;
}
