/* session.cpp
   Handles client connections, authentication, session management, and command dispatch.
*/

#include <iostream>
#include <string>
#include <cerrno>
#include <cstdio>
#include <sys/socket.h>

#include "session.h"

// Prevent SIGPIPE on socket writes across Linux and macOS/BSD.
#ifdef MSG_NOSIGNAL
#define SEND_FLAGS MSG_NOSIGNAL
#else
#define SEND_FLAGS 0
#endif

void send_msg(int client_fd, const std::string &msg) {
    size_t total_sent = 0;

    while (total_sent < msg.size()) {
        ssize_t bytes_sent = send(client_fd, msg.data() + total_sent, msg.size() - total_sent, SEND_FLAGS);

        if (bytes_sent < 0 && errno == EINTR) {
            continue;
        }

        if (bytes_sent <= 0) {
            if (errno == EAGAIN || errno == EWOULDBLOCK) {
                std::cerr << "Client send timeout\n";
            }
            else {
                perror("send_msg");
            }

            shutdown(client_fd, SHUT_RDWR);
            return;
        }

        total_sent += static_cast<size_t>(bytes_sent);
    }
}