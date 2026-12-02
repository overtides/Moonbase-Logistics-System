/* test_client.cpp
   Moonbase Logistics System
   Automated TCP client for integration testing:
   Connects to the server, sends commands across all operational modes, validates server responses, and reports test results
*/

#include <iostream>
#include <string>
#include <vector>
#include <cstring>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <cerrno>
#include <algorithm>

bool send_command(int client_fd, const std::string& command) {
    std::string message = command + "\n";
    size_t total_sent = 0;

    while (total_sent < message.size()) {
        ssize_t sent = send(
            client_fd,
            message.data() + total_sent,
            message.size() - total_sent,
            0
        );

        if (sent <= 0) {
            perror("send");
            return false;
        }

        total_sent += static_cast<size_t>(sent);
    }

    return true;
}

// Establish a TCP connection to the Moonbase Logistics server.
int connect_to_server() {
    int client_fd = socket(AF_INET, SOCK_STREAM, 0);

    if (client_fd == -1) {
        perror("socket");
        return -1;
    }

    timeval timeout{};
    timeout.tv_sec = 3;

    if (setsockopt(client_fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout)) == -1) {
        perror("setsockopt");
        close(client_fd);
        return -1;
    }

    sockaddr_in server_address{};
    server_address.sin_family = AF_INET;
    server_address.sin_port = htons(3490);
    server_address.sin_addr.s_addr = inet_addr("127.0.0.1");

    if (connect(client_fd, reinterpret_cast<sockaddr*>(&server_address), sizeof(server_address)) == -1) {
        perror("connect");
        close(client_fd);
        return -1;
    }

    return client_fd;
}

bool receive_response(int client_fd, std::string& pending, std::string& response, size_t expected_lines) {
    response.clear();

    while (true) {
        size_t newline_count = 0;

        for (char character : pending) {
            if (character == '\n') {
                newline_count++;
            }
        }

        if (newline_count >= expected_lines) {
            size_t position = 0;
            size_t lines_read = 0;

            while (lines_read < expected_lines) {
                if (pending[position] == '\n') {
                    lines_read++;
                }

                position++;
            }

            response = pending.substr(0, position);
            pending.erase(0, position);

            return true;
        }

        char buffer[1024];

        ssize_t received = recv(client_fd, buffer, sizeof(buffer), 0);

        if (received < 0 && errno == EINTR) {
            continue;
        }

        if (received <= 0) {
            if (received == -1) {
                perror("recv");
            }

            std::cerr << "Partial response received:\n";
            std::cerr << pending << "\n";
            std::cerr << "Newline count: " << std::count(pending.begin(), pending.end(), '\n') << "\n";
            return false;
        }
        pending.append(buffer, static_cast<size_t>(received));
    }
}

struct Test {
    std::string command;
    std::string expected_response;
    size_t expected_lines;
};

bool run_test(int client_fd, std::string& pending, const Test& test) {
    if (!send_command(client_fd, test.command)) {
        std::cout << "[FAIL] " << test.command << " - unable to send command\n";
        return false;
    }

    std::string response;

    if (!receive_response(client_fd, pending, response, test.expected_lines)) {
        std::cout << "[FAIL] " << test.command << " - unable to receive complete response\n";
        return false;
    }

    if (response == test.expected_response) {
        std::cout << "[PASS] " << test.command << "\n";
        return true;
    }

    std::cout << "[FAIL] " << test.command << "\nExpected:\n" << test.expected_response << "Received:\n" << response << "\n";
    return false;
}

// Test whether multiple clients can use the server independently.
bool test_concurrent_clients() {
    int client1 = connect_to_server();
    int client2 = connect_to_server();

    if (client1 == -1 || client2 == -1) {
        if (client1 != -1) {
            close(client1);
        }

        if (client2 != -1) {
            close(client2);
        }
        return false;
    }

    std::string pending1;
    std::string pending2;
    std::string response;

    // Receive both welcome messages.
    if (!receive_response(client1, pending1, response, 1) || response != "Moonbase Logistics Systems welcomes you. Please log in to continue.\n") {
        close(client1);
        close(client2);
        return false;
    }

    if (!receive_response(client2, pending2, response, 1) || response != "Moonbase Logistics Systems welcomes you. Please log in to continue.\n") {
        close(client1);
        close(client2);
        return false;
    }

    // Log in both clients.
    Test login1 = {"LOGIN Rachel", "200 WELCOME Rachel\n", 1};
    Test login2 = {"LOGIN Alex", "200 WELCOME Alex\n", 1};
    bool passed = run_test(client1, pending1, login1);
    passed = run_test(client2, pending2, login2) && passed;

    // Switch both clients to PERSONNEL mode.
    Test personnel = {"PERSONNEL", "230 Switched to PERSONNEL Mode\n", 1};
    passed = run_test(client1, pending1, personnel) && passed;
    passed = run_test(client2, pending2, personnel) && passed;

    // Have the second client claim an available bunk.
    Test bunk2 = {"CLAIM 2", "250 Bunk #2\n", 1};
    passed = run_test(client2, pending2, bunk2) && passed;

    // Verify that each client has its own bunk assignment.
    Test status1 = {"STATUS", "250 User Information\nAgent: Rachel | Bunk: #1\n", 2};
    Test status2 = {"STATUS", "250 User Information\nAgent: Alex | Bunk: #2\n", 2};

    passed = run_test(client1, pending1, status1) && passed;
    passed = run_test(client2, pending2, status2) && passed;

    // Close both client connections.
    Test exit_test = {"EXIT", "200 BYE\n", 1};

    passed = run_test(client1, pending1, exit_test) && passed;
    passed = run_test(client2, pending2, exit_test) && passed;

    close(client1);
    close(client2);
    
    return passed;
}

