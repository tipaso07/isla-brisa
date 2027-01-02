// C interface between the C++ core and web/app.js.
#include <string>

#include "isla/code.hpp"
#include "isla/game.hpp"

using namespace isla;

#define API(name) extern "C" __attribute__((export_name(#name)))

namespace {

Game* game = nullptr;
std::vector<Profile> drafts; // characters being written to or read from a code
char buffer[1 << 16]; // shared text buffer, both directions

const char* reply(const std::string& text) {
    const std::size_t n = text.copy(buffer, sizeof(buffer) - 1);
    buffer[n] = 0;
    return buffer;
}

void quote(std::string& out, const std::string& s) {
    out += '"';
    for (const char c : s) {
        if (c == '"' || c == '\\') out += '\\';
        if (static_cast<unsigned char>(c) >= 32) out += c;
    }
    out += '"';
}

std::string num(long long v) { return std::to_string(v); }

} // namespace

API(isla_buffer) char* isla_buffer() { return buffer; }
API(isla_new) void isla_new(unsigned seed, int today) {
    delete game;
    game = new Game(seed);
    game->setToday(today);
}
API(isla_today) int isla_today(int date) { return game->setToday(date); }
API(isla_clock) void isla_clock(int minute) { game->setClock(minute); }
API(isla_age) int isla_age(int birth) { return ageOn(birth, game->town().today()); }
// The name is read from the buffer.
API(isla_add) int isla_add(int energy, int talk, int expression, int decision, int gender, int openTo, int look, int birthDate) {
    return game->addCharacter({buffer, {energy, talk, expression, decision},
                               static_cast<Gender>(gender), static_cast<std::uint8_t>(openTo), look, birthDate});
}
// The new name is read from the buffer.
API(isla_edit) int isla_edit(int id, int look) { return game->editCharacter(id, buffer, look); }
API(isla_travel) int isla_travel(int id) { return game->travel(id); }
// The dish name is read from the buffer.
API(isla_invent) int isla_invent(int first, int second) { return game->invent(buffer, first, second); }
API(isla_draft_clear) void isla_draft_clear() { drafts.clear(); }
API(isla_draft_add) void isla_draft_add(int energy, int talk, int expression, int decision, int gender, int openTo, int look, int birthDate) {
    drafts.push_back({buffer, {energy, talk, expression, decision},
                      static_cast<Gender>(gender), static_cast<std::uint8_t>(openTo), look, birthDate});
}
API(isla_encode) const char* isla_encode() { return reply(encodeProfiles(drafts)); }
// Reads a code from the buffer and returns the characters as JSON, or "" if it is wrong.
API(isla_decode) const char* isla_decode() {
    std::vector<Profile> found;
    if (!decodeProfiles(buffer, found)) return reply("");
    std::string s = "[";
    for (const Profile& p : found) {
        if (s.back() != '[') s += ',';
        s += "{\"name\":";
        quote(s, p.name);
        s += ",\"values\":[" + num(p.personality.energy) + "," + num(p.personality.talk) + "," +
             num(p.personality.expression) + "," + num(p.personality.decision) + "," +
             num(static_cast<int>(p.gender)) + "," + num(p.openTo) + "," + num(p.look) + "," + num(p.birthDate) + "]}";
    }
    return reply(s + "]");
}
API(isla_room_floor) void isla_room_floor(int room) { game->roomFloor(room, buffer); }
API(isla_room_frame) void isla_room_frame() { game->clearBodies(); }
API(isla_restored_cell) int isla_restored_cell() { return game->restoredCell(); }
API(isla_room_body) void isla_room_body(int id, int x, int y) { game->roomBody(id,{x,y}); }
API(isla_lift) int isla_lift(int id) { return game->lift(id); }
API(isla_carry_out) int isla_carry_out(int id) { return game->carryOutside(id); }
API(isla_hold) void isla_hold(int id) { game->hold(id); }
API(isla_lifted) int isla_lifted() { return game->lifted(); }
API(isla_can_drop) int isla_can_drop(int id, int x, int y) { return game->dropKind(id,{x,y}); }
API(isla_mediate) int isla_mediate(int a, int b) { return game->mediate(a, b); }
API(isla_drop) int isla_drop(int id, int x, int y, int commit) { return game->drop(id,{x,y},commit!=0); }
API(isla_tick) void isla_tick() { game->tick(); }
API(isla_catch_up) void isla_catch_up(int hours) { game->catchUp(hours); }
// Read once at boot: footprint, level and position of the entrance all come from the map.
API(isla_catalog) const char* isla_catalog() {
    std::string s = "[";
    for (int i = 0; i <= static_cast<int>(Kind::Arbor); ++i) {
        const auto& k = info(static_cast<Kind>(i));
        if (i) s += ',';
        s += "[" + num(k.level) + "," + num(k.width) + "," + num(k.height) + "," +
             num(k.hasDoor ? k.doorX : -1) + "]";
    }
    return reply(s + "]");
}
API(isla_preview) int isla_preview(int op, int x, int y, int value, int sx, int sy) {
    return static_cast<int>(game->preview(static_cast<Game::Edit>(op), {x, y}, value, {sx, sy}));
}
API(isla_paint) int isla_paint(int x, int y, int tile) {
    return static_cast<int>(game->paint({x, y}, static_cast<Tile>(tile)));
}
API(isla_place) int isla_place(int x, int y, int kind) {
    return static_cast<int>(game->place({x, y}, static_cast<Kind>(kind)));
}
API(isla_erase) int isla_erase(int x, int y) { return static_cast<int>(game->erase({x, y})); }
API(isla_undo) int isla_undo() { return static_cast<int>(game->undo()); }
API(isla_move) int isla_move(int x, int y, int nx, int ny) {
    return static_cast<int>(game->relocate({x, y}, {nx, ny}));
}
API(isla_give) int isla_give(int id, int gift) { return game->give(id, gift); }
API(isla_wear) int isla_wear(int id, int outfit) { return game->wear(id, outfit); }
API(isla_feed) int isla_feed(int id, int food) { return game->feed(id, food); }
API(isla_gift_food) int isla_gift_food(int id, int food) { return game->giftFood(id, food); }
API(isla_eat_gift) int isla_eat_gift(int id) { return game->eatGift(id); }

