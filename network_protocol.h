#ifndef NETWORK_PROTOCOL_H
#define NETWORK_PROTOCOL_H

#include <stdint.h>
#include <stddef.h>

#ifdef _WIN32
  #include <winsock2.h>
  #include <ws2tcpip.h>
  typedef SOCKET sock_t;
  #define INVALID_SOCK INVALID_SOCKET
  #define SOCK_ERR     SOCKET_ERROR
#else
  #include <sys/socket.h>
  #include <arpa/inet.h>
  #include <unistd.h>
  typedef int sock_t;
  #define INVALID_SOCK (-1)
  #define SOCK_ERR     (-1)
  #define closesocket  close
#endif

/* Message types */
typedef enum {
    MSG_CONNECT      = 0,
    MSG_DISCONNECT   = 1,
    MSG_GAME_STATE   = 2,
    MSG_INPUT        = 3,
    MSG_ROOM_INFO    = 4,
    MSG_START_GAME   = 5,
    MSG_GAME_OVER    = 6,
    MSG_PLAYER_LIST  = 7,
    MSG_PLAYER_INFO  = 8,
    MSG_GAME_CONFIG  = 9
} MessageType;

#ifdef __GNUC__
__attribute__((unused))
#endif
static const char *MSG_TYPE_NAMES[] = {
    "CONNECT", "DISCONNECT", "GAME_STATE", "INPUT",
    "ROOM_INFO", "START_GAME", "GAME_OVER",
    "PLAYER_LIST", "PLAYER_INFO", "GAME_CONFIG"
};

/* Max sizes */
#define MAX_MSG_SIZE  8192
#define MAX_JSON_SIZE 4096

/*
 * Encode a message into buf (4-byte big-endian length + JSON body).
 * Returns total bytes written, or -1 on error.
 */
int proto_encode(MessageType type, const char *json_data,
                 char *out_buf, int out_size);

/*
 * Decode a raw body (no length prefix) into type + json_data.
 * json_data must be at least MAX_JSON_SIZE bytes.
 * Returns 0 on success, -1 on error.
 */
int proto_decode(const char *body, int body_len,
                 MessageType *type, char *json_data);

/*
 * Receive one complete message from sock.
 * Fills type and json_data (caller-allocated, MAX_JSON_SIZE).
 * Returns 0 on success, -1 on connection closed / error.
 */
int proto_recv(sock_t sock, MessageType *type, char *json_data);

/*
 * Send an encoded message (result of proto_encode) on sock.
 * Returns 0 on success, -1 on error.
 */
int proto_send(sock_t sock, MessageType type, const char *json_data);

#endif /* NETWORK_PROTOCOL_H */
