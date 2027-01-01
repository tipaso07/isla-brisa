#undef NDEBUG
#include <cassert>
#include <cstdio>

#include "isla/code.hpp"
#include "isla/game.hpp"

using namespace isla;

int main() {
    std::vector<Profile> in = {{"Ana María", {1, 2, 3, 4}, Gender::Female, 3},
                                     {"Beto", {8, 7, 6, 5}, Gender::Male, 0, 19}};
    in[0].birthDate = 20000229;
    const std::string code = encodeProfiles(in);
    std::vector<Profile> out;
    assert(decodeProfiles(code, out) && out.size() == 2 && out[0].name == "Ana María");
    assert(out[0].birthDate == 20000229 && out[1].birthDate == 0);
    assert(out[1].personality.energy == 8 && out[0].openTo == 3 && out[1].look == 19);
    assert(decodeProfiles("  " + code.substr(0, code.size() - 1) + "\n", out));
    std::string bad = code;
    bad[bad.size() - 2] ^= 1;
    assert(!decodeProfiles(bad, out));
    assert(!decodeProfiles(code.substr(0, code.size() - 3), out));
    assert(!decodeProfiles("hola", out) && !decodeProfiles("IB2:", out));

    Game g(5);
    for (const Profile& p : in) g.addCharacter(p);
    assert(g.invent("Arroz con pollo", 0, 8) == kFoodCount);
    assert(g.invent("", 0, 1) == -1 && g.invent("x", 2, 2) == -1);
    assert(g.feed(0, kFoodCount) && !g.feed(0, kFoodCount + 1));
    assert(g.travel(0) && !g.travel(0) && !g.feed(0, 0));
    assert(g.town().character(0).away > 0);

    Game copy(1);
    assert(copy.load(g.save()) && copy.save() == g.save());
    assert(copy.town().recipes().size() == 1 && copy.town().character(0).away > 0);

    for (int i = 0; i < 9 * kTicksPerHour; ++i) g.tick();
    assert(g.town().character(0).away == 0);
    std::puts("All tests passed");
}
