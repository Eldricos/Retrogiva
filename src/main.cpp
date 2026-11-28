// SPDX-License-Identifier: GPL-3.0-or-later
#include <iostream>
#include <string_view>

int main(int argc, char **argv) {
    if (argc == 2 && std::string_view(argv[1]) == "--version") {
        std::cout << "Retrogiva 0.1.0-dev\n";
        return 0;
    }
    if (argc != 1) {
        std::cerr << "Usage: retrogiva [--version]\n";
        return 2;
    }
    std::cout << "Retrogiva bootstrap: renderer not yet integrated.\n";
    return 0;
}
