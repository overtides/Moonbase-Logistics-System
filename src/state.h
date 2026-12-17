/* state.h
   Shared state used by all client threads, and the mutexes that protect it.
*/

#ifndef STATE_H
#define STATE_H

#include <condition_variable>
#include <csignal>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <vector>

#include "logistics.h"

struct Username {
    std::string user;
    int bunk_id = -1;
    std::vector<Item> manifest;

    // Protect concurrent access to this user's manifest.
    std::mutex manifest_mutex;
};

// Shared payload weight
extern int global_weight;

// Synchronize access to global payload weight.
extern std::mutex weight_mutex;

// Registered user accounts
extern std::vector<std::unique_ptr<Username>> usernames;

// Synchronize access to registered users.
extern std::mutex username_mutex;

// Synchronize bunk assignment updates.
extern std::mutex bunk_mutex;

// Successful STOW and JETTISON operation count
extern int global_mission_operations_count;

// Synchronize mission operation count updates.
extern std::mutex global_mission_operations_count_mutex;

// Set by the signal handler when the server should shut down.
extern volatile sig_atomic_t shutdown_requested;

// Sockets of the clients that are currently connected.
extern std::set<int> active_clients;

// Synchronize access to the active client list.
extern std::mutex clients_mutex;

// Signals when a client thread has finished.
extern std::condition_variable clients_cv;

#endif // STATE_H