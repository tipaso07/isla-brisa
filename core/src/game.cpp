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
        if (w.outside < 6) w.outside = 6;
        break;
    }
    const bool speaking = !e.script.empty() && e.script.front().who == id;
    for (auto it=e.script.begin(); it!=e.script.end();) {
        if (it->who == id || it->about == id) it = e.script.erase(it);
        else ++it;
    }
    if (speaking) e.t = 0;
    if (e.leader == id && !e.members.empty()) e.leader = e.members.front().id;
}

void Game::finish(Encounter& e) {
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

void Game::start(int a, int b, Point first, Point second, bool manual) {
    Encounter e;
    e.members = {{a, first}, {b, second}};
    e.manual = manual;
    e.leader = a;
    Memory& past = memory(a,b);
    const bool recent = past.rest > 0;
    past.rest = kPairRest;
    const Bond bond = town_.bond(a,b);
    const auto say = [&](int who, Line line, int ticks) { e.script.push_back({who, line, -1, ticks}); };
    const auto pause = [&](int ticks) { e.script.push_back({-1, Line::None, -1, ticks}); };
    pause(2); // notice and look at each other
    const bool hurried = town_.want(a) == Want::Eat || town_.want(b) == Want::Eat;
    if (town_.fighting(a,b) || bond == Bond::Enemies) {
        say(a, Line::Tense, 2); pause(2); say(b, Line::TenseReply, 2);
    } else if (recent || hurried) {
        say(a, Line::Hello, 2); say(b, Line::Reply, 2);
    } else if (bond == Bond::Strangers) {
        say(a, Line::HelloNew, 2); pause(1); say(b, Line::ReplyNew, 2);
        e.script.push_back({-1, Line::Decide, -1, 0});
    } else {
        const bool close = bond >= Bond::Friends;
        say(a, close ? Line::HelloFriend : Line::Hello, 2); say(b, Line::Reply, 2);
        const auto low = [&](int id) {
            return town_.character(id).worried || town_.character(id).happiness < 36;
        };
        if (close && (low(a) || low(b))) {
            const int sad = low(a) ? a : b;
            pause(1); say(sad, Line::Worry, 2); pause(3);
            say(sad == a ? b : a, Line::Comfort, 2); pause(2);
        } else {
            const int talk = town_.character(a).profile.personality.talk +
                             town_.character(b).profile.personality.talk;
            int turns = close ? 1 + random(2) + (talk >= 11) : 1;
            if (bond >= Bond::BestFriends) turns = 2 + random(2);
            for (int k=0; k<turns; ++k) { pause(1); say(k % 2 ? b : a, Line::Chat, 2); }
        }
        e.script.push_back({-1, Line::Decide, -1, 0});
    }
    encounters_.push_back(e);
}

// Somebody else arrives. They decide once, from how well they know each one.
bool Game::consider(Encounter& e, int third, Point seat, bool placed) {
    if (static_cast<int>(e.members.size()) >= kMaxGroup || e.member(third) ||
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
    const bool hurried = town_.want(third) == Want::Eat;
    const bool metA = town_.bond(third,a) != Bond::Strangers;
    const bool metB = town_.bond(third,b) != Bond::Strangers;
    const bool wellA = town_.bond(third,a) >= Bond::Friends;
    const bool wellB = town_.bond(third,b) >= Bond::Friends;
    const int shy = town_.character(third).profile.personality.talk <= 3 ? 15 : 0;
    const int roll = random(100);
    enum class Choice { Ignore, Wave, Join, Introduce } choice = Choice::Wave;
    int friendId = -1, stranger = -1;
    if (hurried || intimate) choice = placed ? Choice::Wave : Choice::Ignore;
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
    if (w.actor.inside == kNoObject) w.actor.pos = seat;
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
    // Two arrivals on the same tick must not erase the first introduction.
    for (std::size_t k=at; k<e.script.size(); ++k)
        if (e.script[k].line==Line::Join || e.script[k].line==Line::Meet ||
            e.script[k].line==Line::Leave) at=k+1;
    if (choice == Choice::Wave) {
        e.script.insert(e.script.begin() + at, hello.begin(), hello.end());
        return true;
    }
    bool strolls = false;
    for (const Beat& beat : e.script) strolls = strolls || beat.line == Line::Walk;
    if (!strolls) {
        e.script.resize(at);
        hello.push_back({third, Line::Chat, -1, 2});
        hello.push_back({-1, Line::None, -1, 1});
        hello.push_back({host, Line::Chat, -1, 2});
        hello.push_back({-1, Line::Decide, -1, 0});
    }
    e.script.insert(e.script.begin() + at, hello.begin(), hello.end());
    return true;
}

void Game::invite(int id, Point to) {
    if (!available(id) || busy(id)) return;
    Point first, second;
    for (auto& e : encounters_) {
        if (actor(e.members[0].id).inside != actor(id).inside) continue;
        for (const Member m : std::vector<Member>(e.members)) {
            if (!approach(id,m.id,to,first,second)) continue;
            if (consider(e,id,first,true)) return;
            break;
        }
    }
    for (int j=0; j<town_.size(); ++j) {
        if (j==id || !available(j) || busy(j) || actor(j).inside!=actor(id).inside) continue;
        if (!approach(id,j,to,first,second)) continue;
        settle(j,actor(j).pos);
        start(id,j,first,second,true);
        return;
    }
}

// Spontaneous gatherings: neighbours who happen to pass next to each other.
void Game::crossings() {
    const int count = town_.size();
    const auto near = [this](int a, int b) {
        return std::abs(actor(a).pos.x-actor(b).pos.x) + std::abs(actor(a).pos.y-actor(b).pos.y) == 1;
    };
    const auto free = [this](int id) {
        return available(id) && !busy(id) && walkers_[id].rest == 0;
    };
    for (auto& e : encounters_) {
        if (actor(e.members[0].id).inside != kNoObject) continue;
        for (int c=0; c<count; ++c) {
            if (!free(c) || actor(c).inside != kNoObject || !freeOutside(c,actor(c).pos)) continue;
            for (const Member m : std::vector<Member>(e.members))
                if (near(c,m.id)) { consider(e,c,actor(c).pos,false); break; }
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
            start(a,b,x.pos,y.pos,false);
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
            const int a = e.members[0].id, b = e.members[1].id;
            const Bond bond = town_.bond(a,b);
            int chance = bond >= Bond::BestFriends ? 80 : bond >= Bond::Friends ? 60 :
                         bond == Bond::Acquaintances ? 30 : 10;
            int energy = 0;
            for (const Member& m : e.members) energy += town_.character(m.id).profile.personality.energy;
            chance += energy / static_cast<int>(e.members.size()) >= 6 ? 10 : 0;
            if (town_.fighting(a,b) || random(100) >= chance) {
                e.script.push_back({-1, Line::Farewell, -1, 0});
                continue;
            }
            // Take turns choosing where to go.
            Memory& past = memory(a,b);
            e.leader = past.leader == a ? b : a;
            if (!chooseStroll(e)) {
                e.script.push_back({-1, Line::Farewell, -1, 0});
                continue;
            }
            past.leader = e.leader;
            const int other = e.leader == a ? b : a;
            const bool indoors = actor(e.leader).inside != kNoObject;
            e.script = {{e.leader, Line::Invite, other, 2}, {other, Line::Accept, e.leader, 2},
                        {-1, Line::Walk, -1, indoors ? 6 : 14 + random(7)},
                        {-1, Line::None, -1, 3}, {-1, Line::Farewell, -1, 0}};
        } else if (beat.line == Line::Farewell) {
            e.script.erase(e.script.begin());
            if (e.members.size() >= 3 && !e.parted && random(2) == 0) {
                // One goes on their way; the other two stay a little longer.
                const int going = e.members[random(static_cast<int>(e.members.size()))].id;
                e.parted = true;
                std::vector<int> stay;
                for (const Member& m : e.members) if (m.id != going) stay.push_back(m.id);
                e.script = {{going, Line::Bye, -1, 2}, {going, Line::Leave, -1, 0},
                            {stay[0], Line::Chat, -1, 2}, {stay[1], Line::Chat, -1, 2},
                            {-1, Line::Farewell, -1, 0}};
            } else {
                for (const Member& m : e.members) e.script.push_back({m.id, Line::Bye, -1, 2});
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
    if (e.members.size() < 2 || ++e.age > 120) { finish(e); return; }
    settleScript(e);
    if (e.script.empty()) return;
    if (e.age == 1 && room == kNoObject) {
        // Placed two tiles apart: one real step brings them together.
        for (const Member& m : e.members) {
            if (actor(m.id).pos == m.seat) continue;
            if (!freeOutside(m.id,m.seat)) { finish(e); return; }
            walkers_[m.id].actor.pos = m.seat;
        }
    }
    ++e.t;
    bool over = e.t >= e.script.front().ticks;
    if (e.walking()) {
        stroll(e);
        over = over || e.stuck >= 4 || (room == kNoObject && actor(e.leader).pos == e.goal);
    }
    if (!over) return;
    e.script.erase(e.script.begin());
    e.t = 0;
    // Hunger does not wait for the goodbye.
    bool excused = false;
    for (const Beat& b : e.script) excused = excused || b.line == Line::Hurry;
    for (const Member& m : e.members) {
        if (excused || e.script.empty() || town_.want(m.id) != Want::Eat || e.age < 6) continue;
        e.script.insert(e.script.begin(), {{m.id, Line::Hurry, -1, 2}, {m.id, Line::Leave, -1, 0}});
        excused = true;
    }
    settleScript(e);
    if (e.script.empty()) return;
    // Rewards happen exactly once, when the answering sentence starts.
    const Beat& now = e.script.front();
    const int a = e.members[0].id, b = e.members[1].id;
    if (now.line == Line::Reply || now.line == Line::ReplyNew || now.line == Line::TenseReply) {
        const bool fought = town_.fighting(a,b);
        pay(e,a,b);
        if (!fought && town_.fighting(a,b)) e.script = {{b, Line::TenseReply, -1, 2}};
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
    crossings();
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
    out.put(13); // group encounters; held actors always save at their origin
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
        out.put(static_cast<int>(e.script.size()));
        for (const auto& b : e.script) {
            out.put(b.who); out.put(static_cast<int>(b.line)); out.put(b.about); out.put(b.ticks);
        }
    }
    out.put(static_cast<int>(memory_.size()));
    for (const auto& m : memory_) { out.put(m.a); out.put(m.b); out.put(m.rest); out.put(m.leader); }
    for (const Walker& w : walkers_) out.put(w.rest);
    out.put(13);
    return out.data;
}

bool Game::load(const std::string& data) {
    Reader in(data);
    Game next = *this;
    next.lifted_ = -1;
    next.held_ = -1;
    next.encounters_.clear();
    next.memory_.clear();
    const int version = static_cast<int>(in.get(6, 13));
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
                e.age=static_cast<int>(in.get(0,121));
                e.stuck=static_cast<int>(in.get(0,100));
                e.leader=static_cast<int>(in.get(0,people-1));
                e.goal.x=static_cast<int>(in.get(0,kMaxWidth-1));
                e.goal.y=static_cast<int>(in.get(0,kMaxHeight-1));
                e.dir.x=static_cast<int>(in.get(-1,1));
                e.dir.y=static_cast<int>(in.get(-1,1));
                e.asked=static_cast<std::uint32_t>(in.get(0,(1<<kMaxCharacters)-1));
                e.manual=in.get(0,1)!=0;
                e.parted=in.get(0,1)!=0;
                const int beats=static_cast<int>(in.get(1,32));
                for (int k=0; k<beats; ++k) {
                    Beat b;
                    b.who=static_cast<int>(in.get(-1,people-1));
                    b.line=static_cast<Line>(in.get(0,static_cast<int>(Line::Leave)));
                    b.about=static_cast<int>(in.get(-1,people-1));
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
