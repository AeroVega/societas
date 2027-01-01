// Works out the sheet of worn country that the land is drawn with (WornLand, sim/core/src/sim/carved.cpp): a square
// that joins itself at its edges, raised slowly while streams cut into it and its slopes slip and creep.
// It is run by hand, when the sheet itself is to change:
//   g++ -O3 -march=native -std=c++17 tools/worn_land.cpp -o build/worn_land
//   build/worn_land build/worn_land.raw
//   python tools/worn_land_pack.py build/worn_land.raw game/assets/terrain/worn_land.bin
// With these flags it makes the shipped sheet again bit for bit (g++ 16.1 on a Zen processor); with others the
// rounding differs, and so do some valleys.
// The raw file holds two squares of 32-bit floats: the height, then the area that drains through each place.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <queue>
#include <vector>

using Field = std::vector<float>;

namespace {

constexpr int kSeed = 3;
constexpr int kFirstSide = 256, kLastSide = 2048;  // coarse first, then twice as fine each time
constexpr float kSpanKm = 100.0f;                  // the width it is worked out at
constexpr float kCuts = 1.0f, kByArea = 0.50f;     // how fast a stream cuts: kCuts * area^kByArea * slope
constexpr float kCreep = 0.07f;                    // how fast crests round off
constexpr float kStands = 4.0f;                    // the steepest slope that does not slip
constexpr float kOutlets = 0.005f;                 // the share of the square, its lowest, that water leaves by
constexpr float kStep = 0.05f;

int side = 0;
constexpr int kDx[8] = {1, 1, 0, -1, -1, -1, 0, 1}, kDy[8] = {0, 1, 1, 1, 0, -1, -1, -1};

int at(int x, int y) { return ((y + side) % side) * side + ((x + side) % side); }
float way(int k) { return (k & 1) ? 1.41421f : 1.0f; }

uint32_t mix(uint32_t x) {
    x ^= x >> 16;
    x *= 0x7feb352d;
    x ^= x >> 15;
    x *= 0x846ca68b;
    x ^= x >> 16;
    return x;
}

float chance(int x, int y, int s) { return mix(x * 73856093u ^ y * 19349663u ^ s * 83492791u) / 4294967295.0f; }

// Smooth noise over the unit square, `cells` to a side, which joins itself.
float noise(float x, float y, int cells, int seed) {
    x *= cells;
    y *= cells;
    const int i = floor(x), j = floor(y);
    const float u = x - i, v = y - j;
    const auto corner = [&](int a, int b) {
        const float turn = 6.2831853f * chance(((i + a) % cells + cells) % cells, ((j + b) % cells + cells) % cells, seed);
        return std::cos(turn) * (u - a) + std::sin(turn) * (v - b);
    };
    const float s = u * u * u * (u * (u * 6 - 15) + 10), t = v * v * v * (v * (v * 6 - 15) + 10);
    return 1.5f * ((corner(0, 0) * (1 - s) + corner(1, 0) * s) * (1 - t) + (corner(0, 1) * (1 - s) + corner(1, 1) * s) * t);
}

float octaves(float x, float y, int cells, int count, int seed) {
    float share = 1, sum = 0;
    for (int k = 0; k < count; ++k) {
        sum += share * noise(x, y, cells, seed + k);
        cells *= 2;
        share *= .5;
    }
    return sum;
}

// One step of rain: every place drains to a lower neighbour (hollows are filled to their brim for this), and the
// streams cut by what they carry. `area` is what drains through each place.
void rain(Field &h, const Field &rises, const std::vector<char> &outlet, float cell_km, Field &area) {
    const int n = side * side;
    std::vector<int> to(n, -1), order;
    order.reserve(n);
    Field brim(h);
    std::vector<char> seen(n, 0);
    using Place = std::pair<float, int>;
    std::priority_queue<Place, std::vector<Place>, std::greater<Place>> open;
    for (int i = 0; i < n; ++i) {
        if (!outlet[i]) continue;
        open.push({h[i], i});
        seen[i] = 1;
        to[i] = i;
    }
    while (!open.empty()) {
        const auto [z, i] = open.top();
        open.pop();
        order.push_back(i);
        for (int k = 0; k < 8; ++k) {
            const int j = at(i % side + kDx[k], i / side + kDy[k]);
            if (seen[j]) continue;
            seen[j] = 1;
            to[j] = i;
            brim[j] = std::max(h[j], z + 1e-4f);
            open.push({brim[j], j});
        }
    }
    // (the steepest way down, with some chance in it, or streams would run along the lattice)
    Field far(n, cell_km);
    for (int i = 0; i < n; ++i) {
        if (outlet[i]) continue;
        float best = 0, best_way = 1;
        int below = -1;
        for (int k = 0; k < 8; ++k) {
            const int j = at(i % side + kDx[k], i / side + kDy[k]);
            float s = (brim[i] - brim[j]) / way(k);
            if (s <= 0) continue;
            s *= 0.72f + 0.56f * chance(i, k, 77);
            if (s > best) {
                best = s;
                below = j;
                best_way = way(k);
            }
        }
        if (below >= 0) {
            to[i] = below;
            far[i] = cell_km * best_way;
        } else {
            const int ax = std::abs(to[i] % side - i % side), ay = std::abs(to[i] / side - i / side);
            far[i] = cell_km * ((ax && ay) ? 1.41421f : 1);
        }
    }
    area.assign(n, cell_km * cell_km);
    for (int k = n - 1; k >= 0; --k)
        if (to[order[k]] != order[k]) area[to[order[k]]] += area[order[k]];
    for (const int i : order) {
        if (to[i] == i) continue;
        const float cut = kCuts * kStep * std::pow(area[i], kByArea) / far[i], floor_m = h[to[i]];
        float z = h[i] + rises[i] * kStep;
        if (z > floor_m) z = (z + cut * floor_m) / (1 + cut);
        h[i] = z;
    }
}

void creep(Field &h, float rate, const std::vector<char> &outlet) {
    const Field was(h);
    for (int y = 0; y < side; ++y)
        for (int x = 0; x < side; ++x) {
            const int i = y * side + x;
            if (!outlet[i]) h[i] = was[i] + rate * (was[at(x + 1, y)] + was[at(x - 1, y)] + was[at(x, y + 1)] + was[at(x, y - 1)] - 4 * was[i]);
        }
}

void slip(Field &h, float most) {
    Field moved(h.size(), 0);
    for (int y = 0; y < side; ++y)
        for (int x = 0; x < side; ++x) {
            const int i = y * side + x;
            for (int k = 0; k < 8; ++k) {
                const int j = at(x + kDx[k], y + kDy[k]);
                const float over = h[i] - h[j] - most * way(k);
                if (over <= 0) continue;
                moved[i] -= .1f * over;
                moved[j] += .1f * over;
            }
        }
    for (size_t i = 0; i < h.size(); ++i) h[i] += moved[i];
}

Field twice_as_fine(const Field &a, int n) {
    Field out(4 * n * n);
    const auto g = [&](int x, int y) { return a[((y + n) % n) * n + (x + n) % n]; };
    for (int y = 0; y < 2 * n; ++y)
        for (int x = 0; x < 2 * n; ++x) {
            const float fx = x * .5f - .25f, fy = y * .5f - .25f;
            const int i = floor(fx), j = floor(fy);
            const float u = fx - i, v = fy - j;
            out[y * 2 * n + x] = (g(i, j) * (1 - u) + g(i + 1, j) * u) * (1 - v) + (g(i, j + 1) * (1 - u) + g(i + 1, j + 1) * u) * v;
        }
    return out;
}

}  // namespace

