#include "isla/game.hpp"
#include <cstdlib>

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

// The hand is never part of a save. The actor stays at a valid world
// position and does not consume its route while the other walkers advance.
bool Game::available(int id) const {
    return id >= 0 && id < town_.size() && !town_.character(id).away &&
           town_.want(id) != Want::Rest;
}

void Game::interruptVisit(int id) {
    for (int i = 0; i < town_.size(); ++i) {
        Visit& v = walkers_[i].visit;
        if (v.host == id || (i == id && v.host >= 0))
            v = {-1, kEnd, false}; // don't replay the greeting or its award
    }
}

bool Game::lift(int id) {
    if (lifted_ >= 0 || !available(id)) return false;
    const int room = actor(id).inside;
    if (room != kNoObject && (!object(room) || floorRoom_ != room)) return false;
    stopEncounter(id);
    interruptVisit(id);
    lifted_ = id;
    liftRoom_ = room;
    return true;
}

void Game::roomFloor(int room, const std::string& mask) {
    floorRoom_ = kNoObject;
    bodies_.clear();
    if (mask.size() != kRoomCols*kRoomRows || !object(room)) return;
    floorRoom_ = room;
    floor_ = mask;
}

void Game::roomBody(int id, Point p) {
    if (id < 0 || id >= town_.size()) return;
    for (Body& b : bodies_) if (b.id == id) { b.pos=p; return; }
    bodies_.push_back({id,p});
}

bool Game::clearFloor(Point to, int ignore, int partner) const {
    if (to.x < 0 || to.y < 0 || to.x > 448 || to.y > 288 ||
        to.x % kStride || to.y % kStride || floorRoom_ == kNoObject ||
        floor_[to.y/kStride*kRoomCols+to.x/kStride] != '1') return false;
    // Leave the entrance mat unobstructed, even by a partial footprint.
    if (to.x < 272 && to.x+32 > 208 && to.y+32 > 272) return false;
    for (const Body& b : bodies_) {
        if (b.id != ignore && b.id != partner && (actor(b.id).inside == floorRoom_ || actor(b.id).inside == kNoObject) &&
            to.x < b.pos.x+32 && to.x+32 > b.pos.x && to.y < b.pos.y+32 && to.y+32 > b.pos.y)
            return false;
    }
    return true;
}

bool Game::freeOutside(int id, Point to) const {
    if (!map_.walkable(to)) return false;
    for (const auto& o : map_.objects())
        if (info(o.kind).hasDoor && Map::door(o) == to) return false;
    for (int i=0; i<town_.size(); ++i)
        if (i != id && actor(i).inside == kNoObject && !town_.character(i).away &&
            actor(i).pos == to) return false;
    return true;
}

bool Game::canDrop(int id, Point to) const {
    if (id < 0 || id != lifted_ || !available(id) || actor(id).inside != liftRoom_) return false;
    if (liftRoom_ != kNoObject) return floorRoom_ == liftRoom_ && clearFloor(to,id);
    if (!freeOutside(id,to)) return false;
    std::vector<Point> path;
    return map_.findPath(to,actor(id).pos,path);
}

void Game::settle(int id, Point to) {
    Walker& w = walkers_[id];
    w.path.clear();
    w.goal = kNoObject;
    if (w.actor.inside == kNoObject) {
        w.actor.pos = to;
        w.outside = 4;
        w.wait = 2;
    } else if (w.wait < 4) w.wait = 4;
}

bool Game::drop(int id, Point to, bool commit) {
    if (id < 0 || lifted_ != id) return false;
    const bool valid = commit && canDrop(id,to);
    lifted_ = -1;
    restoredCell_ = -1;
    if (valid) {
        settle(id,to);
        invite(id,to);
    }
    else if (available(id) && actor(id).inside==liftRoom_) restoreOrigin(id);
    return valid;
}

