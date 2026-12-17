/* config.cpp
   Implements command parsing and validation for client-server protocol messages.
*/
#include "protocol.h"

#include <algorithm>
#include <cctype>
#include <sstream>
#include <stdexcept>

// Remove trailing line-ending characters.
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

// Validate the LOGIN command without regard to case.
std::string parse_login(const std::string &msg) {
    if (msg.empty()) {
        return "";
    }

    std::string trimmed_msg = trim_msg(msg);

    if (trimmed_msg.empty()) {
        return "";
    }

    if (trimmed_msg.size() < 7) {
        return "";
    }

    std::string cmd = trimmed_msg.substr(0, 5);
    std::transform(cmd.begin(), cmd.end(), cmd.begin(), [](unsigned char c) {
        return static_cast<char>(std::toupper(c));
    });

    if (cmd != "LOGIN") {
        return "";
    }

    if (trimmed_msg[5] != ' ') {
        return "";
    }

    std::string user = trimmed_msg.substr(6);

    if (user.empty()) {
        return "";
    }

    if (user[0] == ' ') {
        return "";
    }

    if (!user.empty() && user.back() == ' ') {
        return "";
    }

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

    // Validate the command name and argument separator.
    if (upper_msg.substr(0, command.size()) != command) {
        return false;
    }

    if (upper_msg[command.size()] != ' ') {
        return false;
    }

    std::string val = upper_msg.substr(command.size() + 1);

    if (val.empty()) {
        return false;
    }

    // Reject non-numeric arguments.
    for (char c : val) {
        if (!std::isdigit(static_cast<unsigned char>(c))) {
            return false;
        }
    }

    try {
        size_t pos;
        int parsed_id = std::stoi(val, &pos);

        if (pos != val.length()) {
            return false;
        }

        if (parsed_id <= 0) {
            return false;
        }

        id = parsed_id;
        return true;
    }
    catch (const std::exception &) {
        // Reject values outside the integer range.
        return false;
    }
}

bool parse_item_quantity(const std::string &msg, const std::string &command, int &item_id, int &quantity) {
    std::istringstream input(msg);
    std::string parsed_command;
    std::string extra;

    if (!(input >> parsed_command >> item_id >> quantity) || (input >> extra)) {
        return false;
    }

    if (parsed_command != command) {
        return false;
    }

    if (item_id <= 0 || quantity <= 0) {
        return false;
    }

    return true;
}