int main(int argc, char **argv) {
    if (argc != 2) {
        fprintf(stderr, "worn_land <raw file to write>\n");
        return 2;
    }
    Field h, area;
    for (side = kFirstSide;; side *= 2) {
        const int n = side * side;
        const float cell_km = kSpanKm / side;
        // Where the ground is raised most, and the low places the water leaves by.
        Field rises(n), low(n);
        std::vector<char> outlet(n, 0);
        for (int y = 0; y < side; ++y)
            for (int x = 0; x < side; ++x) {
                const float u = (x + .5f) / side, v = (y + .5f) / side;
                const float bent_u = u + .035f * octaves(u, v, 4, 4, kSeed + 90), bent_v = v + .035f * octaves(u, v, 4, 4, kSeed + 190);
                low[y * side + x] = octaves(bent_u, bent_v, 3, 6, kSeed);
                rises[y * side + x] = std::exp(1.7f * octaves(bent_u, bent_v, 3, 4, kSeed + 300));
            }
        Field sorted(low);
        const size_t k = size_t(kOutlets * n);
        std::nth_element(sorted.begin(), sorted.begin() + k, sorted.end());
        const float cut = sorted[k];
        for (int i = 0; i < n; ++i) {
            outlet[i] = low[i] < cut;
            rises[i] *= std::min(1.f, (low[i] - cut) * 2.f + .06f);
        }
        if (h.empty()) {
            h.assign(n, 0);
            for (int i = 0; i < n; ++i) h[i] = outlet[i] ? 0 : .05f * (low[i] - cut) + .01f * chance(i, 1, 5);
        } else {
            for (int i = 0; i < n; ++i) {
                if (outlet[i]) h[i] = 0;
                else h[i] += .004f * chance(i, 3, 9) * cell_km;
            }
        }
        const int steps = side == 256 ? 220 : side == 512 ? 70 : side == 1024 ? 40 : 24;
        for (int t = 0; t < steps; ++t) {
            rain(h, rises, outlet, cell_km, area);
            creep(h, std::min(.2f, kCreep * kStep / (cell_km * cell_km)), outlet);
            slip(h, kStands * cell_km);
        }
        if (side == kLastSide) break;
        h = twice_as_fine(h, side);
    }
    FILE *f = fopen(argv[1], "wb");
    if (!f) {
        fprintf(stderr, "cannot write %s\n", argv[1]);
        return 1;
    }
    fwrite(h.data(), 4, h.size(), f);
    fwrite(area.data(), 4, area.size(), f);
    return fclose(f) ? 1 : 0;
}