// A departing visitor or another walker may now occupy the original body.
// Only resolve a genuine overlap; a normal cancel keeps the fractional step.
void Game::restoreOrigin(int id) {
    const bool outside=liftRoom_==kNoObject;
    Point from=actor(id).pos;
    if (outside) {
        bool occupied=false;
        for (int i=0;i<town_.size();++i)
            if (i!=id && actor(i).inside==kNoObject && !town_.character(i).away &&
                actor(i).pos==from) occupied=true;
        if (!occupied) return;
    } else {
        if (floorRoom_!=liftRoom_) return;
        bool found=false, occupied=false;
        for (const auto& b : bodies_) if (b.id==id) { found=true; from=b.pos; }
        if (!found) return;
        for (const auto& b : bodies_) if (b.id!=id && std::abs(from.x-b.pos.x)<32 &&
                std::abs(from.y-b.pos.y)<32) occupied=true;
        if (!occupied) return;
    }
    int best=1000000;
    Point safe=from;
    const int stride=outside ? 1 : kStride;
    const int w=outside ? map_.width() : kRoomCols, h=outside ? map_.height() : kRoomRows;
    std::vector<Point> route;
    for (int y=0; y<h; ++y) for (int x=0; x<w; ++x) {
        Point q{x*stride,y*stride};
        const int d=std::abs(q.x-from.x)+std::abs(q.y-from.y);
        if (d>=best) continue;
        if (outside ? freeOutside(id,q) && map_.findPath(from,q,route) : clearFloor(q,id)) {
            safe=q; best=d;
        }
    }
    if (best==1000000) return;
    settle(id,safe);
    if (!outside) restoredCell_=safe.y/kStride*kRoomCols+safe.x/kStride;
}

const Game::Encounter* Game::encounter(int id) const {
    for (const auto& e : encounters_)
        if (e.first == id || e.second == id) return &e;
    return nullptr;
}

bool Game::busy(int id) const {
    if (lifted_ == id || encounter(id)) return true;
    for (int i=0; i<town_.size(); ++i)
        if (visit(i).host == id || (i == id && visit(i).host >= 0)) return true;
    return false;
}

void Game::stopEncounter(int id) {
    for (auto it=encounters_.begin(); it!=encounters_.end(); ++it) {
        if (it->first==id || it->second==id) { encounters_.erase(it); return; }
    }
}

// Meet within two real steps, not through a wall. Keep the dropped actor
// at the chosen floor tile and let the other one take the last step.
bool Game::approach(int id, int other, Point to, Point& first, Point& second) const {
    first = to;
    if (actor(id).inside == kNoObject) {
        second = actor(other).pos;
        const int dx=second.x-to.x, dy=second.y-to.y;
        const int distance=std::abs(dx)+std::abs(dy);
        if (distance==1) return true;
        if (distance!=2) return false;
        for (const Point via : {Point{to.x+(dx>0)-(dx<0),to.y},Point{to.x,to.y+(dy>0)-(dy<0)}}) {
            if (!(via==to) && freeOutside(id,via)) {
                first=via;
                return true;
            }
        }
        return false;
    }
    // The other actor may be interpolating between two cells. Prefer a
    // straight line, no longer than two footprints, to a clear facing pose.
    for (const Body& b : bodies_) {
        if (b.id != other) continue;
        const int dx=b.pos.x-to.x, dy=b.pos.y-to.y;
        if (std::abs(dx)+std::abs(dy)>64) return false;
        const int sx=(dx>0)-(dx<0), sy=(dy>0)-(dy<0);
        for (const Point dir : {Point{sx,0}, Point{0,sy}}) {
            if (!dir.x && !dir.y) continue;
            // Check the whole gap, not just the two actors' final positions.
            bool clear=true;
            for (int d=kStride; d<=40; d+=kStride) {
                second = {to.x+dir.x*d,to.y+dir.y*d};
                if (!clearFloor(second,id,other)) { clear=false; break; }
            }
            if (!clear) continue;
            Point p = second;
            // Check both legs up to the other person's current cell.
            const Point end{((b.pos.x+4)/8)*8,((b.pos.y+4)/8)*8};
            for (int k=0; k<8 && !(p==end); ++k) {
                if (p.x!=end.x) p.x += p.x < end.x ? kStride : -kStride;
                else p.y += p.y < end.y ? kStride : -kStride;
                if (!clearFloor(p,id,other)) break;
            }
            if (p==end && clearFloor(end,id,other)) return true;
        }
    }
    return false;
}

void Game::invite(int id, Point to) {
    if (!available(id) || busy(id)) return;
    for (int j=0; j<town_.size(); ++j) {
        if (j==id || !available(j) || busy(j) || actor(j).inside!=actor(id).inside) continue;
        Point first, second;
        if (!approach(id,j,to,first,second)) continue;
        settle(j,actor(j).pos);
        encounters_.push_back({id,j,0,first,second});
        return;
    }
}

