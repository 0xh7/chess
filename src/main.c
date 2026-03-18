#include "game.h"
#include <ctype.h>
#include <stdio.h>
#include <string.h>

#define INPUT_BUF_SIZE 128

static PieceType char_to_ptype(char c) {
    switch (toupper((unsigned char) c)) {
        case 'R': return ROOK;
        case 'N': return KNIGHT;
        case 'B': return BISHOP;
        case 'Q': return QUEEN;
        case 'K': return KING;
    }
    return EMPTY;
}

static int move_is_capture(Game *g, Move m, int mtype) {
    return board_get(&g->board, m.to_row, m.to_col).type != EMPTY || mtype == 2;
}

static int find_src_for_pawn(Game *g, int to_row, int to_col, int from_file, int capture_required, Move *out) {
    Color c = g->current_turn;
    int found = 0;

    for (int row = 0; row < BOARD_SIZE; row++) {
        for (int col = 0; col < BOARD_SIZE; col++) {
            Piece p = board_get(&g->board, row, col);
            if (p.type != PAWN || p.color != c) continue;
            if (from_file >= 0 && col != from_file) continue;

            Move test = {row, col, to_row, to_col};
            int mtype = classify_move(g, test);
            if (mtype == -1) continue;
            if (!simulate_legal(g, test, mtype)) continue;
            if (capture_required >= 0 && move_is_capture(g, test, mtype) != capture_required)
                continue;

            *out = test;
            found++;
        }
    }
    return (found == 1) ? 1 : 0;
}

static int find_src_for_piece(Game *g, PieceType type, int to_row, int to_col,
                              int from_file, int from_rank, int capture_required, Move *out) {
    Color c = g->current_turn;
    int found = 0;

    for (int row = 0; row < BOARD_SIZE; row++) {
        for (int col = 0; col < BOARD_SIZE; col++) {
            Piece p = board_get(&g->board, row, col);
            if (p.type != type || p.color != c) continue;
            if (from_file >= 0 && col != from_file) continue;
            if (from_rank >= 0 && row != from_rank) continue;

            Move test = {row, col, to_row, to_col};
            int mtype = classify_move(g, test);
            if (mtype == -1) continue;
            if (!simulate_legal(g, test, mtype)) continue;
            if (capture_required >= 0 && move_is_capture(g, test, mtype) != capture_required)
                continue;

            *out = test;
            found++;
        }
    }
    return (found == 1) ? 1 : 0;
}

static int rank_to_row(char rank, int *row) {
    if (rank < '1' || rank > '8')
        return 0;

    *row = '8' - rank;
    return board_in_bounds(*row, 0);
}

static int parse_square(char file, char rank, int *row, int *col) {
    file = (char) tolower((unsigned char) file);
    if (file < 'a' || file > 'h')
        return 0;

    *col = file - 'a';
    if (!board_in_bounds(0, *col))
        return 0;

    return rank_to_row(rank, row);
}

static void trim_san_suffix(char *input) {
    int len = strlen(input);
    while (len > 0 && (input[len - 1] == '+' || input[len - 1] == '#')) {
        input[len - 1] = '\0';
        len--;
    }
}

static int parse_promotion_suffix(char *input, PieceType *promo_type, int *has_promotion) {
    int len = strlen(input);

    *promo_type = QUEEN;
    *has_promotion = 0;

    if (len < 2 || input[len - 2] != '=')
        return 1;

    PieceType type = char_to_ptype(input[len - 1]);
    if (type != QUEEN && type != ROOK && type != BISHOP && type != KNIGHT)
        return 0;

    input[len - 2] = '\0';
    *promo_type = type;
    *has_promotion = 1;
    return 1;
}

static int parse_piece_san(Game *g, char *input, Move *m) {
    int len = strlen(input);
    if (len < 3)
        return 0;

    PieceType type = char_to_ptype(input[0]);
    if (type == EMPTY)
        return 0;

    int to_row, to_col;
    if (!parse_square(input[len - 2], input[len - 1], &to_row, &to_col))
        return 0;

    int from_file = -1;
    int from_rank = -1;
    int capture_required = -1;

    for (int i = 1; i < len - 2; i++) {
        char ch = input[i];
        if (ch == 'x') {
            capture_required = 1;
            continue;
        }

        ch = tolower((unsigned char) ch);
        if (ch >= 'a' && ch <= 'h') {
            if (from_file != -1)
                return 0;
            from_file = ch - 'a';
            continue;
        }

        if (ch >= '1' && ch <= '8') {
            if (from_rank != -1)
                return 0;
            if (!rank_to_row(ch, &from_rank))
                return 0;
            continue;
        }

        return 0;
    }

    return find_src_for_piece(g, type, to_row, to_col, from_file, from_rank, capture_required, m);
}

static int parse_pawn_san(Game *g, char *input, Move *m) {
    int len = strlen(input);
    if (len < 2)
        return 0;

    int to_row, to_col;
    if (!parse_square(input[len - 2], input[len - 1], &to_row, &to_col))
        return 0;

    if (len == 2)
        return find_src_for_pawn(g, to_row, to_col, -1, 0, m);

    if (len == 4 && input[1] == 'x' &&
        input[0] >= 'a' && input[0] <= 'h') {
        int from_file = input[0] - 'a';
        return find_src_for_pawn(g, to_row, to_col, from_file, 1, m);
    }

    // allow captures without x e.g ed5 
    if (len == 3 && input[0] >= 'a' && input[0] <= 'h') {
        int from_file = input[0] - 'a';
        return find_src_for_pawn(g, to_row, to_col, from_file, -1, m);
    }

    return 0;
}

