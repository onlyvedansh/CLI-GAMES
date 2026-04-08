#include "network_protocol.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

int proto_encode(MessageType type, const char *json_data,
                 char *out_buf, int out_size)
{
    /* Build JSON envelope: {"type":"TYPE","data":<json_data>} */
    char body[MAX_JSON_SIZE];
    int body_len = snprintf(body, sizeof(body),
        "{\"type\":\"%s\",\"data\":%s}",
        MSG_TYPE_NAMES[type], json_data ? json_data : "{}");

    if (body_len < 0 || body_len >= (int)sizeof(body)) return -1;
    if (4 + body_len > out_size) return -1;

    /* 4-byte big-endian length prefix */
    uint32_t net_len = htonl((uint32_t)body_len);
    memcpy(out_buf, &net_len, 4);
    memcpy(out_buf + 4, body, body_len);
    return 4 + body_len;
}

int proto_decode(const char *body, int body_len,
                 MessageType *type, char *json_data)
{
    /* Extract "type" string */
    const char *tp = strstr(body, "\"type\":\"");
    if (!tp) return -1;
    tp += 8;
    const char *te = strchr(tp, '"');
    if (!te) return -1;

    char type_str[64];
    int tlen = (int)(te - tp);
    if (tlen <= 0 || tlen >= (int)sizeof(type_str)) return -1;
    memcpy(type_str, tp, tlen);
    type_str[tlen] = '\0';

    /* Match type string */
    int found = -1;
    for (int i = 0; i < 10; i++) {
        if (strcmp(type_str, MSG_TYPE_NAMES[i]) == 0) { found = i; break; }
    }
    if (found < 0) return -1;
    *type = (MessageType)found;

    /* Extract "data" value */
    const char *dp = strstr(body, "\"data\":");
    if (!dp) { strcpy(json_data, "{}"); return 0; }
    dp += 7;

    /* Copy the rest (trim trailing }) */
    int dlen = body_len - (int)(dp - body);
    if (dlen <= 0) { strcpy(json_data, "{}"); return 0; }

    /* Remove trailing closing brace of the envelope */
    if (dlen > 0 && dp[dlen - 1] == '}') dlen--;

    if (dlen >= MAX_JSON_SIZE) dlen = MAX_JSON_SIZE - 1;
    memcpy(json_data, dp, dlen);
    json_data[dlen] = '\0';
    return 0;
}

/* Helper: recv exactly n bytes */
static int recv_all(sock_t sock, char *buf, int n)
{
    int received = 0;
    while (received < n) {
        int r = (int)recv(sock, buf + received, n - received, 0);
        if (r <= 0) return -1;
        received += r;
    }
    return 0;
}

int proto_recv(sock_t sock, MessageType *type, char *json_data)
{
    /* Read 4-byte length */
    char len_buf[4];
    if (recv_all(sock, len_buf, 4) < 0) return -1;

    uint32_t net_len;
    memcpy(&net_len, len_buf, 4);
    uint32_t msg_len = ntohl(net_len);

    if (msg_len == 0 || msg_len >= MAX_MSG_SIZE) return -1;

    char *body = (char *)malloc(msg_len + 1);
    if (!body) return -1;

    if (recv_all(sock, body, (int)msg_len) < 0) { free(body); return -1; }
    body[msg_len] = '\0';

    int ret = proto_decode(body, (int)msg_len, type, json_data);
    free(body);
    return ret;
}

int proto_send(sock_t sock, MessageType type, const char *json_data)
{
    char buf[MAX_MSG_SIZE];
    int n = proto_encode(type, json_data, buf, sizeof(buf));
    if (n < 0) return -1;

    int sent = 0;
    while (sent < n) {
        int s = (int)send(sock, buf + sent, n - sent, 0);
        if (s <= 0) return -1;
        sent += s;
    }
    return 0;
}
