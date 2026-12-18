# Makefile
# Builds the multi-threaded TCP server and automated tests

CXX = clang++
CXXFLAGS = -std=c++20 -Wall -g -pthread

# Server
TARGET = server
SOURCES = $(wildcard src/*.cpp)
OBJS = $(SOURCES:.cpp=.o)

# Unit tests
TEST_SOURCES = $(filter-out tests/test_session.cpp,$(wildcard tests/*.cpp))
TEST_BINS = $(TEST_SOURCES:.cpp=)

# Exclude main.cpp and session.cpp from unit test linking.
TEST_OBJS = $(filter-out src/main.o src/session.o,$(OBJS))

# Default target
all: $(TARGET) test_client $(TEST_BINS)

# Build server
$(TARGET): $(OBJS)
	$(CXX) $(CXXFLAGS) -o $@ $^

# Build integration test client
test_client: test_client.cpp
	$(CXX) $(CXXFLAGS) -o $@ $<

tests/test_blueprint: tests/test_blueprint.cpp src/blueprint.o src/state.o src/logistics.o src/protocol.o
	$(CXX) $(CXXFLAGS) -o $@ $^

tests/test_config: tests/test_config.cpp src/config.o
	$(CXX) $(CXXFLAGS) -o $@ $^

tests/test_loading: tests/test_loading.cpp src/loading.o src/state.o src/logistics.o src/protocol.o
	$(CXX) $(CXXFLAGS) -o $@ $^

tests/test_logistics: tests/test_logistics.cpp src/logistics.o
	$(CXX) $(CXXFLAGS) -o $@ $^

tests/test_personnel: tests/test_personnel.cpp src/personnel.o src/state.o
	$(CXX) $(CXXFLAGS) -o $@ $^

tests/test_protocol: tests/test_protocol.cpp src/protocol.o
	$(CXX) $(CXXFLAGS) -o $@ $^

tests/test_session: tests/test_session.cpp $(filter-out src/main.o,$(OBJS))
	$(CXX) $(CXXFLAGS) -o $@ $^

# Run unit tests
unit-tests: $(TEST_BINS)
	@for test in $(TEST_BINS); do \
		echo "Running $$test"; \
		./$$test || exit 1; \
	done

# Run E2E tests
e2e-tests: tests/test_session
	./tests/test_session
	
# Run integration tests (server must be running)
integration-tests: test_client
	./test_client

# Run all tests
test: unit-tests e2e-tests

# Compile source files
%.o: %.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

# Clean build files
clean:
	rm -f $(TARGET) test_client $(OBJS) $(TEST_BINS)
	rm -rf test_client.dSYM tests/*.dSYM

.PHONY: all clean unit-tests integration-tests e2e-tests test