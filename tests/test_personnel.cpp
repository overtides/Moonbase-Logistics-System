#include "../src/state.h"
#include "../src/personnel.h"

#include <memory>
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
    Username *alice = add_user("alice");
    Username *bob = add_user("bob");

    personnel_status_command(0, alice);
    CHECK(last_reply == "250 User Information\nAgent: alice | Bunk: Unclaimed\n");

    claim_command(0, alice, 0);
    CHECK(starts(last_reply, "404"));
    claim_command(0, alice, 7);
    CHECK(last_reply == "250 Bunk #7\n");
    claim_command(0, alice, 7);
    CHECK(last_reply == "403 FORBIDDEN You already have this bunk\n");
    claim_command(0, bob, 7);
    CHECK(last_reply == "403 FORBIDDEN Bunk already taken\n");
    claim_command(0, alice, 8);   // moving frees bunk 7
    claim_command(0, bob, 7);
    CHECK(last_reply == "250 Bunk #7\n");

    kit_command(0, alice);
    CHECK(starts(last_reply, "304"));
    alice->manifest = {{1, "Drill", 10, "Tools"}, {2, "Rover", 60, "Vehicles"},
                       {1, "Drill", 10, "Tools"}};
    kit_command(0, alice);
    CHECK(last_reply == "250 Assigned Items\nDrill x2\nRover x1\n");

    if (failures) {
        std::printf("blueprint: FAILED (%d failures)\n", failures);
        return 1;
    }
    std::printf("blueprint: PASSED (%d failures)\n", failures);
    return 0;
}
