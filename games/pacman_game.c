#include "pacman_game.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <time.h>

#ifdef _WIN32
  #include <windows.h>
  static double get_time(void) {
      LARGE_INTEGER f,c; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&c);
      return (double)c.QuadPart/(double)f.QuadPart; }
  static void sleep_ms(int ms) { Sleep(ms); }
#else
  #include <sys/time.h>
  #include <unistd.h>
  static double get_time(void) {
      struct timeval tv; gettimeofday(&tv,NULL);
      return tv.tv_sec + tv.tv_usec/1e6; }
  static void sleep_ms(int ms) { usleep(ms*1000); }
#endif

/* ── maze & dot setup ─────────────────────────────────────────────────── */

static void create_maze(PacManGame *g)
{
    for (int y = 0; y < g->game_height; y++) {
        for (int x = 0; x < g->game_width; x++) {
            if (y == 0 || y == g->game_height-1 ||
                x == 0 || x == g->game_width-1)
                g->maze[y][x] = '#';
            else if (x % 5 == 0 && y % 3 == 0 &&
                     y > 2 && y < g->game_height-3)
                g->maze[y][x] = '#';
            else
                g->maze[y][x] = ' ';
        }
    }
}

static void place_dots(PacManGame *g)
{
    g->dot_count = 0;
    srand((unsigned)time(NULL));
    for (int y = 1; y < g->game_height-1; y++)
        for (int x = 1; x < g->game_width-1; x++)
            if (g->maze[y][x] == ' ' && (rand() % 10) < 3 &&
                g->dot_count < PAC_MAX_DOTS) {
                g->dots[g->dot_count][0] = y;
                g->dots[g->dot_count][1] = x;
                g->dot_count++;
            }
    g->total_dots = g->dot_count;
}

static void create_ghosts(PacManGame *g)
{
    g->ghost_count = g->base.multiplayer ? 2 : 3;
    const char dirs[] = "udlr";
    for (int i = 0; i < g->ghost_count; i++) {
        int y, x;
        do {
            y = 2 + rand() % (g->game_height - 4);
            x = 2 + rand() % (g->game_width - 4);
        } while (g->maze[y][x] != ' ');
        g->ghosts[i].row = y;
        g->ghosts[i].col = x;
        g->ghosts[i].dir = dirs[rand() % 4];
    }
}

/* ── init ──────────────────────────────────────────────────────────────── */

void pacman_init(PacManGame *g, WINDOW *win,
                 int multiplayer, int is_host,
                 const char *player_name, const char *opponent_name,
                 int time_limit)
{
    memset(g, 0, sizeof(*g));
    game_base_init(&g->base, win, multiplayer, is_host,
                   player_name, opponent_name, time_limit);

    int rows, cols;
    getmaxyx(win, rows, cols);
    g->game_height = (rows - 4 < 20) ? rows - 4 : 20;
    g->game_width  = (cols - 2 < 40) ? cols - 2 : 40;

    create_maze(g);
    place_dots(g);
    create_ghosts(g);

    g->player_row = 1; g->player_col = 1;
    if (multiplayer) {
        g->player2_row = g->game_height - 2;
        g->player2_col = g->game_width  - 2;
    }

    g->speed = 0.15;
}

/* ── key handling ──────────────────────────────────────────────────────── */

static void handle_key(PacManGame *g, int key)
{
    if (key == 'q' || key == 'Q') { g->base.running = 0; return; }

    int nr = g->player_row, nc = g->player_col;
    switch (key) {
    case 'w': case 'W': case KEY_UP:    nr--; break;
    case 's': case 'S': case KEY_DOWN:  nr++; break;
    case 'a': case 'A': case KEY_LEFT:  nc--; break;
    case 'd': case 'D': case KEY_RIGHT: nc++; break;
    default: return;
    }

    if (nr >= 0 && nr < g->game_height &&
        nc >= 0 && nc < g->game_width  &&
        g->maze[nr][nc] != '#') {
        g->player_row = nr;
        g->player_col = nc;
    }
}

/* ── ghost movement ──────────────────────────────────────────────────── */

