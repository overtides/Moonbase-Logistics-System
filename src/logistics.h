/* logistics.h
   Moonbase Logistics System
   Declares shared data structures and helper functions for item database management, catalog searches, and payload capacity calculations
*/

#ifndef LOGISTICS_H
#define LOGISTICS_H

#include <string>
#include <vector>

struct Item {
    int id;
    std::string name;
    int weight;
    std::string category;
};

std::vector<Item> load_items_from_db(const std::string& filename, int& capacity);
std::vector<Item> search_items(const std::vector<Item>& catalog, const std::string& category);
Item get_item_by_id(const std::vector<Item>& catalog, int item_id);
bool can_stow(int current_weight, const Item& item, int max_capacity);
int calculate_payload(const std::vector<Item>& manifest);

#endif // LOGISTICS_H