void Game::conversations() {
    for (auto it=encounters_.begin(); it!=encounters_.end();) {
        Encounter& e=*it;
        const int a=e.first,b=e.second;
        if (!available(a) || !available(b) || actor(a).inside!=actor(b).inside ||
            ++e.elapsed >= kGoodbye) {
            it=encounters_.erase(it);
            continue;
        }
        if (e.elapsed==1 && actor(a).inside==kNoObject) {
            if (!freeOutside(a,e.left)) { it=encounters_.erase(it); continue; }
            walkers_[a].actor.pos=e.left;
        }
        // A previous chat today can still get a greeting, but never another
        // player-triggered reward. Town owns arguments, bonds and daily limits.
        if (e.elapsed==kGather && town_.pair(a,b).chatsToday==0)
            e.chatted=town_.chat(a,b);
        ++it;
    }
}

void Game::move(int id) {
    if (lifted_ == id || encounter(id)) return;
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
    if (lifted_ >= 0 && liftRoom_ == kNoObject && next == actor(lifted_).pos) return;
    for (const auto& e : encounters_)
        if (actor(e.first).inside==kNoObject &&
            (next==e.left || next==e.right || next==actor(e.first).pos)) return;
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
        if (guest == lifted_ || encounter(guest) || room == kNoObject || room == w.home || v.elapsed == kEnd) continue;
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
                if (i == lifted_ || encounter(i) || host.home != room || host.actor.inside != room) continue;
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
    if (lifted_ >= 0 && !available(lifted_)) lifted_ = -1;
    conversations();
    for (int i = 0; i < count; ++i) move(i);
    sendVisitorsOut();
    if (lifted_ >= 0 && actor(lifted_).inside != liftRoom_) lifted_ = -1;
    meetings();
    for (int a = 0; a < count; ++a) {
        for (int b = a + 1; b < count; ++b) {
            if (a == lifted_ || b == lifted_ || encounter(a) || encounter(b)) continue;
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
    if (id == lifted_) lifted_ = -1;
    stopEncounter(id);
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
    out.put(12); // resident encounters; held actors always save at their origin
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
    out.put(static_cast<int>(encounters_.size()));
    for (const auto& e : encounters_) {
        out.put(e.first); out.put(e.second); out.put(e.elapsed); out.put(e.chatted);
        out.put(e.left.x); out.put(e.left.y); out.put(e.right.x); out.put(e.right.y);
    }
    out.put(12);
    return out.data;
}

bool Game::load(const std::string& data) {
    Reader in(data);
    Game next = *this;
    next.lifted_ = -1;
    next.encounters_.clear();
    const int version = static_cast<int>(in.get(6, 12));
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
        next.encounters_.clear();
        if (version>=12) {
            const int n=static_cast<int>(in.get(0,next.town_.size()/2));
            for (int j=0; j<n; ++j) {
                const int maxId=next.town_.size()-1;
                Encounter e{};
                e.first=static_cast<int>(in.get(0,maxId));
                e.second=static_cast<int>(in.get(0,maxId));
                e.elapsed=static_cast<int>(in.get(0,kGoodbye-1));
                e.chatted=in.get(0,1)!=0;
                if (!in.ok() || e.first==e.second || (e.chatted && e.elapsed<kGather) ||
                    next.busy(e.first) || next.busy(e.second)) return false;
                const int room=next.actor(e.first).inside;
                if (room!=next.actor(e.second).inside) return false;
                for (Point* p : {&e.left,&e.right}) {
                    p->x=static_cast<int>(in.get(0,448));
                    p->y=static_cast<int>(in.get(0,288));
                    if (room==kNoObject ? !next.map_.walkable(*p) : (p->x%8 || p->y%8)) return false;
                }
                const int gap=std::abs(e.left.x-e.right.x)+std::abs(e.left.y-e.right.y);
                if (gap!=(room==kNoObject ? 1 : 40) || (room==kNoObject &&
                    (!(next.actor(e.second).pos==e.right) ||
                     (e.elapsed && !(next.actor(e.first).pos==e.left))))) return false;
                next.encounters_.push_back(e);
            }
        }
        if (in.get(version,version)!=version) return false;
    }
    if (!in.ok() || !in.done()) return false;
    next.restoredCell_ = -1;
    next.floorRoom_ = kNoObject;
    next.bodies_.clear();
    *this = next;
    return true;
}

} // namespace isla
