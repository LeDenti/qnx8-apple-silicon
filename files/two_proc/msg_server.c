/*
 * msg_server.c: a QNX 8.0 server in its own process.
 * It registers a name with name_attach(), then loops on MsgReceive() and answers each
 * client with MsgReply(). A message whose text is "stop" ends it.
 */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <sys/neutrino.h>
#include <sys/dispatch.h>
#include "msg_proto.h"

typedef union {
    uint16_t      type;
    struct _pulse pulse;
    hello_msg_t   hello;
} recv_buf_t;

int main(void) {
    name_attach_t *att = name_attach(NULL, SERVER_NAME, 0);
    if (att == NULL) { perror("name_attach"); return 1; }
    printf("server pid %d: listening as /dev/name/local/%s\n", getpid(), SERVER_NAME);
    fflush(stdout);

    for (;;) {
        recv_buf_t msg;
        struct _msg_info info;
        int rcvid = MsgReceive(att->chid, &msg, sizeof msg, &info);
        if (rcvid == -1) { perror("MsgReceive"); break; }

        if (rcvid == 0) {                                   /* a pulse, not a message */
            if (msg.pulse.code == _PULSE_CODE_DISCONNECT)   /* a client went away */
                ConnectDetach(msg.pulse.scoid);
            continue;
        }
        if (msg.type == _IO_CONNECT) {                      /* sent by name_open() */
            MsgReply(rcvid, EOK, NULL, 0);
            continue;
        }
        if (msg.type != MSG_HELLO) {                        /* any other I/O message */
            MsgError(rcvid, ENOSYS);
            continue;
        }

        msg.hello.text[sizeof msg.hello.text - 1] = '\0';
        printf("server pid %d: message from pid %d: %s\n", getpid(), info.pid, msg.hello.text);
        fflush(stdout);

        hello_reply_t rep;
        snprintf(rep.text, sizeof rep.text, "server pid %d got your \"%s\"",
                 getpid(), msg.hello.text);
        MsgReply(rcvid, EOK, &rep, sizeof rep);

        if (strcmp(msg.hello.text, "stop") == 0) break;
    }
    name_detach(att, 0);
    printf("server pid %d: stopped\n", getpid());
    return 0;
}