// Test handling multiple commands received in one TCP transmission.
bool test_tcp_message_framing() {
    int client_fd = connect_to_server();

    if (client_fd == -1) {
        return false;
    }

    std::string pending;
    std::string response;

    // Receive the server greeting.
    if (!receive_response(client_fd, pending, response, 1)) {
        close(client_fd);
        return false;
    }

    // Log in.
    Test login = {"LOGIN Rachel", "200 WELCOME Rachel\n", 1};

    if (!run_test(client_fd, pending, login)) {
        close(client_fd);
        return false;
    }

    // Initialize the command session with HELP.
    Test help = {
        "HELP",
        "200 Command Success\n"
        "LOGIN: Initiates connection\n"
        "HELP: List of available commands\n"
        "BLUEPRINT: Switches to BluePrint Mode\n"
        "CATALOG: Lists all available item types\n"
        "SPECS <item_id>: Returns details for a specific item\n"
        "STATUS (in BLUEPRINT): Returns the Global Mission Operations Count\n"
        "LOADING: Switches to Loading Mode\n"
        "STOW <item_id>: Attempts to add item to rocket\n"
        "JETTISON <item_id>: Removes an item from rocket\n"
        "MANIFEST: Lists all items currently loaded\n"
        "STATUS (in LOADING): Returns a Visual Progress Bar representing payload capacity\n"
        "PERSONNEL: Switches to Personnel Mode\n"
        "CLAIM <bunk_id>: Reserves a specific sleeping bunk\n"
        "KIT: Lists personal items assigned to this specific user\n"
        "STATUS (in PERSONNEL): Returns the User's Personal Statistics\n"
        "EXIT: Closes the connection\n",
        17
    };

    if (!run_test(client_fd, pending, help)) {
        close(client_fd);
        return false;
    }

    // Switch to BLUEPRINT mode.
    Test blueprint = {
        "BLUEPRINT",
        "210 Switched to BLUEPRINT Mode\n",
        1
    };

    if (!run_test(client_fd, pending, blueprint)) {
        close(client_fd);
        return false;
    }

    // Send two commands together in one transmission.
    std::string commands = "CATALOG\nSPECS 111\n";

    size_t total_sent = 0;

    while (total_sent < commands.size()) {
        ssize_t sent = send(client_fd, commands.data() + total_sent, commands.size() - total_sent, 0);

        if (sent <= 0) {
            perror("send");
            close(client_fd);
            return false;
        }

        total_sent += static_cast<size_t>(sent);
    }

    // Verify the CATALOG response.
    if (!receive_response(client_fd, pending, response, 2) ||
        response !=
            "210 Command Success\n"
            "Life Support Medical Safety Power Electronics Supplies Maintenance Science\n") {
        std::cout << "[FAIL] Unexpected CATALOG response:\n" << response;
        close(client_fd);
        return false;
    }

    // Verify the SPECS response.
    if (!receive_response(client_fd, pending, response, 5) ||
        response !=
            "250 Item Information:\n"
            "ID: 111\n"
            "Name: Oxygen Tank\n"
            "Weight: 45 kg\n"
            "Category: Life Support\n") {
        std::cout << "[FAIL] Unexpected SPECS response:\n" << response;
        close(client_fd);
        return false;
    }
    // Close the connection.
    Test exit_test = {"EXIT", "200 BYE\n", 1};

    if (!run_test(client_fd, pending, exit_test)) {
        close(client_fd);
        return false;
    }

    close(client_fd);
    return true;
}

