#include "common.h"
#include <errno.h>

void run_tunnel_bridge(int server_sock) {
    int local_sock;
    struct sockaddr_in local_addr;
    char buffer[BUFFER_SIZE];
    
    local_sock = socket(AF_INET, SOCK_STREAM, 0);
    local_addr.sin_family = AF_INET;
    local_addr.sin_port = htons(LOCAL_APP_PORT);
    inet_pton(AF_INET, "127.0.0.1", &local_addr.sin_addr);

    if (connect(local_sock, (struct sockaddr*)&local_addr, sizeof(local_addr)) < 0) {
        perror("[CLIENT] Localhost connection failed");
        close(server_sock);
        exit(1);
    }

    int epoll_fd = epoll_create1(0);
    struct epoll_event ev, events[MAX_EVENTS];

    ev.events = EPOLLIN;
    ev.data.fd = server_sock;
    epoll_ctl(epoll_fd, EPOLL_CTL_ADD, server_sock, &ev);

    ev.events = EPOLLIN;
    ev.data.fd = local_sock;
    epoll_ctl(epoll_fd, EPOLL_CTL_ADD, local_sock, &ev);

    while(1) {
        int nfds = epoll_wait(epoll_fd, events, MAX_EVENTS, -1);
        if (nfds == -1) {
             if (errno == EINTR) continue;
             break;
        }

        for (int i = 0; i < nfds; ++i) {
            int sock = events[i].data.fd;

            // Daca vin date de pe Internet (Server) -> Trimitem la Localhost
            if (sock == server_sock) {
                int n = recv(server_sock, buffer, BUFFER_SIZE, 0);
                if (n <= 0) goto cleanup;
                send(local_sock, buffer, n, 0);
            }
            
            // Daca vin date de la Localhost -> Trimitem pe Internet (Server)
            else if (sock == local_sock) {
                int n = recv(local_sock, buffer, BUFFER_SIZE, 0);
                if (n <= 0) goto cleanup;
                send(server_sock, buffer, n, 0);
            }
        }
    }

cleanup:
    close(server_sock);
    close(local_sock);
    close(epoll_fd);
    exit(0);
}

int main(int argc, char *argv[]) {
    char *server_ip;
    if (argc > 1) server_ip = argv[1];

    struct sockaddr_in serv_addr;
    int server_control_sock;

    server_control_sock = socket(AF_INET, SOCK_STREAM, 0);
    serv_addr.sin_family = AF_INET;
    serv_addr.sin_port = htons(SERVER_CONTROL_PORT); //7000
    inet_pton(AF_INET, server_ip, &serv_addr.sin_addr);

    if (connect(server_control_sock, (struct sockaddr*)&serv_addr, sizeof(serv_addr)) < 0) 
        error("[CLIENT] Cannot connect to server control");

    printf("[CLIENT-EPOLL] Connected to %s. Ready.\n", server_ip);

    while(1) {
        PacketHeader cmd;
        int n = recv(server_control_sock, &cmd, sizeof(cmd), 0);
        if (n <= 0) break;

        if (cmd.type == MSG_NEW_CONNECTION) {
            // Fork pentru fiecare vizitator
            if (fork() == 0) {
                // In procesul copil:
                int data_sock = socket(AF_INET, SOCK_STREAM, 0);
                connect(data_sock, (struct sockaddr*)&serv_addr, sizeof(serv_addr));
                run_tunnel_bridge(data_sock);
            }
        }
    }
    
    close(server_control_sock);
    return 0;
}
