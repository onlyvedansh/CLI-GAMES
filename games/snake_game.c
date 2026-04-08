#include "snake_game.h"
#include "../utils/ui_helpers.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <time.h>

#ifdef _WIN32
  #include <windows.h>
  static double get_time(void) {
      LARGE_INTEGER f, c;
      QueryPerformanceFrequency(&f);
      QueryPerformanceCounter(&c);
      return (double)c.QuadPart / (double)f.QuadPart;
  }
#else
  #include <sys/time.h>
  static double get_time(void) {
      struct timeval tv;
      gettimeofday(&tv, NULL);
      return tv.tv_sec + tv.tv_usec / 1e6;
  }
  #include <unistd.h>
#endif

static void sleep_ms(int ms) {
#ifdef _WIN32
    Sleep(ms);
#else
    usleep(ms * 1000);
#endif
}

/* ── helpers ─────────────────────────────────────────────────────────── */

static void generate_food(SnakeGame *g)
{
    int row, col;
    int ok;
    do {
        ok = 1;
        row = 1 + rand() % (g->game_height - 2);
        col = 1 + rand() % (g->game_width - 2);

        for (int i = 0; i < g->snake_len; i++)
            if (g->snake[i][0] == row && g->snake[i][1] == col) { ok = 0; break; }

        if (ok && g->base.multiplayer)
            for (int i = 0; i < g->snake2_len; i++)
                if (g->snake2[i][0] == row && g->snake2[i][1] == col) { ok = 0; break; }

    } while (!ok);

    g->food[0] = row;
    g->food[1] = col;
}

/* ── init ──────────────────────────────────────────────────────────────── */

void snake_init(SnakeGame *g, WINDOW *win,
                int multiplayer, int is_host,
                const char *player_name, const char *opponent_name,
                int time_limit)
{
    memset(g, 0, sizeof(*g));
    game_base_init(&g->base, win, multiplayer, is_host,
                   player_name, opponent_name, time_limit);

    int rows, cols;
    getmaxyx(win, rows, cols);
    g->game_height = rows - 4;
    g->game_width  = cols - 2;

    /* Player 1: three segments heading right */
    g->snake_len = 3;
    for (int i = 0; i < 3; i++) {
        g->snake[i][0] = g->game_height / 2;
        g->snake[i][1] = 4 - i;
    }
    g->direction = KEY_RIGHT;

    /* Player 2 (multiplayer): heading left from right side */
    if (multiplayer) {
        g->snake2_len = 3;
        for (int i = 0; i < 3; i++) {
            g->snake2[i][0] = g->game_height / 2;
            g->snake2[i][1] = g->game_width - 5 + i;
        }
        g->direction2 = KEY_LEFT;
    }

    g->speed = 0.1;
    generate_food(g);
}

/* ── key handling ──────────────────────────────────────────────────────── */

static void handle_key(SnakeGame *g, int key)
{
    if (key == 'q' || key == 'Q') { g->base.running = 0; return; }

    int dir = -1;
    switch (key) {
    case 'w': case 'W': case KEY_UP:    dir = KEY_UP;    break;
    case 's': case 'S': case KEY_DOWN:  dir = KEY_DOWN;  break;
    case 'a': case 'A': case KEY_LEFT:  dir = KEY_LEFT;  break;
    case 'd': case 'D': case KEY_RIGHT: dir = KEY_RIGHT; break;
    default: return;
    }

    /* Prevent 180-degree reversal */
    if (dir == KEY_UP    && g->direction == KEY_DOWN)  return;
    if (dir == KEY_DOWN  && g->direction == KEY_UP)    return;
    if (dir == KEY_LEFT  && g->direction == KEY_RIGHT) return;
    if (dir == KEY_RIGHT && g->direction == KEY_LEFT)  return;
    g->direction = dir;
}

/* ── update ─────────────────────────────────────────────────────────────── */