static void move_ghosts(PacManGame *g)
{
    const char dirs[] = "udlr";
    for (int i = 0; i < g->ghost_count; i++) {
        if (rand() % 10 < 3)
            g->ghosts[i].dir = dirs[rand() % 4];

        int nr = g->ghosts[i].row, nc = g->ghosts[i].col;
        switch (g->ghosts[i].dir) {
        case 'u': nr--; break;
        case 'd': nr++; break;
        case 'l': nc--; break;
        case 'r': nc++; break;
        }

        if (nr >= 0 && nr < g->game_height &&
            nc >= 0 && nc < g->game_width  &&
            g->maze[nr][nc] != '#') {
            g->ghosts[i].row = nr;
            g->ghosts[i].col = nc;
        } else {
            g->ghosts[i].dir = dirs[rand() % 4];
        }
    }
}

/* ── update ──────────────────────────────────────────────────────────── */

static void update(PacManGame *g)
{
    if (g->base.game_over) return;

    /* Eat dots */
    for (int i = 0; i < g->dot_count; i++)
        if (g->dots[i][0] == g->player_row && g->dots[i][1] == g->player_col) {
            g->score += 10;
            /* Remove dot */
            g->dots[i][0] = g->dots[g->dot_count-1][0];
            g->dots[i][1] = g->dots[g->dot_count-1][1];
            g->dot_count--;
            break;
        }

    /* All dots eaten? */
    if (g->dot_count == 0) {
        g->base.game_over = 1;
        if (g->base.multiplayer) {
            if      (g->score > g->score2) strncpy(g->base.winner, g->base.player_name, PLAYER_NAME_LEN-1);
            else if (g->score < g->score2) strncpy(g->base.winner, g->base.opponent_name, PLAYER_NAME_LEN-1);
            else                           strncpy(g->base.winner, "Tie", PLAYER_NAME_LEN-1);
        } else strncpy(g->base.winner, g->base.player_name, PLAYER_NAME_LEN-1);
        return;
    }

    /* Move ghosts every 2 updates */
    if (++g->ghost_move_counter >= 2) {
        g->ghost_move_counter = 0;
        move_ghosts(g);
    }

    /* Ghost collision */
    for (int i = 0; i < g->ghost_count; i++) {
        if (g->ghosts[i].row == g->player_row && g->ghosts[i].col == g->player_col) {
            g->base.game_over = 1;
            strncpy(g->base.winner,
                    g->base.multiplayer ? g->base.opponent_name : "",
                    PLAYER_NAME_LEN-1);
            return;
        }
        if (g->base.multiplayer &&
            g->ghosts[i].row == g->player2_row && g->ghosts[i].col == g->player2_col) {
            g->base.game_over = 1;
            strncpy(g->base.winner, g->base.player_name, PLAYER_NAME_LEN-1);
            return;
        }
    }
}

/* ── render ──────────────────────────────────────────────────────────── */

static void render(PacManGame *g)
{
    WINDOW *win = g->base.win;
    wclear(win);

    for (int y = 0; y < g->game_height; y++)
        for (int x = 0; x < g->game_width; x++) {
            int attr = (g->maze[y][x] == '#') ? COLOR_PAIR(5) : 0;
            mvwaddch(win, y, x, (unsigned char)g->maze[y][x] | attr);
        }

    for (int i = 0; i < g->dot_count; i++)
        mvwaddch(win, g->dots[i][0], g->dots[i][1], '.' | COLOR_PAIR(4));

    for (int i = 0; i < g->ghost_count; i++)
        mvwaddch(win, g->ghosts[i].row, g->ghosts[i].col, 'G' | COLOR_PAIR(3));

    mvwaddch(win, g->player_row, g->player_col,
             'C' | COLOR_PAIR(1) | A_BOLD);

    if (g->base.multiplayer)
        mvwaddch(win, g->player2_row, g->player2_col,
                 'P' | COLOR_PAIR(2) | A_BOLD);

    double elapsed   = get_time() - (double)g->base.start_time;
    int remaining    = (g->base.time_limit > 0)
                     ? (int)(g->base.time_limit - elapsed) : 0;
    if (remaining < 0) remaining = 0;

    char status[256];
    snprintf(status, sizeof(status),
             "%s: %d | Dots: %d/%d%s%s | Time: %ds",
             g->base.player_name, g->score, g->dot_count, g->total_dots,
             g->base.multiplayer ? " | " : "",
             g->base.multiplayer ? g->base.opponent_name : "",
             remaining);
    mvwaddstr(win, g->game_height,     0, status);
    mvwaddstr(win, g->game_height + 1, 0, "Controls: W/A/S/D | Q: Quit");
    wrefresh(win);
}

/* ── game over ────────────────────────────────────────────────────────── */

