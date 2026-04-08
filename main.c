/*
 * main.c — Multiplayer CLI Game System (C port)
 *
 * Entry point; provides the main menu and wires together the server,
 * client, and game modules.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifdef _WIN32
  #include <winsock2.h>
  #include <ws2tcpip.h>
  #ifdef _MSC_VER
    #pragma comment(lib, "ws2_32.lib")
  #endif
  static void sleep_sec(int s) { Sleep(s * 1000); }
#else
  #include <sys/socket.h>
  #include <arpa/inet.h>
  #include <unistd.h>
  static void sleep_sec(int s) { sleep(s); }
  static void sleep_ms(int ms) { usleep(ms * 1000); }
#endif

#include "curses_compat.h"

#include "utils/ui_helpers.h"
#include "games/snake_game.h"
#include "games/pacman_game.h"
#include "games/typing_game.h"
#include "server.h"
#include "client.h"
#include "network_protocol.h"

/* ── local IP helper ─────────────────────────────────────────────────── */

static void get_local_ip(char *out, int size)
{
    sock_t s = socket(AF_INET, SOCK_DGRAM, 0);
    if (s == INVALID_SOCK) { strncpy(out, "127.0.0.1", size-1); return; }

    struct sockaddr_in sa;
    memset(&sa, 0, sizeof(sa));
    sa.sin_family      = AF_INET;
    sa.sin_port        = htons(80);
    sa.sin_addr.s_addr = inet_addr("8.8.8.8");

    if (connect(s, (struct sockaddr *)&sa, sizeof(sa)) == 0) {
        struct sockaddr_in la;
        socklen_t len = sizeof(la);
        getsockname(s, (struct sockaddr *)&la, &len);
        strncpy(out, inet_ntoa(la.sin_addr), size - 1);
    } else {
        strncpy(out, "127.0.0.1", size - 1);
    }

    closesocket(s);
}

/* ── run a game inside curses wrapper ───────────────────────────────── */

typedef struct {
    int   game_choice;   /* 0=Snake, 1=PacMan, 2=Typing */
    int   multiplayer;
    int   is_host;
    char  player_name[PLAYER_NAME_LEN];
    char  opponent_name[PLAYER_NAME_LEN];
    int   time_limit;
    GameClient *client; /* NULL in single-player */
} RunGameArgs;

static void run_game_curses(WINDOW *win, RunGameArgs *a)
{
    switch (a->game_choice) {
    case 0: {
        SnakeGame g;
        snake_init(&g, win, a->multiplayer, a->is_host,
                   a->player_name, a->opponent_name, a->time_limit);

        if (a->client) {
            /* Multiplayer: patch the client handler so set_state is called */
            /* (simple approach: the game loop here polls the client) */
        }

        snake_start(&g);

        if (a->client && a->is_host) {
            char state[GAME_STATE_SIZE];
            snake_get_state(&g, state);
            client_send_game_state(a->client, state);
        }
        break;
    }
    case 1: {
        PacManGame g;
        pacman_init(&g, win, a->multiplayer, a->is_host,
                    a->player_name, a->opponent_name, a->time_limit);
        pacman_start(&g);

        if (a->client && a->is_host) {
            char state[GAME_STATE_SIZE];
            pacman_get_state(&g, state);
            client_send_game_state(a->client, state);
        }
        break;
    }
    case 2: {
        TypingGame g;
        typing_init(&g, win, a->multiplayer, a->is_host,
                    a->player_name, a->opponent_name, a->time_limit);
        typing_start(&g);

        if (a->client && a->is_host) {
            char state[GAME_STATE_SIZE];
            typing_get_state(&g, state);
            client_send_game_state(a->client, state);
        }
        break;
    }
    }
}

/* ── single player ───────────────────────────────────────────────────── */

