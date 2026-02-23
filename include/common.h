#ifndef COMMON_H
#define COMMON_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <sys/epoll.h>

#define SERVER_CONTROL_PORT 7000
#define SERVER_PUBLIC_PORT 80
#define LOCAL_APP_PORT      3000
#define BUFFER_SIZE         4096
#define MAX_EVENTS          10

#define MSG_NEW_CONNECTION  1

typedef struct {
    int type;
    int length;
} PacketHeader;

void error(const char *msg) {
    perror(msg);
    exit(1);
}

#endif
