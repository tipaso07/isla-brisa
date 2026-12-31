#include <cstdio>

#include "isla/game.hpp"

using namespace isla;

static int failures = 0;
#define CHECK(cond)                                             \
    do {                                                        \
        if (!(cond)) {                                          \
            std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); \
            ++failures;                                         \
        }                                                       \
    } while (0)

int main() {
    Game g(3);
    CHECK(g.map().xp() == 0);
    CHECK(g.map().objects().size() == 4);
    for (const char* n : {"Uno", "Dos con espacio", "Tres:3"}) CHECK(g.addCharacter({n}) >= 0);

    for (int i = 0; i < 5000; ++i) {
        g.tick();
        for (int c = 0; c < 3; ++c) {
            const Actor& a = g.actor(c);
            CHECK(a.inside != kNoObject || g.map().walkable(a.pos));
        }
    }
    CHECK(g.map().xp() > 0);
    CHECK(g.town().bond(0, 1) != Bond::Strangers);

    const std::string data = g.save();
    Game other(99);
    CHECK(other.load(data));
    CHECK(other.save() == data);
    CHECK(other.town().character(1).profile.name == "Dos con espacio");

    Game untouched(5);
    const std::string before = untouched.save();
    CHECK(!untouched.load("basura"));
    CHECK(!untouched.load(data.substr(0, data.size() / 2)));
    CHECK(untouched.save() == before);

    std::printf(failures ? "%d failures\n" : "All tests passed\n", failures);
    return failures ? 1 : 0;
}