// Buffer: UTF-8 name, newline, then the editable fields in the same order as
// the web draft. Validate before narrowing enum and bit-mask fields.
API(isla_profile) int isla_profile(int id) {
    const std::string data(buffer);
    const auto eol = data.find('\n');
    if (eol == std::string::npos || data.find('\r') != std::string::npos) return 0;
    const std::string fields = data.substr(eol + 1);
    Reader in(fields);
    const auto field = [&](int min, int max) { return static_cast<int>(in.get(min, max)); };
    Profile p;
    p.name = data.substr(0, eol);
    p.personality = {field(1,8), field(1,8), field(1,8), field(1,8)};
    p.gender = static_cast<Gender>(field(0,2));
    p.openTo = static_cast<std::uint8_t>(field(0,7));
    p.birthDate = field(10000101,99991231);
    Appearance face{field(0,kSkins-1), field(0,kEyes-1), field(0,kHairstyles-1), field(0,6)};
    return in.ok() && in.done() && game->editProfile(id, p, face);
}
API(isla_worry) int isla_worry(int id) { return game->solveWorry(id); }
API(isla_confession) int isla_confession(int a, int b, int yes) { return game->answerConfession(a, b, yes); }
API(isla_breakup) int isla_breakup(int a, int b, int keep) { return game->answerBreakup(a, b, keep); }
API(isla_save) const char* isla_save() { return reply(game->save()); }
// The save text is read from the buffer.
API(isla_load) int isla_load() { return game->load(buffer); }

