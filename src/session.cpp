/* session.cpp
   Handles client connections, authentication, session management, and command dispatch.
*/

#include "state.h"
#include "protocol.h"
#include "blueprint.h"
#include "loading.h"
#include "personnel.h"

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <cstdio>
#include <iostream>
#include <memory>
#include <mutex>
#include <string>
#include <vector>
#include <arpa/inet.h>
#include <unistd.h>

// Prevent SIGPIPE on socket writes across Linux and macOS/BSD.
#ifdef MSG_NOSIGNAL
#define SEND_FLAGS MSG_NOSIGNAL
#else
#define SEND_FLAGS 0
#endif

#define MAX_COMMAND_LENGTH 1024

// Everything a logged-in client's command handlers need.
struct Session {
    int client_fd;
    std::vector<Item> &items;
    int capacity;
    Username *user = nullptr;
    std::string mode = "N/A";
};

// Close a client's socket and remove it from the active client list.
void finish_client(int client_fd) {
    std::lock_guard<std::mutex> lock(clients_mutex);

    close(client_fd);
    active_clients.erase(client_fd);
    clients_cv.notify_all();
}

void send_msg(int client_fd, const std::string &msg) {
    size_t total_sent = 0;

    while (total_sent < msg.size()) {
        ssize_t bytes_sent = send(client_fd, msg.data() + total_sent, msg.size() - total_sent, SEND_FLAGS);

        if (bytes_sent < 0 && errno == EINTR) {
            continue;
        }

        if (bytes_sent <= 0) {
            if (errno == EAGAIN || errno == EWOULDBLOCK) {
                std::cerr << "Client send timeout\n";
            }
            else {
                perror("send_msg");
            }

            shutdown(client_fd, SHUT_RDWR);
            return;
        }

        total_sent += static_cast<size_t>(bytes_sent);
    }
}

// Find an existing user or create a new account.
Username *login(const std::string &name) {
    std::lock_guard<std::mutex> lock(username_mutex);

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
    "CATALOG: Lists all available equipment IDs, names, and categories",
    "SPECS <item_id>: Returns details for a specific item",
    "STATUS (in BLUEPRINT): Returns the Global Mission Operations Count",
    "LOADING: Switches to Loading Mode",
    "STOW <item_id> <quantity>: Adds multiple items to rocket",
    "JETTISON <item_id> <quantity>: Removes multiple items from rocket",
    "MANIFEST: Lists all items currently loaded",
    "STATUS (in LOADING): Returns a Visual Progress Bar representing payload capacity",
    "PERSONNEL: Switches to Personnel Mode",
    "CLAIM <bunk_id>: Reserves a specific sleeping bunk",
    "KIT: Lists personal items assigned to this specific user",
    "STATUS (in PERSONNEL): Returns the User's Personal Statistics",
    "EXIT: Closes the connection" };

    // Display all available commands outside a mode.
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
        // Check whether a completed command is already buffered.
        size_t newline = pending.find('\n');

        if (newline != std::string::npos) {
            // Enforce the maximum command length.
            if (newline > MAX_COMMAND_LENGTH) {
                std::cerr << "Rejected oversized client command\n";
                return false;
            }

            command = pending.substr(0, newline);
            pending.erase(0, newline + 1);

            if (!command.empty() && command.back() == '\r') {
                command.pop_back();
            }

            return true;
        }

        // Reject incomplete commands that exceed the limit.
        if (pending.size() > MAX_COMMAND_LENGTH) {
            std::cerr << "Rejected oversized client command\n";
            return false;
        }

        // Limit reads to the remaining command capacity plus one byte.
        char buffer[2048];

        size_t remaining = MAX_COMMAND_LENGTH - pending.size();
        size_t receive_limit = std::min(sizeof(buffer), remaining + 1);

        ssize_t bytes_received = recv(client_fd, buffer, receive_limit, 0);

        if (bytes_received > 0) {
            pending.append(buffer, static_cast<size_t>(bytes_received));
        }

        else if (bytes_received == 0) {
            std::cout << "Client disconnected\n";
            return false;
        }

        else {
            if (errno == EINTR) {
                continue;
            }

            if (errno == EAGAIN || errno == EWOULDBLOCK) {
                std::cerr << "Client receive timeout\n";
                return false;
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

// Normalize command input for case-insensitive matching.
static std::string to_upper(std::string text) {
    std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) {
        return static_cast<char>(std::toupper(c));
    });
    return text;
}

static std::string client_address(struct sockaddr_storage &their_addr) {
    char s[INET6_ADDRSTRLEN];
    inet_ntop(their_addr.ss_family, get_in_addr((struct sockaddr *)&their_addr), s, sizeof s);
    return s;
}


