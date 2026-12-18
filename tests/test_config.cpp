/* test_config.cpp
   Unit tests for config.cpp.
*/

#include "../src/config.h"

#include <cstdio>
#include <fstream>
#include <sys/wait.h>
#include <unistd.h>
#include <string>

static int failures = 0;

#define CHECK(cond) do { \
    if (!(cond)) { \
        ++failures; \
        std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
    } \
} while (0)

// parse_config calls exit(1) on bad input, so run it in a child process.
static int exit_code(const std::string &text) {
    std::ofstream("test.conf") << text;
    std::fflush(stdout);

    pid_t pid = fork();

    if (pid == 0) {
        freopen("/dev/null", "w", stderr);
        parse_config("test.conf");
        _exit(0);
    }

    int status = 0;
    waitpid(pid, &status, 0);

    if (WIFEXITED(status)) {
        return WEXITSTATUS(status);
    }

    return -1;
}

int main() {
    CHECK(exit_code("PORT=8080\nDB_FILE=items.db\n") == 0);

    ServerConfig config = parse_config("test.conf");
    CHECK(config.port == "8080");
    CHECK(config.db == "items.db");

    for (const char *bad : {
        "PORT=0\nDB_FILE=a\n",
        "PORT=65536\nDB_FILE=a\n",
        "PORT=80x\nDB_FILE=a\n",
        "PORT=80\nDB_FILE=\n",
        "PORT=80\n",
        "DB_FILE=a\n"
    }) {
        CHECK(exit_code(bad) == 1);
    }

    std::remove("test.conf");

    if (failures) {
        std::printf("config: FAILED (%d failures)\n", failures);
        return 1;
    }

    std::printf("config: PASSED (%d failures)\n", failures);
    return 0;
}