int main() {
    int client_fd = socket(AF_INET, SOCK_STREAM, 0);

    if (client_fd == -1) {
        perror("socket");
        return 1;
    }

    // Set a receive timeout so the test client cannot hang forever.
    timeval timeout{};
    timeout.tv_sec = 3;

    if (setsockopt(client_fd, SOL_SOCKET, SO_RCVTIMEO,
                   &timeout, sizeof(timeout)) == -1) {
        perror("setsockopt");
        close(client_fd);
        return 1;
    }

    sockaddr_in server_address{};
    server_address.sin_family = AF_INET;
    server_address.sin_port = htons(3490);
    server_address.sin_addr.s_addr = inet_addr("127.0.0.1");

    if (connect(client_fd, reinterpret_cast<sockaddr*>(&server_address), sizeof(server_address)) == -1) {
        perror("connect");
        close(client_fd);
        return 1;
    }

    std::cout << "Connected to Moonbase Logistics server.\n\n";

    // Store received data so extra response lines are preserved.
    std::string pending;

    // Read the server's initial welcome message.
    std::string welcome;

    if (!receive_response(client_fd, pending, welcome, 1)) {
        std::cout << "[FAIL] Server welcome message not received.\n";
        close(client_fd);
        return 1;
    }

    if (welcome.empty()) {
        std::cout << "[FAIL] Server welcome message not received.\n";
        close(client_fd);
        return 1;
    }

    std::cout << "Server greeting: " << welcome << "\n";

    int passed = 0;
    int failed = 0;

    // Login must happen before authenticated commands.
    Test login_test = {"LOGIN Rachel", "200 WELCOME Rachel\n", 1};
    
    if (run_test(client_fd, pending, login_test)) {
        passed++;
    }
    else {
        failed++;
        close(client_fd);
        return 1;
    }

    std::vector<Test> tests = {
        // BLUEPRINT mode tests
        {
            "HELP",
            "200 Command Success\n"
            "LOGIN: Initiates connection\n"
            "HELP: List of available commands\n"
            "BLUEPRINT: Switches to BluePrint Mode\n"
            "CATALOG: Lists all available item types\n"
            "SPECS <item_id>: Returns details for a specific item\n"
            "STATUS (in BLUEPRINT): Returns the Global Mission Operations Count\n"
            "LOADING: Switches to Loading Mode\n"
            "STOW <item_id>: Attempts to add item to rocket\n"
            "JETTISON <item_id>: Removes an item from rocket\n"
            "MANIFEST: Lists all items currently loaded\n"
            "STATUS (in LOADING): Returns a Visual Progress Bar representing payload capacity\n"
            "PERSONNEL: Switches to Personnel Mode\n"
            "CLAIM <bunk_id>: Reserves a specific sleeping bunk\n"
            "KIT: Lists personal items assigned to this specific user\n"
            "STATUS (in PERSONNEL): Returns the User's Personal Statistics\n"
            "EXIT: Closes the connection\n",
            17
        },
        {
            "BLUEPRINT", "210 Switched to BLUEPRINT Mode\n", 1
        },
        {
            "CATALOG",
            "210 Command Success\n"
            "Life Support Medical Safety Power Electronics Supplies Maintenance Science\n",
            2
        },
        {
            "SPECS 111",
            "250 Item Information:\n"
            "ID: 111\n"
            "Name: Oxygen Tank\n"
            "Weight: 45 kg\n"
            "Category: Life Support\n",
            5
        },
        {
            "STATUS",
            "250 Mission Ops: 0\n",
            1
        },

        // LOADING mode tests
        {
            "LOADING",
            "220 Switched to LOADING Mode\n",
            1
        },
        {
            "STATUS",
            "250 [....................] 0% full\n",
            1
        },
        {
            "MANIFEST",
            "304 NO CONTENT (Manifest is empty)\n",
            1
        },
        {
            "STOW 111",
            "250 Item Stowed. Payload: 45kg / 500kg\n",
            1
        },
        {
            "MANIFEST",
            "250 Manifest\n"
            "Oxygen Tank\n",
            2
        },
        {
            "JETTISON 111",
            "250 Item Jettisoned. (Freed 45kg)\n",
            1
        },
        {
            "MANIFEST",
            "304 NO CONTENT (Manifest is empty)\n",
            1
        },

        // PERSONNEL mode tests
        {
            "PERSONNEL",
            "230 Switched to PERSONNEL Mode\n",
            1
        },
        {
            "CLAIM 1",
            "250 Bunk #1\n",
            1
        },
        {
            "STATUS",
            "250 User Information\n"
            "Agent: Rachel | Bunk: #1\n",
            2
        },
        {
            "EXIT",
            "200 BYE\n",
            1
        }
    };    
    for (const Test& test : tests) {
        if (run_test(client_fd, pending, test)) {
            passed++;
        }
        else {
            failed++;
        }

        if (test.command == "EXIT") {
            break;
        }
    }

    // Test simultaneous client connections.
    std::cout << "\nRunning concurrent client test...\n";

    if (test_concurrent_clients()) {
        passed++;
        std::cout << "[PASS] Concurrent clients\n";
    }
    else {
        failed++;
        std::cout << "[FAIL] Concurrent clients\n";
    }

    // Test handling multiple commands in one TCP transmission.
    std::cout << "\nRunning TCP message-framing test...\n";

    if (test_tcp_message_framing()) {
        passed++;
        std::cout << "[PASS] TCP message framing\n";
    }
    else {
        failed++;
        std::cout << "[FAIL] TCP message framing\n";
    }

    close(client_fd);

    std::cout << "\n--------------------------\n";
    std::cout << "Tests passed: " << passed << "\n";
    std::cout << "Tests failed: " << failed << "\n";
    std::cout << "--------------------------\n";

    if (failed == 0) {
        return 0;
    } else {
        return 1;
    }
}