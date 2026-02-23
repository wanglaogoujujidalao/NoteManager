#include <fstream>
#include <cstdint>

const uint64_t MAGIC = 0x12345678ABCDEF00ULL;

int main() {
    std::ofstream f("magic.bin", std::ios::binary);
    uint64_t val = MAGIC;
    f.write((char*)&val, 8);
    f.close();
    return 0;
}