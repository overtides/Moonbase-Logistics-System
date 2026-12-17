/* blueprint.cpp
   Implements BLUEPRINT mode commands.
*/

#include "blueprint.h"
#include "state.h"
#include "session.h"
#include "protocol.h"

#include <algorithm>
#include <mutex>
#include <string>
#include <vector>


void blueprint_status(int client_fd) {
    int ops_count = 0;
    
    {   // Read the shared operation count under its mutex.
        std::lock_guard<std::mutex> global_mission_operations_count_lock(global_mission_operations_count_mutex);
        ops_count = global_mission_operations_count; 
    }

    if (ops_count < 0) {
        send_msg(client_fd, "403 FORBIDDEN\n");
    }

    else {
        send_msg(client_fd, "250 Mission Ops: " + std::to_string(ops_count) + "\n");
    }
}

void catalog_command(int client_fd, const std::vector<Item> &items) {
    // Collect unique item categories.
    std::vector<std::string> categories;

    for (size_t i = 0; i < items.size(); ++i) {
        if (std::find(categories.begin(), categories.end(), items[i].category) == categories.end()) {
            categories.push_back(items[i].category);
        }
    }

    if (items.empty()) {
        send_msg(client_fd, "304 NO CONTENT\n");
    }

    else {
        std::string output = "210 Command Success\n";
        for (const auto& item : items) {
            output += "ID: " + std::to_string(item.id);
            output += " | Name: " + item.name;
            output += " | Category: " + item.category + "\n";
        }

        send_msg(client_fd, output);
    }
}

void specs_command(int client_fd, int item_id, const std::vector<Item> &items) {
    if (items.empty()) {
        send_msg(client_fd, "304 NO CONTENT\n");
        return;
    }

    for (size_t i = 0; i < items.size(); ++i) {
        if (items[i].id == item_id) {
            std::string item_details = "250 Item Information:\n";
            item_details += "ID: " + std::to_string(items[i].id) + "\n";
            item_details += "Name: " + items[i].name + "\n";
            item_details += "Weight: " + std::to_string(items[i].weight) + " kg\n";
            item_details += "Category: " + items[i].category + "\n";

            send_msg(client_fd, item_details);
            return;
        }
    }

    // Handle an unknown item ID.
    send_msg(client_fd, "404 NOT FOUND\n");
}