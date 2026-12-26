#include <cstdint>
#include <fstream>
#include <cmath>
// Render the three slanted bars used in the title at actual Windows icon sizes.
int main() {
    std::ofstream f("slate.ico", std::ios::binary);
    auto word = [&](uint16_t n) { f.write((char *)&n, 2); };
    auto dword = [&](uint32_t n) { f.write((char *)&n, 4); };
    int sizes[] = {16, 24, 32, 48, 64, 128, 256};
    word(0);
    word(1);
    word(7);
    unsigned offset = 6 + 16 * 7;
    for (int n : sizes) {
        f.put(char(n));
        f.put(char(n));
        word(0);
        word(1);
        word(32);
        unsigned len = 40 + n * n * 4 + ((n + 31) / 32) * 4 * n;
        dword(len);
        dword(offset);
        offset += len;
    }
    for (int n : sizes) {
        dword(40);
        dword(n);
        dword(2 * n);
        word(1);
        word(32);
        for (int i = 0; i < 6; i++)
            dword(0);
        for (int y = n - 1; y >= 0; --y)
            for (int x = 0; x < n; x++) {
                int a = 0, light = 0;
                for (int j = 0; j < 8; j++)
                    for (int i = 0; i < 8; i++) {
                        double u = (x + (i + .5) / 8) / n, v = (y + (j + .5) / 8) / n;
                        double dx = std::max(0., std::abs(u - .5) - .27),
                               dy = std::max(0., std::abs(v - .5) - .27);
                        if (dx * dx + dy * dy > .225 * .225)
                            continue;
                        a++;
                        double z = u + (v - .5) * .35;
                        if (v > .255 && v < .745 &&
                            (std::abs(z - .3) < .068 || std::abs(z - .5) < .068 || std::abs(z - .7) < .068))
                            light++;
                    }
                for (int c : {189, 229, 129})
                    f.put(char(a ? 17 + (c - 17) * light / a : 0));
                f.put(char(255 * a / 64));
            }
        for (int i = 0; i < (n + 31) / 32 * 4 * n; i++)
            f.put(0);
    }
}