static int parse_coordinate_input(char *input, Move *m, PieceType *promo_type, int *has_promotion) {
    char compact[INPUT_BUF_SIZE];
    int idx = 0;

    for (int i = 0; input[i] != '\0'; i++) {
        if (isspace((unsigned char) input[i]))
            continue;
        if (idx + 1 >= (int) sizeof(compact))
            return 0;
        compact[idx++] = input[i];
    }
    compact[idx] = '\0';

    if (!parse_promotion_suffix(compact, promo_type, has_promotion))
        return 0;
    if (strlen(compact) != 4)
        return 0;

    if (!parse_square(compact[0], compact[1], &m->from_row, &m->from_col))
        return 0;
    if (!parse_square(compact[2], compact[3], &m->to_row, &m->to_col))
        return 0;

    return 1;
}

static int resolve_input(Game *g, char *input, Move *m, PieceType *promo_type, int *has_promotion) {
    char san[INPUT_BUF_SIZE];
    int resolved = 0;

    *promo_type = QUEEN;
    *has_promotion = 0;

    if (parse_coordinate_input(input, m, promo_type, has_promotion))
        resolved = 1;

    if (!resolved) {
        snprintf(san, sizeof(san), "%s", input);
        trim_san_suffix(san);

        if (!parse_promotion_suffix(san, promo_type, has_promotion))
            return 0;

        if (strcmp(san, "O-O") == 0 || strcmp(san, "0-0") == 0) {
            int row = (g->current_turn == WHITE) ? 7 : 0;
            m->from_row = row;
            m->from_col = 4;
            m->to_row = row;
            m->to_col = 6;
            resolved = 1;
        } else if (strcmp(san, "O-O-O") == 0 || strcmp(san, "0-0-0") == 0) {
            int row = (g->current_turn == WHITE) ? 7 : 0;
            m->from_row = row;
            m->from_col = 4;
            m->to_row = row;
            m->to_col = 2;
            resolved = 1;
        } else if (san[0] >= 'A' && san[0] <= 'Z') {
            resolved = parse_piece_san(g, san, m);
        } else {
            resolved = parse_pawn_san(g, san, m);
        }
    }

    if (!resolved)
        return 0;

    if (*has_promotion) {
        Piece piece = board_get(&g->board, m->from_row, m->from_col);
        if (piece.type != PAWN || (m->to_row != 0 && m->to_row != 7))
            return 0;
    }

    return 1;
}

static void discard_rest_of_line(void) {
    int ch;

    do {
        ch = getchar();
    } while (ch != '\n' && ch != EOF);
}

int main() {
    static Game game;
    game_init(&game);

    char input[INPUT_BUF_SIZE];

    printf("Chess\n");
    printf("Formats: e2 e4, e2e4, e7e8=Q, e4, Nf3, Nbd2, R1e2, exd8=Q, O-O, O-O-O\n");
    printf("Commands: undo, history, q\n\n");
    printf("White to move.\n\n");

    while (1) {
        board_print(&game.board);

        if (game_is_terminal(&game)) {
            printf("Game over. Type 'undo' or 'q': ");
        } else if (game.needs_promotion) {
            printf("Promote to (Q/R/B/N): ");
        } else {
            printf("%s: ", (game.current_turn == WHITE) ? "White" : "Black");
        }

        fflush(stdout);
        if (fgets(input, sizeof(input), stdin) == NULL) {
            printf("\nBye.\n");
            break;
        }

        int len = strlen(input);
        if (len > 0 && input[len - 1] == '\n') {
            input[len - 1] = '\0';
        } else if (len == (int) sizeof(input) - 1) {
            discard_rest_of_line();
            printf("Input too long.\n");
            continue;
        }

        if (input[0] == '\0') {
            if (game.needs_promotion)
                printf("Choose Q, R, B, or N.\n");
            continue;
        }

        if (strcmp(input, "q") == 0 || strcmp(input, "quit") == 0) {
            printf("Bye.\n");
            break;
        }

        if (strcmp(input, "undo") == 0) {
            game_undo(&game);
            continue;
        }

        if (strcmp(input, "history") == 0) {
            game_print_history(&game);
            continue;
        }

        if (game_is_terminal(&game)) {
            printf("Game is over. Type 'undo' or 'q'.\n");
            continue;
        }

        if (game.needs_promotion) {
            PieceType pt = EMPTY;
            char ch = (char) toupper((unsigned char) input[0]);
            switch (ch) {
                case 'Q': pt = QUEEN; break;
                case 'R': pt = ROOK; break;
                case 'B': pt = BISHOP; break;
                case 'N': pt = KNIGHT; break;
            }
            if (pt == EMPTY) {
                printf("Choose Q, R, B, or N.\n");
                continue;
            }
            game_promote(&game, pt);
            continue;
        }

        Move m;
        PieceType promo_type;
        int has_promotion;
        if (!resolve_input(&game, input, &m, &promo_type, &has_promotion)) {
            printf("Input format: e2 e4, e2e4, e7e8=Q, e4, Nf3, Nbd2, exd8=Q, O-O\n");
            continue;
        }

        int result = game_make_move(&game, m);
        if (result == 2 && has_promotion)
            game_promote(&game, promo_type);
    }

    return 0;
}
