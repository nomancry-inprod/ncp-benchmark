#include <iostream>
#include <string>

int main() {
    std::string s;
    s.reserve(160000);
    for (int i = 0; i < 20000; i++) {
        s += "abgdefgh";
    }
    const char *needles[4] = {"ghz", "ghx", "ghy", "ghw"};
    std::size_t hits = 0;
    for (int j = 0; j < 10000; j++) {
        if (s.find(needles[j & 3]) != std::string::npos) {
            hits++;
        }
    }
    std::cout << s.size() + hits << '\n';
    return 0;
}
