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

static void belongings() {
    Game g(7);
    CHECK(g.addCharacter({"Ana"}) == 0);
    CHECK(g.addCharacter({"Leo"}) == 1);
    const auto& town = g.town();
    CHECK(town.character(0).outfit == 0 && town.character(1).outfit == 0);
    CHECK(!g.wear(0, 1) && !g.wear(0, -1) && !g.give(0, kGifts));
    CHECK(g.give(0, 0) && town.presents(0) == 1);
    CHECK(!g.give(0, 0) && !g.wear(1, 1) && town.presents(0) == 1);
    CHECK(g.wear(0, 1) && g.editCharacter(0, "Ana", 5));
    CHECK(town.character(0).outfit == 1 && town.character(1).wardrobe == 1);
    const int happy = town.character(1).happiness;
    CHECK(g.give(1, kGifts - 1) && town.character(1).happiness > happy);
    CHECK(!g.feed(-1, 0) && !g.feed(0, -1) && town.portions(0) == 2);
    CHECK(g.feed(0, 0) && g.feed(1, 0) && !g.feed(0, 0) && town.portions(0) == 0);
    CHECK(g.invent("Prueba", 0, 1) == kFoodCount && town.portions(kFoodCount) == 1);
    CHECK(g.feed(1, kFoodCount) && !g.feed(0, kFoodCount));
    CHECK(g.travel(0));
    CHECK(!g.give(0, 2) && !g.wear(0, 0) && !g.feed(0, 1));
    CHECK(town.presents(2) == 2 && town.portions(1) == 2);

    const auto saved = g.save();
    Game restored(5);
    CHECK(restored.load(saved) && restored.save() == saved);
    CHECK(restored.town().character(0).outfit == 1 && restored.town().portions(0) == 0);
    CHECK(!restored.load(saved.substr(0, saved.size() - 2)));
    CHECK(restored.save() == saved);

    // The old version ends immediately after the last walker.
    auto old = saved;
    for (int i = 0; i < kFoodCount + 1 + kGifts + 2 * town.size(); ++i)
        old.erase(old.rfind(' ', old.size() - 2) + 1);
    old[0] = '6';
    CHECK(restored.load(old));
    CHECK(restored.town().character(0).profile.look == 5);
    CHECK(restored.town().character(0).outfit == 0 && restored.town().character(0).wardrobe == 1);
    CHECK(restored.town().portions(0) == 2 && restored.town().portions(kFoodCount) == 1);
    CHECK(restored.town().recipes().size() == 1);
    restored.catchUp(24);
    CHECK(restored.town().character(0).away == 0);
    CHECK(restored.wear(0, 0) && !restored.wear(0, 1));
}

int main() {
    belongings();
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
    const auto beforePreview = g.save();
    CHECK(g.preview(Game::Edit::Place, {5,6}, static_cast<int>(Kind::House)) == Result::Occupied);
    CHECK(g.preview(Game::Edit::Move, {0,0}, 0, {13,9}) == Result::Locked);
    CHECK(g.preview(Game::Edit::Paint, {0,0}, static_cast<int>(Tile::Path)) == Result::Ok);
    CHECK(g.save() == beforePreview && g.undo() == Result::NothingToUndo);
    // Relocation is not erase + place: the house, its resident and XP survive.
    const int home = g.home(0);
    const Point from = g.map().objectAt({5,5})->pos;
    bool relocated = false;
    for (int y = 0; !relocated && y < g.map().height(); ++y)
        for (int x = 0; !relocated && x < g.map().width(); ++x) {
            const Point to{x,y};
            if (g.preview(Game::Edit::Move,to,0,from) != Result::Ok) continue;
            CHECK(g.relocate(from,to) == Result::Ok);
            CHECK(g.map().objectAt(to)->id == home && g.home(0) == home && g.map().xp() == 0);
            CHECK(g.undo() == Result::Ok);
            CHECK(g.map().objectAt(from)->id == home && g.home(0) == home && g.map().xp() == 0);
            relocated = true;
        }
    CHECK(relocated);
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
