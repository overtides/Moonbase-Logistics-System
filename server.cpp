/* server.cpp
   Moonbase Logistics System
   Multi-threaded TCP server

   Project implementation: Rachel Lutsky

   Built using C++20 and TCP sockets
*/

#include <iostream>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>
#include <fstream> // for reading the port number
#include <algorithm> // to ensure letter casing does not matter
#include <cctype>
#include <mutex> // for thread-safe usernames
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netdb.h>
#include <arpa/inet.h>
#include <memory>
#include <functional>
#include <cstdlib>
#include <cerrno>

#include "logistics.h"

#define PENDING_QUEUE_MAX 10

// Prevent SIGPIPE when writing to a closed socket; Uses MSG_NOSIGNAL on Linux and SO_NOSIGPIPE on macOS/BSD.
#ifdef MSG_NOSIGNAL
#define SEND_FLAGS MSG_NOSIGNAL
#else
#define SEND_FLAGS 0
#endif

// Stores user data on server for future sessions
struct Username {
    std::string user;
    int bunk_id = -1;
    std::vector<Item> manifest;

    // Allows only 1 user to modify manifest at a time
    std::mutex manifest_mutex;
};

// Server configuration settings
struct ServerConfig {
    std::string port;
    std::string db;
};

// Tracks total payload weight across all users
int global_weight = 0;

// Protects shared payload weight across client threads
std::mutex weight_mutex;

// Stores registered user accounts
std::vector<std::unique_ptr<Username>> usernames;

// Mutex for thread-safe access to usernames
std::mutex username_mutex;

// Protects bunk assignments across client threads
std::mutex bunk_mutex;

// Counts successful STOW and JETTISON operations
int global_mission_operations_count = 0;

// Protects the global mission operation count
std::mutex global_mission_operations_count_mutex;

void send_msg(int client_fd, const std::string &msg) {
    size_t total_sent = 0;

    while (total_sent < msg.size()) {
        ssize_t bytes_sent = send(client_fd, msg.data() + total_sent, msg.size() - total_sent, SEND_FLAGS);

        if (bytes_sent <= 0) {
            perror("send_msg");
            return;
        }

        total_sent += static_cast<size_t>(bytes_sent);
    }
}

// User login function, for LOGIN
Username *login(const std::string &name) {
    std::lock_guard<std::mutex> lock(username_mutex);

    // Determines if the user is returning
    for (size_t i = 0; i < usernames.size(); ++i) {
        if (usernames[i]->user == name) {
            return usernames[i].get();
        }
    }

    usernames.emplace_back(std::make_unique<Username>());
    Username *new_username = usernames.back().get();
    new_username->user = name;

    return new_username;
}

void help_command(int client_fd, std::string mode) {
    std::vector<std::string> commands = {
    "LOGIN: Initiates connection",
    "HELP: List of available commands",
    "BLUEPRINT: Switches to BluePrint Mode",
    "CATALOG: Lists all available item types",
    "SPECS <item_id>: Returns details for a specific item",
    "STATUS (in BLUEPRINT): Returns the Global Mission Operations Count",
    "LOADING: Switches to Loading Mode",
    "STOW <item_id>: Attempts to add item to rocket",
    "JETTISON <item_id>: Removes an item from rocket",
    "MANIFEST: Lists all items currently loaded",
    "STATUS (in LOADING): Returns a Visual Progress Bar representing payload capacity",
    "PERSONNEL: Switches to Personnel Mode",
    "CLAIM <bunk_id>: Reserves a specific sleeping bunk",
    "KIT: Lists personal items assigned to this specific user",
    "STATUS (in PERSONNEL): Returns the User's Personal Statistics",
    "EXIT: Closes the connection" };

    // Prints out every command when user is not logged into a mode
    if (mode == "N/A") {
        std::string output = "200 Command Success\n";
        for (size_t i = 0; i < commands.size(); ++i) {
            output += commands[i] + "\n";
        }
        send_msg(client_fd, output);
    }

    else if (mode == "BLUEPRINT") {
        std::string output = "200 Command Success\n";
        output += commands[2] + "\n";
        output += commands[3] + "\n";
        output += commands[4] + "\n";
        output += commands[5] + "\n";
        send_msg(client_fd, output);
    }
    
    else if (mode == "LOADING") {
        std::string output = "200 Command Success\n";
        output += commands[6] + "\n";
        output += commands[7] + "\n";
        output += commands[8] + "\n";
        output += commands[9] + "\n";
        output += commands[10] + "\n";
        send_msg(client_fd, output);
    }

    else if (mode == "PERSONNEL") {
        std::string output = "200 Command Success\n";
        output += commands[11] + "\n";
        output += commands[12] + "\n";
        output += commands[13] + "\n";
        output += commands[14] + "\n";
        send_msg(client_fd, output);
    }
}

