/* test_loading.cpp
   Unit tests for LOADING mode.
*/

#include "../src/state.h"
#include "../src/loading.h"

#include <memory>
#include <vector>
#include <cstdio>
#include <string>

// Replaces send_msg so replies can be inspected.
static std::string last_reply;
void send_msg(int, const std::string &msg) { last_reply = msg; }

static int failures = 0;

#define CHECK(cond) do { if (!(cond)) { ++failures; \
    std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)

static bool starts(const std::string &text, const std::string &prefix) {
    return text.rfind(prefix, 0) == 0;
}

static Username *add_user(const std::string &name) {
    usernames.emplace_back(std::make_unique<Username>());
    usernames.back()->user = name;
    return usernames.back().get();
}

int main() {
    const std::vector<Item> items = {{1, "Drill", 10, "Tools"}};
    Username *alice = add_user("alice");
    Username *bob = add_user("bob");

    manifest(0);
    CHECK(starts(last_reply, "304"));

    stow(0, "STOW 1 3", alice, items, 50);
    CHECK(starts(last_reply, "250"));
    CHECK(global_weight == 30);
    CHECK(alice->manifest.size() == 3);

    stow(0, "STOW 1 3", bob, items, 50);  // 60 > 50, shared limit
    CHECK(starts(last_reply, "403"));
    CHECK(global_weight == 30);
    CHECK(bob->manifest.empty());

    stow(0, "STOW 1 2", bob, items, 50);  // exactly full
    CHECK(global_weight == 50);

    stow(0, "STOW 9 1", alice, items, 50);
    CHECK(starts(last_reply, "404"));

    stow(0, "STOW 1 -1", alice, items, 50);
    CHECK(starts(last_reply, "400"));

    stow(0, "STOW 1 300000000", alice, items, 50);  // would overflow int
    CHECK(starts(last_reply, "403"));
    CHECK(global_weight == 50);
    CHECK(alice->manifest.size() == 3);

    jettison(0, "JETTISON 1 3", bob);     // bob only has 2
    CHECK(starts(last_reply, "403"));
    CHECK(bob->manifest.size() == 2);

    jettison(0, "JETTISON 1 2", alice);
    CHECK(starts(last_reply, "250"));
    CHECK(alice->manifest.size() == 1);
    CHECK(global_weight == 30);
    CHECK(global_mission_operations_count == 3);  // successes only

    manifest(0);
    CHECK(last_reply == "250 Manifest\nDrill\nDrill\nDrill\n");

    loading_status(0, 60);
    CHECK(last_reply == "250 [##########..........] 50% full\n");
    loading_status(0, 20);
    CHECK(starts(last_reply, "250 [ERROR]"));

    CHECK(can_stow(40, items[0], 50));
    CHECK(!can_stow(41, items[0], 50));
    CHECK(calculate_payload(alice->manifest) == 10);

    if (failures) {
            std::printf("loading: FAILED (%d failures)\n", failures);
            return 1;
        }

    std::printf("loading: PASSED (%d failures)\n", failures);
    return 0;
}