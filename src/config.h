/* config.cpp
   Declares the server configuration structure and configuration parsing function.
*/
#ifndef CONFIG_H
#define CONFIG_H

#include <string>


struct ServerConfig {
    std::string port;
    std::string db;
};

// Parse server settings from the configuration file.
ServerConfig parse_config(const std::string& filename);

#endif // CONFIG_H