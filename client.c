#include "client.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#ifndef _WIN32
  #include <netinet/in.h>
  #include <netdb.h>
#endif

static void *recv_thread_fn(void *arg)
{
    GameClient *cli = (GameClient *)arg;

    while (cli->running && cli->connected) {
        MessageType type;
        char data[MAX_JSON_SIZE];

        if (proto_recv(cli->socket, &type, data) < 0) {
            if (cli->running)
                fprintf(stderr, "[CLIENT] Connection closed by server\n");
            cli->connected = 0;
            break;
        }

        /* Special: extract player_id on CONNECT */
        if (type == MSG_CONNECT) {
            const char *ip = strstr(data, "\"player_id\":");
            if (ip) {
                ip += 12;
                cli->player_id = atoi(ip);
                printf("[CLIENT] Assigned player ID: %d\n", cli->player_id);
            }
        }

        /* Dispatch to registered handler */
        pthread_mutex_lock(&cli->lock);
        for (int i = 0; i < cli->handler_count; i++) {
            if (cli->handlers[i].type == type) {
                cli->handlers[i].handler(data);
                break;
            }
        }
        pthread_mutex_unlock(&cli->lock);
    }
    return NULL;
}

int client_connect(GameClient *cli, const char *host, int port)
{
    memset(cli, 0, sizeof(*cli));
    pthread_mutex_init(&cli->lock, NULL);

    cli->socket = socket(AF_INET, SOCK_STREAM, 0);
    if (cli->socket == INVALID_SOCK) return -1;

    struct sockaddr_in sa;
    memset(&sa, 0, sizeof(sa));
    sa.sin_family = AF_INET;
    sa.sin_port   = htons((uint16_t)port);

#ifdef _WIN32
    sa.sin_addr.s_addr = inet_addr(host);
#else
    struct hostent *he = gethostbyname(host);
    if (!he) { closesocket(cli->socket); return -1; }
    memcpy(&sa.sin_addr, he->h_addr_list[0], he->h_length);
#endif

    if (connect(cli->socket, (struct sockaddr *)&sa, sizeof(sa)) < 0) {
        fprintf(stderr, "[CLIENT] Error connecting to %s:%d\n", host, port);
        closesocket(cli->socket);
        return -1;
    }

    cli->connected = 1;
    cli->running   = 1;
    printf("[CLIENT] Connected to %s:%d\n", host, port);

    pthread_create(&cli->recv_thread, NULL, recv_thread_fn, cli);
    pthread_detach(cli->recv_thread);
    return 0;
}

void client_register_handler(GameClient *cli, MessageType type,
                              MessageHandler handler)
{
    pthread_mutex_lock(&cli->lock);
    /* Update existing or add new */
    for (int i = 0; i < cli->handler_count; i++) {
        if (cli->handlers[i].type == type) {
            cli->handlers[i].handler = handler;
            pthread_mutex_unlock(&cli->lock);
            return;
        }
    }
    if (cli->handler_count < MAX_HANDLERS) {
        cli->handlers[cli->handler_count].type    = type;
        cli->handlers[cli->handler_count].handler = handler;
        cli->handler_count++;
    }
    pthread_mutex_unlock(&cli->lock);
}

int client_send(GameClient *cli, MessageType type, const char *json)
{
    if (!cli->connected) {
        fprintf(stderr, "[CLIENT] Not connected\n");
        return -1;
    }
    return proto_send(cli->socket, type, json);
}

int client_send_input(GameClient *cli, const char *json)
{
    return client_send(cli, MSG_INPUT, json);
}

int client_send_game_state(GameClient *cli, const char *json)
{
    return client_send(cli, MSG_GAME_STATE, json);
}

void client_disconnect(GameClient *cli)
{
    printf("[CLIENT] Disconnecting...\n");
    cli->running   = 0;
    cli->connected = 0;
    if (cli->socket != INVALID_SOCK) {
        proto_send(cli->socket, MSG_DISCONNECT, "{}");
        closesocket(cli->socket);
    }
    pthread_mutex_destroy(&cli->lock);
    printf("[CLIENT] Disconnected\n");
}

int client_is_connected(GameClient *cli)
{
    return cli->connected;
}
