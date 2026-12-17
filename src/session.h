/* session.h
   Declares the client session management and connection handling functions.
*/

#ifndef SESSION_H
#define SESSION_H

#include "logistics.h"

#include <string>
#include <vector>
#include <sys/socket.h>

void send_msg(int client_fd, const std::string &msg);
void client_thread(int client_fd, struct sockaddr_storage their_addr, std::vector<Item> &items, int capacity);

#endif // SESSION_H