static void show_game_over(PacManGame *g)
{
    WINDOW *win = g->base.win;
    wclear(win);
    int rows, cols; getmaxyx(win, rows, cols);

    int is_win = strlen(g->base.winner) && strcmp(g->base.winner, g->base.player_name) == 0;
    int is_tie = strcmp(g->base.winner, "Tie") == 0;
    const char *msg;
    if      (is_win)                          msg = "*** WINNER! ***";
    else if (strlen(g->base.winner) && !is_tie) msg = "SORRY, YOU LOST";
    else if (is_tie)                           msg = "IT'S A TIE!";
    else                                       msg = "GAME OVER!";

    char score_msg[256]; /* Increased buffer size to prevent truncation warning */
    if (g->base.multiplayer)
        snprintf(score_msg, sizeof(score_msg), "%s: %d | %s: %d",
                 g->base.player_name, g->score,
                 g->base.opponent_name, g->score2);
    else
        snprintf(score_msg, sizeof(score_msg), "%s: %d", g->base.player_name, g->score);

    mvwaddstr(win, rows/2-1, (cols-(int)strlen(msg))/2,       msg);
    mvwaddstr(win, rows/2+1, (cols-(int)strlen(score_msg))/2, score_msg);
    mvwaddstr(win, rows/2+3, (cols-22)/2,                     "Press ENTER to exit...");
    wrefresh(win);
    nodelay(win, FALSE);
    while (1) { int k = wgetch(win); if (k=='\n'||k=='\r') break; }
}

/* ── public ──────────────────────────────────────────────────────────── */

void pacman_start(PacManGame *g)
{
    WINDOW *win = g->base.win;
    start_color();
    init_pair(1, COLOR_YELLOW, COLOR_BLACK);
    init_pair(2, COLOR_CYAN,   COLOR_BLACK);
    init_pair(3, COLOR_RED,    COLOR_BLACK);
    init_pair(4, COLOR_WHITE,  COLOR_BLACK);
    init_pair(5, COLOR_BLUE,   COLOR_BLACK);

    g->base.running    = 1;
    g->base.game_over  = 0;
    g->base.start_time = time(NULL);
    g->last_update     = get_time();

    while (g->base.running && !g->base.game_over) {
        double now = get_time();

        if (g->base.time_limit > 0 &&
            now - (double)g->base.start_time >= g->base.time_limit) {
            g->base.game_over = 1;
            if (g->base.multiplayer) {
                if      (g->score > g->score2) strncpy(g->base.winner, g->base.player_name, PLAYER_NAME_LEN-1);
                else if (g->score < g->score2) strncpy(g->base.winner, g->base.opponent_name, PLAYER_NAME_LEN-1);
                else                           strncpy(g->base.winner, "Tie", PLAYER_NAME_LEN-1);
            }
            break;
        }

        int key = wgetch(win);
        if (key != ERR) handle_key(g, key);

        if (now - g->last_update >= g->speed) {
            update(g);
            g->last_update = now;
        }

        render(g);
        sleep_ms(10);
    }

    show_game_over(g);
    game_base_cleanup(&g->base);
}

void pacman_get_state(PacManGame *g, char *json_out)
{
    snprintf(json_out, GAME_STATE_SIZE,
             "{\"player_pos\":[%d,%d],\"score\":%d,"
             "\"game_over\":%d,\"winner\":\"%s\"}",
             g->player_row, g->player_col, g->score,
             g->base.game_over, g->base.winner);
}

void pacman_set_state(PacManGame *g, const char *json)
{
    const char *pp = strstr(json, "\"player_pos\":[");
    if (pp) {
        pp += 14;
        g->player2_row = atoi(pp);
        const char *cp = strchr(pp, ',');
        if (cp) g->player2_col = atoi(cp+1);
    }
    const char *sp = strstr(json, "\"score\":");
    if (sp) g->score2 = atoi(sp+8);
    const char *gp = strstr(json, "\"game_over\":");
    if (gp) g->base.game_over = atoi(gp+12);
    const char *wp = strstr(json, "\"winner\":\"");
    if (wp) {
        wp += 10;
        const char *we = strchr(wp, '"');
        if (we) {
            int wlen = (int)(we-wp); if (wlen>=PLAYER_NAME_LEN) wlen=PLAYER_NAME_LEN-1;
            memcpy(g->base.winner, wp, wlen); g->base.winner[wlen]='\0';
        }
    }
}