API(isla_state) const char* isla_state() {
    const Map& m = game->map();
    const Town& t = game->town();
    std::string s = "{\"level\":" + num(m.level()) + ",\"xp\":" + num(m.xp()) + ",\"w\":" + num(m.width()) +
                    ",\"h\":" + num(m.height()) + ",\"hour\":" + num(t.hour()) + ",\"clock\":" + num(t.clock()) + ",\"tiles\":\"";
    for (int y = 0; y < m.height(); ++y)
        for (int x = 0; x < m.width(); ++x) s += static_cast<char>('0' + static_cast<int>(m.tile({x, y})));
    s += "\",\"objects\":[";
    for (const Object& o : m.objects()) {
        if (s.back() != '[') s += ',';
        s += "[" + num(o.id) + "," + num(static_cast<int>(o.kind)) + "," + num(o.pos.x) + "," + num(o.pos.y) + "]";
    }
    s += "],\"pantry\":[";
    for (int i = 0; i < kFoodCount + static_cast<int>(t.recipes().size()); ++i) {
        if (i) s += ',';
        s += num(t.portions(i));
    }
    s += "],\"gifts\":[";
    for (int i = 0; i < kGifts; ++i) {
        if (i) s += ',';
        s += num(t.presents(i));
    }
    const auto ids = [&](const std::array<int,3>& v) {
        return "[" + num(v[0]) + "," + num(v[1]) + "," + num(v[2]) + "]";
    };
    s += "],\"people\":[";
    for (int i = 0; i < t.size(); ++i) {
        const Character& c = t.character(i);
        const Actor& a = game->actor(i);
        if (i) s += ',';
        s += "{\"name\":";
        quote(s, c.profile.name);
        const auto& p = c.profile;
        const auto& aFace = c.face;
        s += ",\"age\":" + num(t.age(i)) + ",\"birthDate\":" + num(p.birthDate) + ",\"gender\":" + num(static_cast<int>(p.gender)) +
             ",\"openTo\":" + num(p.openTo) + ",\"traits\":[" + num(p.personality.energy) + "," +
             num(p.personality.talk) + "," + num(p.personality.expression) + "," + num(p.personality.decision) +
             "],\"face\":[" + num(aFace.skin) + "," + num(aFace.eyes) + "," + num(aFace.hair) + "," + num(aFace.color) +
             "],\"snacks\":" + ids(c.snacks);
        s += ",\"tasted\":" + num(c.tasted);
        if (const auto* e=game->encounter(i)) {
            const Game::Beat now = e->current();
            const Point seat = e->member(i)->seat;
            s += ",\"encounter\":{\"with\":[";
            bool first = true;
            for (const auto& m : e->members) {
                if (m.id == i) continue;
                if (!first) s += ',';
                s += num(m.id);
                first = false;
            }
            s += "],\"x\":" + num(seat.x) + ",\"y\":" + num(seat.y) +
                 ",\"speaker\":" + num(now.who) + ",\"line\":" + num(static_cast<int>(now.line)) +
                 ",\"about\":" + num(now.about) + ",\"walk\":" + num(e->walking()) +
                 ",\"age\":" + num(e->age) + ",\"t\":" + num(e->t) + "}";
        }
        const Game::Visit& visit = game->visit(i);
        if (visit.host >= 0) {
            const int phase = visit.elapsed < Game::kApproach ? 0 :
                visit.elapsed < Game::kApproach + Game::kTurn ? 1 : 2;
            s += ",\"visit\":{\"host\":" + num(visit.host) + ",\"phase\":" + num(phase) +
                 ",\"chatted\":" + num(visit.chatted) + "}";
        }
        s += ",\"favorites\":" + ids(t.favorites(i)) + ",\"closest\":" + ids(t.closest(i));
        s += ",\"reactions\":[";
        for (int n = 0; n < kFoodCount + static_cast<int>(t.recipes().size()); ++n) {
            if (n) s += ',';
            s += num(t.reaction(i, n));
        }
        s += "]";
        s += ",\"group\":" + num(static_cast<int>(groupOf(c.profile.personality))) + ",\"x\":" + num(a.pos.x) +
             ",\"y\":" + num(a.pos.y) + ",\"inside\":" + num(a.inside) + ",\"hunger\":" + num(c.hunger) +
             ",\"happiness\":" + num(c.happiness) + ",\"worried\":" + num(c.worried) + ",\"away\":" + num(c.away) + ",\"look\":" + num(c.profile.look) +
             ",\"outfit\":" + num(c.outfit) + ",\"wardrobe\":" + num(c.wardrobe) + ",\"home\":" + num(game->home(i)) + "}";
    }
    s += "],\"recipes\":[";
    for (const Recipe& r : t.recipes()) {
        if (s.back() != '[') s += ',';
        quote(s, r.name);
    }
    s += "],\"pairs\":[";
    for (int i = 0; i < t.size(); ++i) {
        for (int j = i + 1; j < t.size(); ++j) {
            if (s.back() != '[') s += ',';
            const int confess = t.confessionPending(i, j) ? i : t.confessionPending(j, i) ? j : -1;
            s += "{\"a\":" + num(i) + ",\"b\":" + num(j) + ",\"bond\":" + num(static_cast<int>(t.bond(i, j))) +
                 ",\"ex\":" + num(t.formerPartners(i,j)) +
                 ",\"crush\":" + num(t.romance(i,j)>=30 || t.romance(j,i)>=30) +
                 ",\"fight\":" + num(t.fighting(i, j)) + ",\"mediate\":" + num(game->mediating(i, j)) +
                 ",\"confess\":" + num(confess) +
                 ",\"breakup\":" + num(t.breakupPending(i, j)) + "}";
        }
    }
    s += "],\"news\":[";
    for (const Event& e : game->takeNews()) {
        if (s.back() != '[') s += ',';
        s += "[" + num(static_cast<int>(e.type)) + "," + num(e.a) + "," + num(e.b) + "]";
    }
    s += "]}";
    return reply(s);
}
