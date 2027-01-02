#include "isla/game.hpp"

#include <algorithm>
#include <cstdlib>
#include <utility>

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
    leave(id);
    interruptVisit(id);
    lifted_ = id;
    liftRoom_ = room;
    return true;
}

bool Game::carryOutside(int id) {
    if (id < 0 || id != lifted_ || liftRoom_ == kNoObject || !available(id) ||
        actor(id).inside != liftRoom_) return false;
    const Object* house = object(liftRoom_);
    if (!house || !info(house->kind).hasDoor) return false;
    const Point door = Map::door(*house);
    // Reserve a real, accessible fallback on the street. Cancel, F5 and the
    // autosave must not strand the actor on the entrance or in both scenes.
    std::vector<Point> path;
    for (int radius=1; radius<=3; ++radius) {
        for (int dy=radius; dy>=-radius; --dy) {
            const int dx=radius-std::abs(dy);
            for (int offset : {dx,-dx}) {
                const Point to{door.x+offset,door.y+dy};
                if (!freeOutside(id,to) || !map_.findPath(door,to,path) ||
                    static_cast<int>(path.size())!=radius) continue;
                Walker& w=walkers_[id];
                w.actor.inside=liftRoom_=kNoObject;
                w.visit={}; w.path.clear(); w.goal=kNoObject;
                w.outside=32; w.wait=2;
                w.actor.pos=to;
                sendVisitorsOut();
                return true;
            }
        }
    }
    return false;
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

// Dropping onto somebody is a wish to bring them together: they step aside.
// When they cannot, the held resident goes to the nearest free spot by them.
Game::Landing Game::landing(int id, Point to) const {
    Landing l{0, -1, to, {}};
    if (id < 0 || id != lifted_ || !available(id) || actor(id).inside != liftRoom_) return l;
    const bool indoors = liftRoom_ != kNoObject;
    if (indoors && floorRoom_ != liftRoom_) return l;
    Point at{};
    if (!indoors) {
        for (int j=0; j<town_.size(); ++j)
            if (j != id && available(j) && actor(j).inside == kNoObject && actor(j).pos == to) {
                l.partner = j; at = to;
            }
    } else {
        int closest = 1000;
        for (const Body& b : bodies_) {
            const int dx = std::abs(b.pos.x-to.x), dy = std::abs(b.pos.y-to.y);
            if (b.id != id && available(b.id) && actor(b.id).inside == liftRoom_ &&
                dx < 32 && dy < 32 && dx+dy < closest) {
                closest = dx+dy; l.partner = b.id; at = b.pos;
            }
        }
    }
    std::vector<Point> path;
    const auto openCell = [&](Point p, int also) {
        if (indoors) return clearFloor(p, id, also);
        if (!map_.walkable(p)) return false;
        for (const auto& o : map_.objects())
            if (info(o.kind).hasDoor && Map::door(o) == p) return false;
        for (int i=0; i<town_.size(); ++i)
            if (i != id && i != also && actor(i).inside == kNoObject && !town_.character(i).away &&
                actor(i).pos == p) return false;
        return true;
    };
    if (l.partner < 0) {
        if (openCell(to,-1) && (indoors || map_.findPath(to,actor(id).pos,path))) l.kind = 1;
        return l;
    }
    const Encounter* e = encounter(l.partner);
    const bool closed = e && (static_cast<int>(e->members.size()) >= kMaxGroup ||
                              e->meeting == Meeting::Mediation);
    if (!closed && openCell(to,l.partner) && (indoors || map_.findPath(to,actor(id).pos,path))) {
        // One short step to the side, so that they end up facing each other.
        const Point outside[] = {{1,0},{-1,0},{0,1},{0,-1}};
        const Point room[] = {{40,0},{-40,0},{48,0},{-48,0},{0,40},{0,-40}};
        const int n = indoors ? 6 : 4;
        for (int k=0; k<n; ++k) {
            const Point d = indoors ? room[k] : outside[k];
            const Point p{at.x+d.x, at.y+d.y}, beside{to.x+d.x, to.y+d.y};
            const Point spot = indoors ? beside : p;
            if (!openCell(spot,l.partner) || (!indoors && spot == actor(id).pos && !map_.walkable(spot)))
                continue;
            l.kind = 2; l.other = spot;
            return l;
        }
    }
    // Keep them where they are and find room next to them.
    int best = 1000000;
    const int stride = indoors ? kStride : 1;
    const int w = indoors ? kRoomCols : map_.width(), h = indoors ? kRoomRows : map_.height();
    const int reach = indoors ? 72 : 2;
    for (int y=0; y<h; ++y) for (int x=0; x<w; ++x) {
        const Point p{x*stride, y*stride};
        const int gap = std::abs(p.x-at.x) + std::abs(p.y-at.y);
        const int score = gap*1000 + std::abs(p.x-to.x) + std::abs(p.y-to.y);
        if (gap > reach || gap == 0 || score >= best || !openCell(p,-1)) continue;
        if (!indoors && !map_.findPath(p,at,path)) continue;
        if (!indoors && static_cast<int>(path.size()) > 2) continue;
        best = score; l.kind = 3; l.self = p;
    }
    return l;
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
    const Landing spot = commit ? landing(id,to) : Landing{};
    lifted_ = -1;
    restoredCell_ = -1;
    if (spot.kind) {
        settle(id,spot.self);
        // The client draws rooms itself: tell it when the spot is not the one aimed at.
        if (liftRoom_ != kNoObject && !(spot.self == to))
            restoredCell_ = spot.self.y/kStride*kRoomCols+spot.self.x/kStride;
        if (spot.kind == 2) meet(id,spot);
        else invite(id,spot.self);
    }
    else if (available(id) && actor(id).inside==liftRoom_) restoreOrigin(id);
    separate();
    return spot.kind != 0;
}

void Game::meet(int id, const Landing& spot) {
    const int other = spot.partner;
    interruptVisit(other);
    Walker& w = walkers_[other];
    w.path.clear();
    w.goal = kNoObject;
    if (w.actor.inside == kNoObject) w.actor.pos = spot.other;
    else {
        for (Body& b : bodies_) if (b.id == other) b.pos = spot.other;
        if (w.wait < 6) w.wait = 6;
    }
    // A promise to mediate comes before whatever either of them was doing.
    const Pledge* promise = pledge(id,other);
    if (promise && promise->wait == 0) {
        if (encounter(other)) leave(other);
        start(id,other,spot.self,spot.other,Meeting::Stacked);
        return;
    }
    for (auto& e : encounters_) {
        if (!e.member(other)) continue;
        for (Member& m : e.members) if (m.id == other) m.seat = spot.other;
        consider(e,id,spot.self,Meeting::Stacked);
        return;
    }
    start(id,other,spot.self,spot.other,Meeting::Stacked);
}

bool Game::mediate(int a, int b) {
    if (a < 0 || b < 0 || a >= town_.size() || b >= town_.size() || a == b || !town_.fighting(a,b))
        return false;
    if (!pledge(a,b)) pledges_.push_back({a,b,0,0});
    return true;
}

Game::Pledge* Game::pledge(int a, int b) {
    for (auto& p : pledges_)
        if (((p.a == a && p.b == b) || (p.a == b && p.b == a)) && town_.fighting(a,b)) return &p;
    return nullptr;
}

bool Game::mediating(int a, int b) const { return const_cast<Game*>(this)->pledge(a,b) != nullptr; }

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

const Game::Member* Game::Encounter::member(int id) const {
    for (const auto& m : members) if (m.id == id) return &m;
    return nullptr;
}

Game::Beat Game::Encounter::current() const {
    if (script.empty()) return {};
    const Beat& b = script.front();
    if (b.line != Line::Walk) return b;
    // A short remark now and then while strolling, taking turns.
    if (t % 6 == 3 || t % 6 == 4)
        return {members[(t / 6) % members.size()].id, Line::Stroll, -1, b.ticks};
    return {-1, Line::Walk, -1, b.ticks};
}

const Game::Encounter* Game::encounter(int id) const {
    for (const auto& e : encounters_)
        if (e.member(id)) return &e;
    return nullptr;
}

bool Game::busy(int id) const {
    if (lifted_ == id || encounter(id)) return true;
    for (int i=0; i<town_.size(); ++i)
        if (visit(i).host == id || (i == id && visit(i).host >= 0)) return true;
    return false;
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

Game::Memory& Game::memory(int a, int b) {
    if (a > b) { const int c = a; a = b; b = c; }
    for (auto& m : memory_)
        if (m.a == a && m.b == b) return m;
    memory_.push_back({a, b, 0, -1});
    return memory_.back();
}

void Game::removeMember(Encounter& e, int id) {
    for (auto it=e.members.begin(); it!=e.members.end(); ++it) {
        if (it->id != id) continue;
        e.members.erase(it);
        Walker& w = walkers_[id];
        w.rest = kSocialRest;
        w.path.clear();
        w.goal = kNoObject;
        if (w.actor.inside != kNoObject && w.wait < 6) w.wait = 6;
        // Brought together by the player, they do not rush back to what they were doing.
        const int settle = e.meeting == Meeting::Spontaneous ? 6 : 30;
        if (w.outside < settle) w.outside = settle;
        break;
    }
    const bool speaking = !e.script.empty() && e.script.front().who == id;
    for (auto it=e.script.begin(); it!=e.script.end();) {
        const bool names = it->line == Line::Introduce || it->line == Line::Meet ||
                           it->line == Line::Welcome || it->line == Line::Join;
        if (it->who == id || (names && it->about == id)) it = e.script.erase(it);
        else ++it;
    }
    if (speaking) e.t = 0;
    if (e.leader == id && !e.members.empty()) e.leader = e.members.front().id;
}

void Game::finish(Encounter& e) {
    // Long gatherings start their rest when they end, not when they began.
    for (const auto& a : e.members)
        for (const auto& b : e.members)
            if (a.id < b.id) memory(a.id,b.id).rest = kPairRest;
    while (!e.members.empty()) removeMember(e, e.members.back().id);
    e.script.clear();
}

// Take one resident out; the others carry on while there are at least two.
void Game::leave(int id) {
    for (auto it=encounters_.begin(); it!=encounters_.end(); ++it) {
        if (!it->member(id)) continue;
        removeMember(*it, id);
        if (it->members.size() < 2) finish(*it);
        else settleScript(*it);
        if (it->members.empty()) encounters_.erase(it);
        return;
    }
}

// A placed resident earns one conversation a day with someone; Town owns
// arguments, bonds and the daily limit for spontaneous ones.
void Game::pay(const Encounter& e, int a, int b) {
    if (town_.fighting(a,b)) {
        // Only a completed exchange can lead to a truce. A failed attempt
        // consumes the same daily opportunity as a successful one.
        auto& pair=town_.pair(a,b);
        if (pair.chatsToday!=0) return;
        ++pair.chatsToday;
        const int trust=std::min(town_.friendship(a,b),town_.friendship(b,a));
        if (random(100)<(trust>=30 ? 60 : trust<0 ? 15 : 35)) town_.reconcile(a,b);
        return;
    }
    if (!e.manual || town_.pair(a,b).chatsToday == 0) town_.chat(a,b);
}

// How long and in what way these two would like to spend time together.
void Game::plan(Encounter& e) {
    const int a = e.members[0].id, b = e.members[1].id;
    const Bond bond = town_.bond(a,b);
    const auto& x = town_.character(a);
    const auto& y = town_.character(b);
    const int talk = (x.profile.personality.talk + y.profile.personality.talk) / 2;
    const int energy = (x.profile.personality.energy + y.profile.personality.energy) / 2;
    const bool low = x.worried || y.worried || x.happiness < 36 || y.happiness < 36;
    const int closeness = bond >= Bond::BestFriends ? 3 : bond >= Bond::Friends ? 2 :
                          bond == Bond::Acquaintances ? 1 : 0;
    // Passing by, many just say hello. Brought together, they rarely do.
    const int passing[] = {40,30,15,8}, placed[] = {10,5,2,0};
    int brief = e.meeting == Meeting::Spontaneous ? passing[closeness] + (talk <= 3 ? 10 : 0)
              : e.meeting == Meeting::Near ? placed[closeness] : 0;
    if (e.meeting == Meeting::Spontaneous &&
        (town_.want(a) == Want::Eat || town_.want(b) == Want::Eat)) brief += 30;
    if (random(100) < brief) {
        e.outing = false;
        e.span = e.until = 0;
        return;
    }
    const auto within = [](int low_, int high, int extra) {
        return std::max(low_, std::min(high, low_ + extra));
    };
    int chance = closeness == 3 ? 80 : closeness == 2 ? 65 : closeness == 1 ? 35 : 12;
    chance += (energy >= 6 ? 10 : 0) - (energy <= 2 ? 10 : 0);
    e.outing = random(100) < chance;
    const int mood = (talk-4)*4 + (low ? 8 : 0) + random(20);
    if (e.outing) {
        e.span = within(pacing_.outingMin, pacing_.outingMax,
                        (closeness-1)*14 + (energy-4)*6 + (low ? 10 : 0) + random(30));
        if (random(10) == 0) e.span += 20 + random(20);
    } else if (closeness >= 2)
        e.span = within(pacing_.closeMin, pacing_.closeMax, mood + (closeness-2)*12 + random(12));
    else
        e.span = within(pacing_.chatMin, pacing_.chatMax, mood + closeness*8);
    e.until = e.outing ? pacing_.blockMin + random(pacing_.blockMax-pacing_.blockMin+1) : e.span;
}

// One subject: somebody brings it up, the others answer and react.
void Game::takeTurn(Encounter& e) {
    const int size = static_cast<int>(e.members.size());
    int at = 0;
    for (int k=0; k<size; ++k) if (e.members[k].id == e.last) at = k+1;
    // Quiet people sometimes let their turn to start pass.
    if (town_.character(e.members[at % size].id).profile.personality.talk <= 3 && random(2) == 0 &&
        e.members[(at+1) % size].id != e.last) ++at;
    const int who = e.members[at % size].id, other = e.members[(at+1) % size].id;
    e.last = who;
    int topic = random(kTopics-1);
    if (topic >= e.topic && e.topic >= 0) ++topic;
    e.topic = topic;
    const auto say = [&](int id, Line line) {
        e.script.push_back({id, line, topic, town_.character(id).profile.personality.talk >= 6 ? 4 : 3});
    };
    const auto pause = [&](int ticks) { e.script.push_back({-1, Line::None, -1, ticks}); };
    pause(1 + random(2));
    say(who, Line::Topic); pause(1);
    say(other, Line::Answer); pause(random(5) == 0 ? 3 + random(2) : 1 + random(2));
    say(size > 2 ? e.members[(at+2) % size].id : who, Line::Opinion); pause(1);
    say(size > 3 ? e.members[(at+3) % size].id : other, Line::React);
    e.script.push_back({-1, Line::Decide, -1, 0});
}

void Game::start(int a, int b, Point first, Point second, Meeting meeting) {
    Encounter e;
    Memory& past = memory(a,b);
    e.members = {{a, first}, {b, second}};
    e.meeting = meeting;
    e.manual = meeting != Meeting::Spontaneous;
    e.leader = a;
    const bool recent = past.rest > 0;
    past.rest = kPairRest;
    const Bond bond = town_.bond(a,b);
    const auto say = [&](int who, Line line, int ticks) {
        e.script.push_back({who, line, -1, ticks});
        e.last = who;
    };
    const auto pause = [&](int ticks) { e.script.push_back({-1, Line::None, -1, ticks}); };
    pause(2); // notice and look at each other
    const Pledge* promise = e.manual ? pledge(a,b) : nullptr;
    if (promise && promise->wait == 0 && !town_.urgent(a) && !town_.urgent(b)) {
        startMediation(e, *promise);
    } else if (town_.fighting(a,b) || bond == Bond::Enemies) {
        say(a, Line::Tense, 3); pause(2); say(b, Line::TenseReply, 3);
    } else if (town_.urgent(a) || town_.urgent(b) || (recent && !e.manual)) {
        say(a, Line::Hello, 3); say(b, Line::Reply, 3);
        const int hungry = town_.urgent(a) ? a : town_.urgent(b) ? b : -1;
        if (hungry >= 0) { pause(1); say(hungry, Line::Hurry, 3); }
    } else {
        plan(e);
        const bool stranger = bond == Bond::Strangers, close = bond >= Bond::Friends;
        say(a, stranger ? Line::HelloNew : close ? Line::HelloFriend : Line::Hello, 3);
        pause(1);
        say(b, stranger ? Line::ReplyNew : Line::Reply, 3);
        const auto low = [&](int id) {
            return town_.character(id).worried || town_.character(id).happiness < 36;
        };
        if (close && (low(a) || low(b))) {
            const int sad = low(a) ? a : b;
            pause(1); say(sad, Line::Worry, 3); pause(3);
            say(sad == a ? b : a, Line::Comfort, 3); pause(2);
        }
        e.script.push_back({-1, Line::Decide, -1, 0});
    }
    encounters_.push_back(e);
}

// Both say their part. How it ends is decided by who they are and what happened
// between them; the player only made the meeting possible.
void Game::startMediation(Encounter& e, const Pledge& p) {
    const int a = p.a, b = p.b;
    e.meeting = Meeting::Mediation;
    e.manual = true;
    e.leader = a;
    const auto& x = town_.character(a);
    const auto& y = town_.character(b);
    const int trust = std::min(town_.friendship(a,b), town_.friendship(b,a));
    // The longer a quarrel lasts the more friendship it eats: trust is its weight.
    const int score = 52 + std::max(-40, std::min(40, trust/2)) +
        ((x.happiness + y.happiness)/2 - 50)/3 +
        (y.profile.personality.expression + y.profile.personality.decision - 8)*2 +
        (town_.formerPartners(a,b) ? -12 : 0) + p.tries*8 + random(61) - 30;
    e.outcome = static_cast<int>(score >= 62 ? Outcome::Reconciled : score >= 48 ? Outcome::NeedTime :
                                 score >= 34 ? Outcome::NotReady : Outcome::Failed);
    const auto say = [&](int who, Line line, int ticks) {
        e.script.push_back({who, line, e.outcome, ticks});
        e.last = who;
    };
    const auto pause = [&](int ticks) { e.script.push_back({-1, Line::None, -1, ticks}); };
    const Line answers[] = {Line::Forgive, Line::NeedTime, Line::NotReady, Line::Reject};
    say(a, Line::Upset, 4); pause(2); say(b, Line::Listen, 3); pause(2);
    say(a, Line::Sorry, 4); pause(4);
    say(b, answers[e.outcome], 4); pause(2);
    say(a, Line::Closing, 3); pause(2);
    e.span = 0;
    e.script.push_back({-1, Line::Decide, -1, 0});
}

// Applied once, when the answer to the apology begins.
void Game::settleMediation(Encounter& e) {
    const int a = e.members[0].id, b = e.members[1].id;
    Pledge* p = pledge(a,b);
    if (!p) return;
    const auto warm = [&](int amount) {
        for (const auto& side : {std::pair<int,int>{a,b}, std::pair<int,int>{b,a}}) {
            auto& l = town_.link(side.first, side.second);
            l.friendship = std::min(100, l.friendship + amount);
        }
    };
    const auto outcome = static_cast<Outcome>(e.outcome);
    if (outcome == Outcome::Reconciled) {
        town_.reconcile(a,b);
        warm(6);
        e.span = e.until = e.age + pacing_.chatMin; // and they stay a while
    } else {
        if (outcome == Outcome::NeedTime && p->tries == 0) warm(4);
        p->wait = kMediationRest;
        if (++p->tries < kMediationTries) return;
    }
    for (auto it = pledges_.begin(); it != pledges_.end(); ++it)
        if (&*it == p) { pledges_.erase(it); break; }
}

// Somebody else arrives. They decide once, from how well they know each one.
bool Game::consider(Encounter& e, int third, Point seat, Meeting how) {
    const bool placed = how != Meeting::Spontaneous;
    // A mediation is private, and a full group stays as it is.
    if (e.meeting == Meeting::Mediation ||
        static_cast<int>(e.members.size()) >= kMaxGroup || e.member(third) ||
        (!placed && (e.asked & (1u << third)))) return false;
    e.asked |= 1u << third;
    int a = e.members[0].id, b = e.members[1].id;
    const auto hostile = [&](int m) {
        return town_.fighting(third,m) || town_.bond(third,m) == Bond::Enemies;
    };
    // A fourth guest also knows (or may have argued with) the third.
    // Use the most familiar host and the least familiar guest for introductions.
    for (const auto& member : e.members) {
        if (hostile(member.id)) return false;
        if (town_.bond(third,member.id)>town_.bond(third,a)) a=member.id;
        if (town_.bond(third,member.id)<town_.bond(third,b)) b=member.id;
    }
    if (a==b) b=e.members[1].id;
    bool intimate = false;
    for (const Beat& beat : e.script)
        intimate = intimate || beat.line == Line::Worry || beat.line == Line::Comfort ||
                   beat.line == Line::Tense || beat.line == Line::TenseReply;
    const bool hurried = town_.urgent(third);
    const bool metA = town_.bond(third,a) != Bond::Strangers;
    const bool metB = town_.bond(third,b) != Bond::Strangers;
    const bool wellA = town_.bond(third,a) >= Bond::Friends;
    const bool wellB = town_.bond(third,b) >= Bond::Friends;
    const int shy = town_.character(third).profile.personality.talk <= 3 ? 15 : 0;
    // Set down on one of them on purpose: much keener to be part of it.
    const int roll = random(100) - (how == Meeting::Stacked ? 30 : 0);
    enum class Choice { Ignore, Wave, Join, Introduce } choice = Choice::Wave;
    int friendId = -1, stranger = -1;
    // Once the goodbyes have started there is nothing left to join.
    bool bye = false, goesOn = false;
    for (const Beat& beat : e.script) {
        bye = bye || beat.line == Line::Bye;
        goesOn = goesOn || beat.line == Line::Decide;
    }
    if (hurried || intimate || (bye && !goesOn)) choice = placed ? Choice::Wave : Choice::Ignore;
    else if (wellA && wellB) choice = roll < 90 - shy ? Choice::Join : Choice::Wave;
    else if (metA != metB) {
        friendId = metA ? a : b;
        stranger = metA ? b : a;
        const bool well = metA ? wellA : wellB;
        if (roll < (well ? 85 : 50) - shy) choice = Choice::Introduce;
    } else if (metA) choice = roll < 60 - shy ? Choice::Join : Choice::Wave;
    else {
        const bool chatty = town_.character(a).profile.personality.talk >= 6 ||
                            town_.character(b).profile.personality.talk >= 6;
        if (placed && roll < (chatty ? 35 : 12) - shy) choice = Choice::Join; // invited in
        else if (!placed && roll >= 35) choice = Choice::Ignore;
    }
    if (choice == Choice::Ignore) return false;

    e.members.push_back({third, seat});
    Walker& w = walkers_[third];
    w.path.clear();
    w.goal = kNoObject;
    // Placed by the player they are already there; walking up they step next tick.
    if (w.actor.inside == kNoObject && placed) w.actor.pos = seat;
    else if (w.wait < 6) w.wait = 6;

    std::vector<Beat> hello;
    const int host = metA ? a : b;
    if (choice == Choice::Wave) {
        hello = {{third, Line::Wave, -1, 2}, {third, Line::Leave, -1, 0}};
    } else if (choice == Choice::Introduce) {
        hello = {{friendId, Line::Introduce, third, 3}, {stranger, Line::Meet, third, 2},
                 {third, Line::Meet, stranger, 2}};
    } else {
        const int welcomer = (wellB && !wellA) ? b : host;
        hello = {{welcomer, Line::Welcome, third, 2}, {third, Line::Join, welcomer, 2}};
    }
    // Nobody talks over the sentence being said. A stroll stops for a moment.
    const bool walking = e.walking();
    if (walking) { e.script.front().ticks -= e.t; e.t = 0; }
    std::size_t at = walking || e.script.empty() ? 0 : 1;
    // Queue behind anybody who is still being greeted.
    const auto arriving = [](Line l) {
        return l == Line::Introduce || l == Line::Meet || l == Line::Welcome ||
               l == Line::Join || l == Line::Wave;
    };
    while (at < e.script.size() &&
           (arriving(e.script[at].line) ||
            (e.script[at].line == Line::Leave && at > 0 && e.script[at-1].line == Line::Wave))) ++at;
    if (choice != Choice::Wave) {
        // The pending turns stay; there is simply more time and one more voice.
        hello.push_back({third, Line::Chat, -1, 2});
        e.span = std::max(e.span, e.age + 20);
        e.until = std::max(e.until, e.age + 10);
        if (e.meeting == Meeting::Spontaneous) e.meeting = how;
        bool carriesOn = false;
        for (const Beat& beat : e.script)
            carriesOn = carriesOn || beat.line == Line::Decide || beat.line == Line::Walk;
        if (!carriesOn) e.script.push_back({-1, Line::Decide, -1, 0});
    }
    e.script.insert(e.script.begin() + std::min(at, e.script.size()), hello.begin(), hello.end());
    return true;
}

void Game::invite(int id, Point to) {
    if (!available(id) || busy(id)) return;
    Point first, second;
    for (auto& e : encounters_) {
        if (actor(e.members[0].id).inside != actor(id).inside) continue;
        for (const Member m : std::vector<Member>(e.members)) {
            if (!approach(id,m.id,to,first,second)) continue;
            if (consider(e,id,first,Meeting::Near)) return;
            break;
        }
    }
    // Somebody they owe a talk to comes first.
    for (int pass=0; pass<2; ++pass) for (int j=0; j<town_.size(); ++j) {
        if (j==id || !available(j) || busy(j) || actor(j).inside!=actor(id).inside) continue;
        if (pass == 0 && !pledge(id,j)) continue;
        if (!approach(id,j,to,first,second)) continue;
        settle(j,actor(j).pos);
        start(id,j,first,second,Meeting::Near);
        return;
    }
}

// Spontaneous gatherings: neighbours who happen to pass next to each other.
void Game::crossings() {
    const int count = town_.size();
    const auto near = [this](int a, int b) {
        const int gap = std::abs(actor(a).pos.x-actor(b).pos.x) + std::abs(actor(a).pos.y-actor(b).pos.y);
        return gap >= 1 && gap <= 2;
    };
    const auto free = [this](int id) {
        return id != held_ && available(id) && !busy(id) && walkers_[id].rest == 0;
    };
    for (auto& e : encounters_) {
        if (actor(e.members[0].id).inside != kNoObject) continue;
        for (int c=0; c<count; ++c) {
            if (!free(c) || actor(c).inside != kNoObject || !freeOutside(c,actor(c).pos)) continue;
            for (const Member m : std::vector<Member>(e.members)) {
                Point first, second;
                if (!near(c,m.id) || !approach(c,m.id,actor(c).pos,first,second)) continue;
                consider(e,c,first,Meeting::Spontaneous);
                break;
            }
        }
    }
    for (int a = 0; a < count; ++a) {
        for (int b = a + 1; b < count; ++b) {
            if (a == lifted_ || b == lifted_ || encounter(a) || encounter(b)) continue;
            const Actor& x = walkers_[a].actor;
            const Actor& y = walkers_[b].actor;
            if (x.inside != kNoObject || y.inside != kNoObject) {
                // Shops and cafés keep their quick chats; houses use visits.
                if (x.inside != y.inside) continue;
                const Object* room = object(x.inside);
                if (room && room->kind != Kind::House && random(8) == 0) town_.chat(a, b);
                continue;
            }
            if (!near(a,b) || !free(a) || !free(b) || memory(a,b).rest > 0) continue;
            if (town_.fighting(a,b) || town_.bond(a,b) == Bond::Enemies) continue;
            if (!freeOutside(a,x.pos) || !freeOutside(b,y.pos) || random(3) != 0) continue;
            Point first, second;
            if (!approach(a,b,x.pos,first,second)) continue;
            // Whoever did not start last time takes the initiative.
            if (memory(a,b).leader == a) start(b,a,y.pos,first,Meeting::Spontaneous);
            else start(a,b,first,y.pos,Meeting::Spontaneous);
        }
    }
}

// Somewhere to wander to together; false when there is no comfortable way.
bool Game::chooseStroll(Encounter& e) {
    const int lead = e.leader;
    const int room = actor(lead).inside;
    if (room == kNoObject) {
        const Point from = actor(lead).pos;
        std::vector<Point> route;
        for (int n=0; n<40; ++n) {
            const Point to{from.x + random(19) - 9, from.y + random(15) - 7};
            if (!freeOutside(lead,to) || !map_.findPath(from,to,route)) continue;
            if (route.size() < 5 || route.size() > 14) continue;
            e.goal = to;
            e.dir = {};
            e.stuck = 0;
            return true;
        }
        return false;
    }
    // Indoors: everybody moves a few steps to another free spot of the same room.
    if (floorRoom_ != room) return false;
    const std::vector<Body> everyone = bodies_;
    for (auto it=bodies_.begin(); it!=bodies_.end();)
        if (e.member(it->id)) it = bodies_.erase(it); else ++it;
    const Point offsets[] = {{80,0},{-80,0},{0,48},{0,-48},{48,40},{-48,40},{48,-40},{-48,-40}};
    const int first = random(8);
    bool found = false;
    for (int n=0; n<8 && !found; ++n) {
        const Point d = offsets[(first+n)%8];
        bool clear = true;
        for (const Member& m : e.members)
            clear = clear && clearFloor({m.seat.x+d.x, m.seat.y+d.y}, m.id);
        if (!clear) continue;
        for (Member& m : e.members) m.seat = {m.seat.x+d.x, m.seat.y+d.y};
        found = true;
    }
    bodies_ = everyone;
    return found;
}

// One tile per tick. Side by side where there is room, otherwise in file.
void Game::stroll(Encounter& e) {
    if (actor(e.leader).inside != kNoObject) return;
    const auto gap = [](Point a, Point b) { return std::abs(a.x-b.x) + std::abs(a.y-b.y); };
    const Point from = actor(e.leader).pos;
    std::vector<Point> route;
    if (from == e.goal || !map_.findPath(from,e.goal,route) || route.empty()) {
        e.stuck = 99;
        return;
    }
    const Point next = route.front();
    const Point dir{next.x-from.x, next.y-from.y};
    for (int i=0; i<town_.size(); ++i)
        if (!e.member(i) && actor(i).inside == kNoObject && !town_.character(i).away &&
            (actor(i).pos == next || (i == lifted_ && actor(i).pos == next))) {
            ++e.stuck;
            return;
        }
    // The leader waits for whoever fell behind, and hesitates at a corner.
    bool wait = false;
    for (const Member& m : e.members)
        if (m.id != e.leader && gap(actor(m.id).pos, from) > 2) wait = true;
    if (!wait && !(e.dir == Point{}) && !(e.dir == dir)) { e.dir = dir; return; }
    Point trail = from;
    if (!wait) {
        walkers_[e.leader].actor.pos = next;
        e.dir = dir;
        e.stuck = 0;
    } else {
        ++e.stuck;
    }
    const Point head = actor(e.leader).pos;
    // Whoever stood on the leader's next tile swaps places: they cross.
    int crossed = -1;
    for (const Member& m : e.members)
        if (!wait && m.id != e.leader && actor(m.id).pos == head) {
            walkers_[m.id].actor.pos = from;
            crossed = m.id;
        }
    bool beside = false;
    for (const Member& m : e.members) {
        if (m.id == e.leader || m.id == crossed) continue;
        const Point at = actor(m.id).pos;
        Point to = at;
        if (!wait && !beside) {
            for (const Point side : {Point{head.x-dir.y, head.y+dir.x}, Point{head.x+dir.y, head.y-dir.x}})
                if (gap(at,side) == 1 && freeOutside(m.id,side)) { to = side; beside = true; break; }
        }
        if (to == at) {
            std::vector<Point> step;
            if (gap(at,trail) == 1 && freeOutside(m.id,trail)) to = trail;
            else if (gap(at,trail) > 1 && map_.findPath(at,trail,step) && !step.empty() &&
                     freeOutside(m.id,step.front())) to = step.front();
        }
        walkers_[m.id].actor.pos = to;
        trail = at;
    }
    for (Member& m : e.members) m.seat = actor(m.id).pos;
}

// Apply the pending decisions and the effects of the beat that just began.
void Game::settleScript(Encounter& e) {
    while (!e.script.empty()) {
        const Beat beat = e.script.front();
        if (beat.line == Line::Leave) {
            e.script.erase(e.script.begin());
            e.t = 0;
            removeMember(e, beat.who);
            if (e.members.size() < 2) { finish(e); return; }
        } else if (beat.line == Line::Decide) {
            e.script.erase(e.script.begin());
            if (e.age >= e.span) {
                e.script.push_back({-1, Line::Farewell, -1, 0});
                continue;
            }
            if (e.age < e.until || !e.outing || e.age + 16 >= e.span) {
                takeTurn(e);
                continue;
            }
            // Time for a stroll; somebody different leads each time.
            const int size = static_cast<int>(e.members.size());
            int at = 0;
            Memory& past = memory(e.members[0].id, e.members[1].id);
            for (int k=0; k<size; ++k) if (e.members[k].id == past.leader) at = k+1;
            e.leader = e.members[at % size].id;
            if (!chooseStroll(e)) {
                e.outing = false;
                e.span = std::min(e.span, std::max(e.age + 6, pacing_.chatMax));
                takeTurn(e);
                continue;
            }
            past.leader = e.leader;
            const int other = e.members[(at+1) % size].id;
            const bool indoors = actor(e.leader).inside != kNoObject;
            const int walk = indoors ? 6 : 20;
            e.until = e.age + 4 + walk + pacing_.blockMin +
                      random(pacing_.blockMax-pacing_.blockMin+1);
            e.script = {{e.leader, Line::Invite, other, 2}, {other, Line::Accept, e.leader, 2},
                        {-1, Line::Walk, -1, walk}, {-1, Line::None, -1, 2},
                        {-1, Line::Decide, -1, 0}};
        } else if (beat.line == Line::Farewell) {
            e.script.erase(e.script.begin());
            const int size = static_cast<int>(e.members.size());
            if (size >= 3 && random(5) != 0) {
                // The least attached goes first; the rest stay a while longer.
                int going = -1, best = 0;
                for (const Member& m : e.members) {
                    int pull = random(60);
                    for (const Member& o : e.members)
                        if (o.id != m.id) pull += town_.friendship(m.id,o.id) / (size-1);
                    if (going < 0 || pull < best) { going = m.id; best = pull; }
                }
                e.parted = true;
                e.span = e.until = e.age + 12 + random(12);
                e.outing = false;
                e.script = {{going, Line::Bye, -1, 2}, {going, Line::Leave, -1, 0},
                            {-1, Line::None, -1, 1}, {-1, Line::Decide, -1, 0}};
            } else {
                const int first = random(size);
                for (int k=0; k<size; ++k) {
                    if (k) e.script.push_back({-1, Line::None, -1, 1});
                    e.script.push_back({e.members[(first+k)%size].id, Line::Bye, -1, 2});
                }
            }
        } else {
            return;
        }
    }
    finish(e);
}

void Game::encounterTick(Encounter& e) {
    if (held_ >= 0 && e.member(held_)) return; // the others wait too
    const int room = actor(e.members[0].id).inside;
    for (const Member m : std::vector<Member>(e.members))
        if (!available(m.id) || actor(m.id).inside != room) removeMember(e, m.id);
    if (e.members.size() < 2 || ++e.age > pacing_.outingMax + 90) { finish(e); return; }
    settleScript(e);
    if (e.script.empty()) return;
    if (room == kNoObject && !e.walking()) {
        // Noticed two tiles apart: one real step brings them together.
        for (const Member m : std::vector<Member>(e.members)) {
            if (actor(m.id).pos == m.seat) continue;
            if (freeOutside(m.id,m.seat)) walkers_[m.id].actor.pos = m.seat;
            else removeMember(e, m.id);
        }
        if (e.members.size() < 2) { finish(e); return; }
    }
    ++e.t;
    bool over = e.t >= e.script.front().ticks;
    if (e.walking()) {
        stroll(e);
        over = over || e.stuck >= 8 || (room == kNoObject && actor(e.leader).pos == e.goal);
    }
    if (!over) return;
    e.script.erase(e.script.begin());
    e.t = 0;
    // Only a real emergency does not wait for the goodbye, and even then they
    // give company that was arranged for them a moment.
    bool excused = false;
    // The Leave that follows the excuse counts too, or it would be said again and again.
    for (const Beat& b : e.script) excused = excused || b.line == Line::Hurry || b.line == Line::Leave;
    for (const Member& m : e.members) {
        if (excused || e.script.empty() || !town_.urgent(m.id) || e.age < (e.manual ? 16 : 8)) continue;
        e.script.insert(e.script.begin(), {{m.id, Line::Hurry, -1, 2}, {m.id, Line::Leave, -1, 0}});
        excused = true;
    }
    settleScript(e);
    if (e.script.empty()) return;
    // Rewards happen exactly once, when the answering sentence starts.
    const Beat now = e.script.front();
    const int a = e.members[0].id, b = e.members[1].id;
    if (e.meeting == Meeting::Mediation) {
        if (now.line >= Line::Forgive && now.line <= Line::Reject) settleMediation(e);
        return;
    }
    if (now.line == Line::Reply || now.line == Line::ReplyNew || now.line == Line::TenseReply) {
        const bool fought = town_.fighting(a,b);
        pay(e,a,b);
        // An argument breaks out: both have their say before leaving.
        if (!fought && town_.fighting(a,b))
            e.script = {{b, Line::TenseReply, -1, 3}, {-1, Line::None, -1, 2}, {a, Line::Tense, -1, 3},
                        {-1, Line::None, -1, 2}, {a, Line::Bye, -1, 2}, {b, Line::Bye, -1, 2}};
    } else if (now.line == Line::Meet && now.about >= 0 && e.member(now.about) && now.who > -1) {
        // Only the newcomer's reply, not both halves of the introduction.
        if (e.script.size()<2 || e.script[1].line!=Line::Meet || e.script[1].about!=now.who)
            pay(e,now.who,now.about);
    } else if (now.line == Line::Join && now.about >= 0) {
        pay(e,now.who,now.about);
    }
}

void Game::conversations() {
    for (auto& m : memory_) if (m.rest > 0) --m.rest;
    for (auto it=pledges_.begin(); it!=pledges_.end();) {
        if (!town_.fighting(it->a,it->b)) { it = pledges_.erase(it); continue; }
        if (it->wait > 0) --it->wait;
        ++it;
    }
    for (auto& w : walkers_) if (w.rest > 0) --w.rest;
    for (auto it=encounters_.begin(); it!=encounters_.end();) {
        encounterTick(*it);
        if (it->members.empty()) it=encounters_.erase(it);
        else ++it;
    }
}

void Game::move(int id) {
    if (lifted_ == id || held_ == id || encounter(id)) return;
    Walker& w = walkers_[id];
    if (w.stepped) return;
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
        for (const Member& m : e.members)
            if (actor(m.id).inside==kNoObject && (next==m.seat || next==actor(m.id).pos)) return;
    if (!map_.walkable(next)) {
        w.path.clear();
        w.goal = kNoObject;
        return;
    }
    // Never into somebody. Face to face they pass each other; otherwise wait
    // a moment and then look for another way.
    for (int j=0; j<town_.size(); ++j) {
        if (j==id || j==lifted_ || town_.character(j).away || actor(j).inside != kNoObject ||
            !(actor(j).pos == next)) continue;
        Walker& o = walkers_[j];
        if (j != held_ && !o.stepped && !encounter(j) && !o.path.empty() && o.path.front() == w.actor.pos) {
            o.actor.pos = w.actor.pos;
            o.path.erase(o.path.begin());
            o.stepped = true;
            o.blocked = 0;
            break;
        }
        if (++w.blocked >= 2) { w.path.clear(); w.goal = kNoObject; w.blocked = 0; }
        return;
    }
    w.blocked = 0;
    w.stepped = true;
    w.actor.pos = next;
    w.path.erase(w.path.begin());
}

// Doors, loaded games and other shortcuts can still leave two on one tile:
// the one who is not busy talking takes the nearest free step.
void Game::separate() {
    const auto outside = [this](int i) {
        return i != lifted_ && !town_.character(i).away && actor(i).inside == kNoObject;
    };
    for (int b=1; b<town_.size(); ++b)
        for (int a=0; a<b; ++a) {
            if (!outside(a) || !outside(b) || !(actor(a).pos == actor(b).pos)) continue;
            const int who = encounter(b) && !encounter(a) ? a : b;
            const Point from = actor(who).pos;
            std::vector<Point> route;
            bool moved = false;
            for (int radius=1; radius<=4 && !moved; ++radius)
                for (int dy=-radius; dy<=radius && !moved; ++dy) {
                    const int dx = radius-std::abs(dy);
                    // Sideways first: one above the other still hides a face.
                    for (const int side : {dx,-dx}) {
                        const Point to{from.x+side, from.y+dy};
                        if (!freeOutside(who,to) || !map_.findPath(from,to,route)) continue;
                        walkers_[who].actor.pos = to;
                        walkers_[who].path.clear();
                        walkers_[who].goal = kNoObject;
                        for (auto& e : encounters_)
                            for (Member& m : e.members) if (m.id == who) m.seat = to;
                        moved = true;
                        break;
                    }
                }
        }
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
    }
    const bool night = town_.sleepingHours();
    if (night != asleep_) {
        asleep_ = night;
        forgetRoutes();
        for (Walker& w : walkers_) {
            if (w.actor.inside == kNoObject) continue;
            w.wait = night ? 2 : 1;
        }
    }
    const int count = static_cast<int>(walkers_.size());
    if (lifted_ >= 0 && !available(lifted_)) lifted_ = -1;
    conversations();
    for (Walker& w : walkers_) w.stepped = false;
    for (int i = 0; i < count; ++i) move(i);
    sendVisitorsOut();
    separate();
    if (lifted_ >= 0 && actor(lifted_).inside != liftRoom_) lifted_ = -1;
    meetings();
    crossings();
}

void Game::catchUp(int hours) {
    if (hours <= 0) return;
    if (hours > kMaxOfflineHours) hours = kMaxOfflineHours;
    const int before = town_.takeXp();
    // Each missed step is one real minute, so people slept when it was night.
    const int now = town_.clock();
    for (int i = 0; i < hours * kTicksPerHour; ++i) {
        if (now >= 0) town_.setClock(((now - hours*kTicksPerHour + i) % 1440 + 1440) % 1440);
        step();
    }
    town_.setClock(now);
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
bool Game::travel(int id) {
    if (!town_.travel(id)) return false;
    if (id == lifted_) lifted_ = -1;
    leave(id);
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
bool Game::answerBreakup(int a, int b, bool encourage) {
    if (!town_.breakupPending(a,b)) return false;
    const int trust = std::min(town_.friendship(a,b), town_.friendship(b,a));
    const int chance = (trust<0 ? 15 : 45) + (encourage ? 15 : 0);
    return after(town_.answerBreakup(a,b,random(100)<chance));
}

std::string Game::save() const {
    Writer out;
    out.put(15); // kinds of meeting and promises to mediate; held actors save at their origin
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
        out.put(static_cast<int>(e.members.size()));
        for (const auto& m : e.members) { out.put(m.id); out.put(m.seat.x); out.put(m.seat.y); }
        out.put(e.t); out.put(e.age); out.put(e.stuck); out.put(e.leader);
        out.put(e.goal.x); out.put(e.goal.y); out.put(e.dir.x); out.put(e.dir.y);
        out.put(static_cast<long long>(e.asked)); out.put(e.manual); out.put(e.parted);
        out.put(e.span); out.put(e.until); out.put(e.last); out.put(e.outing);
        out.put(static_cast<int>(e.meeting)); out.put(e.topic); out.put(e.outcome);
        out.put(static_cast<int>(e.script.size()));
        for (const auto& b : e.script) {
            out.put(b.who); out.put(static_cast<int>(b.line)); out.put(b.about); out.put(b.ticks);
        }
    }
    out.put(static_cast<int>(memory_.size()));
    for (const auto& m : memory_) { out.put(m.a); out.put(m.b); out.put(m.rest); out.put(m.leader); }
    for (const Walker& w : walkers_) out.put(w.rest);
    out.put(static_cast<int>(pledges_.size()));
    for (const auto& p : pledges_) { out.put(p.a); out.put(p.b); out.put(p.wait); out.put(p.tries); }
    out.put(15);
    return out.data;
}

bool Game::load(const std::string& data) {
    Reader in(data);
    Game next = *this;
    next.lifted_ = -1;
    next.held_ = -1;
    next.encounters_.clear();
    next.memory_.clear();
    next.pledges_.clear();
    const int version = static_cast<int>(in.get(6, 15));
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
        const int people = next.town_.size();
        if (version == 12) {
            // Two-person records of the previous format. The chat they paid is
            // already in Town, so dropping the gathering repeats nothing.
            const int n=static_cast<int>(in.get(0,people/2));
            for (int j=0; j<n*8; ++j) in.get(0,1000000);
        } else if (version >= 13) {
            const int n=static_cast<int>(in.get(0,people/2));
            for (int j=0; j<n; ++j) {
                Encounter e;
                const int size=static_cast<int>(in.get(2,kMaxGroup));
                for (int k=0; k<size; ++k) {
                    Member m{};
                    m.id=static_cast<int>(in.get(0,people-1));
                    m.seat.x=static_cast<int>(in.get(0,448));
                    m.seat.y=static_cast<int>(in.get(0,288));
                    if (!in.ok() || e.member(m.id) || next.busy(m.id) ||
                        (k && next.actor(m.id).inside!=next.actor(e.members[0].id).inside)) return false;
                    e.members.push_back(m);
                }
                e.t=static_cast<int>(in.get(0,60));
                e.age=static_cast<int>(in.get(0,100000));
                e.stuck=static_cast<int>(in.get(0,100));
                e.leader=static_cast<int>(in.get(0,people-1));
                e.goal.x=static_cast<int>(in.get(0,kMaxWidth-1));
                e.goal.y=static_cast<int>(in.get(0,kMaxHeight-1));
                e.dir.x=static_cast<int>(in.get(-1,1));
                e.dir.y=static_cast<int>(in.get(-1,1));
                e.asked=static_cast<std::uint32_t>(in.get(0,(1<<kMaxCharacters)-1));
                e.manual=in.get(0,1)!=0;
                e.parted=in.get(0,1)!=0;
                if (version>=14) {
                    e.span=static_cast<int>(in.get(0,100000));
                    e.until=static_cast<int>(in.get(0,100000));
                    e.last=static_cast<int>(in.get(-1,people-1));
                    e.outing=in.get(0,1)!=0;
                } else {
                    // A v13 script is complete: let it play out and say goodbye.
                    e.span=e.until=e.age;
                }
                e.meeting=e.manual ? Meeting::Near : Meeting::Spontaneous;
                if (version>=15) {
                    e.meeting=static_cast<Meeting>(in.get(0,static_cast<int>(Meeting::Mediation)));
                    e.topic=static_cast<int>(in.get(-1,kTopics-1));
                    e.outcome=static_cast<int>(in.get(-1,static_cast<int>(Outcome::Failed)));
                    if (e.meeting==Meeting::Mediation && (size!=2 || e.outcome<0)) return false;
                }
                const int beats=static_cast<int>(in.get(1,64));
                for (int k=0; k<beats; ++k) {
                    Beat b;
                    b.who=static_cast<int>(in.get(-1,people-1));
                    b.line=static_cast<Line>(in.get(0,static_cast<int>(Line::Closing)));
                    b.about=static_cast<int>(in.get(-1,kMaxCharacters-1));
                    b.ticks=static_cast<int>(in.get(-60,60));
                    if (!in.ok() || (b.who>=0 && !e.member(b.who))) return false;
                    e.script.push_back(b);
                }
                if (!in.ok() || !e.member(e.leader)) return false;
                next.encounters_.push_back(e);
            }
            const int pairs=static_cast<int>(in.get(0,people*people));
            for (int j=0; j<pairs; ++j) {
                Memory m{};
                m.a=static_cast<int>(in.get(0,people-1));
                m.b=static_cast<int>(in.get(0,people-1));
                m.rest=static_cast<int>(in.get(0,kPairRest));
                m.leader=static_cast<int>(in.get(-1,people-1));
                if (!in.ok()) return false;
                next.memory_.push_back(m);
            }
            for (Walker& w : next.walkers_) w.rest=static_cast<int>(in.get(0,kSocialRest));
            if (version>=15) {
                const int promises=static_cast<int>(in.get(0,people*people));
                for (int j=0; j<promises; ++j) {
                    Pledge q{};
                    q.a=static_cast<int>(in.get(0,people-1));
                    q.b=static_cast<int>(in.get(0,people-1));
                    q.wait=static_cast<int>(in.get(0,kMediationRest));
                    q.tries=static_cast<int>(in.get(0,kMediationTries));
                    if (!in.ok() || q.a==q.b) return false;
                    next.pledges_.push_back(q);
                }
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
