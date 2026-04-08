#include "typing_game.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <time.h>

#ifdef _WIN32
  #include <windows.h>
  static void sleep_ms(int ms) { Sleep(ms); }
#else
  #include <unistd.h>
  static void sleep_ms(int ms) { usleep(ms * 1000); }
#endif

/* ── word bank ───────────────────────────────────────────────────────── */

#ifdef __GNUC__
__attribute__((unused))
#endif
static const char *WORDS_EASY[] = {
    "the","and","for","are","but","not","you","all",
    "can","her","was","one","our","out","day"
};
static const char *WORDS_MEDIUM[] = {
    "about","after","again","below","could","every","first","found",
    "great","house","large","learn","never","other","place","plant", 
    "point","right","small","sound","spell","still","study","their", 
    "there","these","thing","think","three","water","where","which", 
    "world","would","write" 
};
#ifdef __GNUC__
__attribute__((unused))
#endif
static const char *WORDS_HARD[] = {
    "through","because","between","different","important","another", 
    "example","following","sentence","without","something","together", 
    "children","mountain","question","remember","beautiful","beginning",
    "community","education","government","information","particular", 
    "understand","development" 
};

#define ARRAY_LEN(a) (int)(sizeof(a)/sizeof(a[0]))

/* ── init ──────────────────────────────────────────────────────────────── */

void typing_init(TypingGame *g, WINDOW *win,
                 int multiplayer, int is_host,
                 const char *player_name, const char *opponent_name,
                 int time_limit)
{
    memset(g, 0, sizeof(*g));
    game_base_init(&g->base, win, multiplayer, is_host,
                   player_name, opponent_name, time_limit);

    g->accuracy          = 100.0;
    g->opponent_accuracy = 100.0;

    /* Generate 30 random medium words */
    srand((unsigned)time(NULL));
    g->word_count = TYPING_MAX_WORDS;
    for (int i = 0; i < g->word_count; i++) {
        const char *w = WORDS_MEDIUM[rand() % ARRAY_LEN(WORDS_MEDIUM)];
        strncpy(g->target[i], w, TYPING_WORD_LEN - 1);
    }
}

/* ── instructions screen ─────────────────────────────────────────────── */

static void show_instructions(TypingGame *g)
{
    WINDOW *win = g->base.win;
    wclear(win);

    int rows, cols;
    getmaxyx(win, rows, cols);

    const char *lines[] = {
        "TYPING MASTER",
        "",
        "Type the words as they appear on screen.",
        "Press SPACE after each word.",
        "Try to type as fast and accurately as possible!",
        "",
        "Press any key to start..."
    };
    int n = (int)(sizeof(lines) / sizeof(lines[0]));
    int start_y = (rows - n) / 2;

    for (int i = 0; i < n; i++) {
        int x = (cols - (int)strlen(lines[i])) / 2;
        if (x < 0) x = 0;
        if (i == 0)
            mvwaddstr(win, start_y + i, x, lines[i]);  /* bold would need attr */
        else
            mvwaddstr(win, start_y + i, x, lines[i]);
    }

    wrefresh(win);
    nodelay(win, FALSE);
    wgetch(win);
    nodelay(win, TRUE);

    g->base.start_time = time(NULL);
}

/* ── key handling ──────────────────────────────────────────────────────── */

static void handle_key(TypingGame *g, int key)
{
    if (key == 'q' || key == 'Q') { g->base.running = 0; return; }

    /* Backspace */
    if (key == KEY_BACKSPACE || key == 127 || key == 8) {
        if (g->input_len > 0) {
            g->input_len--;
            g->current_input[g->input_len] = '\0';
        }
        return;
    }

    /* Space = submit word */
    if (key == ' ') {
        if (g->current_word_index < g->word_count) {
            if (strcmp(g->current_input, g->target[g->current_word_index]) != 0)
                g->errors++;
            g->current_word_index++;
            g->input_len = 0;
            g->current_input[0] = '\0';
        }
        return;
    }

    /* Printable character */
    if (key >= 32 && key < 127 &&
        g->input_len < TYPING_INPUT_LEN - 1) {
        g->current_input[g->input_len++] = (char)key;
        g->current_input[g->input_len]   = '\0';
    }
}

/* ── update ──────────────────────────────────────────────────────────── */

