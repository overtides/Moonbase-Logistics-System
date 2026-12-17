/* protocol.h
   Parsing helpers for client commands.
*/

#ifndef PROTOCOL_H
#define PROTOCOL_H

#include <string>

// Remove trailing line-ending characters.
std::string trim_msg(std::string msg);

// Validate the LOGIN command without regard to case.
std::string parse_login(const std::string &msg);

// Parse "<command> <id>", where id is a positive integer.
bool parse_with_arguments(const std::string &upper_msg, const std::string &command, int &id);

// Parse "<command> <item_id> <quantity>".
bool parse_item_quantity(const std::string &msg, const std::string &command, int &item_id, int &quantity);
#endif // PROTOCOL_H