static void update(SnakeGame *g)
{
    if (g->base.game_over) return;

    int head[2] = { g->snake[0][0], g->snake[0][1] };

    switch (g->direction) {
    case KEY_UP:    head[0]--; break;
    case KEY_DOWN:  head[0]++; break;
    case KEY_LEFT:  head[1]--; break;
    case KEY_RIGHT: head[1]++; break;
    }

    /* Wall collision */
    if (head[0] <= 0 || head[0] >= g->game_height - 1 ||
        head[1] <= 0 || head[1] >= g->game_width - 1) {
        g->base.game_over = 1;
        strncpy(g->base.winner,
                g->base.multiplayer ? g->base.opponent_name : "",
                PLAYER_NAME_LEN - 1);
        return;
    }

    /* Self collision */
    for (int i = 0; i < g->snake_len; i++)
        if (g->snake[i][0] == head[0] && g->snake[i][1] == head[1]) {
            g->base.game_over = 1;
            strncpy(g->base.winner,
                    g->base.multiplayer ? g->base.opponent_name : "",
                    PLAYER_NAME_LEN - 1);
            return;
        }

    /* Collision with snake2 */
    if (g->base.multiplayer)
        for (int i = 0; i < g->snake2_len; i++)
            if (g->snake2[i][0] == head[0] && g->snake2[i][1] == head[1]) {
                g->base.game_over = 1;
                strncpy(g->base.winner, g->base.opponent_name, PLAYER_NAME_LEN - 1);
                return;
            }

    /* Shift body */
    int grow = (head[0] == g->food[0] && head[1] == g->food[1]);
    if (!grow && g->snake_len > 0) g->snake_len--;

    /* Insert new head */
    memmove(&g->snake[1], &g->snake[0], g->snake_len * sizeof(g->snake[0]));
    g->snake[0][0] = head[0];
    g->snake[0][1] = head[1];
    g->snake_len++;

    if (grow) { g->score += 10; generate_food(g); }
}

/* ── render ──────────────────────────────────────────────────────────── */

static void render(SnakeGame *g)
{
    WINDOW *win = g->base.win;
    wclear(win);

    /* Border */
    for (int i = 0; i < g->game_width; i++) {
        mvwaddch(win, 0, i, ACS_HLINE | COLOR_PAIR(4));
        mvwaddch(win, g->game_height - 1, i, ACS_HLINE | COLOR_PAIR(4));
    }
    for (int i = 0; i < g->game_height; i++) {
        mvwaddch(win, i, 0, ACS_VLINE | COLOR_PAIR(4));
        mvwaddch(win, i, g->game_width - 1, ACS_VLINE | COLOR_PAIR(4));
    }
    mvwaddch(win, 0, 0, ACS_ULCORNER | COLOR_PAIR(4));
    mvwaddch(win, 0, g->game_width - 1, ACS_URCORNER | COLOR_PAIR(4));
    mvwaddch(win, g->game_height - 1, 0, ACS_LLCORNER | COLOR_PAIR(4));
    mvwaddch(win, g->game_height - 1, g->game_width - 1,
             ACS_LRCORNER | COLOR_PAIR(4));

    /* Snake 1 */
    for (int i = 0; i < g->snake_len; i++) {
        int r = g->snake[i][0], c = g->snake[i][1];
        if (r > 0 && r < g->game_height - 1 &&
            c > 0 && c < g->game_width - 1)
            mvwaddch(win, r, c, (i == 0 ? 'O' : 'o') | COLOR_PAIR(1));
    }

    /* Snake 2 */
    if (g->base.multiplayer)
        for (int i = 0; i < g->snake2_len; i++) {
            int r = g->snake2[i][0], c = g->snake2[i][1];
            if (r > 0 && r < g->game_height && c > 0 && c < g->game_width)
                mvwaddch(win, r, c, (i == 0 ? 'X' : 'x') | COLOR_PAIR(2));
        }

    /* Food */
    mvwaddch(win, g->food[0], g->food[1], '*' | COLOR_PAIR(3));

    /* Status bar */
    double elapsed = get_time() - (double)g->base.start_time;
    int remaining  = (g->base.time_limit > 0)
                   ? (int)(g->base.time_limit - elapsed) : 0;
    if (remaining < 0) remaining = 0;

    char status[256];
    if (g->base.multiplayer)
        snprintf(status, sizeof(status),
                 "%s: %d | %s: %d | Time: %ds",
                 g->base.player_name, g->score,
                 g->base.opponent_name, g->score2, remaining);
    else
        snprintf(status, sizeof(status), "%s: %d | Time: %ds",
                 g->base.player_name, g->score, remaining);

    mvwaddstr(win, g->game_height, 2, status);
    mvwaddstr(win, g->game_height + 1, 2,
              "Controls: W/A/S/D or Arrow Keys | Q: Quit");
    wrefresh(win);
}

/* ── game over screen ─────────────────────────────────────────────────── */