void blueprint_status(int client_fd) {
    int ops_count = 0;
    // Accesses and stores global_mission_operations_count
    { std::lock_guard<std::mutex> global_mission_operations_count_lock(global_mission_operations_count_mutex);
    ops_count = global_mission_operations_count; }

    // Error, invalid number
    if (ops_count < 0) {
        send_msg(client_fd, "403 FORBIDDEN\n");
    }

    // Returns number of times STOW and JETTISON have been successfully used
    else {
        send_msg(client_fd, "250 Mission Ops: " + std::to_string(ops_count) + "\n");
    }
}

void catalog_command(int client_fd, const std::vector<Item> &items) {
    // Stores itemdb categories to a vector
    std::vector<std::string> categories;

    for (size_t i = 0; i < items.size(); ++i) {
        if (std::find(categories.begin(), categories.end(), items[i].category) == categories.end()) {
            categories.push_back(items[i].category);
        }
    }

    // If the populated vector is empty
    if (categories.empty()) {
        send_msg(client_fd, "304 NO CONTENT\n");
    }

    // Prints out unique categories
    else {
        std::string output = "210 Command Success\n";
        for (size_t i = 0; i < categories.size(); ++i) {
            output += categories[i];
            output += " ";
        }
        // Removes trailing whitespace
        output.pop_back();

        output += "\n";
        send_msg(client_fd, output);
    }
}

void specs_command(int client_fd, int item_id, const std::vector<Item> &items) {
    // Vector is empty but the command was successful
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

    // Item ID does not exist
    send_msg(client_fd, "404 NOT FOUND\n");
}

void kit_command(int client_fd, Username *currentUser) {
    std::string reply;

    {   // Build the reply while holding the lock; send it after releasing
        std::lock_guard<std::mutex> manifest_lock(currentUser->manifest_mutex);

        if (currentUser->manifest.empty()) {
            reply = "304 NO CONTENT\n";
        }

        else {
            std::string user_items = "250 Assigned Items\n";

            // Iterates through user's manifest and saves matching items
            for (size_t i = 0; i < currentUser->manifest.size(); ++i) {
                Item &item = currentUser->manifest[i];
                user_items += item.name + "\n";
            }

            user_items.pop_back();
            reply = user_items + "\n";
        }
    }

    send_msg(client_fd, reply);
}

void personnel_status_command(int client_fd, Username *currentUser) {
    // Read the bunk assignment while holding the username mutex
    int bunk_id;

    {   // Protect access to bunk_id with the same mutex used by CLAIM
        std::lock_guard<std::mutex> username_lock(username_mutex);
        bunk_id = currentUser->bunk_id;
    }

    std::string user_info = "250 User Information\n";
    user_info += "Agent: " + currentUser->user + " | ";

    // User has claimed a bunk
    if (bunk_id != -1) {
        user_info += "Bunk: #" + std::to_string(bunk_id) + "\n";
    }

    // User has not yet claimed a bunk
    else {
        user_info += "Bunk: Unclaimed\n";
    }

    send_msg(client_fd, user_info);
}

