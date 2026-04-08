#include "server.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#ifndef _WIN32
  #include <netinet/in.h>
#endif

/* ── internal helpers ─────────────────────────────────────────────────── */

static void send_to_client(GameServer *srv, int idx,
                            MessageType type, const char *json)
{
    if (!srv->clients[idx].active) return;
    if (proto_send(srv->clients[idx].socket, type, json) < 0) {
        fprintf(stderr, "[SERVER] Error sending to client %d\n",
                srv->clients[idx].id);
    }
}

static void broadcast(GameServer *srv, MessageType type, const char *json,
                      int exclude_idx)
{
    pthread_mutex_lock(&srv->lock);
    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (srv->clients[i].active && i != exclude_idx)
            send_to_client(srv, i, type, json);
    }
    pthread_mutex_unlock(&srv->lock);
}

static void broadcast_player_list(GameServer *srv)
{
    /* Build JSON: {"players":[{"id":1,"name":"..."},...]} */
    char json[MAX_JSON_SIZE];
    char tmp[256];
    strcpy(json, "{\"players\":[");

    pthread_mutex_lock(&srv->lock);
    int first = 1;
    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (!srv->clients[i].active) continue;
        if (!first) strcat(json, ",");
        snprintf(tmp, sizeof(tmp), "{\"id\":%d,\"name\":\"%s\"}",
                 srv->clients[i].id, srv->clients[i].name);
        strcat(json, tmp);
        first = 0;
    }
    strcat(json, "]}");
    pthread_mutex_unlock(&srv->lock);

    broadcast(srv, MSG_PLAYER_LIST, json, -1);
}

static void disconnect_client(GameServer *srv, int idx)
{
    pthread_mutex_lock(&srv->lock);
    if (srv->clients[idx].active) {
        printf("[SERVER] Player %d disconnected\n", srv->clients[idx].id);
        closesocket(srv->clients[idx].socket);
        srv->clients[idx].active = 0;
        srv->client_count--;
    }
    pthread_mutex_unlock(&srv->lock);
    broadcast_player_list(srv);
}

/* ── per-client thread ───────────────────────────────────────────────── */

typedef struct { GameServer *srv; int idx; } ClientArg;

static void *client_thread(void *arg)
{
    ClientArg *ca  = (ClientArg *)arg;
    GameServer *srv = ca->srv;
    int idx         = ca->idx;
    free(ca);

    /* Welcome */
    char json[MAX_JSON_SIZE];
    snprintf(json, sizeof(json),
             "{\"player_id\":%d,\"message\":\"Connected to game server\"}",
             srv->clients[idx].id);
    send_to_client(srv, idx, MSG_CONNECT, json);
    broadcast_player_list(srv);

    printf("[SERVER] Player %d connected from %s\n",
           srv->clients[idx].id, srv->clients[idx].address);

    /* Message loop */
    while (srv->running && srv->clients[idx].active) {
        MessageType type;
        char data[MAX_JSON_SIZE];

        if (proto_recv(srv->clients[idx].socket, &type, data) < 0)
            break;

        switch (type) {
        case MSG_INPUT:
            /* Stamp player_id and broadcast to all others */
            {
                char out[MAX_JSON_SIZE];
                /* data already a JSON object – inject player_id */
                if (data[0] == '{')
                    snprintf(out, sizeof(out), "{\"player_id\":%d,%s",
                             srv->clients[idx].id, data + 1);
                else
                    snprintf(out, sizeof(out),
                             "{\"player_id\":%d}", srv->clients[idx].id);
                broadcast(srv, MSG_INPUT, out, idx);
            }
            break;
        case MSG_GAME_STATE:
            broadcast(srv, MSG_GAME_STATE, data, idx);
            break;
        case MSG_START_GAME:
            srv->game_started = 1;
            broadcast(srv, MSG_START_GAME, data, -1);
            break;
        case MSG_GAME_OVER:
            srv->game_started = 0;
            broadcast(srv, MSG_GAME_OVER, data, -1);
            break;
        case MSG_PLAYER_INFO:
            /* Update stored player name */
            {
                const char *np = strstr(data, "\"name\":\"");
                if (np) {
                    np += 8;
                    const char *ne = strchr(np, '"');
                    if (ne) {
                        pthread_mutex_lock(&srv->lock);
                        int nlen = (int)(ne - np);
                        if (nlen >= 64) nlen = 63;
                        memcpy(srv->clients[idx].name, np, nlen);
                        srv->clients[idx].name[nlen] = '\0';
                        pthread_mutex_unlock(&srv->lock);
                    }
                }
                broadcast(srv, MSG_PLAYER_INFO, data, idx);
            }
            break;
        default:
            break;
        }
    }

    disconnect_client(srv, idx);
    return NULL;
}

