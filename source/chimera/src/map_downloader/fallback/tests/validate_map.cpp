// SPDX-License-Identifier: GPL-3.0-only
// Standalone developer CLI; not a runtime dependency or game launcher.
#include "../payload.hpp"
#include <iostream>
int main(int argc, char **argv) {
    if (argc != 3) {
        std::cerr << "Usage: validate-map <file> <internal-map-name>\n";
        return 2;
    }
    try {
        ChimeraFallback::validate_map(argv[1], argv[2]);
        std::cout << "PASS independent structural validation: " << argv[2] << " ("
                  << std::filesystem::file_size(argv[1]) << " bytes)\n";
        return 0;
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
