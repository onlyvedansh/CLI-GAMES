#ifndef CLIENT_H
#define CLIENT_H

#include "network_protocol.h"
#include <pthread.h>

#define MAX_HANDLERS 16

typedef void (*MessageHandler)(const char *json_data);

typedef struct {
    MessageType  type;
    MessageHandler handler;
} HandlerEntry;

typedef struct {
    sock_t         socket;
    int            connected;
    int            player_id;
    int            running;
    HandlerEntry   handlers[MAX_HANDLERS];
    int            handler_count;
    pthread_t      recv_thread;
    pthread_mutex_t lock;
} GameClient;

/* Connect to server. Returns 0 on success. */
int  client_connect(GameClient *cli, const char *host, int port);

/* Register a callback for a message type. */
void client_register_handler(GameClient *cli, MessageType type,
                              MessageHandler handler);

/* Send a message. */
int  client_send(GameClient *cli, MessageType type, const char *json);

/* Convenience wrappers */
int  client_send_input(GameClient *cli, const char *json);
int  client_send_game_state(GameClient *cli, const char *json);

/* Disconnect. */
void client_disconnect(GameClient *cli);

/* Is connected? */
int  client_is_connected(GameClient *cli);

#endif /* CLIENT_H */