static void update(TypingGame *g)
{
    if (g->base.game_over) return;

    double elapsed  = difftime(time(NULL), g->base.start_time);
    if (elapsed < 0.01) elapsed = 0.01;

    /* WPM */
    int words_typed = g->current_word_index;
    double minutes  = elapsed / 60.0;
    g->wpm          = (int)(words_typed / minutes);

    /* Accuracy */
    if (g->current_word_index > 0)
        g->accuracy = (double)(g->current_word_index - g->errors) /
                      (double)g->current_word_index * 100.0;

    /* All words typed? */
    if (g->current_word_index >= g->word_count) {
        g->base.game_over = 1;
        g->end_time = time(NULL);

        if (g->base.multiplayer) {
            double my_score  = g->wpm * (g->accuracy / 100.0);
            double opp_score = g->opponent_wpm * (g->opponent_accuracy / 100.0);
            if      (my_score > opp_score) strncpy(g->base.winner, g->base.player_name, PLAYER_NAME_LEN-1);
            else if (my_score < opp_score) strncpy(g->base.winner, g->base.opponent_name, PLAYER_NAME_LEN-1);
            else                           strncpy(g->base.winner, "Tie", PLAYER_NAME_LEN-1);
        }
        return;
    }

    /* Time limit */
    if (g->base.time_limit > 0 && elapsed >= g->base.time_limit) {
        g->base.game_over = 1;
        g->end_time = time(NULL);

        if (g->base.multiplayer) {
            double my_score  = g->wpm * (g->accuracy / 100.0);
            double opp_score = g->opponent_wpm * (g->opponent_accuracy / 100.0);
            if      (my_score > opp_score) strncpy(g->base.winner, g->base.player_name, PLAYER_NAME_LEN-1);
            else if (my_score < opp_score) strncpy(g->base.winner, g->base.opponent_name, PLAYER_NAME_LEN-1);
            else                           strncpy(g->base.winner, "Tie", PLAYER_NAME_LEN-1);
        }
    }
}

/* ── render ──────────────────────────────────────────────────────────── */

static void render(TypingGame *g)
{
    WINDOW *win = g->base.win;
    wclear(win);

    int rows, cols;
    getmaxyx(win, rows, cols);

    start_color();
    init_pair(1, COLOR_GREEN,  COLOR_BLACK);
    init_pair(2, COLOR_RED,    COLOR_BLACK);
    init_pair(3, COLOR_YELLOW, COLOR_BLACK);
    init_pair(4, COLOR_CYAN,   COLOR_BLACK);

    /* Title */
    const char *title = "TYPING MASTER";
    mvwaddstr(win, 1, (cols - (int)strlen(title)) / 2, title);

    /* Stats */
    double elapsed   = difftime(time(NULL), g->base.start_time);
    int remaining    = (g->base.time_limit > 0)
                     ? (int)(g->base.time_limit - elapsed) : 0;
    if (remaining < 0) remaining = 0;

    char stats[256];
    snprintf(stats, sizeof(stats),
             "WPM: %d | Accuracy: %.1f%% | Errors: %d | Time: %ds",
             g->wpm, g->accuracy, g->errors, remaining);
    mvwaddstr(win, 3, (cols - (int)strlen(stats)) / 2, stats);

    /* Opponent stats */
    if (g->base.multiplayer) {
        char opp[256];
        snprintf(opp, sizeof(opp),
                 "%s - WPM: %d | Accuracy: %.1f%%",
                 g->base.opponent_name,
                 g->opponent_wpm, g->opponent_accuracy);
        mvwaddstr(win, 4, (cols - (int)strlen(opp)) / 2, opp);
    }

    /* Word display: show a window of 5 words around the current */
    int start_idx = g->current_word_index - 2;
    if (start_idx < 0) start_idx = 0;
    int end_idx = start_idx + 5;
    if (end_idx > g->word_count) end_idx = g->word_count;

    int y_pos  = rows / 2 - 2;
    int col_w  = 15;

    for (int i = start_idx; i < end_idx; i++) {
        int x = 5 + (i - start_idx) * col_w;
        if (x + col_w > cols) break;

        if (i < g->current_word_index) {
            /* Already typed – show in green */
            wattron(win, COLOR_PAIR(1));
            mvwaddstr(win, y_pos, x, g->target[i]);
            wattroff(win, COLOR_PAIR(1));
        } else if (i == g->current_word_index) {
            /* Current word – highlight */
            wattron(win, COLOR_PAIR(3) | A_BOLD);
            mvwaddstr(win, y_pos, x, g->target[i]);
            wattroff(win, COLOR_PAIR(3) | A_BOLD);

            /* Typed input with per-char colouring */
            for (int j = 0; j < g->input_len; j++) {
                int correct = (j < (int)strlen(g->target[i]) &&
                               g->current_input[j] == g->target[i][j]);
                wattron(win, COLOR_PAIR(correct ? 1 : 2) | A_BOLD);
                mvwaddch(win, y_pos + 2, x + j,
                         (unsigned char)g->current_input[j]);
                wattroff(win, COLOR_PAIR(correct ? 1 : 2) | A_BOLD);
            }
            /* Cursor */
            if (x + g->input_len < cols - 1)
                mvwaddch(win, y_pos + 2, x + g->input_len,
                         '_' | A_BLINK);
        } else {
            /* Future word */
            mvwaddstr(win, y_pos, x, g->target[i]);
        }
    }

    /* Instructions */
    const char *hint = "Type the word and press SPACE | Q: Quit";
    mvwaddstr(win, rows - 2, (cols - (int)strlen(hint)) / 2, hint);

    wrefresh(win);
}

