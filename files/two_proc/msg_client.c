/*
 * msg_client.c: a QNX 8.0 client in its own process.
 * It finds the server by name with name_open(), sends one message with MsgSend() and stays
 * blocked until the server replies. Usage: msg_client "some text"   (or: msg_client stop)
 */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/neutrino.h>
#include <sys/dispatch.h>
#include "msg_proto.h"

int main(int argc, char *argv[]) {
    const char *text = argc > 1 ? argv[1] : "hello from another process";

    int coid = name_open(SERVER_NAME, 0);
    if (coid == -1) { perror("name_open (is msg_server running?)"); return 1; }

    hello_msg_t msg = { .type = MSG_HELLO, .subtype = 0 };
    snprintf(msg.text, sizeof msg.text, "%s", text);

    hello_reply_t rep;
    if (MsgSend(coid, &msg, sizeof msg, &rep, sizeof rep) == -1) { perror("MsgSend"); return 1; }
    printf("client pid %d: reply: %s\n", getpid(), rep.text);

    name_close(coid);
    return 0;
}
