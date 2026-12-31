#include "isla/map.hpp"

#include <algorithm>

namespace isla {
namespace {

constexpr KindInfo kKinds[] = {
    // A footprint covers everything the drawing shows, so nobody gets hidden.
    {2, 3, false, 1, 0}, // Tree
    {2, 2, false, 1, 0}, // Bench
    {5, 5, true, 1, 3},  // House
    {5, 5, true, 1, 1},  // Shop
    {2, 3, false, 2, 0}, // Fountain
    {6, 9, true, 3, 3},  // Cafe
    {4, 4, true, 3, 2},  // Workshop
    {2, 3, false, 1, 0}, // Plaza: a landmark, never a shop or a home
    {1, 1, false, 1, 0}, // Flowers
    {1, 2, false, 1, 0}, // Lamp
    {2, 1, false, 1, 0}, // Basket
    {1, 1, false, 1, 0}, // Postbox
    {3, 3, false, 1, 0}, // Arbor
};

struct Size {
    int width;
    int height;
};
constexpr Size kSizes[kMaxLevel] = {{24, 16}, {30, 20}, {40, 30}};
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
        if (info(o.kind).hasDoor || o.kind == Kind::Plaza || o.kind == Kind::Shop) points.push_back(door(o));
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

bool Map::unlock(int design, bool gift) {
    if (design < 0 || design >= 5 || (plans_ & (1 << design))) return false;
    if (gift) {
        // At most one free plan per level reached, including skipped levels.
        if (pending() <= 0) return false;
        int shown = 0;
        for (int i = 0; i < design; ++i) if (!(plans_ & (1 << i))) ++shown;
        if (shown >= 3) return false;
        ++claimed_;
    } else {
        // The last two plans are sold in town. They never consume a pending wish.
        if (design < 3 || stamps_ < 2) return false;
        stamps_ -= 2;
    }
    plans_ |= (1 << design);
    return true;
}

Result Map::place(Point p, Kind kind, const std::vector<Actor>& actors) {
    if (static_cast<int>(kind) > static_cast<int>(Kind::Arbor)) return Result::Locked;
    if (kind >= Kind::Flowers && !(plans_ & (1 << (static_cast<int>(kind) - 8)))) return Result::Locked;
    if (kind == Kind::Plaza)
        for (const Object& o : objects_) if (o.kind == Kind::Plaza) return Result::Locked;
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

Result Map::relocate(Point from, Point to, const std::vector<Actor>& actors) {
    if (!contains(from) || !contains(to)) return Result::OutOfBounds;
    const Object* source = objectAt(from);
    if (!source || source->pos == to) return Result::NoChange;
    if (source->kind == Kind::Plaza) return Result::Locked;
    const auto& k = info(source->kind);
    for (int y = 0; y < k.height; ++y) {
        for (int x = 0; x < k.width; ++x) {
            Point cell{to.x + x, to.y + y};
            if (!contains(cell)) return Result::OutOfBounds;
            if (tile(cell) == Tile::Water) return Result::OnWater;
            if (objectAt(cell) && objectAt(cell) != source) return Result::Occupied;
            for (const Actor& a : actors)
                if (a.inside == kNoObject && a.pos == cell) return Result::Occupied;
        }
    }
    Snapshot before = snapshot();
    for (Object& o : objects_) if (o.id == source->id) o.pos = to;
    if (!connected(actors)) {
        objects_ = std::move(before.objects);
        return Result::WouldIsolate;
    }
    remember(std::move(before));
    for (int y = 0; y < k.height; ++y)
        for (int x = 0; x < k.width; ++x) built_[index({to.x+x, to.y+y})] = true;
    return Result::Ok;
}

Result Map::erase(Point p, const std::vector<Actor>& actors) {
    if (!contains(p)) return Result::OutOfBounds;

    if (const Object* o = objectAt(p)) {
        if (o->kind == Kind::Plaza) return Result::Locked;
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
    out.put(stamps_);
    out.put(plans_);
    out.put(claimed_);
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
    stamps_ = in.get(0, 9999);
    plans_ = in.get(0, 31);
    claimed_ = in.get(0, level() - 1);
    if (claimed_ > ((plans_ & 1) + ((plans_ >> 1) & 1) + ((plans_ >> 2) & 1))) return false;
    for (Tile& t : tiles_) t = static_cast<Tile>(in.get(0, 3));
    for (bool& b : built_) b = in.get(0, 1) == 1;
    objects_.clear();
    history_.clear();
    const int count = in.get(0, kMaxWidth * kMaxHeight);
    for (int i = 0; i < count && in.ok(); ++i) {
        Object o;
        o.id = in.get(0, 1000000);
        o.kind = static_cast<Kind>(in.get(0, static_cast<int>(Kind::Arbor)));
        o.pos.x = in.get(0, kMaxWidth - 1);
        o.pos.y = in.get(0, kMaxHeight - 1);
        if (!in.ok() || o.id >= nextId_) return false;
        if (o.kind >= Kind::Flowers && !(plans_ & (1 << (static_cast<int>(o.kind) - 8)))) return false;
        for (const auto& old : objects_)
            if (old.id == o.id || (old.kind == Kind::Plaza && o.kind == Kind::Plaza)) return false;
        const auto& k = info(o.kind);
        for (int y = 0; y < k.height; ++y)
            for (int x = 0; x < k.width; ++x) {
                const Point c{o.pos.x + x, o.pos.y + y};
                if (!contains(c) || tile(c) == Tile::Water || objectAt(c)) return false;
            }
        objects_.push_back(o);
    }
    return in.ok() && connected({});
}

} // namespace isla
