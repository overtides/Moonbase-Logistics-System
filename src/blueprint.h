/* blueprint.h
   Handles commands for BLUEPRINT mode.
*/

#ifndef BLUEPRINT_H
#define BLUEPRINT_H

#include "logistics.h"

#include <string>
#include <vector>

void handle_blueprint_command(int client_fd, const std::string &command, const std::vector<Item> &items);

// Blueprint handler commands.
void blueprint_status(int client_fd);
void catalog_command(int client_fd, const std::vector<Item> &items);
void specs_command(int client_fd, int item_id, const std::vector<Item> &items);

#endif // BLUEPRINT_H