void claim_command(int client_fd, Username *currentUser, int bunk_id) {
    // Only positive bunk ids are valid 
    if (bunk_id <= 0) {
        send_msg(client_fd, "404 NOT FOUND Invalid bunk id\n");
        return;
    }

    std::string reply;

    {   // Decide the reply while holding the locks; send it after they are released
        std::lock_guard<std::mutex> bunk_lock(bunk_mutex);
        
        // Locks username mutex, due to bunk_id being stored in the Username struct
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


// Loads server configuration from the specified file
ServerConfig parse_config(const std::string& filename) {
    std::ifstream file(filename);

    if (!file.is_open()) {
        std::cerr << "Error: Could not open config file " << filename << std::endl;
        exit(1);
    }

    ServerConfig config;
    std::string line;

    while (std::getline(file, line)) {
        if (line.starts_with("PORT=")) {
            std::string port = line.substr(5);

            try {
                size_t pos;
                int port_number = std::stoi(port, &pos);
            
                // Reject trailing characters and invalid port numbers
                if (pos != port.length()) {
                    throw std::invalid_argument("Invalid characters detected in port");
                }

                if (port_number <= 0 || port_number > 65535) {
                    std::cerr << "Error: port config out of range " << filename << std::endl;
                    throw std::out_of_range("Invalid port range");
                }

                config.port = std::to_string(port_number);
            }
            catch (const std::exception &) {
                std::cerr << "Error, invalid port config " << filename << std::endl;
                exit(1);
            }
        }
            
        else if (line.starts_with("DB_FILE=")) {
            std::string db = line.substr(8);

            if (db.empty()) {
                std::cerr << "Error, db is empty " << filename << std::endl;
                exit(1);
            }
            config.db = db;
        }
    }

    if (config.port.empty()) {
        std::cerr << "Error, port not specified " << filename << std::endl;
        exit(1);
    }

    if (config.db.empty()) {
        std::cerr << "Error, db not specified " << filename << std::endl;
        exit(1);
    }

    return config;
}

// Trims extra whitespace from message
std::string trim_msg(std::string msg) {
    while (msg.size() != 0) {
        if (msg.back() == '\r' || msg.back() == '\n') {
            msg.pop_back();
        }
        else {
            break;
        }
    }
    return msg;
}

std::string parse_login(const std::string &msg) {
    if (msg.empty()) {
        return "";
    }

    std::string trimmed_msg = trim_msg(msg);

    // Error, trimmed message only had whitespace
    if (trimmed_msg.empty()) {
        return "";
    }

    // Error, message is too small
    if (trimmed_msg.size() < 7) {
        return "";
    }


    // Separates login command from trimmed msg and makes it case insensitive
    std::string cmd = trimmed_msg.substr(0, 5);
    std::transform(cmd.begin(), cmd.end(), cmd.begin(), [](unsigned char c) {
        return static_cast<char>(std::toupper(c));
    });

    // Wrong command given
    if (cmd != "LOGIN") {
        return "";
    }

    // No space found between command and agent's name
    if (trimmed_msg[5] != ' ') {
        return "";
    }

    std::string user = trimmed_msg.substr(6);

    // Ensures an empty string was not submitted
    if (user.empty()) {
        return "";
    }

    // Rejects consecutive spaces in usernames
    if (user[0] == ' ') {
        return "";
    }

    // Error, trailing whitespace after username
    if (!user.empty() && user.back() == ' ') {
        return "";
    }

    // There cannot be more than 1 space between everything
    for (size_t i = 0; i + 1 < user.size(); ++i) {
        if (user[i] == ' ' && user[i + 1] == ' ') {
            return "";
        }
    }

    return user;
}

bool parse_with_arguments(const std::string &upper_msg, const std::string &command, int &id) {
    if (upper_msg.size() <= command.size() + 1) {
        return false;
    }

    // Make sure the command name matches
    if (upper_msg.substr(0, command.size()) != command) {
        return false;
    }

    // Make sure there is exactly one space before the argument
    if (upper_msg[command.size()] != ' ') {
        return false;
    }

    std::string val = upper_msg.substr(command.size() + 1);

    // Reject empty arguments
    if (val.empty()) {
        return false;
    }

    // Require every character to be a digit
    for (char c : val) {
        if (!std::isdigit(static_cast<unsigned char>(c))) {
            return false;
        }
    }

    try {
        size_t pos;
        int parsed_id = std::stoi(val, &pos);

        // Confirm the entire string was converted
        if (pos != val.length()) {
            return false;
        }

        // Item IDs and bunk IDs must be positive
        if (parsed_id <= 0) {
            return false;
        }

        id = parsed_id;
        return true;
    }
    catch (const std::exception &) {
        // Handles numbers outside the range of int
        return false;
    }
}

Username* login_command(int client_fd, const std::string &msg, std::string &username) {
    username = parse_login(msg);

    if (username.empty()) {
        return nullptr;
    }

    Username* user = login(username);
    send_msg(client_fd, "200 WELCOME " + user->user + "\n");
    return user;
}

bool recv_command(int client_fd, std::string& pending, std::string& command) {
    while (true) {
        // Check whether a complete command is already buffered.
        size_t newline = pending.find('\n');

        if (newline != std::string::npos) {
            command = pending.substr(0, newline);

            // Remove the processed command and its newline.
            pending.erase(0, newline + 1);

            // Remove carriage return if the client uses CRLF.
            if (!command.empty() && command.back() == '\r') {
                command.pop_back();
            }

            return true;
        }

        // Receive more data if no complete command is available.
        char buffer[2048];

        ssize_t bytes_received = recv(client_fd, buffer, sizeof(buffer), 0);

        if (bytes_received > 0) {
            pending.append(buffer, static_cast<size_t>(bytes_received));
        }

        else if (bytes_received == 0) {
            std::cout << "The client has been disconnected\n";
            return false;
        }

        else {
            if (errno == EINTR) {
                continue;
            }

            perror("recv");
            return false;
        }
    }
}

void *get_in_addr(struct sockaddr *sa) {
    if (sa->sa_family == AF_INET) {
        return &(((struct sockaddr_in*)sa)->sin_addr);
    }
    return &(((struct sockaddr_in6*)sa)->sin6_addr);
}

void handle_client(int client_fd, struct sockaddr_storage their_addr, std::vector<Item> &items, int capacity) {
    char s[INET6_ADDRSTRLEN];
    inet_ntop(their_addr.ss_family, get_in_addr((struct sockaddr *)&their_addr), s, sizeof s);

    std::cout << "Moonbase Logistics: connection from " << s << std::endl;

    // Send a welcome message to test connectivity
    send_msg(client_fd, "Moonbase Logistics Systems welcomes you. Please log in to continue.\n");

    Username* currentUser = nullptr;
    bool loggedIn = false;

    std::string pending;
    std::string username;
    std::string msg;
    std::string mode = "N/A";

    while (!loggedIn) {
        if (!recv_command(client_fd, pending, msg)) {
            close(client_fd);
            std::cout << "Moonbase Logistics: connection with " << s << " closed." << std::endl;
            return;
        }

        // Makes command case-insensitive
        std::string upper_msg = msg;

        std::transform(upper_msg.begin(), upper_msg.end(), upper_msg.begin(), [](unsigned char c) {
            return static_cast<char>(std::toupper(c));
        });

        // Checks if EXIT was given before login
        if (upper_msg == "EXIT") {
            send_msg(client_fd, "200 BYE\n");
            close(client_fd);
            std::cout << "Moonbase Logistics: connection with " << s << " closed." << std::endl;
            return;
        }

        // Parse login command
        std::string user = parse_login(msg);

        if (user.empty()) {
            send_msg(client_fd, "400 BAD REQUEST Invalid username format\n");
            continue;
        }
        // Attempt to log in user, using case-sensitive username
        currentUser = login_command(client_fd, msg, username);

        if (currentUser != nullptr) {
            loggedIn = true;
        }
    }

    while (loggedIn) {
        if (!recv_command(client_fd, pending, msg)) {
            close(client_fd);
            std::cout << "Moonbase Logistics: connection with " << s << " closed." << std::endl;
            return;
        }
        // Makes command case-insensitive
        std::string upper_msg = msg;

        std::transform(upper_msg.begin(), upper_msg.end(), upper_msg.begin(), [](unsigned char c) {
            return static_cast<char>(std::toupper(c));
        });

        // Allows logged-in users to exit the server
        if (upper_msg == "EXIT") {
            send_msg(client_fd, "200 BYE\n");
            close(client_fd);
            std::cout << "Moonbase Logistics: connection with " << s << " closed." << std::endl;
            return;
        }

        // Prints every command, since user has not selected a mode yet
        if (upper_msg == "HELP" && mode == "N/A") {
            help_command(client_fd, mode);
            continue;
        }


        // User has entered a mode
        if (upper_msg == "BLUEPRINT") {
            mode = upper_msg;
            send_msg(client_fd, "210 Switched to " + mode + " Mode\n");
            continue;
        }
        else if (upper_msg == "LOADING") {
            mode = upper_msg;
            send_msg(client_fd, "220 Switched to " + mode + " Mode\n");
            continue;
        }
        else if (upper_msg == "PERSONNEL") {
            mode = upper_msg;
            send_msg(client_fd, "230 Switched to " + mode + " Mode\n");
            continue;
        }

        // Error, user has not entered a mode yet and is trying to use mode-specific commands
        if (mode == "N/A" && upper_msg != "HELP" && upper_msg != "EXIT") {
            send_msg(client_fd, "503 Bad sequence of commands. Must enter a mode first.\n");
            continue;
        }

        // Handles BLUEPRINT commands
        if (mode == "BLUEPRINT") {
            // Lists all available item types
            if (upper_msg == "CATALOG") {
                catalog_command(client_fd, items);
            }

            // Returns details for a specific item
            else if (upper_msg.starts_with("SPECS ")) {
                int item_id;

                if (!parse_with_arguments(upper_msg, "SPECS", item_id)) {
                    send_msg(client_fd, "400 BAD REQUEST Invalid item ID\n");
                    continue;
                }
                specs_command(client_fd, item_id, items);
            }

            // Returns the total number of successful STOW and JETTISON operations
            else if (upper_msg == "STATUS") {
                blueprint_status(client_fd);
            }

            // Requests a list of available commands for Blueprint Mode
            else if (upper_msg == "HELP") {
                help_command(client_fd, mode);
            }

            else {
                send_msg(client_fd, "400 BAD REQUEST\n");
            }
        }

        // Handles LOADING commands
        else if (mode == "LOADING") {
            // Attempts to add an item to the rocket
            if (upper_msg.starts_with("STOW ")) {
                int item_id;
            
                // Error, could not find matching item id
                
                if (!parse_with_arguments(upper_msg, "STOW", item_id)) {
                    send_msg(client_fd, "400 BAD REQUEST Item ID is invalid\n");
                    continue;
                }

                // Checks if item exists
                Item item = get_item_by_id(items, item_id);

                // Error, searched item does not exist
                if (item.id == -1) {
                    send_msg(client_fd, "404 NOT FOUND Item doesn't exist\n");
                    continue;
                }

                // Adds item and updates weight
                std::string reply;
                {   // Decide the reply while holding the locks; send it after they are released
                    // Lock the current user's manifest and the global payload weight
                    std::lock_guard<std::mutex> manifest_lock(currentUser->manifest_mutex);
                    std::lock_guard<std::mutex> weight_lock(weight_mutex);

                    // Prevent duplicate items in a user's manifest
                    bool stowed = false;

                    for (size_t i = 0; i < currentUser->manifest.size(); ++i) {
                        if (currentUser->manifest[i].id == item.id) {
                            stowed = true;
                            break;
                        }
                    }

                    // Item has already been stowed
                    if (stowed) {
                        reply = "403 FORBIDDEN Item has already been stowed\n";
                    }

                    // Check the global payload weight, including every user's cargo
                    else if (global_weight + item.weight <= capacity) {
                        // Add item to the current user's manifest and update global payload weight
                        currentUser->manifest.push_back(item);
                        global_weight += item.weight;

                        // Update the number of successful STOW/JETTISON operations
                        {
                            std::lock_guard<std::mutex> count_lock(
                                global_mission_operations_count_mutex
                            );

                            global_mission_operations_count++;
                        }

                        reply = "250 Item Stowed. Payload: " + std::to_string(global_weight) + "kg / " + std::to_string(capacity) + "kg\n";
                    }

                    else {
                        reply = "403 FORBIDDEN. Over Weight Limit (Current: " + std::to_string(global_weight) + "kg, Add: " + std::to_string(item.weight) + "kg).\n";
                    }
                }
                send_msg(client_fd, reply);
            }
            
            else if (upper_msg.starts_with("JETTISON ")) {
                int item_id;

                // Error, could not find matching item id
                if (!parse_with_arguments(upper_msg, "JETTISON", item_id)) {
                    send_msg(client_fd, "400 BAD REQUEST Item ID is invalid\n");
                    continue;
                }

                int updated_weight = 0;
                bool found = false;
                
                {   // Protect manifest and global payload weight
                    std::lock_guard<std::mutex> manifest_lock(currentUser->manifest_mutex);
                    std::lock_guard<std::mutex> weight_lock(weight_mutex);

                    for (size_t i = 0; i < currentUser->manifest.size(); ++i) {
                        if (currentUser->manifest[i].id == item_id) {
                            updated_weight = currentUser->manifest[i].weight;

                            for (size_t j = i; j + 1 < currentUser->manifest.size(); ++j) {
                                currentUser->manifest[j] = currentUser->manifest[j + 1];
                            }

                            currentUser->manifest.pop_back();
                            global_weight -= updated_weight;
                            found = true;

                            break;
                        }
                    }
                }

                if (found) {
                    { 
                        std::lock_guard<std::mutex> global_mission_operations_count_lock(global_mission_operations_count_mutex);
                        global_mission_operations_count++; 
                    }

                    send_msg(client_fd, "250 Item Jettisoned. (Freed " + std::to_string(updated_weight) + "kg)\n");
                }

                else {
                    send_msg(client_fd, "404 NOT FOUND Item not in your manifest\n");
                }
            }

            else if (upper_msg == "MANIFEST") {
                std::string manifest_items;
                {   // Build the list while holding the locks; send after they are released
                    std::lock_guard<std::mutex> username_lock(username_mutex);
                    for (size_t i = 0; i < usernames.size(); ++i) {
                        std::lock_guard<std::mutex> manifest_lock(usernames[i]->manifest_mutex);

                        for (size_t j = 0; j < usernames[i]->manifest.size(); ++j) {
                            manifest_items += usernames[i]->manifest[j].name + " ";
                        }
                    }
                }

                if (!manifest_items.empty()) {
                    manifest_items.pop_back();
                    send_msg(client_fd, "250 Manifest\n" + manifest_items + "\n");
                }

                else {
                    send_msg(client_fd, "304 NO CONTENT (Manifest is empty)\n");
                }          
            }


            // Displays current payload capacity usage
            else if (upper_msg == "STATUS") {
                int total_weight = 0;

                { 
                    std::lock_guard<std::mutex> weight_lock(weight_mutex);
                    total_weight = global_weight;
                }

                double percentage = (double)total_weight / capacity * 100.0;

                std::string progress_bar = "[";

                if (percentage < 3.0) {
                    progress_bar += "....................";
                }

                else if (percentage < 8.0) {
                    progress_bar += "#...................";
                }

                else if (percentage < 13.0) {
                    progress_bar += "##..................";
                }

                else if (percentage < 18.0) {
                    progress_bar += "###.................";
                }

                else if (percentage < 23.0) {
                    progress_bar += "####................";
                }

                else if (percentage < 28.0) {
                    progress_bar += "#####...............";
                }

                else if (percentage < 33.0) {
                    progress_bar += "######..............";
                }

                else if (percentage < 38.0) {
                    progress_bar += "#######.............";
                }

                else if (percentage < 43.0) {
                    progress_bar += "########............";
                }

                else if (percentage < 48.0) {
                    progress_bar += "#########...........";
                } 

                else if (percentage < 53.0) {
                    progress_bar += "##########..........";
                }

                else if (percentage < 58.0) {
                    progress_bar += "###########.........";
                }

                else if (percentage < 63.0) {
                    progress_bar += "############........";
                }

                else if (percentage < 68.0) {
                    progress_bar += "#############.......";
                }

                else if (percentage < 73.0) {
                    progress_bar += "##############......";
                }

                else if (percentage < 78.0) {
                    progress_bar += "###############.....";
                }

                else if (percentage < 83.0) {
                    progress_bar += "################....";
                }

                else if (percentage < 88.0) {
                    progress_bar += "#################...";
                }

                else if (percentage < 93.0) {
                    progress_bar += "##################..";
                }

                else if (percentage < 98.0) {
                    progress_bar += "###################.";
                }

                else if (percentage <= 100.0) {
                    progress_bar += "####################";
                }

                // Error has occurred, cannot display progress bar
                else {
                    progress_bar += "ERROR";
                }

                progress_bar += "]";
                send_msg(client_fd, "250 " + progress_bar + " " + std::to_string(static_cast<int>(percentage)) + "% full\n");
            }

            else if (upper_msg == "HELP") {
                help_command(client_fd, mode);                
            }

            else {
                send_msg(client_fd, "400 BAD REQUEST\n");
            }
        }
    
        // Handles PERSONNEL commands
        else if (mode == "PERSONNEL") {
            // Note: unlimited number of bunks
            if (upper_msg.starts_with("CLAIM ")) {
                int bunk_id;

                if (!parse_with_arguments(upper_msg, "CLAIM", bunk_id)) {
                    send_msg(client_fd, "404 INVALID\n");
                    continue;
                }
                claim_command(client_fd, currentUser, bunk_id);
            }

            else if (upper_msg == "KIT") {
                kit_command(client_fd, currentUser);
            }

            // Returns the current user's personnel information
            else if (upper_msg == "STATUS") {
                personnel_status_command(client_fd, currentUser);
            }

            else if (upper_msg == "HELP") {
                help_command(client_fd, mode);
            }

            else {
                send_msg(client_fd, "400 BAD REQUEST\n");
            }

        }

    }
    close(client_fd);
    std::cout << "Moonbase Logistics: connection with " << s << " closed." << std::endl;
}

int main(int argc, char *argv[]) {
    int listen_fd, client_fd;

    struct addrinfo hints, *servinfo, *p;
    struct sockaddr_storage their_addr;
    socklen_t sin_size;
    int yes = 1;
    int rv;

    // Read the configuration file path from the command-line argument
    if (argc != 2) {
        std::cerr << "Usage: " << argv[0] << " <config_file>" << std::endl;
        return 1;
    }
    
    ServerConfig config = parse_config(argv[1]);
    const char* port_to_use = config.port.c_str();
    std::string db_file_to_use = config.db;

    int capacity = 0;

    std::vector<Item> items = load_items_from_db(db_file_to_use, capacity);

    if (capacity <= 0) {
        std::cerr << "Error: Database capacity must be greater than zero." << std::endl;
        return 1;
    }

    memset(&hints, 0, sizeof hints);
    hints.ai_family = AF_INET;       // IPv4
    hints.ai_socktype = SOCK_STREAM; // TCP
    hints.ai_flags = AI_PASSIVE;     // use my IP

    if ((rv = getaddrinfo(NULL, port_to_use, &hints, &servinfo)) != 0) {
        fprintf(stderr, "getaddrinfo: %s\n", gai_strerror(rv));
        return 1;
    }

    for(p = servinfo; p != NULL; p = p->ai_next) {
        if ((listen_fd = socket(p->ai_family, p->ai_socktype, p->ai_protocol)) == -1) {
            perror("server: socket");
            continue;
        }

        if (setsockopt(listen_fd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(int)) == -1) {
            perror("setsockopt");
            exit(1);
        }

        if (bind(listen_fd, p->ai_addr, p->ai_addrlen) == -1) {
            close(listen_fd);
            perror("server: bind");
            continue;
        }

        break;
    }

    freeaddrinfo(servinfo);

    if (p == NULL) {
        fprintf(stderr, "server: failed to bind\n");
        exit(1);
    }

    if (listen(listen_fd, PENDING_QUEUE_MAX) == -1) {
        perror("listen");
        exit(1);
    }

    std::cout << "Moonbase Logistics: waiting for connections..." << std::endl;

    while (true) {
        sin_size = sizeof their_addr;
        client_fd = accept(listen_fd, (struct sockaddr *)&their_addr, &sin_size);

        if (client_fd == -1) {
            perror("accept");
            continue;
        }

        // Prevent SIGPIPE from terminating the server if a client disconnects (macOS)
        #ifdef SO_NOSIGPIPE
                int no_sigpipe = 1;

                if (setsockopt(client_fd, SOL_SOCKET, SO_NOSIGPIPE, &no_sigpipe, sizeof(no_sigpipe)) == -1) {
                    perror("setsockopt SO_NOSIGPIPE");
                    close(client_fd);
                    continue;
                }
        #endif

        // Handle each client connection in a detached thread
        std::jthread thread(handle_client, client_fd, their_addr, std::ref(items), capacity);
        thread.detach();
    }

    close(listen_fd);
    return 0;
}