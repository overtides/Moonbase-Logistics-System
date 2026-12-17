/* logistics.h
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

#endif // LOGISTICS_H
