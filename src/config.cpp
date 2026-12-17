/* config.cpp
   Implements server configuration file parsing and validation.
*/

#include "config.h"

#include <cstdlib>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
// Parse server settings from the configuration file.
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