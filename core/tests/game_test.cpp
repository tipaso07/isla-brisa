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
    CHECK(g.map().objects().size() == 11);
    for (const char* n : {"Uno", "Dos con espacio", "Tres:3"}) CHECK(g.addCharacter({n}) >= 0);

    CHECK(g.editCharacter(1, "Nueva", 7));
    CHECK(g.town().character(1).profile.name == "Nueva" && g.town().character(1).profile.look == 7);
    CHECK(g.editCharacter(1, "Dos con espacio", 7));
    CHECK(!g.editCharacter(1, "", 7) && !g.editCharacter(3, "X", 0) && !g.editCharacter(0, "X", 99));
    CHECK(g.home(0) != g.home(1) && g.home(1) != g.home(2) && g.home(0) != g.home(2));
    CHECK(g.map().width() == 24 && g.map().height() == 16);
    for (const Point door : {Point{5,6}, Point{12,6}, Point{19,6}, Point{4,13}, Point{13,12}}) {
        std::vector<Point> route;
        CHECK(g.map().findPath({5,6},door,route));
    }
    CHECK(g.map().tile({0,0}) == Tile::Water);
    CHECK(g.erase({13,9}) == Result::Locked);
    int visits = 0;
    for (int i = 0; i < 20000; ++i) {
        g.tick();
        for (int c = 0; c < 3; ++c) {
            const Actor& a = g.actor(c);
            CHECK(a.inside != kNoObject || g.map().walkable(a.pos));
            // Nobody stays in someone else's house without its owner.
            for (int o = 0; o < 3; ++o) {
                if (o != c && a.inside == g.home(o)) {
                    CHECK(g.actor(o).inside == a.inside);
                    ++visits;
                }
            }
        }
    }
    CHECK(g.map().xp() > 0);
    CHECK(visits > 0);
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
