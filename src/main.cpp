/* main.cpp
   Moonbase Logistics System
   Multi-threaded TCP server

   Project implementation: Rachel Lutsky

   Built using C++20 and TCP sockets
*/

#include <iostream>
#include <string>
#include <thread>
#include <vector>
#include <fstream>
#include <mutex>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netdb.h>
#include <arpa/inet.h>
#include <memory>
#include <functional>
#include <cstdlib>
#include <cerrno>
#include <csignal>
#include <condition_variable>
#include <poll.h>

#include "logistics.h"
#include "state.h"
#include "protocol.h"
#include "config.h"
#include "session.h"
#include "blueprint.h"
#include "loading.h"
#include "personnel.h"

#define PENDING_QUEUE_MAX 10
#define CLIENT_TIMEOUT_SECONDS 30
#define MAX_CLIENTS 64


// Request a clean shutdown (when Ctrl+C is pressed or the server is terminated).
void handle_shutdown_signal(int) {
    shutdown_requested = 1;
}

int main(int argc, char *argv[]) {
    int listen_fd, client_fd;

    struct addrinfo hints, *servinfo, *p;
    struct sockaddr_storage their_addr;
    socklen_t sin_size;
    int yes = 1;
    int rv;

    // Load server configuration.
    if (argc != 2) {
        std::cerr << "Usage: " << argv[0] << " <config_file>" << std::endl;
        return 1;
    }
    
    ServerConfig config = parse_config(argv[1]);
    const char* port_to_use = config.port.c_str();
    std::string db_file_to_use = config.db;

    int capacity = 0;

    std::vector<Item> items = load_items_from_db(db_file_to_use, capacity);

    if (capacity <= 0) {
        std::cerr << "Error: Database capacity must be greater than zero." << std::endl;
        return 1;
    }

    memset(&hints, 0, sizeof hints);
    hints.ai_family = AF_INET;       // IPv4
    hints.ai_socktype = SOCK_STREAM; // TCP
    hints.ai_flags = AI_PASSIVE;     // use my IP

    if ((rv = getaddrinfo(NULL, port_to_use, &hints, &servinfo)) != 0) {
        fprintf(stderr, "getaddrinfo: %s\n", gai_strerror(rv));
        return 1;
    }

    for(p = servinfo; p != NULL; p = p->ai_next) {
        if ((listen_fd = socket(p->ai_family, p->ai_socktype, p->ai_protocol)) == -1) {
            perror("server: socket");
            continue;
        }

        if (setsockopt(listen_fd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(int)) == -1) {
            perror("setsockopt");
            exit(1);
        }

        if (bind(listen_fd, p->ai_addr, p->ai_addrlen) == -1) {
            close(listen_fd);
            perror("server: bind");
            continue;
        }

        break;
    }

    freeaddrinfo(servinfo);

    if (p == NULL) {
        fprintf(stderr, "server: failed to bind\n");
        exit(1);
    }

    if (listen(listen_fd, PENDING_QUEUE_MAX) == -1) {
        perror("listen");
        exit(1);
    }

    // Shut down cleanly on Ctrl+C (SIGINT) or SIGTERM. SA_RESTART is not set, so blocking calls are interrupted when a signal arrives.
    struct sigaction shutdown_action;
    memset(&shutdown_action, 0, sizeof shutdown_action);
    shutdown_action.sa_handler = handle_shutdown_signal;
    sigemptyset(&shutdown_action.sa_mask);
    sigaction(SIGINT, &shutdown_action, NULL);
    sigaction(SIGTERM, &shutdown_action, NULL);

    std::cout << "Moonbase Logistics: waiting for connections..." << std::endl;

    while (!shutdown_requested) {
        // Wake up once a second so a shutdown request is noticed even when nobody connects.
        struct pollfd listen_poll;
        listen_poll.fd = listen_fd;
        listen_poll.events = POLLIN;
        listen_poll.revents = 0;

        int ready = poll(&listen_poll, 1, 1000);

        if (ready < 0) {
            if (errno == EINTR) {
                continue;
            }

            perror("poll");
            break;
        }

        if (ready == 0) {
            continue;
        }

        sin_size = sizeof their_addr;
        client_fd = accept(listen_fd, (struct sockaddr *)&their_addr, &sin_size);

        if (client_fd == -1) {
            if (errno != EINTR) {
                perror("accept");
            }
            continue;
        }

        // Configure send and receive timeouts.
        struct timeval timeout;
        timeout.tv_sec = CLIENT_TIMEOUT_SECONDS;
        timeout.tv_usec = 0;

        if (setsockopt(client_fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout)) == -1) {
            perror("setsockopt SO_RCVTIMEO");
            close(client_fd);
            continue;
        }

        if (setsockopt(client_fd, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout)) == -1) {
            perror("setsockopt SO_SNDTIMEO");
            close(client_fd);
            continue;
        }

        // Enable macOS socket-level SIGPIPE suppression.
        #ifdef SO_NOSIGPIPE
                int no_sigpipe = 1;

                if (setsockopt(client_fd, SOL_SOCKET, SO_NOSIGPIPE, &no_sigpipe, sizeof(no_sigpipe)) == -1) {
                    perror("setsockopt SO_NOSIGPIPE");
                    close(client_fd);
                    continue;
                }
        #endif

        // Track the client so shutdown can disconnect it, unless the server is full.
        bool server_busy = false;
        {
            std::lock_guard<std::mutex> lock(clients_mutex);

            if (active_clients.size() >= MAX_CLIENTS) {
                server_busy = true;
            }

            else {
                active_clients.insert(client_fd);
            }
        }

        if (server_busy) {
            send_msg(client_fd, "503 SERVER BUSY Too many connections. Try again later.\n");
            close(client_fd);
            continue;
        }

        // Run each client session in a separate thread.
        std::jthread thread(client_thread, client_fd, their_addr, std::ref(items), capacity);
        thread.detach();
    }

    std::cout << "Moonbase Logistics: shutting down..." << std::endl;
    close(listen_fd);

    {   // Disconnect every client, then wait for their threads to finish.
        std::unique_lock<std::mutex> lock(clients_mutex);

        for (int fd : active_clients) {
            shutdown(fd, SHUT_RDWR);
        }

        if (!clients_cv.wait_for(lock, std::chrono::seconds(10), [] { return active_clients.empty(); })) {
            std::cerr << "Clients did not disconnect in time. Forcing exit." << std::endl;
            std::_Exit(1);
        }
    }

    std::cout << "Moonbase Logistics: shutdown complete." << std::endl;
    return 0;
}