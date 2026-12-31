#include <cstdio>
#include <vector>

#include "isla/map.hpp"

using namespace isla;

static int failures = 0;
#define CHECK(cond)                                             \
    do {                                                        \
        if (!(cond)) {                                          \
            std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); \
            ++failures;                                         \
        }                                                       \
    } while (0)

static void levels() {
    Map m;
    CHECK(m.level() == 1 && m.width() == 20 && m.height() == 15);
    CHECK(m.place({1, 1}, Kind::Cafe) == Result::Locked);
    CHECK(m.paint({1, 1}, Tile::Sand) == Result::Locked);
    m.addXp(-5);
    CHECK(m.xp() == 0);
    m.addXp(200);
    CHECK(m.level() == 2 && m.width() == 30);
    CHECK(m.place({25, 1}, Kind::Shop) == Result::Ok);
    m.addXp(1000);
    CHECK(m.level() == 3 && m.width() == 40 && m.height() == 30);
}

static void placement() {
    Map m;
    CHECK(m.place({2, 2}, Kind::House) == Result::Ok);
    CHECK(m.xp() == kBuildXp);
    CHECK(m.place({3, 3}, Kind::Tree) == Result::Occupied);
    CHECK(m.paint({2, 2}, Tile::Water) == Result::Occupied);
    CHECK(m.place({19, 0}, Kind::House) == Result::OutOfBounds);
    CHECK(m.place({5, 10}, Kind::House) == Result::WouldIsolate); // door off map
    CHECK(m.paint({10, 10}, Tile::Water) == Result::Ok);
    CHECK(m.place({10, 10}, Kind::Tree) == Result::OnWater);
    CHECK(m.place({7, 7}, Kind::Tree, {{{7, 7}}}) == Result::Occupied);
}

static void connectivity() {
    Map m;
    CHECK(m.place({2, 2}, Kind::House) == Result::Ok);
    const Point door = Map::door(m.objects()[0]);
    CHECK((door == Point{4, 7}));
    CHECK(m.place(door, Kind::Tree) == Result::WouldIsolate);
    CHECK(m.paint(door, Tile::Water) == Result::WouldIsolate);
    CHECK(m.tile(door) == Tile::Grass);

    // A character in the corner cannot be walled in.
    const std::vector<Actor> corner{{{0, 0}}};
    CHECK(m.paint({1, 0}, Tile::Water, corner) == Result::Ok);
    CHECK(m.paint({0, 1}, Tile::Water, corner) == Result::WouldIsolate);
}

static void paths() {
    Map m;
    std::vector<Point> route;
    CHECK(m.findPath({0, 0}, {3, 0}, route) && route.size() == 3);
    CHECK((route.back() == Point{3, 0}));
    CHECK(m.findPath({0, 0}, {0, 0}, route) && route.empty());
    for (int y = 0; y < m.height(); ++y) m.paint({5, y}, Tile::Water);
    CHECK(!m.findPath({0, 0}, {9, 0}, route));
}

static void xpCannotBeFarmed() {
    Map m;
    m.place({2, 2}, Kind::House);
    m.erase({2, 2});
    m.place({2, 2}, Kind::House);
    CHECK(m.xp() == kBuildXp);
    m.erase({2, 2});
    m.place({3, 2}, Kind::House); // shifted, overlaps the old footprint
    CHECK(m.xp() == kBuildXp);
    m.paint({8, 8}, Tile::Path);
    m.erase({8, 8});
    m.place({8, 8}, Kind::Tree); // painting a tile does not spend the cell
    CHECK(m.xp() == 2 * kBuildXp);
}

static void eraseAndUndo() {
    Map m;
    CHECK(m.undo() == Result::NothingToUndo);
    CHECK(m.erase({0, 0}) == Result::NoChange);
    m.place({2, 2}, Kind::House);
    const std::vector<Actor> inside{{{0, 0}, m.objects()[0].id}};
    CHECK(m.erase({2, 2}, inside) == Result::Occupied);
    CHECK(m.undo(inside) == Result::Occupied);
    CHECK(m.undo() == Result::Ok);
    CHECK(m.objects().empty());

    m.paint({4, 4}, Tile::Water);
    m.erase({4, 4});
    const std::vector<Actor> there{{{4, 4}}};
    CHECK(m.undo(there) == Result::WouldIsolate); // would put water under them
    CHECK(m.undo() == Result::Ok);
    CHECK(m.tile({4, 4}) == Tile::Water);
}

int main() {
    levels();
    placement();
    connectivity();
    paths();
    xpCannotBeFarmed();
    eraseAndUndo();
    std::printf(failures ? "%d failures\n" : "All tests passed\n", failures);
    return failures ? 1 : 0;
}
