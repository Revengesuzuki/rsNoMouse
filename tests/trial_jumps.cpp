#include "../src/order.h"
#include "../src/walk.h"
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
using namespace nomouse;
int main(int n, char** a) {
    int moved = 0, seen = 0, other = 0, walks = 0, with = 0, jumps = 0;
    std::vector<std::string> files;
    for (int i = 1; i < n; i++) if (std::filesystem::is_directory(a[i])) for (auto& e : std::filesystem::directory_iterator(a[i])) { if (e.path().extension() == ".json") files.push_back(e.path().string()); } else files.push_back(a[i]);
    for (const std::string& name : files) {
        std::ifstream f(name, std::ios::binary); std::string s((std::istreambuf_iterator<char>(f)), {});
        Recording r; try { r = readRecording(s); } catch (const std::exception& e) { std::printf("%s: %s\n", name.c_str(), e.what()); continue; }
        Walk w = follow(r);
        if (w.forward.end != End::Round) { std::printf("%s: no round\n", name.c_str()); continue; }
        std::vector<int> round = tabRound(r, w);
        walks++;
        auto j = findJumps(r, round);
        // One stop after the other goes to the end of the order, as if somebody had added it later.
        if (j.empty()) for (size_t k = 1; k + 1 < round.size(); k++) {
            std::vector<int> late = round;
            late.erase(late.begin() + long(k));
            late.push_back(round[k]);
            const auto found = findJumps(r, late);
            moved++;
            seen += found.size() == 1 && found[0].passed == std::vector<int>{round[k]};
            other += !found.empty() && !(found.size() == 1 && found[0].passed == std::vector<int>{round[k]});
        }
        with += !j.empty(); jumps += int(j.size());
        for (const Jump& k : j) { std::printf("%s (%d stops):", name.c_str(), int(round.size())); auto p = [&](int e) { const Element& x = r.elements[size_t(e)]; std::printf(" %s %s [%d,%d %dx%d]", std::string(typeName(x.type)).c_str(), x.name.c_str(), x.rect.x, x.rect.y, x.rect.w, x.rect.h); }; if (k.group >= 0) { std::printf(k.guest ? " guest in" : " torn"); p(k.group); } else { p(k.from); std::printf(" ->"); p(k.to); } std::printf("  past"); for (int e : k.passed) p(e); std::puts(""); }
    }
    std::printf("%d walks, %d with jumps, %d jumps, moved to the end %d, found alone %d, something else %d\n", walks, with, jumps, moved, seen, other);
}
