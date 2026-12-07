/*
 * msg_proto.h: the message format shared by msg_server and msg_client.
 * Every QNX message starts with a 16-bit type. Types from _IO_BASE to _IO_MAX belong to the
 * POSIX I/O protocol (open, read, write...), so our own type sits just above that range.
 */
#ifndef MSG_PROTO_H
#define MSG_PROTO_H

#include <stdint.h>
#include <sys/iomsg.h>

#define SERVER_NAME  "tuto_hello"          /* appears as /dev/name/local/tuto_hello */
#define MSG_HELLO    (_IO_MAX + 1)

typedef struct {
    uint16_t type;                         /* MSG_HELLO */
    uint16_t subtype;                      /* unused, keeps the header aligned */
    char     text[120];
} hello_msg_t;

typedef struct {
    char     text[200];
} hello_reply_t;

#endif
