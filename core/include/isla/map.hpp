#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "isla/serial.hpp"

namespace isla {

constexpr int kMaxWidth = 40;
constexpr int kMaxHeight = 30;
constexpr int kMaxLevel = 3;
constexpr int kNoObject = -1;
constexpr int kBuildXp = 20;
constexpr std::size_t kUndoLimit = 20;

enum class Tile : std::uint8_t { Grass, Path, Water, Sand };
enum class Kind : std::uint8_t { Tree, Bench, House, Shop, Fountain, Cafe, Workshop, Plaza, Flowers, Lamp, Basket, Postbox, Arbor };

enum class Result : std::uint8_t {
    Ok,
    Locked,      // level too low
    OutOfBounds,
    NoChange,
    Occupied,
    OnWater,
    WouldIsolate, // a door or a character would become unreachable
    NothingToUndo,
};

struct Point {
    int x = 0;
    int y = 0;
    bool operator==(const Point& o) const { return x == o.x && y == o.y; }
};

struct KindInfo {
    int width;
    int height;
    bool hasDoor;
    int level;
    int doorX; // column of the door, from the left edge
};

const KindInfo& info(Kind kind);
int levelFor(Tile tile);

struct Object {
    int id;
    Kind kind;
    Point pos; // top-left cell
};

// A character as the map sees it: outside at `pos`, or inside an object.
struct Actor {
    Point pos;
    int inside = kNoObject;
};

class Map {
public:
    Map();

    int level() const;
    int xp() const { return xp_; }
    void addXp(int amount);
    void resetProgress(); // after laying out the starting island
    void save(Writer& out) const;
    bool load(Reader& in);
    // Plans, XP and gifts are permanent; undo only rewinds the layout.
    int stamps() const { return stamps_; }
    int unlocked() const { return plans_; }
    int pending() const { return level() - 1 - claimed_; }
    void earnStamp() { if (stamps_ < 9999) ++stamps_; }
    bool unlock(int design, bool gift);
    Result relocate(Point from, Point to, const std::vector<Actor>& actors = {});
    int width() const;
    int height() const;

    bool contains(Point p) const;
    Tile tile(Point p) const; // p must be inside the map
    const Object* objectAt(Point p) const;
    const std::vector<Object>& objects() const { return objects_; }
    bool walkable(Point p) const;
    static Point door(const Object& object);

    // Steps from `from` (excluded) to `to` (included).
    // Returns false if there is no route.
    bool findPath(Point from, Point to, std::vector<Point>& out) const;

    Result paint(Point p, Tile tile, const std::vector<Actor>& actors = {});
    Result place(Point p, Kind kind, const std::vector<Actor>& actors = {});
    Result erase(Point p, const std::vector<Actor>& actors = {});
    Result undo(const std::vector<Actor>& actors = {});

private:
    using Grid = std::array<Tile, kMaxWidth * kMaxHeight>;
    struct Snapshot {
        Grid tiles;
        std::vector<Object> objects;
    };

    static int index(Point p) { return p.y * kMaxWidth + p.x; }
    bool connected(const std::vector<Actor>& actors) const;
    void remember(Snapshot before);
    Snapshot snapshot() const { return {tiles_, objects_}; }

    Grid tiles_;
    std::vector<Object> objects_;
    std::vector<Snapshot> history_;
    // Cells that have already held an object; they give no more XP.
    std::array<bool, kMaxWidth * kMaxHeight> built_;
    int stamps_ = 0, plans_ = 0, claimed_ = 0;
    int xp_ = 0;
    int nextId_ = 0;
};

} // namespace isla