// Process commands until login succeeds.
// Returns nullptr if the client exits or the connection fails first.
static Username *authenticate(int client_fd, std::string &pending) {
    std::string msg;

    while (recv_command(client_fd, pending, msg)) {
        if (to_upper(msg) == "EXIT") {
            send_msg(client_fd, "200 BYE\n");
            return nullptr;
        }

        std::string username;
        if (Username *user = login_command(client_fd, msg, username)) {
            return user;
        }

        send_msg(client_fd, "400 BAD REQUEST Invalid username format\n");
    }

    return nullptr;
}

// If the command names a mode, switch to it and return true.
static bool try_switch_mode(Session &session, const std::string &command) {
    std::string code;

    if (command == "BLUEPRINT") {
        code = "210";
    }
    else if (command == "LOADING") {
        code = "220";
    }
    else if (command == "PERSONNEL") {
        code = "230";
    }
    else {
        return false;
    }

    session.mode = command;
    send_msg(session.client_fd, code + " Switched to " + session.mode + " Mode\n");
    return true;
}

static void handle_blueprint_command(Session &session, const std::string &command) {
    if (command == "CATALOG") {
        catalog_command(session.client_fd, session.items);
    }
    else if (command.starts_with("SPECS ")) {
        int item_id;

        if (!parse_with_arguments(command, "SPECS", item_id)) {
            send_msg(session.client_fd, "400 BAD REQUEST Invalid item ID\n");
            return;
        }
        specs_command(session.client_fd, item_id, session.items);
    }
    else if (command == "STATUS") {
        blueprint_status(session.client_fd);
    }
    else {
        send_msg(session.client_fd, "400 BAD REQUEST\n");
    }
}

static void handle_loading_command(Session &session, const std::string &command) {
    if (command.starts_with("STOW ")) {
        stow(session.client_fd, command, session.user, session.items, session.capacity);
    }
    else if (command.starts_with("JETTISON ")) {
        jettison(session.client_fd, command, session.user);
    }
    else if (command == "MANIFEST") {
        manifest(session.client_fd);
    }
    else if (command == "STATUS") {
        loading_status(session.client_fd, session.capacity);
    }
    else {
        send_msg(session.client_fd, "400 BAD REQUEST\n");
    }
}

// Note: unlimited number of bunks
static void handle_personnel_command(Session &session, const std::string &command) {
    if (command.starts_with("CLAIM ")) {
        int bunk_id;

        if (!parse_with_arguments(command, "CLAIM", bunk_id)) {
            send_msg(session.client_fd, "404 INVALID\n");
            return;
        }
        claim_command(session.client_fd, session.user, bunk_id);
    }
    else if (command == "KIT") {
        kit_command(session.client_fd, session.user);
    }
    else if (command == "STATUS") {
        personnel_status_command(session.client_fd, session.user);
    }
    else {
        send_msg(session.client_fd, "400 BAD REQUEST\n");
    }
}

// Route one command. EXIT is handled by the caller.
static void dispatch_command(Session &session, const std::string &command) {
    if (command == "HELP") {
        help_command(session.client_fd, session.mode);
    }
    else if (try_switch_mode(session, command)) {
        return;
    }
    else if (session.mode == "BLUEPRINT") {
        handle_blueprint_command(session, command);
    }
    else if (session.mode == "LOADING") {
        handle_loading_command(session, command);
    }
    else if (session.mode == "PERSONNEL") {
        handle_personnel_command(session, command);
    }
    else {
        send_msg(session.client_fd, "503 Bad sequence of commands. Must enter a mode first.\n");
    }
}

// Process commands for an authenticated client until EXIT or disconnect.
static void run_session(Session &session, std::string &pending) {
    std::string msg;

    while (recv_command(session.client_fd, pending, msg)) {
        std::string command = to_upper(msg);

        if (command == "EXIT") {
            send_msg(session.client_fd, "200 BYE\n");
            return;
        }

        dispatch_command(session, command);
    }
}

void handle_client(int client_fd, struct sockaddr_storage their_addr, std::vector<Item> &items, int capacity) {
    const std::string address = client_address(their_addr);
    std::cout << "Moonbase Logistics: connection from " << address << std::endl;

    send_msg(client_fd, "Moonbase Logistics Systems welcomes you. Please log in to continue.\n");

    Session session{client_fd, items, capacity};
    std::string pending;  // Buffered input, shared by login and the session.

    session.user = authenticate(client_fd, pending);
    if (session.user != nullptr) {
        run_session(session, pending);
    }

    std::cout << "Moonbase Logistics: connection with " << address << " closed." << std::endl;
}

void client_thread(int client_fd, struct sockaddr_storage their_addr, std::vector<Item> &items, int capacity) {
    handle_client(client_fd, their_addr, items, capacity);
    finish_client(client_fd);
}