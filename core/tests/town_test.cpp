#include <cstdio>

#include "isla/town.hpp"

using namespace isla;

static int failures = 0;
#define CHECK(cond)                                             \
    do {                                                        \
        if (!(cond)) {                                          \
            std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); \
            ++failures;                                         \
        }                                                       \
    } while (0)

static Profile person(const char* name, std::uint8_t openTo = 0) {
    return {name, {}, Gender::Female, openTo};
}

// Chats over several days, always fixing fights.
static void befriend(Town& t, int days) {
    for (int d = 0; d < days; ++d) {
        for (int i = 0; i < kChatsPerDay; ++i) {
            t.chat(0, 1);
            t.reconcile(0, 1);
        }
        for (int h = 0; h < 24; ++h) t.passHour();
    }
}

static void creation() {
    Town t;
    CHECK(t.add(person("")) == -1);
    CHECK(t.add({"x", {0, 4, 4, 4}}) == -1);
    for (int i = 0; i < kMaxCharacters; ++i) CHECK(t.add(person("a")) == i);
    CHECK(t.add(person("extra")) == -1);
    CHECK(groupOf({8, 8, 8, 8}) == Group::Spark);
    CHECK(groupOf({8, 1, 1, 8}) == Group::Leader);
    CHECK(groupOf({1, 8, 8, 1}) == Group::Calm);
    CHECK(groupOf({1, 1, 1, 1}) == Group::Dreamer);
}

static void limits() {
    Town t;
    t.add(person("a"));
    t.add(person("b"));
    CHECK(t.bond(0, 1) == Bond::Strangers);
    CHECK(!t.chat(0, 0) && !t.chat(0, 5));
    int chats = 0;
    for (int i = 0; i < 10; ++i) {
        chats += t.chat(0, 1);
        t.reconcile(0, 1);
    }
    CHECK(chats == kChatsPerDay);
    int meals = 0;
    for (int i = 0; i < 10; ++i) meals += t.feed(0, 1);
    CHECK(meals == kMealsPerDay);
    CHECK(!t.feed(0, kFoodCount));
}

static void friendsWithoutRomance() {
    Town t;
    t.add(person("a"));
    t.add(person("b"));
    befriend(t, 30);
    CHECK(t.bond(0, 1) == Bond::BestFriends);
    CHECK(t.romance(0, 1) == 0 && !t.confessionPending(0, 1));
}

static void couple() {
    Town t;
    t.add(person("a", bit(Gender::Female)));
    t.add(person("b", bit(Gender::Female)));
    befriend(t, 30);
    const bool first = t.confessionPending(0, 1);
    CHECK(first || t.confessionPending(1, 0));
    CHECK(t.partner(0) == -1); // nothing happens without the player
    CHECK(t.answerConfession(first ? 0 : 1, first ? 1 : 0, true));
    CHECK(t.partner(0) == 1 && t.partner(1) == 0);
    CHECK(t.bond(0, 1) == Bond::Couple);
}

static void sameSeedSameStory() {
    Town a(7), b(7);
    for (Town* t : {&a, &b}) {
        t->add(person("a"));
        t->add(person("b"));
        t->add(person("c"));
        t->catchUp(1000);
    }
    CHECK(a.hour() == 8 + kMaxOfflineHours);
    CHECK(a.friendship(0, 1) == b.friendship(0, 1));
    CHECK(a.takeNews().size() == b.takeNews().size());
    CHECK(a.partner(0) == -1);
    CHECK(a.takeXp() % 50 == 0); // only milestones pay while away
}

static void uniqueRecipes() {
    Town t;
    CHECK(t.invent("Prueba", 0, 1) == kFoodCount);
    CHECK(t.invent("Prueba", 0, 1) == Town::kDuplicateRecipe);
    CHECK(t.invent("Prueba", 1, 0) == Town::kDuplicateRecipe);
    CHECK(t.invent("Otra", 0, 1) == kFoodCount + 1);
    CHECK(t.recipes().size() == 2);
    CHECK(t.invent("", 0, 1) == -1);
    CHECK(t.invent("Mal", 2, 2) == -1);

    // Simulate the duplicate saved by the old v6 client in the second slot.
    Writer out;
    t.save(out);
    const auto second = out.data.find("4:Otra");
    CHECK(second != std::string::npos);
    if (second == std::string::npos) return;
    out.data.replace(second, 6, "6:Prueba");
    Reader in(out.data);
    Town loaded;
    CHECK(loaded.load(in) && in.done());
    CHECK(loaded.recipes().size() == 1);
    CHECK(loaded.invent("Prueba", 1, 0) == Town::kDuplicateRecipe);
    for (int i = 1; i < kMaxRecipes; ++i)
        CHECK(loaded.invent(std::to_string(i), 0, 1) == kFoodCount + i);
    CHECK(loaded.invent("Extra", 1, 2) == -1);
    CHECK(loaded.invent("Prueba", 0, 1) == Town::kDuplicateRecipe);
}

int main() {
    uniqueRecipes();
    creation();
    limits();
    friendsWithoutRomance();
    couple();
    sameSeedSameStory();
    std::printf(failures ? "%d failures\n" : "All tests passed\n", failures);
    return failures ? 1 : 0;
}
