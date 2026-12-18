/* test_protocol.cpp
   Unit tests for protocol.cpp.
*/

#include "../src/protocol.h"

#include <cstdio>
#include <string>

static int failures = 0;

#define CHECK(cond) do { if (!(cond)) { ++failures; \
    std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)

int main() {
    CHECK(parse_login("LOGIN alice") == "alice");
    CHECK(parse_login("login Bob Smith\r\n") == "Bob Smith");
    for (const char *bad : {"", "LOGIN", "LOGIN ", "LOGINalice", "LOGON alice",
                            "LOGIN  alice", "LOGIN alice ", "LOGIN a  b"}) {
        CHECK(parse_login(bad).empty());
    }

    int id = 0;
    CHECK(parse_with_arguments("CLAIM 5", "CLAIM", id) && id == 5);
    for (const char *bad : {"CLAIM", "CLAIM ", "CLAIM 0", "CLAIM -1", "CLAIM 1X",
                            "CLAIM 1 2", "CLAIM5", "CLAIM 99999999999"}) {
        CHECK(!parse_with_arguments(bad, "CLAIM", id));
    }

    int quantity = 0;
    CHECK(parse_item_quantity("STOW 2 3", "STOW", id, quantity) && id == 2 && quantity == 3);
    for (const char *bad : {"STOW 1", "STOW 1 2 3", "STOW 0 1", "STOW 1 0",
                            "STOW 1 -1", "STOW 1 2.5", "STOW a 1", "JETTISON 1 1"}) {
        CHECK(!parse_item_quantity(bad, "STOW", id, quantity));
    }

    if (failures) {
        std::printf("blueprint: FAILED (%d failures)\n", failures);
        return 1;
    }

    std::printf("blueprint: PASSED (%d failures)\n", failures);
    return 0;
}
