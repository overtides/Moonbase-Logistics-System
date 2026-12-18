/* test_session.cpp
   E2E Test: runs handle_client end to end over a socketpair, using the real send_msg.
*/

#include "../src/state.h"
#include "../src/session.h"

#include <vector>
#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>
#include <cstdio>
#include <string>

static int failures = 0;

#define CHECK(cond) do { if (!(cond)) { ++failures; \
    std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)

void handle_client(int client_fd, struct sockaddr_storage their_addr, std::vector<Item> &items, int capacity);

// Send all input, run the session, and return everything the server wrote.
static std::string run(const std::string &input) {
    int fds[2];
    if (socketpair(AF_UNIX, SOCK_STREAM, 0, fds) != 0) return "";
    CHECK(write(fds[1], input.data(), input.size()) == static_cast<ssize_t>(input.size()));
    shutdown(fds[1], SHUT_WR);

    struct sockaddr_storage addr = {};
    addr.ss_family = AF_INET;
    std::vector<Item> items = {{1, "Drill", 10, "Tools"}};
    handle_client(fds[0], addr, items, 100);
    close(fds[0]);

    std::string output;
    char buffer[512];
    ssize_t n;
    while ((n = read(fds[1], buffer, sizeof buffer)) > 0) output.append(buffer, n);
    close(fds[1]);
    return output;
}

static bool has(const std::string &text, const std::string &part) {
    return text.find(part) != std::string::npos;
}

int main() {
    std::string out = run("exit\n");
    CHECK(has(out, "200 BYE"));
    CHECK(!has(out, "WELCOME"));

    out = run("hello\nlogin Alice\r\nCATALOG\nhelp\nblueprint\ncatalog\nspecs x\nnope\n"
              "loading\nstow 1 2\npersonnel\nclaim 3\nclaim x\nexit\nstatus\n");
    CHECK(has(out, "400 BAD REQUEST Invalid username format"));
    CHECK(has(out, "200 WELCOME Alice"));
    CHECK(has(out, "503 Bad sequence"));
    CHECK(has(out, "LOGIN: Initiates connection"));
    CHECK(has(out, "210 Switched to BLUEPRINT Mode"));
    CHECK(has(out, "Name: Drill"));
    CHECK(has(out, "400 BAD REQUEST Invalid item ID"));
    CHECK(has(out, "220 Switched to LOADING Mode"));
    CHECK(has(out, "250 Items Stowed"));
    CHECK(has(out, "230 Switched to PERSONNEL Mode"));
    CHECK(has(out, "250 Bunk #3"));
    CHECK(has(out, "404 INVALID"));
    CHECK(has(out, "200 BYE"));
    CHECK(!has(out, "250 User Information"));  // nothing runs after EXIT

    out = run(std::string(2000, 'a') + "\n");  // oversized command drops the client
    CHECK(!has(out, "400"));
    
    if (failures) {
        std::printf("blueprint: FAILED (%d failures)\n", failures);
        return 1;
    }

    std::printf("blueprint: PASSED (%d failures)\n", failures);
    return 0;
}