static void single_player_mode(void)
{
    const char *games[] = { "Snake", "Pac-Man", "Typing Master" };
    int choice = ui_get_menu_choice(games, 3, "Select a game:");
    if (choice < 0) return;

    ui_clear_screen();
    printf("\nStarting %s...\nLoading game...\n", games[choice]);
    fflush(stdout);
    sleep_sec(1);

    RunGameArgs a;
    memset(&a, 0, sizeof(a));
    a.game_choice = choice;
    a.multiplayer = 0;
    a.is_host     = 0;
    a.time_limit  = 0;
    a.client      = NULL;
    strncpy(a.player_name,   "Player 1", PLAYER_NAME_LEN - 1);
    strncpy(a.opponent_name, "Player 2", PLAYER_NAME_LEN - 1);

    WINDOW *win = initscr();
    run_game_curses(win, &a);
    endwin();
}

/* ── host room ───────────────────────────────────────────────────────── */

static void host_room_mode(void)
{
    ui_clear_screen();
    ui_print_banner();
    printf("\n=== HOST GAME ROOM ===\n\n");

    char player_name[PLAYER_NAME_LEN];
    char port_str[16];

    ui_get_input("Enter your name",   "Host", player_name, sizeof(player_name));
    ui_get_input("Enter port number", "5555", port_str,    sizeof(port_str));

    int port = atoi(port_str);
    if (port <= 0) { ui_show_message("Invalid port number!", 1); return; }

    /* Start server */
    GameServer srv;
    if (server_start(&srv, "0.0.0.0", port) < 0) {
        ui_show_message("Failed to start server!", 1);
        return;
    }

    char local_ip[64];
    get_local_ip(local_ip, sizeof(local_ip));

    ui_clear_screen();
    ui_print_banner();
    printf("\n=== ROOM HOSTED ===\n\n");
    printf("Server Address: %s:%d\n", local_ip, port);
    printf("Players can connect to: %s:%d\n", local_ip, port);
    printf("\nWaiting for players to join...\n");
    printf("Current players: %d\n", server_player_count(&srv));
    printf("\nPress Enter when ready to select game...\n");
    fflush(stdout);

    char buf[8];
    (void)fgets(buf, sizeof(buf), stdin);

    /* Select game */
    const char *games[] = { "Snake", "Pac-Man", "Typing Master" };
    int game_choice = ui_get_menu_choice(games, 3, "Select a game to play:");
    if (game_choice < 0) { server_stop(&srv); return; }

    /* Select time limit */
    const char *limits[] = { "1 minute", "2 minutes", "5 minutes" };
    int tlimit_choice = ui_get_menu_choice(limits, 3, "Select time limit:");
    if (tlimit_choice < 0) { server_stop(&srv); return; }

    int time_limits[] = { 60, 120, 300 };
    int time_limit    = time_limits[tlimit_choice];

    ui_clear_screen();
    printf("\nStarting %s in multiplayer mode...\nLoading game...\n",
           games[game_choice]);
    fflush(stdout);
    sleep_sec(1);

    /* Connect own client to server */
    GameClient cli;
    if (client_connect(&cli, "127.0.0.1", port) < 0) {
        ui_show_message("Failed to connect to own server!", 1);
        server_stop(&srv);
        return;
    }

    /* Announce game start */
    char json[256];
    snprintf(json, sizeof(json),
             "{\"game\":\"%s\",\"time_limit\":%d}",
             games[game_choice], time_limit);
    client_send(&cli, MSG_START_GAME, json);

    snprintf(json, sizeof(json), "{\"name\":\"%s\"}", player_name);
    client_send(&cli, MSG_PLAYER_INFO, json);

    RunGameArgs a;
    memset(&a, 0, sizeof(a));
    a.game_choice = game_choice;
    a.multiplayer = 1;
    a.is_host     = 1;
    a.time_limit  = time_limit;
    a.client      = &cli;
    strncpy(a.player_name,   player_name, PLAYER_NAME_LEN - 1);
    strncpy(a.opponent_name, "Player 2",  PLAYER_NAME_LEN - 1);

    WINDOW *win = initscr();
    run_game_curses(win, &a);
    endwin();

    client_disconnect(&cli);
    server_stop(&srv);
}

/* ── join room ───────────────────────────────────────────────────────── */

