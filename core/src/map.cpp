#include "isla/map.hpp"

#include <algorithm>

namespace isla {
namespace {

constexpr KindInfo kKinds[] = {
    // A footprint covers everything the drawing shows, so nobody gets hidden.
    {2, 3, false, 1, 0}, // Tree
    {2, 2, false, 1, 0}, // Bench
    {4, 5, true, 1, 2},  // House
    {5, 5, true, 1, 1},  // Shop
    {2, 3, false, 2, 0}, // Fountain
    {6, 9, true, 3, 3},  // Cafe
    {4, 4, true, 3, 2},  // Workshop
};

struct Size {
    int width;
    int height;
};
constexpr Size kSizes[kMaxLevel] = {{20, 15}, {30, 20}, {40, 30}};
constexpr int kLevelXp[kMaxLevel] = {0, 200, 600};

} // namespace

const KindInfo& info(Kind kind) { return kKinds[static_cast<int>(kind)]; }

int levelFor(Tile tile) { return tile == Tile::Sand ? 2 : 1; }

Map::Map() {
    tiles_.fill(Tile::Grass);
    built_.fill(false);
}

int Map::level() const {
    int level = 1;
    while (level < kMaxLevel && xp_ >= kLevelXp[level]) ++level;
    return level;
}

void Map::addXp(int amount) {
    if (amount > 0) xp_ += amount;
}

int Map::width() const { return kSizes[level() - 1].width; }
int Map::height() const { return kSizes[level() - 1].height; }

bool Map::contains(Point p) const {
    return p.x >= 0 && p.y >= 0 && p.x < width() && p.y < height();
}

Tile Map::tile(Point p) const { return tiles_[index(p)]; }

const Object* Map::objectAt(Point p) const {
    for (const Object& o : objects_) {
        const KindInfo& k = info(o.kind);
        if (p.x >= o.pos.x && p.y >= o.pos.y && p.x < o.pos.x + k.width &&
            p.y < o.pos.y + k.height) {
            return &o;
        }
    }
    return nullptr;
}

bool Map::walkable(Point p) const {
    return contains(p) && tile(p) != Tile::Water && objectAt(p) == nullptr;
}

Point Map::door(const Object& object) {
    return {object.pos.x + info(object.kind).doorX, object.pos.y + info(object.kind).height};
}

bool Map::findPath(Point from, Point to, std::vector<Point>& out) const {
    out.clear();
    if (!walkable(from) || !walkable(to)) return false;

    std::vector<int> previous(kMaxWidth * kMaxHeight, -1);
    std::vector<Point> queue{from};
    previous[index(from)] = index(from);

    for (std::size_t head = 0; head < queue.size(); ++head) {
        const Point p = queue[head];
        if (p == to) {
            for (int i = index(to); i != index(from); i = previous[i]) {
                out.push_back({i % kMaxWidth, i / kMaxWidth});
            }
            std::reverse(out.begin(), out.end());
            return true;
        }
        const Point next[] = {{p.x + 1, p.y}, {p.x - 1, p.y}, {p.x, p.y + 1}, {p.x, p.y - 1}};
        for (const Point n : next) {
            if (walkable(n) && previous[index(n)] < 0) {
                previous[index(n)] = index(p);
                queue.push_back(n);
            }
        }
    }
    return false;
}

// Every door and every character outside must be able to reach each other.
bool Map::connected(const std::vector<Actor>& actors) const {
    std::vector<Point> points;
    for (const Object& o : objects_) {
        if (info(o.kind).hasDoor) points.push_back(door(o));
    }
    for (const Actor& a : actors) {
        if (a.inside == kNoObject) points.push_back(a.pos);
    }
    std::vector<Point> route;
    for (const Point p : points) {
        if (!walkable(p) || !findPath(points.front(), p, route)) return false;
    }
    return true;
}

void Map::remember(Snapshot before) {
    if (history_.size() == kUndoLimit) history_.erase(history_.begin());
    history_.push_back(std::move(before));
}

Result Map::paint(Point p, Tile newTile, const std::vector<Actor>& actors) {
    if (level() < levelFor(newTile)) return Result::Locked;
    if (!contains(p)) return Result::OutOfBounds;
    if (tile(p) == newTile) return Result::NoChange;
    if (objectAt(p)) return Result::Occupied;

    Snapshot before = snapshot();
    tiles_[index(p)] = newTile;
    if (!connected(actors)) {
        tiles_ = before.tiles;
        return Result::WouldIsolate;
    }
    remember(std::move(before));
    return Result::Ok;
}

Result Map::place(Point p, Kind kind, const std::vector<Actor>& actors) {
    const KindInfo& k = info(kind);
    if (level() < k.level) return Result::Locked;

    for (int y = p.y; y < p.y + k.height; ++y) {
        for (int x = p.x; x < p.x + k.width; ++x) {
            const Point c{x, y};
            if (!contains(c)) return Result::OutOfBounds;
            if (tile(c) == Tile::Water) return Result::OnWater;
            if (objectAt(c)) return Result::Occupied;
            for (const Actor& a : actors) {
                if (a.inside == kNoObject && a.pos == c) return Result::Occupied;
            }
        }
    }

    Snapshot before = snapshot();
    objects_.push_back({nextId_, kind, p});
    if (!connected(actors)) {
        objects_.pop_back();
        return Result::WouldIsolate;
    }
    ++nextId_;
    remember(std::move(before));

    // XP only when the whole footprint is new, so shifting a building
    // one cell at a time cannot be used to farm it.
    bool allNew = true;
    for (int y = p.y; y < p.y + k.height; ++y) {
        for (int x = p.x; x < p.x + k.width; ++x) {
            allNew = allNew && !built_[index({x, y})];
            built_[index({x, y})] = true;
        }
    }
    if (allNew) addXp(kBuildXp);
    return Result::Ok;
}

Result Map::erase(Point p, const std::vector<Actor>& actors) {
    if (!contains(p)) return Result::OutOfBounds;

    if (const Object* o = objectAt(p)) {
        for (const Actor& a : actors) {
            if (a.inside == o->id) return Result::Occupied;
        }
        const int id = o->id;
        remember(snapshot());
        objects_.erase(std::remove_if(objects_.begin(), objects_.end(),
                                      [id](const Object& x) { return x.id == id; }),
                       objects_.end());
        return Result::Ok;
    }
    if (tile(p) == Tile::Grass) return Result::NoChange;
    remember(snapshot());
    tiles_[index(p)] = Tile::Grass;
    return Result::Ok;
}

Result Map::undo(const std::vector<Actor>& actors) {
    if (history_.empty()) return Result::NothingToUndo;
    const Snapshot& target = history_.back();

    for (const Actor& a : actors) {
        if (a.inside == kNoObject) continue;
        const bool stillThere =
            std::any_of(target.objects.begin(), target.objects.end(),
                        [&a](const Object& o) { return o.id == a.inside; });
        if (!stillThere) return Result::Occupied;
    }

    Snapshot current = snapshot();
    tiles_ = target.tiles;
    objects_ = target.objects;
    if (!connected(actors)) {
        tiles_ = current.tiles;
        objects_ = std::move(current.objects);
        return Result::WouldIsolate;
    }
    history_.pop_back();
    return Result::Ok;
}

} // namespace isla

