/* session.h
   Declares the client session management and connection handling functions.
*/

#ifndef SESSION_H
#define SESSION_H

#include <string>

void send_msg(int client_fd, const std::string &msg);

#endif // SESSION_H