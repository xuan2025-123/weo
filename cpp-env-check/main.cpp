#include <iostream>
#include <string>
#include <vector>

int main() {
    std::vector<std::string> languages = {"C++11", "STL", "Dev-C++"};
    for (const auto& item : languages) {
        std::cout << item << std::endl;
    }
    return 0;
}
