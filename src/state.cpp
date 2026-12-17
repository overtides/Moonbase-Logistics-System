/* state.cpp
   Defines shared server state, global variables, and mutexes.
*/

#include "state.h"

int global_weight = 0;
std::mutex weight_mutex;

std::vector<std::unique_ptr<Username>> usernames;
std::mutex username_mutex;

std::mutex bunk_mutex;

int global_mission_operations_count = 0;
std::mutex global_mission_operations_count_mutex;

volatile sig_atomic_t shutdown_requested = 0;

std::set<int> active_clients;
std::mutex clients_mutex;
std::condition_variable clients_cv;