static void show_game_over(SnakeGame *g)
{
    WINDOW *win = g->base.win;
    wclear(win);

    int rows, cols;
    getmaxyx(win, rows, cols);

    const char *msg;
    int is_winner = (strlen(g->base.winner) > 0 &&
                     strcmp(g->base.winner, g->base.player_name) == 0);
    int is_tie    = strcmp(g->base.winner, "Tie") == 0;
    int is_loser  = (strlen(g->base.winner) > 0 && !is_winner && !is_tie);

    if      (is_winner) msg = "*** WINNER! ***";
    else if (is_loser)  msg = "SORRY, YOU LOST";
    else if (is_tie)    msg = "IT'S A TIE!";
    else                msg = "GAME OVER!";

    char score_msg[256];
    if (g->base.multiplayer)
        snprintf(score_msg, sizeof(score_msg), "%s: %d | %s: %d",
                 g->base.player_name, g->score,
                 g->base.opponent_name, g->score2);
    else
        snprintf(score_msg, sizeof(score_msg), "%s: %d",
                 g->base.player_name, g->score);

    mvwaddstr(win, rows / 2 - 1, (cols - (int)strlen(msg)) / 2,      msg);
    mvwaddstr(win, rows / 2 + 1, (cols - (int)strlen(score_msg)) / 2, score_msg);
    mvwaddstr(win, rows / 2 + 3, (cols - 22) / 2, "Press ENTER to exit...");
    wrefresh(win);
    nodelay(win, FALSE);
    while (1) { int k = wgetch(win); if (k == '\n' || k == '\r') break; }
}

/* ── public: start ──────────────────────────────────────────────────── */

void snake_start(SnakeGame *g)
{
    WINDOW *win = g->base.win;

    start_color();
    init_pair(1, COLOR_GREEN,  COLOR_BLACK);
    init_pair(2, COLOR_BLUE,   COLOR_BLACK);
    init_pair(3, COLOR_RED,    COLOR_BLACK);
    init_pair(4, COLOR_YELLOW, COLOR_BLACK);

    g->base.running    = 1;
    g->base.game_over  = 0;
    g->base.start_time = time(NULL);
    g->last_update     = get_time();

    while (g->base.running && !g->base.game_over) {
        double now = get_time();

        /* Time limit */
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

        /* Input */
        int key = wgetch(win);
        if (key != ERR) handle_key(g, key);

        /* State update */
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

/* ── network state ──────────────────────────────────────────────────── */

void snake_get_state(SnakeGame *g, char *json_out)
{
    char snake_arr[1024] = "[";
    for (int i = 0; i < g->snake_len; i++) {
        char tmp[32];
        snprintf(tmp, sizeof(tmp), "[%d,%d]%s",
                 g->snake[i][0], g->snake[i][1],
                 i < g->snake_len - 1 ? "," : "");
        strcat(snake_arr, tmp);
    }
    strcat(snake_arr, "]");

    snprintf(json_out, GAME_STATE_SIZE,
             "{\"snake\":%s,\"direction\":%d,\"score\":%d,"
             "\"food\":[%d,%d],\"game_over\":%d,\"winner\":\"%s\"}",
             snake_arr, g->direction, g->score,
             g->food[0], g->food[1],
             g->base.game_over, g->base.winner);
}

void snake_set_state(SnakeGame *g, const char *json)
{
    /* Parse score */
    const char *sp = strstr(json, "\"score\":");
    if (sp) g->score2 = atoi(sp + 8);

    /* Parse game_over */
    const char *gop = strstr(json, "\"game_over\":");
    if (gop) g->base.game_over = atoi(gop + 12);

    /* Parse winner */
    const char *wp = strstr(json, "\"winner\":\"");
    if (wp) {
        wp += 10;
        const char *we = strchr(wp, '"');
        if (we) {
            int wlen = (int)(we - wp);
            if (wlen >= PLAYER_NAME_LEN) wlen = PLAYER_NAME_LEN - 1;
            memcpy(g->base.winner, wp, wlen);
            g->base.winner[wlen] = '\0';
        }
    }

    /* Parse food */
    const char *fp = strstr(json, "\"food\":[");
    if (fp) {
        fp += 8;
        g->food[0] = atoi(fp);
        const char *cp = strchr(fp, ',');
        if (cp) g->food[1] = atoi(cp + 1);
    }

    /* Parse remote snake into snake2 (simple array parse) */
    const char *arr = strstr(json, "\"snake\":[");
    if (arr) {
        arr += 9;
        int idx = 0;
        while (*arr && *arr != ']' && idx < SNAKE_MAX_LEN) {
            if (*arr == '[') {
                arr++;
                g->snake2[idx][0] = atoi(arr);
                const char *cp2 = strchr(arr, ',');
                if (cp2) g->snake2[idx][1] = atoi(cp2 + 1);
                idx++;
            }
            arr++;
        }
        g->snake2_len = idx;
    }
}
