/* test_logistics.cpp
   Unit tests for logistics.cpp.
*/

#include "../src/logistics.h"

#include <cstdio>
#include <fstream>
#include <string>
#include <unistd.h>

static int failures = 0;

#define CHECK(cond) do { if (!(cond)) { ++failures; \
    std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)

static void write_file(const char *path, const std::string &text) {
    std::ofstream(path) << text;
}

int main() {
    freopen("/dev/null", "w", stderr);
    const char *path = "test_items.db";
    write_file(path, "capacity=100\n1|Drill|10|Tools\n2|Rover|60|Vehicles\n"
                     "x|BadId|5|Tools\n3|BadWeight|-4|Tools\n4|NoCategory|1|\n");
    int capacity = -1;
    auto items = load_items_from_db(path, capacity);
    
    CHECK(capacity == 100);
    CHECK(items.size() == 3);
    CHECK(get_item_by_id(items, 2).name == "Rover");
    CHECK(get_item_by_id(items, 99).id == -1);
    CHECK(get_item_by_id(items, 4).category == "Unknown");
    CHECK(search_items(items, "tool").size() == 1);
    CHECK(search_items(items, "").size() == 3);

    for (const char *header : {"capacity=0\n", "capacity=12kg\n",
                               "capacity=99999999999\n", "size=10\n", "nonsense\n"}) {
        write_file(path, header);
        capacity = -1;
        load_items_from_db(path, capacity);
        CHECK(capacity == 0);
    }
    std::remove(path);
    if (failures) {
            std::printf("logistics: FAILED (%d failures)\n", failures);
            return 1;
        }

    std::printf("loading: PASSED (%d failures)\n", failures);
    return 0;
}
