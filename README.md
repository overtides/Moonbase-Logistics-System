# Moonbase Logistics System

[![Build and Test](https://github.com/overtides/Moonbase-Logistics-System/actions/workflows/build-and-test.yml/badge.svg)](https://github.com/overtides/Moonbase-Logistics-System/actions/workflows/build-and-test.yml)
[![Build and Publish Docker Image](https://github.com/overtides/Moonbase-Logistics-System/actions/workflows/publish.yml/badge.svg)](https://github.com/overtides/Moonbase-Logistics-System/actions/workflows/publish.yml)

A multithreaded TCP server written in C++20 that simulates logistics operations aboard a lunar mission. The system supports user login, equipment catalog searches, payload management, and crew bunk assignments through a text-based command interface.

## Features

- **Multithreaded TCP Server:** Handles multiple client connections concurrently using independent client threads.
- **Connection Management:** Supports up to 64 simultaneous client connections and rejects additional connections with a `503 SERVER BUSY` response.
- **Cross-Platform Support:** Supports Linux and macOS with platform-specific socket handling.
- **User Login:** Username-based identification intended for simulation purposes, not security.
- **Blueprint Mode:** Browse equipment, retrieve item specifications, and view mission operations status.
- **Loading Mode:** Stow and jettison equipment, view the shared cargo manifest, and monitor payload capacity.
- **Personnel Mode:** Claim crew bunks, view assigned equipment, and check personnel status.
- **TCP Message Framing:** Handles partial TCP reads and multiple newline-delimited commands received together.
- **Shared State Management:** Uses mutexes to protect shared payload information, user accounts, bunk assignments, and mission operation counts.
- **Automated Testing:** Includes unit tests, session-level end-to-end tests, and TCP integration tests.
- **Docker Support:** Provides a multi-stage Docker build for running the server.
- **GitHub Actions:** Automatically builds and tests the project on Linux and macOS.

## Project Structure

```text
Moonbase-Logistics-System/
│
├── src/
│   ├── main.cpp             # Server initialization, socket setup, accept loop, shutdown
│   ├── session.cpp          # Client sessions, login, command dispatch, socket messaging
│   ├── session.h
│   ├── protocol.cpp         # Client command parsing and input validation
│   ├── protocol.h
│   ├── state.cpp            # Shared server state and global variables
│   ├── state.h
│   ├── config.cpp           # Server configuration parsing and validation
│   ├── config.h
│   ├── logistics.cpp        # Database loading, item lookup, searches
│   ├── logistics.h
│   ├── blueprint.cpp        # Blueprint mode commands
│   ├── blueprint.h
│   ├── loading.cpp          # Loading mode commands and payload management
│   ├── loading.h
│   ├── personnel.cpp        # Personnel mode and bunk assignments
│   └── personnel.h
│
├── tests/
│   ├── test_blueprint.cpp   # Blueprint unit tests
│   ├── test_config.cpp      # Configuration unit tests
│   ├── test_loading.cpp     # Loading unit tests
│   ├── test_logistics.cpp   # Logistics unit tests
│   ├── test_personnel.cpp   # Personnel unit tests
│   ├── test_protocol.cpp    # Protocol unit tests
│   └── test_session.cpp     # Session end-to-end tests
│
├── docs/
│   ├── architecture-diagram.png
│   ├── sequence-diagram.png
│   └── class-diagram.png
│
├── .github/
│   └── workflows/
│       ├── build-and-test.yml
│       └── publish.yml
│
├── Dockerfile
├── Makefile
├── server.conf
├── items.db
├── test_client.cpp         # Integration tests
├── .dockerignore
└── .gitignore
```

### Source Module Responsibilities

| Module | Responsibility |
|---|---|
| `main.cpp` | Initializes the server, loads configuration and equipment data, accepts connections, and handles shutdown. |
| `session.cpp` | Manages client connections, authentication, command dispatch, and communication with clients. |
| `protocol.cpp` | Parses and validates login information, command arguments, item IDs, and quantities. |
| `state.cpp` | Defines shared server state, user accounts, and synchronization primitives. |
| `config.cpp` | Reads and validates the server configuration file. |
| `logistics.cpp` | Loads and validates equipment data, searches the catalog, and retrieves items. |
| `blueprint.cpp` | Implements equipment catalog, specifications, and mission operations commands. |
| `loading.cpp` | Implements STOW, JETTISON, MANIFEST, and payload status commands. |
| `personnel.cpp` | Implements crew bunk assignments, equipment information, and personnel status. |

## Architecture & UML Diagrams

The system is organized into separate modules that divide server initialization, client session handling, command parsing, shared state, and logistics operations.

### System Architecture

The architecture diagram shows how incoming client connections flow through the server and how the operational modules interact with shared state and equipment data.

```mermaid
flowchart TD
    Client["TCP Clients<br/>Terminal / test_client.cpp"]
    Main["main.cpp<br/>Server Initialization<br/>Socket Listener / Accept Loop"]
    Config["config.cpp<br/>Configuration Parsing"]
    Database["items.db<br/>Equipment Data and Capacity"]
    Session["session.cpp<br/>Client Sessions / Login<br/>Command Dispatch / send_msg()"]
    Protocol["protocol.cpp<br/>Command Parsing and Validation"]
    Blueprint["blueprint.cpp<br/>Blueprint Commands"]
    Loading["loading.cpp<br/>Payload Management"]
    Personnel["personnel.cpp<br/>Bunk Assignments"]
    Logistics["logistics.cpp<br/>Database Loading / Item Lookup"]
    State["state.cpp<br/>Shared State and Mutexes"]

    Client -->|TCP Connection| Main
    Main --> Config
    Main --> Logistics
    Config -->|Port and DB filename| Main
    Database --> Logistics
    Main -->|Accepted Client| Session

    Session --> Protocol
    Session --> Blueprint
    Session --> Loading
    Session --> Personnel

    Blueprint --> Logistics
    Loading --> Logistics
    Blueprint --> State
    Loading --> State
    Personnel --> State
    Session --> State
```

### Sequence Diagram

The sequence diagram illustrates a typical client interaction, from connection and authentication through a successful equipment loading operation and session termination.

```mermaid
sequenceDiagram
    participant C as Client
    participant M as main.cpp
    participant S as session.cpp
    participant P as protocol.cpp
    participant L as logistics.cpp
    participant ST as state.cpp
    participant LO as loading.cpp

    C->>M: TCP connection
    M->>S: Start client_thread()
    S->>C: Welcome message

    C->>S: LOGIN Alice
    S->>P: parse_login()
    P-->>S: Valid username
    S->>ST: Find or create user
    ST-->>S: Username pointer
    S->>C: 200 WELCOME Alice

    C->>S: LOADING
    S->>C: 220 Switched to LOADING Mode

    C->>S: STOW 111 2
    S->>LO: stow()
    LO->>P: parse_item_quantity()
    P-->>LO: Item ID and quantity
    LO->>L: get_item_by_id()
    L-->>LO: Equipment item
    LO->>ST: Update user manifest and shared weight
    ST-->>LO: Updated state
    LO->>C: 250 Items Stowed

    C->>S: EXIT
    S->>C: 200 BYE
    S->>M: Finish client connection
```

### Class Diagram

The project primarily uses modular functions and shared data structures rather than a class-based object hierarchy. The following diagram represents the actual structures used by the implementation.

```mermaid
classDiagram
    class Item {
        +int id
        +string name
        +int weight
        +string category
    }

    class Username {
        +string user
        +int bunk_id
        +vector~Item~ manifest
        +mutex manifest_mutex
    }

    class ServerConfig {
        +string port
        +string db
    }

    class Session {
        +int client_fd
        +vector~Item~ items
        +int capacity
        +Username* user
        +string mode
    }

    Username "1" --> "0..*" Item : manifest
    Session --> Username : current user
    Session --> Item : catalog reference
```

`Session` is an internal structure defined in `session.cpp`. `Item`, `Username`, and `ServerConfig` represent the project's actual data structures.

## Requirements

- C++20-compatible compiler
- Clang++ (used by the Makefile)
- GNU Make
- Linux or macOS

For Docker usage:
- Docker Desktop or Docker Engine

## Build

Build the server, integration test client, and unit test executables:

```bash
make
```

## Run

Start the server:

```bash
./server server.conf
```

The default configuration listens on port `3490`.

Connect using a separate terminal:

```bash
nc localhost 3490
```

Log in with a username:

```text
LOGIN Rachel
```

After a successful login, enter `HELP` to view the available commands.

## Configuration

The server reads its configuration from `server.conf`.

```text
PORT=3490
DB_FILE=items.db
```

- `PORT` specifies the TCP port used by the server.
- `DB_FILE` specifies the equipment database file.

## Equipment Database

The equipment database begins with a payload capacity declaration, followed by equipment records.

Example:

```text
capacity=500
111|Oxygen Tank|45|Life Support
112|Water Storage Unit|60|Life Support
113|Emergency Medical Kit|8|Medical
```

Each equipment record contains:

```text
ID|Name|Weight|Category
```

Invalid records are skipped during database loading.

## Connection Limit

The server supports up to **64 simultaneous client connections** by default.

When the maximum number of active connections is reached, additional clients receive:

```text
503 SERVER BUSY Too many connections. Try again later.
```

The maximum number of simultaneous client connections is controlled by `MAX_CLIENTS` in `src/main.cpp`.

## Operational Modes

### Blueprint Mode

Switch to Blueprint Mode:

```text
BLUEPRINT
```

| Command | Description |
|---|---|
| `CATALOG` | Display available equipment IDs, names, and categories. |
| `SPECS <id>` | Display specifications for an equipment item. |
| `STATUS` | Display the total number of successful STOW and JETTISON operations. |
| `HELP` | Display available Blueprint commands. |

### Loading Mode

Switch to Loading Mode:

```text
LOADING
```

| Command | Description |
|---|---|
| `STOW <id> <quantity>` | Add equipment to the payload. |
| `JETTISON <id> <quantity>` | Remove equipment from your manifest. |
| `MANIFEST` | Display the shared cargo manifest. |
| `STATUS` | Display payload capacity usage. |
| `HELP` | Display available Loading commands. |

### Personnel Mode

Switch to Personnel Mode:

```text
PERSONNEL
```

| Command | Description |
|---|---|
| `CLAIM <id>` | Claim an available crew bunk. |
| `KIT` | Display your assigned equipment. |
| `STATUS` | Display your personnel and bunk information. |
| `HELP` | Display available Personnel commands. |

Use `EXIT` to disconnect from the server.

## Example Session

A typical command sequence:

```text
LOGIN Rachel
BLUEPRINT
CATALOG
SPECS 111
LOADING
STOW 111 2
MANIFEST
STATUS
PERSONNEL
CLAIM 3
KIT
STATUS
EXIT
```

## Automated Testing

The project includes three types of automated testing.

### Unit Tests

Unit tests independently verify the functionality of individual modules.

| Test | Module |
|---|---|
| `test_blueprint.cpp` | Blueprint commands |
| `test_config.cpp` | Configuration parsing |
| `test_loading.cpp` | Loading commands and payload management |
| `test_logistics.cpp` | Equipment database loading, validation, and searches |
| `test_personnel.cpp` | Personnel commands and bunk assignments |
| `test_protocol.cpp` | Command parsing and input validation |

Run all unit tests:

```bash
make unit-tests
```

### Session End-to-End Tests

`tests/test_session.cpp` exercises the client session handling flow using a socket pair and the real `handle_client()` and `send_msg()` implementations.

Tests cover:

- Login and invalid username handling.
- Command processing and error responses.
- Operational mode switching.
- Blueprint, Loading, and Personnel commands.
- Logout and session termination.
- Oversized command handling.

Run the session E2E tests:

```bash
make e2e-tests
```

A separately running server is not required for these tests.

### TCP Integration Tests

The integration test client (`test_client.cpp`) connects to the running TCP server and tests actual client-server communication.

Tests cover:

- User login.
- Command responses and error handling.
- Operational mode switching.
- Equipment catalog and specifications.
- Payload stowing and jettisoning.
- Personnel bunk assignments.
- Concurrent client connections.
- Multiple commands received in a single TCP transmission.

Start the server in one terminal:

```bash
./server server.conf
```

Run the integration tests in another terminal:

```bash
make integration-tests
```

The integration test client connects to `127.0.0.1:3490`.

### Run Unit and E2E Tests Together

```bash
make test
```

This runs unit tests and session E2E tests. Integration tests are a separate target because they require a running server.

## GitHub Actions

The project uses GitHub Actions to build and test on Linux and macOS.

The workflow is located at:

```text
.github/workflows/build-and-test.yml
```

The workflow:

1. Checks out the repository.
2. Builds the server and test executables.
3. Runs unit tests.
4. Starts the server.
5. Waits for the server to become available.
6. Runs TCP integration tests.
7. Stops the server.

The build matrix uses separate `ubuntu-latest` and `macos-latest` runners with `fail-fast: false`.

## Docker

The project can also be built and run using Docker.

### Build the Docker Image

From the repository root:

```bash
docker build -t moonbase-logistics:local .
```

### Run the Container

```bash
docker run --rm -p 3490:3490 moonbase-logistics:local
```

### Connect to the Server

Open another terminal:

```bash
nc localhost 3490
```

Log in:

```text
LOGIN Rachel
```

### Stop the Container

Find the container ID:

```bash
docker ps
```

Stop the container:

```bash
docker stop --time 30 CONTAINER_ID
```

Docker sends `SIGTERM` and waits up to 30 seconds before forcibly stopping the container.

### Pull the Published Image

```bash
docker pull ghcr.io/overtides/moonbase-logistics-system:latest
```

### Run the Published Image

```bash
docker run --rm -p 3490:3490 \
    ghcr.io/overtides/moonbase-logistics-system:latest
```

### View Container Logs

```bash
docker logs CONTAINER_ID
```

## Shared State and Thread Safety

Each client connection runs in its own thread. The server maintains both shared state and per-user state.

| State | Scope | Behavior |
|---|---|---|
| Payload weight and capacity | Shared | All users' STOW operations count toward the same payload capacity. |
| `MANIFEST` | Shared view | Displays equipment stowed by all users. |
| Stowed items (`KIT`, `JETTISON`) | Per-user | Each user has an individual manifest and can only jettison their own items. |
| Crew bunks | Shared | Each bunk can belong to only one user at a time, and each user holds at most one bunk. |
| Mission operations count | Shared | Counts successful STOW and JETTISON operations from all users. |
| Equipment database | Shared, read-only | Loaded once during startup and used by all client sessions. |

Usernames are case-sensitive. Logging in again with the same username gives access to the same in-memory account, including its manifest and bunk assignment.

State is kept in memory and resets when the server restarts.

### Mutexes

| Mutex | Protects |
|---|---|
| `username_mutex` | Registered user accounts and bunk assignment access. |
| `bunk_mutex` | Crew bunk assignment updates. |
| `weight_mutex` | Shared payload weight and capacity updates. |
| `manifest_mutex` | Each user's equipment manifest. |
| `global_mission_operations_count_mutex` | The shared mission operations counter. |
| `clients_mutex` | The active client connection list. |

Mutexes protect shared state from concurrent access by client threads. The equipment database is read-only after startup.

## Cleanup

Remove generated executables, object files, and debug symbols:

```bash
make clean
```

## Author

Rachel Lutsky