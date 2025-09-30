#include <exception>
#include <iostream>
#include <memory>
#include <stdio.h>
#include <array>
#include <sys/socket.h>
#include <sys/un.h>
#include <cstdio>
#include <unistd.h>
#include <stdexcept>
#include <string>
#include <cstdint>
#include <cstring>
#include <vector>

struct I3IpcHeader {
    char magic[6];
    uint32_t length;
    uint32_t type;
}__attribute__((packed));

constexpr uint32_t I3_IPC_MESSAGE_TYPE_GET_WORKSPACES = 1;

void sendGetWorkspaces(int sock) {
    I3IpcHeader hdr{};
    std::memcpy(hdr.magic, "i3-ipc", 6);
    hdr.length = 0; // no payload
    hdr.type = I3_IPC_MESSAGE_TYPE_GET_WORKSPACES;

    // Write header only
    if (write(sock, &hdr, sizeof(hdr)) != sizeof(hdr)) {
        perror("write");
        throw std::runtime_error("Failed to send IPC request");
    }
}

std::string readI3Response(int sock) {
    I3IpcHeader hdr{};

    // Read header
    ssize_t n = read(sock, &hdr, sizeof(hdr));
    if (n != sizeof(hdr)) {
        perror("read header");
        throw std::runtime_error("Failed to read IPC header");
    }

    if (std::memcmp(hdr.magic, "i3-ipc", 6) != 0) {
        throw std::runtime_error("Invalid IPC magic string");
    }

    // Read payload
    std::vector<char> buf(hdr.length + 1, '\0');
    n = read(sock, buf.data(), hdr.length);
    if (n != static_cast<ssize_t>(hdr.length)) {
        perror("read payload");
        throw std::runtime_error("Failed to read IPC payload");
    }

    return std::string(buf.data(), hdr.length);
}

// Runs the command to get the sway ipc path
std::string getSocketPath(){
    std::string command{"sway --get-socketpath"};
    std::string path{};
    std::array<char, 128> buffer{};

    std::unique_ptr<FILE, int(*)(FILE*)> pipe(popen(command.c_str(), "r"), pclose);

    while (fgets(buffer.data(), buffer.size(), pipe.get()) != nullptr) {
        path += buffer.data();
    }

    // Clean up new line so the socket doesn't get angry later
    if (path.back() == '\n') {
        path.pop_back();
    }

    return path;
}

int connnectUnixSocket(std::string path) {
    int sock = socket(AF_UNIX, SOCK_STREAM, 0);
    if (sock < 0) {
        perror("socket");
        throw std::runtime_error("Failed To Create Socket");
    }

    sockaddr_un addr{};
    addr.sun_family = AF_UNIX;

    if (path.size() >= sizeof(addr.sun_path)) {
        close(sock);
        throw std::runtime_error("Socket Path Too Long");
    }

    std::snprintf(addr.sun_path, sizeof(addr.sun_path), "%s", path.c_str());

    if (connect(sock, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
        perror("connect");
        close(sock);
        throw std::runtime_error("Failed to connect to socket");
    }

    return sock;
}

int main() {
    // Get the socket path
    try {
        std::string socketPath = getSocketPath();

        int sock = connnectUnixSocket(socketPath);
        std::cout << "Connected at: " << socketPath << std::endl;

        sendGetWorkspaces(sock);
        std::string response = readI3Response(sock);

        std::cout << "Response from i3:\n" << response << std::endl;        

        close(sock);
    } catch (const std::exception e) {
        std::cerr << "Error: " << e.what() << std::endl;
    }
}
