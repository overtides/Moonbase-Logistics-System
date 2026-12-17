/* loading.h
   Header for LOADING mode commands.
*/

#ifndef LOADING_H
#define LOADING_H

#include "logistics.h"
#include "state.h"
#include "session.h"

#include <string>
#include <vector>

void stow(int client_fd, const std::string &upper_msg, Username *currentUser, const std::vector<Item> &items, int capacity);
void jettison(int client_fd, const std::string &upper_msg, Username *currentUser);
void manifest(int client_fd);
void loading_status(int client_fd, int capacity);

bool can_stow(int current_weight, const Item& item, int max_capacity);
int calculate_payload(const std::vector<Item>& manifest);

#endif // LOADING_H