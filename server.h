#ifndef SERVER_H
#define SERVER_H

#include "network_protocol.h"
#include <pthread.h>

#define MAX_CLIENTS 8

typedef struct {
    sock_t      socket;
    int         id;
    char        name[64];
    char        address[64];
    int         active;
} ClientInfo;

typedef struct {
    char        host[64];
    int         port;
    sock_t      server_socket;
    ClientInfo  clients[MAX_CLIENTS];
    int         client_count;
    int         running;
    int         game_started;
    pthread_t   accept_thread;
    pthread_mutex_t lock;
} GameServer;

/* Initialize and start the server. Returns 0 on success. */
int  server_start(GameServer *srv, const char *host, int port);

/* Stop the server and disconnect all clients. */
void server_stop(GameServer *srv);

/* Get current connected player count (thread-safe). */
int  server_player_count(GameServer *srv);

#endif /* SERVER_H */
