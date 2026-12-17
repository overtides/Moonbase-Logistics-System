
# Makefile
# Moonbase Logistics System
# Builds the multi-threaded TCP server and automated test client

CXX = clang++
CXXFLAGS = -std=c++20 -Wall -g -pthread

# Target executable
TARGET = server

# Source and object files
SOURCES = $(wildcard src/*.cpp)
OBJS = $(SOURCES:.cpp=.o)

# Default target
all: $(TARGET) test_client

# Link the server executable
$(TARGET): $(OBJS)
	$(CXX) $(CXXFLAGS) -o $(TARGET) $(OBJS)

# Build the automated test client
test_client: test_client.cpp
	$(CXX) $(CXXFLAGS) -o test_client test_client.cpp

# Compile source files into object files
%.o: %.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

# Clean up build files
clean:
	rm -f $(TARGET) test_client $(OBJS)
	rm -rf test_client.dSYM

# Phony targets
.PHONY: all clean test_client