/* ── results screen ──────────────────────────────────────────────────── */

static void show_results(TypingGame *g)
{
    WINDOW *win = g->base.win;
    wclear(win);

    int rows, cols;
    getmaxyx(win, rows, cols);

    int is_win = strlen(g->base.winner) &&
                 strcmp(g->base.winner, g->base.player_name) == 0;
    int is_tie = strcmp(g->base.winner, "Tie") == 0;
    int is_los = strlen(g->base.winner) && !is_win && !is_tie;

    const char *msg;
    if      (is_win) msg = "*** WINNER! ***";
    else if (is_los) msg = "SORRY, YOU LOST";
    else if (is_tie) msg = "IT'S A TIE!";
    else             msg = "RESULTS";

    time_t total = (g->end_time ? g->end_time : time(NULL)) - g->base.start_time;

    char lines[8][128];
    int  n = 0;
    strncpy(lines[n++], msg, 127);
    strncpy(lines[n++], "", 127);
    snprintf(lines[n++], 128, "%s - WPM: %d | Accuracy: %.1f%%",
             g->base.player_name, g->wpm, g->accuracy);
    if (g->base.multiplayer)
        snprintf(lines[n++], 128, "%s - WPM: %d | Accuracy: %.1f%%",
                 g->base.opponent_name, g->opponent_wpm, g->opponent_accuracy);
    strncpy(lines[n++], "", 127);
    snprintf(lines[n++], 128, "Time: %d seconds", (int)total);
    strncpy(lines[n++], "", 127);
    strncpy(lines[n++], "Press ENTER to exit...", 127);

    int start_y = (rows - n) / 2;
    for (int i = 0; i < n; i++) {
        int x = (cols - (int)strlen(lines[i])) / 2;
        if (x < 0) x = 0;
        if (i == 0) {
            int attr = is_win ? COLOR_PAIR(1)|A_BOLD
                     : is_los ? COLOR_PAIR(2)|A_BOLD
                     : A_BOLD;
            wattron(win, attr);
            mvwaddstr(win, start_y + i, x, lines[i]);
            wattroff(win, attr);
        } else {
            mvwaddstr(win, start_y + i, x, lines[i]);
        }
    }

    wrefresh(win);
    nodelay(win, FALSE);
    while (1) { int k = wgetch(win); if (k == '\n' || k == '\r') break; }
}

/* ── public ──────────────────────────────────────────────────────────── */

void typing_start(TypingGame *g)
{
    start_color();
    init_pair(1, COLOR_GREEN,  COLOR_BLACK);
    init_pair(2, COLOR_RED,    COLOR_BLACK);
    init_pair(3, COLOR_YELLOW, COLOR_BLACK);
    init_pair(4, COLOR_CYAN,   COLOR_BLACK);

    g->base.running   = 1;
    g->base.game_over = 0;

    show_instructions(g);   /* also sets start_time after keypress */

    while (g->base.running && !g->base.game_over) {
        int key = wgetch(g->base.win);
        if (key != ERR) handle_key(g, key);

        update(g);
        render(g);
        sleep_ms(10);
    }

    show_results(g);
    game_base_cleanup(&g->base);
}

/* ── network state ──────────────────────────────────────────────────── */

void typing_get_state(TypingGame *g, char *json_out)
{
    int progress = (g->word_count > 0)
                 ? (int)((double)g->current_word_index / g->word_count * 100)
                 : 0;

    snprintf(json_out, GAME_STATE_SIZE,
             "{\"progress\":%d,\"wpm\":%d,\"accuracy\":%.1f,"
             "\"game_over\":%d,\"winner\":\"%s\"}",
             progress, g->wpm, g->accuracy,
             g->base.game_over, g->base.winner);
}

void typing_set_state(TypingGame *g, const char *json)
{
    const char *pp = strstr(json, "\"progress\":");
    if (pp) g->opponent_progress = atoi(pp + 11);

    const char *wp = strstr(json, "\"wpm\":");
    if (wp) g->opponent_wpm = atoi(wp + 6);

    const char *ap = strstr(json, "\"accuracy\":");
    if (ap) g->opponent_accuracy = atof(ap + 11);

    const char *gop = strstr(json, "\"game_over\":");
    if (gop) g->base.game_over = atoi(gop + 12);

    const char *winp = strstr(json, "\"winner\":\"");
    if (winp) {
        winp += 10;
        const char *we = strchr(winp, '"');
        if (we) {
            int wlen = (int)(we - winp);
            if (wlen >= PLAYER_NAME_LEN) wlen = PLAYER_NAME_LEN - 1;
            memcpy(g->base.winner, winp, wlen);
            g->base.winner[wlen] = '\0';
        }
    }
}
