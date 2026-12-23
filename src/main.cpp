#include <exception>
#include <iostream>
#include <string>
#include <vector>

#include "net/TcpSocket.h"
#include "ui/CommandLineInterface.h"

int main(int argc, char* argv[]) {
    if (argc > 3) {
        std::cerr << "Usage: ftpclient [host [port]]\n";
        return 2;
    }
    try {
        const net::WinsockSession winsock;
        ui::CommandLineInterface cli;
        cli.run(std::vector<std::string>(argv + 1, argv + argc));
    } catch (const std::exception& error) {
        std::cerr << "Error: " << error.what() << '\n';
        return 1;
    }
    return 0;
}
