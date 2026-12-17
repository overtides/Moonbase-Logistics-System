/* loading.cpp
   Handles LOADING mode commands.
*/

#include <mutex>
#include <string>
#include <vector>

#include "logistics.h"
#include "loading.h"
#include "protocol.h"
#include "state.h"

void stow(int client_fd, const std::string &upper_msg, Username *currentUser, const std::vector<Item> &items, int capacity) {
    int item_id;
    int quantity;

    if (!parse_item_quantity(upper_msg, "STOW", item_id, quantity)) {
        send_msg(client_fd, "400 BAD REQUEST Item ID is invalid\n");
        return;
    }

    Item item = get_item_by_id(items, item_id);

    if (item.id == -1) {
        send_msg(client_fd, "404 NOT FOUND Item doesn't exist\n");
        return;
    }

    std::string reply;
    {   // Protect manifest and payload updates.
        std::lock_guard<std::mutex> manifest_lock(currentUser->manifest_mutex);
        std::lock_guard<std::mutex> weight_lock(weight_mutex);

        int total_added_weight = item.weight * quantity;

        // Enforce the shared payload capacity limit.
        if (can_stow(global_weight, Item{item.id, item.name, total_added_weight, item.category}, capacity)) {
            for (int i = 0; i < quantity; ++i) {
                currentUser->manifest.push_back(item);
            }

            global_weight += total_added_weight;

            {   // Update the successful loading operation count.
                std::lock_guard<std::mutex> count_lock(global_mission_operations_count_mutex);
                global_mission_operations_count++;
            }

            reply = "250 Items Stowed. Payload: " + std::to_string(global_weight) + "kg / " + std::to_string(capacity) + "kg\n";
        }

        else {
            reply = "403 FORBIDDEN. Over Weight Limit (Current: " + std::to_string(global_weight) + "kg, Add: " + std::to_string(total_added_weight) + "kg).\n";
        }
    }
    send_msg(client_fd, reply);
}

void jettison(int client_fd, const std::string &upper_msg, Username *currentUser) {
    int item_id;
    int quantity;

    if (!parse_item_quantity(upper_msg, "JETTISON", item_id, quantity)) {
        send_msg(client_fd, "400 BAD REQUEST Item ID is invalid\n");
        return;
    }

    int removed = 0;
    int freed_weight = 0;
    
    {   // Synchronize manifest and payload updates.
        std::lock_guard<std::mutex> manifest_lock(currentUser->manifest_mutex);
        std::lock_guard<std::mutex> weight_lock(weight_mutex);

        int available = 0;

        for (const Item &item : currentUser->manifest) {
            if (item.id == item_id) {
                available++;
            }
        }

        if (available >= quantity) {
            auto it = currentUser->manifest.begin();
            
            while (it != currentUser->manifest.end() && removed < quantity) {
                if (it->id == item_id) {
                    freed_weight += it->weight;
                    it = currentUser->manifest.erase(it);
                    removed++;
                }
                else {
                    ++it;
                }
            }
            global_weight -= freed_weight;
        }
    }

    if (removed == quantity) {
        {
            std::lock_guard<std::mutex> count_lock(global_mission_operations_count_mutex);
            global_mission_operations_count++;
        }

        send_msg(client_fd, "250 Items Jettisoned. (Freed " + std::to_string(freed_weight) + "kg)\n");
    }


    else {
        send_msg(client_fd, "403 FORBIDDEN Not enough units in your manifest\n");
    }
}

void manifest(int client_fd) {
    std::string manifest_items;

    {   // Collect manifest entries while protecting shared state.
        std::lock_guard<std::mutex> username_lock(username_mutex);

        for (size_t i = 0; i < usernames.size(); ++i) {
            std::lock_guard<std::mutex> manifest_lock(usernames[i]->manifest_mutex);

            for (size_t j = 0; j < usernames[i]->manifest.size(); ++j) {
                manifest_items += usernames[i]->manifest[j].name + "\n";
            }
        }
    }

    if (!manifest_items.empty()) {
        send_msg(client_fd, "250 Manifest\n" + manifest_items);
    }

    else {
        send_msg(client_fd, "304 NO CONTENT (Manifest is empty)\n");
    }
}

// Displays the current payload capacity status.
void loading_status(int client_fd, int capacity) {
    int total_weight = 0;

    { 
        std::lock_guard<std::mutex> weight_lock(weight_mutex);
        total_weight = global_weight;
    }

    double percentage = (double)total_weight / capacity * 100.0;

    std::string progress_bar = "[";

    if (percentage > 100.0 || !(percentage <= 100)) {
        progress_bar += "ERROR";
    }

    else {
        int filled = 0;

        for (double threshold = 3.0; threshold <= 98.0; threshold += 5.0) {
            if (percentage >= threshold) {
                ++filled;
            }
        }

        for (int i = 0; i < 20; ++i) {
            if (i < filled) {
                progress_bar += "#";
            }

            else {
                progress_bar += ".";
            }
        }
    }

    progress_bar += "]";
    send_msg(client_fd, "250 " + progress_bar + " " + std::to_string(static_cast<int>(percentage)) + "% full\n");
}

// Check whether an item can fit within the remaining payload capacity.
bool can_stow(int current_weight, const Item& item, int max_capacity) {
    return current_weight + item.weight <= max_capacity;
}

// Calculate the total weight of all items in the manifest.
int calculate_payload(const std::vector<Item>& manifest) {
    int weight = 0;

    for (const Item& item : manifest) {
        weight += item.weight;
    }

    return weight;
}