/* ── accept thread ───────────────────────────────────────────────────── */

static void *accept_thread(void *arg)
{
    GameServer *srv = (GameServer *)arg;

    while (srv->running) {
        struct sockaddr_in addr;
        socklen_t addrlen = sizeof(addr);
        sock_t cs = accept(srv->server_socket,
                           (struct sockaddr *)&addr, &addrlen);
        if (cs == INVALID_SOCK) continue;

        pthread_mutex_lock(&srv->lock);
        int slot = -1;
        for (int i = 0; i < MAX_CLIENTS; i++) {
            if (!srv->clients[i].active) { slot = i; break; }
        }

        if (slot < 0) {
            fprintf(stderr, "[SERVER] Max clients reached\n");
            closesocket(cs);
            pthread_mutex_unlock(&srv->lock);
            continue;
        }

        srv->clients[slot].socket = cs;
        srv->clients[slot].id     = srv->client_count + 1;
        srv->clients[slot].active = 1;
        srv->client_count++;
        snprintf(srv->clients[slot].name, 64,
                 "Player %d", srv->clients[slot].id);
        snprintf(srv->clients[slot].address, 64,
                 "%s:%d", inet_ntoa(addr.sin_addr), ntohs(addr.sin_port));
        pthread_mutex_unlock(&srv->lock);

        printf("[SERVER] New connection from %s\n",
               srv->clients[slot].address);

        ClientArg *ca = (ClientArg *)malloc(sizeof(ClientArg));
        ca->srv = srv; ca->idx = slot;
        pthread_t tid;
        pthread_create(&tid, NULL, client_thread, ca);
        pthread_detach(tid);
    }
    return NULL;
}

/* ── public API ──────────────────────────────────────────────────────── */

int server_start(GameServer *srv, const char *host, int port)
{
    memset(srv, 0, sizeof(*srv));
    strncpy(srv->host, host, sizeof(srv->host) - 1);
    srv->port = port;
    pthread_mutex_init(&srv->lock, NULL);

    srv->server_socket = socket(AF_INET, SOCK_STREAM, 0);
    if (srv->server_socket == INVALID_SOCK) return -1;

    int opt = 1;
    setsockopt(srv->server_socket, SOL_SOCKET, SO_REUSEADDR,
               (const char *)&opt, sizeof(opt));

    struct sockaddr_in sa;
    memset(&sa, 0, sizeof(sa));
    sa.sin_family      = AF_INET;
    sa.sin_port        = htons((uint16_t)port);
    sa.sin_addr.s_addr = INADDR_ANY;

    if (bind(srv->server_socket, (struct sockaddr *)&sa, sizeof(sa)) < 0) {
        closesocket(srv->server_socket);
        return -1;
    }

    if (listen(srv->server_socket, 5) < 0) {
        closesocket(srv->server_socket);
        return -1;
    }

    srv->running = 1;
    printf("[SERVER] Started on %s:%d\n", host, port);

    pthread_create(&srv->accept_thread, NULL, accept_thread, srv);
    pthread_detach(srv->accept_thread);
    return 0;
}

void server_stop(GameServer *srv)
{
    printf("[SERVER] Shutting down...\n");
    srv->running = 0;

    pthread_mutex_lock(&srv->lock);
    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (srv->clients[i].active) {
            closesocket(srv->clients[i].socket);
            srv->clients[i].active = 0;
        }
    }
    pthread_mutex_unlock(&srv->lock);

    closesocket(srv->server_socket);
    pthread_mutex_destroy(&srv->lock);
    printf("[SERVER] Stopped\n");
}

int server_player_count(GameServer *srv)
{
    pthread_mutex_lock(&srv->lock);
    int cnt = srv->client_count;
    pthread_mutex_unlock(&srv->lock);
    return cnt;
}
