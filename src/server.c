#include "common.h"
#include <sys/wait.h>
#include <errno.h>

void bridge_connections(int public_data_sock, int agent_data_sock) {
    int epoll_fd = epoll_create1(0);
    if (epoll_fd == -1) error("epoll_create1 failed");

    struct epoll_event ev, events[MAX_EVENTS];
    char buffer[BUFFER_SIZE];

    ev.events = EPOLLIN;
    ev.data.fd = public_data_sock;
    if (epoll_ctl(epoll_fd, EPOLL_CTL_ADD, public_data_sock, &ev) == -1) 
        error("epoll_ctl: browser_sock");

    ev.events = EPOLLIN;
    ev.data.fd = agent_data_sock;
    if (epoll_ctl(epoll_fd, EPOLL_CTL_ADD, agent_data_sock, &ev) == -1) 
        error("epoll_ctl: agent_data_sock");

    while(1) {
        int nfds = epoll_wait(epoll_fd, events, MAX_EVENTS, -1);
        if (nfds == -1) {
            if (errno == EINTR) continue; 
            break;
        }

        for (int i = 0; i < nfds; ++i) {
            int current_fd = events[i].data.fd;

            // Daca e Browser-ul cel care a trimis date
            if (current_fd == public_data_sock) {
                int n = recv(public_data_sock, buffer, BUFFER_SIZE, 0);
                if (n <= 0) goto close_connection; 
                send(agent_data_sock, buffer, n, 0);
            }
           
            else if (current_fd == agent_data_sock) {
                int n = recv(agent_data_sock, buffer, BUFFER_SIZE, 0);
                if (n <= 0) goto close_connection;
                send(public_data_sock, buffer, n, 0);
            }
        }
    }

close_connection:
    close(public_data_sock);
    close(agent_data_sock);
    close(epoll_fd);
    exit(0);
}

int main() {
    int control_listener, public_listener;
    struct sockaddr_in addr;
    int agent_control_sock = -1;

    // --- Setup Control Port (7000) ---
    control_listener = socket(AF_INET, SOCK_STREAM, 0);
    int opt = 1;
    setsockopt(control_listener, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
    
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons(SERVER_CONTROL_PORT);
    
    if (bind(control_listener, (struct sockaddr*)&addr, sizeof(addr)) < 0) {
	error("Bind Control Failed");
    }
    
    listen(control_listener, 5); //setam sa acceptam conexiuni pe socketul asta
    
    printf("[SERVER-EPOLL] Astept Agentul pe port %d...\n", SERVER_CONTROL_PORT);
    agent_control_sock = accept(control_listener, NULL, NULL); //acceptam conexiunea
    printf("[SERVER-EPOLL] Agent conectat! Pornesc Public Listener.\n");

    public_listener = socket(AF_INET, SOCK_STREAM, 0);
    setsockopt(public_listener, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    addr.sin_port = htons(SERVER_PUBLIC_PORT);
    if (bind(public_listener, (struct sockaddr*)&addr, sizeof(addr)) < 0) {
	error("Bind Public Failed");
    }

    listen(public_listener, 1000); //setam sa acceptam conexiuni din public pe socketul asta

    printf("[SERVER-EPOLL] Gata! Acceseaza http://<IP>:%d\n", SERVER_PUBLIC_PORT);

    //Acceptare conexiuni din public
    while(1) {
        int public_sock = accept(public_listener, NULL, NULL);
        if (public_sock < 0) continue;

	//Cream un mesaj nou pentru client
        PacketHeader cmd;
        cmd.type = MSG_NEW_CONNECTION;
        cmd.length = 0;
        send(agent_control_sock, &cmd, sizeof(cmd), 0);

        int agent_data_sock = accept(control_listener, NULL, NULL);
        
        if (agent_data_sock < 0) {
            close(public_sock);
            continue;
        }

        // Fork pentru a gestiona tunelul izolat
        if (fork() == 0) {
            close(public_listener); 
            close(control_listener);
	    //cream un nou proces cu 2 socketuri public_sock catre internet si agent_data_sock catre client
            bridge_connections(public_sock, agent_data_sock);
        } else {
            close(public_sock);
            close(agent_data_sock);
            waitpid(-1, NULL, WNOHANG); // Curatam zombies
        }
    }
    return 0;
}
