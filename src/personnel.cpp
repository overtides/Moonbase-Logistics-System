/* personnel.cpp
   Handles PERSONNEL mode commands.
*/

#include "personnel.h"
#include "session.h"

#include <algorithm>
#include <mutex>
#include <string>
#include <vector>

void kit_command(int client_fd, Username *currentUser) {
    std::string reply;

    {   // Build the reply under lock; perform socket I/O after unlocking.
        std::lock_guard<std::mutex> manifest_lock(currentUser->manifest_mutex);

        if (currentUser->manifest.empty()) {
            reply = "304 NO CONTENT\n";
        }

        else {
            std::string user_items = "250 Assigned Items\n";
            std::vector<int> counted_items;

            for (const Item &item : currentUser->manifest) {
                if (std::find(counted_items.begin(), counted_items.end(), item.id) != counted_items.end()) {
                    continue;
                }

                int quantity = 0;

                for (const Item &manifest_id: currentUser->manifest) {
                    if (manifest_id.id == item.id) {
                        quantity++;
                    }
                }

                counted_items.push_back(item.id);
                user_items += item.name + " x" + std::to_string(quantity) + "\n";
            }

            user_items.pop_back();
            reply = user_items + "\n";
        }
    }

    send_msg(client_fd, reply);
}

void personnel_status_command(int client_fd, Username *currentUser) {
    int bunk_id;

    {   // Read the bunk assignment under the username mutex.
        std::lock_guard<std::mutex> username_lock(username_mutex);
        bunk_id = currentUser->bunk_id;
    }

    std::string user_info = "250 User Information\n";
    user_info += "Agent: " + currentUser->user + " | ";

    if (bunk_id != -1) {
        user_info += "Bunk: #" + std::to_string(bunk_id) + "\n";
    }

    else {
        user_info += "Bunk: Unclaimed\n";
    }

    send_msg(client_fd, user_info);
}

void claim_command(int client_fd, Username *currentUser, int bunk_id) {
    // Reject invalid bunk IDs.
    if (bunk_id <= 0) {
        send_msg(client_fd, "404 NOT FOUND Invalid bunk id\n");
        return;
    }

    std::string reply;

    {   // Protect shared bunk and user state while determining the result.
        std::lock_guard<std::mutex> bunk_lock(bunk_mutex);
        std::lock_guard<std::mutex> username_lock(username_mutex);
        
        bool taken = false;

        for (size_t i = 0; i < usernames.size(); ++i) {
            if (usernames[i]->bunk_id == bunk_id) {
                taken = true;
                break;
            }
        }

        if (currentUser->bunk_id == bunk_id) {
            reply = "403 FORBIDDEN You already have this bunk\n";
        }
        
        else if (taken) {
            reply = "403 FORBIDDEN Bunk already taken\n";
        }

        else {
            currentUser->bunk_id = bunk_id;
            reply = "250 Bunk #" + std::to_string(bunk_id) + "\n";
        }
    }
    send_msg(client_fd, reply);
}