namespace isla {

void Map::resetProgress() {
    xp_ = 0;
    history_.clear();
}

void Map::save(Writer& out) const {
    out.put(xp_);
    out.put(nextId_);
    for (const Tile t : tiles_) out.put(static_cast<int>(t));
    for (const bool b : built_) out.put(b);
    out.put(static_cast<long long>(objects_.size()));
    for (const Object& o : objects_) {
        out.put(o.id);
        out.put(static_cast<int>(o.kind));
        out.put(o.pos.x);
        out.put(o.pos.y);
    }
}

bool Map::load(Reader& in) {
    xp_ = in.get(0, 1000000);
    nextId_ = in.get(0, 1000000);
    for (Tile& t : tiles_) t = static_cast<Tile>(in.get(0, 3));
    for (bool& b : built_) b = in.get(0, 1) == 1;
    objects_.clear();
    history_.clear();
    const int count = in.get(0, kMaxWidth * kMaxHeight);
    for (int i = 0; i < count && in.ok(); ++i) {
        Object o;
        o.id = in.get(0, 1000000);
        o.kind = static_cast<Kind>(in.get(0, 6));
        o.pos.x = in.get(0, kMaxWidth - 1);
        o.pos.y = in.get(0, kMaxHeight - 1);
        objects_.push_back(o);
    }
    return in.ok();
}

} // namespace isla
