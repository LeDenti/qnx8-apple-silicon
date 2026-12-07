/*
 * hello_msg.c: the smallest useful QNX 8.0 program.
 * One process, two threads, talking through QNX Neutrino native message passing:
 * the server thread owns a channel, the main thread connects to it, sends a request
 * and blocks until the server replies (send-receive-reply).
 */
#include <stdio.h>
#include <string.h>
#include <pthread.h>
#include <sys/neutrino.h>
#include <sys/utsname.h>

static int chid = -1;

static void *server(void *arg) {
    (void)arg;
    char req[64];
    struct _msg_info info;
    for (;;) {
        int rcvid = MsgReceive(chid, req, sizeof req, &info);
        if (rcvid == -1) { perror("MsgReceive"); return NULL; }
        if (rcvid == 0) continue;                       /* a pulse: nothing to reply to */
        char rep[96];
        snprintf(rep, sizeof rep, "server (pid %d, tid %d) got: %.*s",
                 info.pid, info.tid, (int)sizeof req - 1, req);
        MsgReply(rcvid, 0, rep, strlen(rep) + 1);
        if (strcmp(req, "bye") == 0) return NULL;
    }
}

int main(void) {
    struct utsname u;
    uname(&u);
    printf("running on %s %s (%s)\n", u.sysname, u.release, u.machine);

    chid = ChannelCreate(0);                            /* the server's channel */
    if (chid == -1) { perror("ChannelCreate"); return 1; }
    pthread_t t;
    if (pthread_create(&t, NULL, server, NULL) != 0) { perror("pthread_create"); return 1; }

    int coid = ConnectAttach(0, 0, chid, _NTO_SIDE_CHANNEL, 0);  /* our end of it */
    if (coid == -1) { perror("ConnectAttach"); return 1; }

    const char *msgs[] = { "hello from an Apple Silicon Mac", "bye" };
    for (int i = 0; i < 2; i++) {
        char rep[96];
        if (MsgSend(coid, msgs[i], strlen(msgs[i]) + 1, rep, sizeof rep) == -1) { perror("MsgSend"); return 1; }
        printf("reply: %s\n", rep);
    }
    pthread_join(t, NULL);
    return 0;
}
