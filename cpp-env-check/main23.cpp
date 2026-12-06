#include <bit>
#include <cstdint>
#include <format>
#include <iostream>
#include <string>
#include <vector>

int main() {
    constexpr std::uint32_t value = 0x12345678u;
    std::vector<std::string> items = {
        "GCC 16.2.0",
        "C++23 std::byteswap",
        std::format("byteswap(0x{:08X}) = 0x{:08X}", value, std::byteswap(value))
    };
    for (const auto& item : items) {
        std::cout << item << '\n';
    }
    return 0;
}
