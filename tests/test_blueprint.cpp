/* test_blueprint.cpp
   Unit tests for BLUEPRINT command.
*/

#include "../src/state.h"
#include "../src/blueprint.h"

#include <vector>
#include <cstdio>
#include <string>

// Replaces send_msg so replies can be inspected.
static std::string last_reply;
void send_msg(int, const std::string &msg) {
    last_reply = msg;
}

static int failures = 0;

#define CHECK(cond) do { \
    if (!(cond)) { \
        ++failures; \
        std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
    } \
} while (0)

static bool starts(const std::string &text, const std::string &prefix) {
    return text.rfind(prefix, 0) == 0;
}

int main() {
    const std::vector<Item> items = {{1, "Drill", 10, "Tools"}};
    const std::vector<Item> none;

    catalog_command(0, none);
    CHECK(starts(last_reply, "304"));

    catalog_command(0, items);
    CHECK(last_reply == "210 Command Success\nID: 1 | Name: Drill | Category: Tools\n");

    specs_command(0, 1, items);
    CHECK(starts(last_reply, "250"));
    CHECK(last_reply.find("Weight: 10 kg") != std::string::npos);

    specs_command(0, 2, items);
    CHECK(starts(last_reply, "404"));

    specs_command(0, 1, none);
    CHECK(starts(last_reply, "304"));

    blueprint_status(0);
    CHECK(last_reply == "250 Mission Ops: 0\n");

    if (failures) {
        std::printf("blueprint: FAILED (%d failures)\n", failures);
        return 1;
    }

    std::printf("blueprint: PASSED (%d failures)\n", failures);
    return 0;
}