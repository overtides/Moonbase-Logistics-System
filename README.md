# Moonbase Logistics System

[![Build and Test](https://github.com/overtides/Moonbase-Logistics-System/actions/workflows/build-and-test.yml/badge.svg)](https://github.com/overtides/Moonbase-Logistics-System/actions/workflows/build-and-test.yml)
[![Build and Publish Docker Image](https://github.com/overtides/Moonbase-Logistics-System/actions/workflows/publish.yml/badge.svg)](https://github.com/overtides/Moonbase-Logistics-System/actions/workflows/publish.yml)

A multithreaded TCP server written in C++20 that simulates logistics operations aboard a lunar mission. The system supports user login, equipment catalog searches, payload management, and crew bunk assignments through a text-based command interface.

## Features

- **Multithreaded TCP Server:** Handles multiple client connections concurrently, with a configurable-in-code maximum of 64 simultaneous connections.
- **Connection Limit:** Rejects additional connections with a `503 SERVER BUSY` response when the maximum number of active clients is reached.
- **Cross-Platform Support:** Supports Linux and macOS with platform-specific socket handling.
- **User Login:** Identity-based (username only) and intended for simulation purposes, not security.
- **Blueprint Mode:** Browse equipment categories, retrieve item specifications, and check mission operations status.
- **Loading Mode:** Stow and jettison equipment, view the cargo manifest, and monitor payload capacity.
- **Personnel Mode:** Claim crew bunks, view assigned personnel information, and check bunk status.
- **TCP Message Framing:** Handles partial TCP reads and multiple newline-delimited commands received together.
- **Automated Integration Tests:** Tests login, commands, mode switching, concurrent clients, and TCP message framing.
- **GitHub Actions:** Automatically builds and runs integration tests on Linux and macOS for pushes and pull requests.

## Project Structure

| File | Description |
|---|---|
| `server.cpp` | Multithreaded TCP server and command processing |
| `logistics.cpp` | Database loading, validation, catalog searches, and payload calculations |
| `logistics.h` | Shared data structures and helper function declarations |
| `items.db` | Equipment database and payload capacity configuration |
| `server.conf` | Server configuration, including port and database file |
| `test_client.cpp` | Automated TCP integration testing client |
| `Makefile` | Build and cleanup targets |

## Requirements

- C++20-compatible compiler
- GNU Make
- Linux or macOS

## Build

Build the server:

```bash
make
```

Build the automated test client:

```bash
make test_client
```

Alternatively, compile the server manually:

```bash
clang++ -std=c++20 -Wall -Wextra -pthread server.cpp logistics.cpp -o server
```

## Run

Start the server:

```bash
./server server.conf
```

The server listens on port `3490` by default.

Connect using a separate terminal:

```bash
nc localhost 3490
```

Log in with:

```text
LOGIN Rachel
```

After a successful login, enter `HELP` to view the available commands.

## Connection Limit

The server supports up to **64 simultaneous client connections** by default.

When the maximum number of active connections is reached, additional clients are rejected with:

```text
503 SERVER BUSY Too many connections. Try again later.
```

A connection slot becomes available when an existing client disconnects or times out.

The maximum number of simultaneous client connections is controlled by the `MAX_CLIENTS` constant in `server.cpp`.

## Docker

The project can also be built and run using Docker.

### Requirements

- Docker Desktop or Docker Engine

### Build the Docker image locally

From the repository root:

```bash
docker build -t moonbase-logistics:local .
```

### Run the container

```bash
docker run --rm -p 3490:3490 moonbase-logistics:local
```

The server listens on port `3490` inside the container.

### Connect to the server

Open another terminal:

```bash
nc localhost 3490
```

Log in using:

```text
LOGIN Rachel
```

### Stop the container

Open another terminal and run:

```bash
docker ps
```

Find the container ID, then stop it:

```bash
docker stop --time 30 CONTAINER_ID
```

Docker sends `SIGTERM` and waits up to 30 seconds before forcibly stopping the container.


### Pull the published image

Once a version has been published to GHCR, pull it using:

```bash
docker pull ghcr.io/overtides/moonbase-logistics-system:latest
```

### Run the published image

Run the following command from your terminal:

```bash
docker run --rm -p 3490:3490 \
    ghcr.io/overtides/moonbase-logistics-system:latest
```

### View container logs

```bash
docker logs CONTAINER_ID
```


## Example Session

A typical flow after connecting with `nc localhost 3490` (commands shown; the server replies to each one):

```text
LOGIN Rachel     # log in with a username
BLUEPRINT        # switch to Blueprint Mode
CATALOG          # list equipment categories
SPECS <id>       # view specs for an item
LOADING          # switch to Loading Mode
STOW <id>        # add the item to the payload
MANIFEST         # view the cargo manifest
STATUS           # check payload capacity usage
PERSONNEL        # switch to Personnel Mode
CLAIM <id>       # claim a crew bunk
EXIT             # disconnect
```

## Operational Modes

### Blueprint Mode

Switch to Blueprint Mode:

```text
BLUEPRINT
```

| Command | Description |
|---|---|
| `CATALOG` | Display available equipment categories |
| `SPECS <id>` | Display specifications for an equipment item |
| `STATUS` | Display the total number of successful STOW and JETTISON operations |
| `HELP` | Display available Blueprint commands |

### Loading Mode

Switch to Loading Mode:

```text
LOADING
```

| Command | Description |
|---|---|
| `STOW <id>` | Add an equipment item to the payload |
| `JETTISON <id>` | Remove an equipment item from the payload |
| `MANIFEST` | Display the current cargo manifest |
| `STATUS` | Display payload capacity usage |
| `HELP` | Display available Loading commands |

### Personnel Mode

Switch to Personnel Mode:

```text
PERSONNEL
```

| Command | Description |
|---|---|
| `CLAIM <id>` | Claim an available crew bunk |
| `KIT` | Display assigned personnel equipment |
| `STATUS` | Display personnel and bunk information |
| `HELP` | Display available Personnel commands |

Use `EXIT` to disconnect from the server.

## Automated Testing

The project includes a standalone integration test client.

Start the server in one terminal:

```bash
./server server.conf
```

Run the test client in another terminal:

```bash
./test_client
```

The test suite covers:

- User login
- Command responses and error handling
- Operational mode switching
- Equipment catalog and specifications
- Payload stowing and jettisoning
- Personnel bunk assignments
- Concurrent client connections
- Multiple commands received in a single TCP transmission

The current test suite contains 19 tests.

## GitHub Actions

The project uses GitHub Actions to build and test on both Linux and macOS.

The workflow is located at:

```text
.github/workflows/build-and-test.yml
```

The workflow runs on separate `ubuntu-latest` and `macos-latest` runners to verify cross-platform compatibility.

For each platform, the workflow:
1. Checks out the repository.
2. Builds the server and test client.
3. Starts the server.
4. Waits for the server to become available.
5. Runs the integration test suite.
6. Stops the server.

The build matrix uses `fail-fast: false`, allowing both platform jobs to finish even if one fails.

This helps catch platform-specific issues and ensures changes are tested across both environments.

## Design Considerations

- **Concurrency:** Client connections are handled independently so multiple users can interact with the server simultaneously.
- **Thread Safety:** All state shared between client threads is protected by mutexes. See [Shared State and Thread Safety](#shared-state-and-thread-safety).
- **TCP Stream Handling:** Incoming data is buffered until complete newline-delimited commands are available.
- **Data Management:** Equipment information is loaded from an external database file rather than hardcoded into command handlers.
- **Payload Validation:** Payload operations account for item weights and configured capacity.
- **Command Organization:** Commands are separated by operational mode to keep the interface organized.

## Shared State and Thread Safety

Each client connection runs in its own thread. Some state belongs to one user and some is shared by everyone connected.

### What is shared and what is per-user

| State | Scope | Behavior |
|---|---|---|
| Payload weight and capacity | Shared | One payload for the whole server. Every user's `STOW` counts toward the same capacity limit. |
| `MANIFEST` | Shared view | Lists items stowed by all users. |
| Stowed items (`KIT`, `JETTISON`) | Per-user | Each user has their own list. `KIT` shows only your items, and you can only `JETTISON` your own. An item can't be stowed twice by the same user. |
| Crew bunks | Shared, one per user | A bunk can belong to only one user at a time, and each user holds at most one. Claiming a new bunk replaces your current one. |
| Mission operations count | Shared | Counts successful `STOW` and `JETTISON` operations from all users (shown by `STATUS` in Blueprint Mode). |
| Equipment database | Shared, read-only | Loaded once at startup and never modified, so it needs no locking. |

Usernames are case-sensitive. Logging in again with the same name, including from a second connection, gives you the same account, with the same manifest and bunk. State is kept in memory only and resets when the server restarts.

### Mutexes

| Mutex | Protects |
|---|---|
| `username_mutex` | The list of registered users, and reads and writes of each user's bunk assignment |
| `bunk_mutex` | Bunk claims, so two clients can't claim the same bunk at once |
| `weight_mutex` | The shared payload weight, so the capacity check and the update happen together |
| `manifest_mutex` (one per user) | That user's list of stowed items |
| `global_mission_operations_count_mutex` | The shared mission operations counter |

Locks are always acquired in the same order (`bunk_mutex`, then `username_mutex`, then a user's `manifest_mutex`, then `weight_mutex`, then the operations count mutex), which prevents deadlocks between threads. `std::lock_guard` releases each lock automatically, including on early returns. Payload capacity checks run while the weight lock is held, so two simultaneous `STOW` commands can't together exceed capacity.

## Cleanup

Remove generated executables, object files, and debug symbols:

```bash
make clean
```

## Author

Rachel Lutsky