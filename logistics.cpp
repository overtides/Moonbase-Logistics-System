
/* logistics.cpp
   Moonbase Logistics System
   Implements core utility functions for loading and validating the item database, searching the catalog, retrieving item information, and managing payload capacity calculations
*/

#include "logistics.h"
#include <algorithm>
#include <cctype>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

std::vector<Item> load_items_from_db(const std::string& filename, int& capacity) {
    std::vector<Item> items;
    std::ifstream file(filename);

    if (!file.is_open()) {
        std::cerr << "Error: Could not open database file " << filename << std::endl;
        capacity = 0;
        return items;
    }

    std::string line;

    // Read and validate the capacity header.
    if (!std::getline(file, line)) {
        std::cerr << "Error: Database file is empty" << std::endl;
        capacity = 0;
        return items;
    }

    std::stringstream header(line);
    std::string key;
    std::string max_capacity;

    if (std::getline(header, key, '=') && std::getline(header, max_capacity)) {

        std::transform(key.begin(), key.end(), key.begin(), [](unsigned char c) { 
            return std::toupper(c);
        });

        if (key == "CAPACITY") {
            try {
                size_t pos = 0;
                int value = std::stoi(max_capacity, &pos);

                if (pos == max_capacity.size() && value > 0) {
                    capacity = value;
                }
                else {
                    std::cerr << "Error: Invalid capacity" << std::endl;
                    capacity = 0;
                }
            } catch (const std::invalid_argument&) {
                std::cerr << "Error: Invalid capacity" << std::endl;
                capacity = 0;
            } catch (const std::out_of_range&) {
                std::cerr << "Error: Capacity is out of range" << std::endl;
                capacity = 0;
            }
        } 
        
        else {
            std::cerr << "Error: File must begin with capacity=" << std::endl;
            capacity = 0;
        }
    } 
    
    else {
        std::cerr << "Error: Invalid capacity header" << std::endl;
        capacity = 0;
    }

    // Read and validate each item.
    while (std::getline(file, line)) {
        std::stringstream ss(line);
        std::string segment;
        Item item;

        // Read item ID.
        std::getline(ss, segment, '|');

        try {
            size_t pos = 0;
            int id = std::stoi(segment, &pos);

            if (pos == segment.size() && id > 0) {
                item.id = id;
            }
            else {
                item.id = -1;
            }
        } catch (const std::exception&) {
            item.id = -1;
        }

        // Read item name.
        std::getline(ss, segment, '|');
        if (!segment.empty()) {
            item.name = segment;
        }
        else {
            item.name = "Unknown";
        }

        // Read item weight.
        std::getline(ss, segment, '|');

        try {
            size_t pos = 0;
            int weight = std::stoi(segment, &pos);

            if (pos == segment.size() && weight > 0) {
                item.weight = weight;
            }
            else {
                item.weight = -1;
            }
        } catch (const std::exception&) {
            item.weight = -1;
        }

        // Read item category.
        std::getline(ss, segment, '|');
        item.category = segment.empty() ? "Unknown" : segment;

        // Only add items with valid IDs and positive weights.
        if (item.id > 0 && item.weight > 0) {
            items.push_back(item);
        }
        else {
            std::cerr << "Invalid item detected: " << item.name << ". Skipping..." << std::endl;
        }
    }

    return items;
}

// Search the catalog by category (case-insensitive)
std::vector<Item> search_items(const std::vector<Item>& catalog, const std::string& category) {
    std::vector<Item> results;
    std::string search = category;

    std::transform(search.begin(), search.end(), search.begin(), [](unsigned char c) {
        return std::toupper(c);
    });

    for (const Item& item : catalog) {
        std::string item_category = item.category;

        std::transform(item_category.begin(), item_category.end(), item_category.begin(), [](unsigned char c) {
            return std::toupper(c);
        });

        if (search.empty() || item_category.find(search) != std::string::npos) {
            results.push_back(item);
        }
    }

    return results;
}

// Find an item in the catalog using its ID
Item get_item_by_id(const std::vector<Item>& catalog, int item_id) {
    for (const Item& item : catalog) {
        if (item.id == item_id) {
            return item;
        }
    }

    return {-1, "", 0, ""};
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