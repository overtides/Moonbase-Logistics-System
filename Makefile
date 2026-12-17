# Makefile
# Moonbase Logistics System
# Builds the multi-threaded TCP server and automated test client

CXX = g++
CXXFLAGS = -std=c++20 -Wall -g -pthread

# Target executable
TARGET = server

# Source files
SRCS = src/main.cpp src/logistics.cpp src/state.cpp src/protocol.cpp src/config.cpp

# Object files
OBJS = $(SRCS:.cpp=.o)

# Default target
all: $(TARGET) test_client

# Link the server executable
$(TARGET): $(OBJS)
	$(CXX) $(CXXFLAGS) -o $(TARGET) $(OBJS)

# Build the automated test client
test_client: test_client.cpp
	$(CXX) $(CXXFLAGS) -o test_client test_client.cpp

# Compile source files into object files
%.o: %.cpp src/logistics.h src/state.h src/protocol.cpp src/config.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

# Clean up build files
clean:
	rm -f $(TARGET) test_client $(OBJS)
	rm -rf test_client.dSYM

# Phony targets
.PHONY: all clean test_client
