# Compiler
CXX = g++

# Compiler flags
CXXFLAGS = -Wall

# OpenSSL and Crypto libraries
LIBS = -lssl -lcrypto

# Source files for each target
SERVER_SRCS = src/grep_server.cpp
CLIENT_SRCS = src/grep_client.cpp
NODE_SRCS = src/TCP_server.cpp src/TCP_client.cpp src/main_cli.cpp src/node.cpp src/UDP_sender.cpp src/file_system.cpp src/addr_util.cpp src/leader_server.cpp src/rainstorm_client.cpp src/rainstorm_server.cpp src/process.cpp

# Target executables
SERVER_TARGET = server
CLIENT_TARGET = client
NODE_TARGET = node

# Default target
all: $(SERVER_TARGET) $(CLIENT_TARGET) $(NODE_TARGET)

# Build the server
$(SERVER_TARGET): $(SERVER_SRCS)
	$(CXX) $(CXXFLAGS) -o $(SERVER_TARGET) $(SERVER_SRCS)

# Build the client
$(CLIENT_TARGET): $(CLIENT_SRCS)
	$(CXX) $(CXXFLAGS) -o $(CLIENT_TARGET) $(CLIENT_SRCS)

# Build the node
$(NODE_TARGET): $(NODE_SRCS)
	$(CXX) $(CXXFLAGS) -o $(NODE_TARGET) $(NODE_SRCS) $(LIBS)

# Clean up build artifacts
clean:
	rm -f $(SERVER_TARGET) $(CLIENT_TARGET) $(NODE_TARGET) *.log *.txt