/* Shared state for the "waiting for game start" phase */
static volatile int g_game_started      = 0;
static char         g_game_name[64]     = "Snake";
static int          g_time_limit        = 120;

static void on_start_game(const char *json)
{
    const char *gp = strstr(json, "\"game\":\"");
    if (gp) {
        gp += 8;
        const char *ge = strchr(gp, '"');
        if (ge) {
            int l = (int)(ge - gp);
            if (l >= 64) l = 63;
            memcpy(g_game_name, gp, l);
            g_game_name[l] = '\0';
        }
    }
    const char *tp = strstr(json, "\"time_limit\":");
    if (tp) g_time_limit = atoi(tp + 13);

    g_game_started = 1;
}

static void join_room_mode(void)
{
    ui_clear_screen();
    ui_print_banner();
    printf("\n=== JOIN GAME ROOM ===\n\n");

    char player_name[PLAYER_NAME_LEN];
    char host[64];
    char port_str[16];

    ui_get_input("Enter your name",         "Player",    player_name, sizeof(player_name));
    ui_get_input("Enter server IP address", "127.0.0.1", host,        sizeof(host));
    ui_get_input("Enter port number",       "5555",      port_str,    sizeof(port_str));

    int port = atoi(port_str);
    if (port <= 0) { ui_show_message("Invalid port number!", 1); return; }

    GameClient cli;
    ui_clear_screen();
    printf("\nConnecting to %s:%d...\n", host, port);
    fflush(stdout);

    if (client_connect(&cli, host, port) < 0) {
        ui_show_message("Failed to connect to server!", 1);
        return;
    }

    printf("Connected! Waiting for host to start game...\n");
    fflush(stdout);

    /* Register handler and send player info */
    g_game_started = 0;
    client_register_handler(&cli, MSG_START_GAME, on_start_game);

    char json[128];
    snprintf(json, sizeof(json), "{\"name\":\"%s\"}", player_name);
    client_send(&cli, MSG_PLAYER_INFO, json);

    /* Poll until game starts (up to 5 minutes) */
    int waited = 0;
    while (!g_game_started && waited < 300) {
        sleep_sec(1);
        waited++;
    }

    if (!g_game_started) {
        ui_show_message("Timeout waiting for game to start!", 1);
        client_disconnect(&cli);
        return;
    }

    ui_clear_screen();
    printf("\nStarting %s...\n", g_game_name);
    fflush(stdout);
    sleep_sec(1);

    /* Map game name to index */
    int game_choice = 0;
    if      (strcmp(g_game_name, "Pac-Man")       == 0) game_choice = 1;
    else if (strcmp(g_game_name, "Typing Master")  == 0) game_choice = 2;

    RunGameArgs a;
    memset(&a, 0, sizeof(a));
    a.game_choice = game_choice;
    a.multiplayer = 1;
    a.is_host     = 0;
    a.time_limit  = g_time_limit;
    a.client      = &cli;
    strncpy(a.player_name,   player_name, PLAYER_NAME_LEN - 1);
    strncpy(a.opponent_name, "Host",      PLAYER_NAME_LEN - 1);

    WINDOW *win = initscr();
    run_game_curses(win, &a);
    endwin();

    client_disconnect(&cli);
}

/* ── main ────────────────────────────────────────────────────────────── */

int main(void)
{
#ifdef _WIN32
    WSADATA wsa;
    WSAStartup(MAKEWORD(2,2), &wsa);
#endif

    srand((unsigned)time(NULL));

    const char *options[] = {
        "Single Player",
        "Host Game Room",
        "Join Game Room"
    };

    while (1) {
        int choice = ui_get_menu_choice(options, 3, "Main Menu");

        if (choice < 0) {
            ui_clear_screen();
            printf("\nThanks for playing! Goodbye!\n\n");
            break;
        }

        switch (choice) {
        case 0: single_player_mode(); break;
        case 1: host_room_mode();     break;
        case 2: join_room_mode();     break;
        }
    }

#ifdef _WIN32
    WSACleanup();
#endif
    return 0;
}
