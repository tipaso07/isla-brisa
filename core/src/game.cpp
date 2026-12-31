#include "isla/game.hpp"

namespace isla {

Game::Game(std::uint32_t seed) : town_(seed), rng_(seed * 2654435761u | 1u) {
    for (int x = 3; x < 17; ++x) map_.paint({x, 8}, Tile::Path);
    map_.place({4, 6}, Kind::House);
    map_.place({11, 6}, Kind::House);
    map_.place({7, 10}, Kind::Shop);
    map_.place({9, 4}, Kind::Tree);
    map_.resetProgress();
}

int Game::random(int n) {
    rng_ ^= rng_ << 13;
    rng_ ^= rng_ >> 17;
    rng_ ^= rng_ << 5;
    return static_cast<int>(rng_ % static_cast<std::uint32_t>(n));
}

int Game::addCharacter(const Profile& profile) {
    const int id = town_.add(profile);
    if (id < 0) return id;
    Walker w;
    for (int i = 0; i < kMaxWidth; ++i) {
        const Point p{(5 + i * 3) % map_.width(), 8};
        if (map_.walkable(p)) {
            w.actor.pos = p;
            break;
        }
    }
    walkers_.push_back(w);
    return id;
}

std::vector<Actor> Game::actors() const {
    std::vector<Actor> out;
    for (const Walker& w : walkers_) out.push_back(w.actor);
    return out;
}

const Object* Game::object(int id) const {
    for (const Object& o : map_.objects()) {
        if (o.id == id) return &o;
    }
    return nullptr;
}

void Game::decide(int id) {
    Walker& w = walkers_[id];
    const Want want = town_.want(id);
    std::vector<const Object*> places;
    for (const Object& o : map_.objects()) {
        if (!info(o.kind).hasDoor) continue;
        if (want == Want::Eat && o.kind != Kind::Shop) continue;
        if (want == Want::Rest && o.kind != Kind::House) continue;
        places.push_back(&o);
    }
    if (!places.empty() && (want != Want::Wander || random(5) == 0)) {
        const Object* target = places[random(static_cast<int>(places.size()))];
        if (map_.findPath(w.actor.pos, Map::door(*target), w.path)) w.goal = target->id;
        return;
    }
    const Point near{w.actor.pos.x + random(9) - 4, w.actor.pos.y + random(7) - 3};
    map_.findPath(w.actor.pos, near, w.path);
}

void Game::move(int id) {
    Walker& w = walkers_[id];
    if (town_.character(id).away) return;
    if (w.actor.inside != kNoObject) {
        if (--w.wait <= 0) {
            if (const Object* o = object(w.actor.inside)) w.actor.pos = Map::door(*o);
            w.actor.inside = kNoObject;
        }
        return;
    }
    if (w.path.empty() && w.goal != kNoObject) {
        const Object* o = object(w.goal);
        w.goal = kNoObject;
        if (o && Map::door(*o) == w.actor.pos) {
            int inside = 0;
            for (const Walker& other : walkers_) inside += other.actor.inside == o->id;
            if (inside < kRoomCapacity) {
                w.actor.inside = o->id;
                w.wait = 12 + random(15);
                if (o->kind == Kind::Shop && town_.character(id).hunger >= 40) {
                    town_.feed(id, random(kFoodCount + static_cast<int>(town_.recipes().size())));
                }
                return;
            }
        }
    }
    if (w.path.empty()) decide(id);
    if (w.path.empty()) return;
    const Point next = w.path.front();
    if (!map_.walkable(next)) {
        w.path.clear();
        w.goal = kNoObject;
        return;
    }
    w.actor.pos = next;
    w.path.erase(w.path.begin());
}

void Game::tick() {
    if (++ticks_ >= kTicksPerHour) {
        ticks_ = 0;
        town_.passHour();
    }
    const int count = static_cast<int>(walkers_.size());
    for (int i = 0; i < count; ++i) move(i);
    for (int a = 0; a < count; ++a) {
        for (int b = a + 1; b < count; ++b) {
            const Actor& x = walkers_[a].actor;
            const Actor& y = walkers_[b].actor;
            const int dx = x.pos.x - y.pos.x;
            const int dy = x.pos.y - y.pos.y;
            const bool together =
                x.inside != kNoObject || y.inside != kNoObject
                    ? x.inside == y.inside
                    : dx * dx + dy * dy <= 1;
            if (together && random(8) == 0) town_.chat(a, b);
        }
    }
    collectXp();
}

void Game::catchUp(int hours) {
    town_.catchUp(hours);
    collectXp();
}

void Game::forgetRoutes() {
    for (Walker& w : walkers_) {
        w.path.clear();
        w.goal = kNoObject;
    }
}

Result Game::after(Result result) {
    if (result == Result::Ok) forgetRoutes();
    return result;
}
bool Game::after(bool done) {
    collectXp();
    return done;
}

Result Game::paint(Point p, Tile tile) { return after(map_.paint(p, tile, actors())); }
Result Game::place(Point p, Kind kind) { return after(map_.place(p, kind, actors())); }
Result Game::erase(Point p) { return after(map_.erase(p, actors())); }
Result Game::undo() { return after(map_.undo(actors())); }

bool Game::feed(int id, int food) { return after(town_.feed(id, food)); }
bool Game::solveWorry(int id) { return after(town_.solveWorry(id)); }
bool Game::reconcile(int a, int b) { return after(town_.reconcile(a, b)); }
bool Game::travel(int id) {
    if (!town_.travel(id)) return false;
    Walker& w = walkers_[id];
    if (const Object* o = object(w.actor.inside)) w.actor.pos = Map::door(*o);
    w.actor.inside = kNoObject;
    w.path.clear();
    w.goal = kNoObject;
    return true;
}
bool Game::answerConfession(int a, int b, bool yes) { return after(town_.answerConfession(a, b, yes)); }
bool Game::answerBreakup(int a, int b, bool keep) { return after(town_.answerBreakup(a, b, keep)); }

std::string Game::save() const {
    Writer out;
    out.put(2); // format version
    out.put(static_cast<long long>(rng_));
    out.put(ticks_);
    map_.save(out);
    town_.save(out);
    for (const Walker& w : walkers_) {
        out.put(w.actor.pos.x);
        out.put(w.actor.pos.y);
        out.put(w.actor.inside);
        out.put(w.wait);
    }
    return out.data;
}

bool Game::load(const std::string& data) {
    Reader in(data);
    Game next = *this;
    in.get(2, 2);
    next.rng_ = static_cast<std::uint32_t>(in.get(1, 4294967295LL));
    next.ticks_ = static_cast<int>(in.get(0, kTicksPerHour));
    if (!next.map_.load(in) || !next.town_.load(in)) return false;
    next.walkers_.assign(next.town_.size(), {});
    for (Walker& w : next.walkers_) {
        w.actor.pos.x = static_cast<int>(in.get(0, kMaxWidth - 1));
        w.actor.pos.y = static_cast<int>(in.get(0, kMaxHeight - 1));
        w.actor.inside = static_cast<int>(in.get(kNoObject, 1000000));
        w.wait = static_cast<int>(in.get(-1000, 1000));
    }
    if (!in.ok() || !in.done()) return false;
    *this = next;
    return true;
}

} // namespace isla
