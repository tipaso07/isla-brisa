#include "isla/game.hpp"

namespace isla {

Game::Game(std::uint32_t seed) : town_(seed), rng_(seed * 2654435761u | 1u) {
    // Three different homes facing a promenade. Reserve every entrance.
    for (int x = 4; x <= 19; ++x) map_.paint({x, 6}, Tile::Path);
    for (int y = 7; y <= 13; ++y) map_.paint({8, y}, Tile::Path);
    for (int x = 4; x <= 16; ++x) map_.paint({x, 13}, Tile::Path);
    for (int x = 11; x <= 16; ++x)
        for (int y = 8; y <= 13; ++y)
            if (x == 11 || x == 16 || y == 8 || y == 13) map_.paint({x, y}, Tile::Path);
    for (int y = 7; y <= 8; ++y) map_.paint({13, y}, Tile::Path);
    for (const int x : {2, 9, 16}) map_.place({x, 1}, Kind::House);
    map_.place({3, 8}, Kind::Shop);
    map_.place({13, 9}, Kind::Plaza);
    for (const int x : {9, 17}) map_.place({x, 10}, Kind::Bench);
    for (const Point p : {Point{1, 8}, Point{21, 2}, Point{20, 8}, Point{20, 11}}) map_.place(p, Kind::Tree);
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
    walkers_.push_back({});
    assignHomes();
    Walker& w = walkers_.back();
    if (const Object* house = object(w.home)) {
        w.actor.pos = Map::door(*house);
    } else {
        for (int i = 0; i < map_.width() * map_.height(); ++i) {
            const Point p{i % map_.width(), i / map_.width()};
            if (map_.walkable(p)) {
                w.actor.pos = p;
                break;
            }
        }
    }
    return id;
}

// Everybody gets a house; empty ones are taken by whoever was sharing.
void Game::assignHomes() {
    std::vector<int> houses;
    for (const Object& o : map_.objects()) {
        if (o.kind == Kind::House) houses.push_back(o.id);
    }
    const auto owners = [this](int house) {
        int n = 0;
        for (const Walker& w : walkers_) n += w.home == house;
        return n;
    };
    for (Walker& w : walkers_) {
        bool valid = false;
        for (const int house : houses) valid = valid || w.home == house;
        if (valid) continue;
        w.home = kNoObject;
        int best = kNoObject;
        for (const int house : houses) {
            if (best == kNoObject || owners(house) < owners(best)) best = house;
        }
        w.home = best;
    }
    for (const int house : houses) {
        if (owners(house) > 0) continue;
        for (Walker& w : walkers_) {
            if (w.home != kNoObject && owners(w.home) > 1) {
                w.home = house;
                break;
            }
        }
    }
}

bool Game::ownerInside(int house) const {
    for (const Walker& w : walkers_) {
        if (w.home == house && w.actor.inside == house) return true;
    }
    return false;
}

void Game::sendVisitorsOut() {
    for (Walker& w : walkers_) {
        const Object* o = object(w.actor.inside);
        if (o && o->kind == Kind::House && o->id != w.home &&
            (!ownerInside(o->id) || town_.sleepingHours() ||
             (w.visit.host >= 0 && walkers_[w.visit.host].actor.inside != o->id))) {
            w.actor.pos = Map::door(*o);
            w.actor.inside = kNoObject;
            w.outside = 32;
            w.visit = {};
        }
    }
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
    std::vector<const Object*> shops, open, visits; // open: public places
    for (const Object& o : map_.objects()) {
        if (!info(o.kind).hasDoor) continue;
        if (o.kind == Kind::Shop) shops.push_back(&o);
        if (o.kind != Kind::House) open.push_back(&o);
        else if (o.id != w.home && ownerInside(o.id)) visits.push_back(&o);
    }
    const Object* target = nullptr;
    const auto pick = [this](const std::vector<const Object*>& from) {
        return from.empty() ? nullptr : from[random(static_cast<int>(from.size()))];
    };
    const int roll = random(100);
    if (want == Want::Rest) {
        target = object(w.home);
    } else if (w.outside > 0) {
        target = nullptr; // keep walking before another daytime stop
    } else if (want == Want::Eat) {
        target = pick(shops);
    } else if (roll < 9) {
        target = object(w.home);
    } else if (roll < (want == Want::Company ? 60 : 22)) {
        target = pick(visits);
    } else if (roll < (want == Want::Company ? 80 : 28)) {
        target = pick(open);
    }
    if (target && map_.findPath(w.actor.pos, Map::door(*target), w.path)) {
        w.goal = target->id;
        return;
    }
    const Point near{w.actor.pos.x + random(9) - 4, w.actor.pos.y + random(7) - 3};
    map_.findPath(w.actor.pos, near, w.path);
}

void Game::move(int id) {
    Walker& w = walkers_[id];
    if (town_.character(id).away) return;
    if (w.actor.inside != kNoObject) {
        if (w.actor.inside == w.home && town_.want(id) == Want::Rest) return;
        if (--w.wait > 0) return;
        if (const Object* o = object(w.actor.inside)) w.actor.pos = Map::door(*o);
        w.actor.inside = kNoObject;
        w.visit = {};
        w.outside = 30 + random(31);
        return;
    }
    if (w.outside > 0) --w.outside;
    if (w.path.empty() && w.goal != kNoObject) {
        const Object* o = object(w.goal);
        w.goal = kNoObject;
        if (o && Map::door(*o) == w.actor.pos) {
            int inside = 0;
            for (const Walker& other : walkers_) inside += other.actor.inside == o->id;
            const bool mine = o->id == w.home;
            const bool welcome = o->kind != Kind::House || ownerInside(o->id);
            if (mine || (welcome && inside < kRoomCapacity)) {
                w.actor.inside = o->id;
                w.wait = o->kind == Kind::House ? 26 + random(20) : 10 + random(11);
                w.visit = {};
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

void Game::meetings() {
    const int count = town_.size();
    for (int guest = 0; guest < count; ++guest) {
        Walker& w = walkers_[guest];
        Visit& v = w.visit;
        const int room = w.actor.inside;
        if (room == kNoObject || room == w.home || v.elapsed == kEnd) continue;
        const Object* o = object(room);
        if (!o || o->kind != Kind::House) continue;
        if (v.host < 0) {
            // Reserve both participants. A third arrival waits for its turn.
            bool busy = false;
            for (const Walker& other : walkers_)
                if (other.actor.inside == room && other.visit.host >= 0) busy = true;
            if (busy) continue;
            for (int i = 0; i < count; ++i) {
                Walker& host = walkers_[i];
                if (host.home != room || host.actor.inside != room) continue;
                v.host = i;
                if (w.wait < kEnd + 3) w.wait = kEnd + 3;
                if (host.wait < kEnd + 3) host.wait = kEnd + 3;
                break;
            }
        }
        if (v.host < 0) continue;
        const Walker& host = walkers_[v.host];
        if (host.actor.inside != room || host.home != room) {
            v = {-1, kEnd, false};
            continue;
        }
        // Only this transition may award social progress. An exhausted pair
        // can still exchange a nod without another chat, reward or milestone.
        if (++v.elapsed == kApproach) v.chatted = town_.chat(v.host, guest);
        if (v.elapsed == kEnd) v.host = -1;
    }
}

void Game::tick() {
    step();
    collectXp();
}

void Game::step() {
    if (++ticks_ >= kTicksPerHour) {
        ticks_ = 0;
        town_.passHour();
        const int clock = town_.hour() % 24;
        if (clock == 22 || clock == 7) {
            forgetRoutes();
            for (Walker& w : walkers_) {
                if (w.actor.inside == kNoObject) continue;
                w.wait = clock == 7 ? 1 : 2;
            }
        }
    }
    const int count = static_cast<int>(walkers_.size());
    for (int i = 0; i < count; ++i) move(i);
    sendVisitorsOut();
    meetings();
    for (int a = 0; a < count; ++a) {
        for (int b = a + 1; b < count; ++b) {
            const Actor& x = walkers_[a].actor;
            const Actor& y = walkers_[b].actor;
            if (x.inside != kNoObject || y.inside != kNoObject) {
                if (x.inside != y.inside) continue;
                const Object* room = object(x.inside);
                if (!room || room->kind == Kind::House) continue;
            }
            const int dx = x.pos.x - y.pos.x;
            const int dy = x.pos.y - y.pos.y;
            if (dx * dx + dy * dy <= 1 && random(8) == 0) town_.chat(a, b);
        }
    }
}

void Game::catchUp(int hours) {
    if (hours <= 0) return;
    if (hours > kMaxOfflineHours) hours = kMaxOfflineHours;
    const int before = town_.takeXp();
    for (int i = 0; i < hours * kTicksPerHour; ++i) step();
    town_.limitOfflineXp(hours, before);
    collectXp();
}

void Game::forgetRoutes() {
    for (Walker& w : walkers_) {
        w.path.clear();
        w.goal = kNoObject;
    }
}

Result Game::after(Result result) {
    if (result == Result::Ok) {
        forgetRoutes();
        // A building keeps its ID on relocation and undo, but its door moves.
        for (auto& w : walkers_) {
            if (const auto* o = object(w.actor.inside)) w.actor.pos = Map::door(*o);
        }
        assignHomes(); // a house may have been built or removed
        sendVisitorsOut();
    }
    return result;
}
bool Game::after(bool done) {
    collectXp();
    return done;
}

Result Game::preview(Edit action, Point at, int value, Point from) const {
    Map trial = map_;
    switch (action) {
        case Edit::Paint:
            if (value < 0 || value > static_cast<int>(Tile::Sand)) return Result::Locked;
            return trial.paint(at, static_cast<Tile>(value), actors());
        case Edit::Place:
            if (value < 0 || value > static_cast<int>(Kind::Arbor)) return Result::Locked;
            return trial.place(at, static_cast<Kind>(value), actors());
        case Edit::Erase: return trial.erase(at, actors());
        case Edit::Move: return trial.relocate(from, at, actors());
    }
    return Result::Locked;
}

Result Game::paint(Point p, Tile tile) { return after(map_.paint(p, tile, actors())); }
Result Game::place(Point p, Kind kind) { return after(map_.place(p, kind, actors())); }
Result Game::erase(Point p) { return after(map_.erase(p, actors())); }
Result Game::relocate(Point from, Point to) {
    return after(map_.relocate(from, to, actors()));
}
Result Game::undo() { return after(map_.undo(actors())); }

bool Game::feed(int id, int food) { return after(town_.serve(id, food)); }
bool Game::solveWorry(int id) { return after(town_.solveWorry(id)); }
bool Game::reconcile(int a, int b) { return after(town_.reconcile(a, b)); }
bool Game::travel(int id) {
    if (!town_.travel(id)) return false;
    Walker& w = walkers_[id];
    if (const Object* o = object(w.actor.inside)) w.actor.pos = Map::door(*o);
    w.actor.inside = kNoObject;
    w.visit = {};
    w.path.clear();
    w.goal = kNoObject;
    sendVisitorsOut();
    return true;
}
bool Game::answerConfession(int a, int b, bool yes) { return after(town_.answerConfession(a, b, yes)); }
bool Game::answerBreakup(int a, int b, bool keep) { return after(town_.answerBreakup(a, b, keep)); }

std::string Game::save() const {
    Writer out;
    out.put(11); // learned recipes and live house visits
    out.put(static_cast<long long>(rng_));
    out.put(ticks_);
    map_.save(out);
    town_.save(out);
    for (const Walker& w : walkers_) {
        out.put(w.actor.pos.x);
        out.put(w.actor.pos.y);
        out.put(w.actor.inside);
        out.put(w.wait);
        out.put(w.home);
    }
    town_.saveItems(out);
    for (const Walker& w : walkers_) {
        out.put(w.outside);
        out.put(w.visit.host);
        out.put(w.visit.elapsed);
        out.put(w.visit.chatted);
    }
    out.put(11);
    return out.data;
}

bool Game::load(const std::string& data) {
    Reader in(data);
    Game next = *this;
    const int version = static_cast<int>(in.get(6, 11));
    next.rng_ = static_cast<std::uint32_t>(in.get(1, 4294967295LL));
    next.ticks_ = static_cast<int>(in.get(0, kTicksPerHour));
    if (!next.map_.load(in) || !next.town_.load(in)) return false;
    next.walkers_.assign(next.town_.size(), {});
    for (Walker& w : next.walkers_) {
        w.actor.pos.x = static_cast<int>(in.get(0, kMaxWidth - 1));
        w.actor.pos.y = static_cast<int>(in.get(0, kMaxHeight - 1));
        w.actor.inside = static_cast<int>(in.get(kNoObject, 1000000));
        w.wait = static_cast<int>(in.get(-1000, 1000));
        w.home = static_cast<int>(in.get(kNoObject, 1000000));
    }
    if (!next.town_.loadItems(in, version)) return false;
    if (version >= 11) {
        for (Walker& w : next.walkers_) {
            w.outside = static_cast<int>(in.get(0, 60));
            Visit& v = w.visit;
            v.host = static_cast<int>(in.get(-1, next.town_.size()-1));
            v.elapsed = static_cast<int>(in.get(0, kEnd));
            v.chatted = in.get(0, 1) != 0;
            if (!in.ok() || (v.chatted && v.elapsed < kApproach)) return false;
            if (v.host >= 0) {
                const Walker& host = next.walkers_[v.host];
                if (v.elapsed == 0 || v.elapsed == kEnd || w.actor.inside == kNoObject ||
                    w.actor.inside == w.home || host.home != w.actor.inside ||
                    host.actor.inside != w.actor.inside) return false;
            } else if (v.elapsed != 0 && v.elapsed != kEnd) return false;
        }
        if (in.get(11, 11) != 11) return false;
    }
    if (!in.ok() || !in.done()) return false;
    *this = next;
    return true;
}

} // namespace isla
