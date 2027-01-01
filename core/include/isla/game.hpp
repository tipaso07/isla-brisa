#pragma once
#include <string>
#include <vector>

#include "isla/map.hpp"
#include "isla/town.hpp"

namespace isla {

constexpr int kTicksPerHour = 60; // one tick is one walking step
constexpr int kRoomCapacity = 3;

// Joins the map and the town: characters walk, meet and use buildings.
class Game {
public:
    explicit Game(std::uint32_t seed = 1); // lays out the starting island

    int addCharacter(const Profile& profile);
    bool editCharacter(int id, const std::string& name, int look) { return town_.edit(id, name, look); }
    // One greeting per visit. The guest owns the clock, never the camera.
    static constexpr int kApproach = 11;
    static constexpr int kTurn = 3;
    static constexpr int kEnd = kApproach + 2 * kTurn;
    struct Visit {
        int host = -1;
        int elapsed = 0; // kEnd = already greeted on this visit
        bool chatted = false;
    };
    const Visit& visit(int id) const { return walkers_.at(id).visit; }
    void tick();
    void catchUp(int hours);

    const Map& map() const { return map_; }
    const Town& town() const { return town_; }
    const Actor& actor(int id) const { return walkers_.at(id).actor; }
    int home(int id) const { return walkers_.at(id).home; } // house object id, or kNoObject
    std::vector<Event> takeNews() { return town_.takeNews(); }

    Result paint(Point p, Tile tile);
    Result place(Point p, Kind kind);
    Result erase(Point p);
    Result undo();
    Result relocate(Point from, Point to);
    // Preview the same validation as a real edit, without mutating the island.
    enum class Edit { Paint, Place, Erase, Move };
    Result preview(Edit action, Point at, int value, Point from = {}) const;

    bool feed(int id, int food);
    bool giftFood(int id, int food) { return town_.giftFood(id, food); }
    bool eatGift(int id) { return after(town_.eatGift(id)); }
    bool setToday(int date) { return town_.setToday(date); }
    bool editProfile(int id, const Profile& profile, Appearance face) {
        return town_.editProfile(id, profile, face);
    }
    bool give(int id, int gift) { return town_.give(id, gift); }
    bool wear(int id, int outfit) { return town_.wear(id, outfit); }
    bool solveWorry(int id);
    bool reconcile(int a, int b);
    bool travel(int id);
    int invent(const std::string& name, int first, int second) { return town_.invent(name, first, second); }
    bool answerConfession(int a, int b, bool encourage);
    bool answerBreakup(int a, int b, bool saveCouple);

    std::string save() const;
    bool load(const std::string& data); // leaves the game untouched on failure

private:
    struct Walker {
        Actor actor;
        std::vector<Point> path;
        int goal = kNoObject;
        int wait = 0;
        int outside = 0; // minimum walk before another daytime stop
        Visit visit;
        int home = kNoObject;
    };

    std::vector<Actor> actors() const;
    const Object* object(int id) const;
    void step();
    void meetings();
    void move(int id);
    void decide(int id);
    void assignHomes();
    bool ownerInside(int house) const;
    void sendVisitorsOut();
    void forgetRoutes();
    Result after(Result result);
    bool after(bool done);
    void collectXp() { map_.addXp(town_.takeXp()); }
    int random(int n);

    Map map_;
    Town town_;
    std::vector<Walker> walkers_;
    std::uint32_t rng_;
    int ticks_ = 0;
};

} // namespace isla
