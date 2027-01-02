#include <algorithm>
#include <cstdio>
#include <cstdlib>

#include "isla/game.hpp"

using namespace isla;

static int failures = 0;
#define CHECK(cond)                                             \
    do {                                                        \
        if (!(cond)) {                                          \
            std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); \
            ++failures;                                         \
        }                                                       \
    } while (0)

static void belongings() {
    Game g(7);
    CHECK(g.addCharacter({"Ana"}) == 0);
    CHECK(g.addCharacter({"Leo"}) == 1);
    const auto& town = g.town();
    CHECK(town.character(0).outfit == 0 && town.character(1).outfit == 0);
    CHECK(!g.wear(0, 1) && !g.wear(0, -1) && !g.give(0, kGifts));
    CHECK(g.give(0, 0) && town.presents(0) == 1);
    CHECK(!g.give(0, 0) && !g.wear(1, 1) && town.presents(0) == 1);
    CHECK(g.wear(0, 1) && g.editCharacter(0, "Ana", 5));
    CHECK(town.character(0).outfit == 1 && town.character(1).wardrobe == 1);
    const int happy = town.character(1).happiness;
    CHECK(g.give(1, kGifts - 1) && town.character(1).happiness > happy);
    CHECK(!g.feed(-1, 0) && !g.feed(0, -1) && town.portions(0) == 2);
    CHECK(g.feed(0, 0) && g.feed(1, 0) && !g.feed(0, 0) && town.portions(0) == 0);
    CHECK(g.invent("Prueba", 0, 1) == kFoodCount && town.portions(kFoodCount) == 1);
    CHECK(g.feed(1, kFoodCount) && !g.feed(0, kFoodCount));
    CHECK(g.travel(0));
    CHECK(!g.give(0, 2) && !g.wear(0, 0) && !g.feed(0, 1));
    CHECK(town.presents(2) == 2 && town.portions(1) == 2);

    const auto saved = g.save();
    Game restored(5);
    CHECK(restored.load(saved) && restored.save() == saved);
    CHECK(restored.town().character(0).outfit == 1 && restored.town().portions(0) == 0);
    CHECK(!restored.load(saved.substr(0, saved.size() - 2)));
    CHECK(restored.save() == saved);

    CHECK(restored.town().character(0).tasted == 1);
    CHECK(restored.town().character(1).tasted == (1 | (1 << kFoodCount)));
    CHECK(restored.town().reaction(1,kFoodCount) == town.reaction(1,kFoodCount));
    // Remove the v11 recipe scores, walker clocks and end marker.
    auto v10 = saved;
    v10.erase(v10.rfind(' ', v10.size()-2)+1); // v13 marker (no active encounters)
    // v13 adds an empty pair memory count and one social rest per walker.
    for (int n = 0; n < (5 + static_cast<int>(town.recipes().size())) * town.size() + 3; ++n)
        v10.erase(v10.rfind(' ', v10.size() - 2) + 1);
    v10.replace(0,2,"10");
    CHECK(restored.load(v10));
    CHECK(restored.town().reaction(1,kFoodCount) == town.reaction(1,0));
    // A v9 resident had an integer age in place of each birth date.
    auto v9 = v10;
    v9.replace(0,2,"9");
    v9.replace(v9.size()-3, 2, "9");
    for (int i = 0; i < town.size(); ++i) {
        const auto pos = v9.find(std::to_string(town.character(i).profile.birthDate)+" ");
        CHECK(pos != std::string::npos);
        if (pos != std::string::npos) v9.replace(pos, 8, i == 0 ? "35" : "23");
    }
    CHECK(restored.setToday(20270714) && restored.load(v9));
    CHECK(restored.town().character(0).profile.birthDate == 19920101 && restored.town().age(1)==23);
    CHECK(restored.town().character(0).taste == town.character(0).taste);
    auto v8 = v10;
    // Age, four independently editable layers, three saved foods and a final marker.
    for (int i = 0; i < (5 + kSnackSlots) * town.size() + 1; ++i)
        v8.erase(v8.rfind(' ', v8.size() - 2) + 1);
    v8.replace(0,2,"8");
    CHECK(restored.load(v8));
    CHECK(restored.town().character(0).tasted == 1 && restored.town().character(0).outfit == 1);
    CHECK(restored.town().age(0) == 20 && restored.town().character(0).snacks[0] == -1);
    CHECK(restored.town().character(0).face.hair == 2);
    auto v7 = v8;
    for (int i = 0; i <= town.size(); ++i)
        v7.erase(v7.rfind(' ', v7.size() - 2) + 1);
    v7[0] = '7';
    CHECK(restored.load(v7));
    CHECK(restored.town().character(0).tasted == 0);
    CHECK(restored.town().character(0).outfit == 1);
    CHECK(restored.town().portions(0) == 0);
    // The old version ends immediately after the last walker.
    auto old = v7;
    for (int i = 0; i < kFoodCount + 1 + kGifts + 2 * town.size(); ++i)
        old.erase(old.rfind(' ', old.size() - 2) + 1);
    old[0] = '6';
    CHECK(restored.load(old));
    CHECK(restored.town().character(0).profile.look == 5);
    CHECK(restored.town().character(0).outfit == 0 && restored.town().character(0).wardrobe == 1);
    CHECK(restored.town().portions(0) == 2 && restored.town().portions(kFoodCount) == 1);
    CHECK(restored.town().recipes().size() == 1);
    restored.catchUp(24);
    CHECK(restored.town().character(0).away == 0);
    CHECK(restored.wear(0, 0) && !restored.wear(0, 1));
}

static void visitProfile() {
    Town t(37);
    for (const char* n : {"Ema","Teo","Ana","Luz","Max"}) CHECK(t.add({n}) >= 0);
    CHECK(t.favorites(0)[0] == -1 && t.character(0).tasted == 0);
    for (int f = 0; f < kFoodCount; ++f) {
        CHECK(t.character(0).taste[f] == 0 && t.reaction(0,f) == 0);
        if (f && f % kMealsPerDay == 0) for (int h = 0; h < 24; ++h) t.passHour();
        CHECK(t.feed(0, f));
    }
    const int liked = t.favorites(0)[0];
    CHECK(liked >= 0 && t.reaction(0, liked) == 2);
    CHECK(t.favorites(1)[0] == -1 && t.character(1).tasted == 0);
    CHECK(t.closest(0)[0] == -1);
    for (int j = 1; j < 5; ++j) CHECK(t.chat(0, j));
    const auto friends = t.closest(0);
    CHECK(friends[0] > 0 && friends[1] > 0 && friends[2] > 0);
    CHECK(friends[0] != friends[1] && friends[0] != friends[2] && friends[1] != friends[2]);
    for (int i = 1; i < 3; ++i)
        CHECK(t.friendship(0, friends[i - 1]) >= t.friendship(0, friends[i]));
    for (int j = 1; j < 5; ++j) CHECK(t.friendship(0, friends[2]) >= t.friendship(0, j) ||
                                       friends[0] == j || friends[1] == j);
}

static void profilesAndGifts() {
    Game g(7), restored(18);
    CHECK(g.addCharacter({"Ana"}) == 0 && g.addCharacter({"Leo"}) == 1);
    CHECK(g.give(0, 0) && g.wear(0, 1));
    const auto& town = g.town();
    const int hunger = town.character(0).hunger;
    CHECK(!g.giftFood(-1, 0) && !g.giftFood(0, -1));
    CHECK(g.giftFood(0, 1) && g.giftFood(0, 0) && g.giftFood(0, 2));
    CHECK(!g.giftFood(0, 3) && town.portions(3) == 2 && !g.eatGift(1));
    CHECK(town.character(0).hunger == hunger && town.character(0).tasted == 0);
    Profile profile{"Sol", {1, 8, 3, 5}, Gender::NonBinary, 5};
    CHECK(g.setToday(20270101) && restored.setToday(20270101));
    const auto tastes = town.character(0).taste;
    profile.birthDate = 19910602;
    Appearance face{5, 2, 9, 0};
    const auto before = g.save();
    CHECK(!g.editProfile(0, profile, {5, 7, 9, 0}));
    profile.birthDate = 19910229;
    CHECK(!g.editProfile(0, profile, face));
    profile.birthDate = 20270102;
    CHECK(!g.editProfile(0, profile, face));
    CHECK(g.save() == before);
    profile.birthDate = 19910602;
    CHECK(g.editProfile(0, profile, face));
    const auto snapshot = g.save();
    CHECK(restored.load(snapshot));
    const auto& t = restored.town();
    const auto& c = t.character(0);
    CHECK(c.profile.name == "Sol" && t.age(0) == 35 && c.profile.birthDate == 19910602 && c.profile.openTo == 5);
    CHECK(c.profile.gender == Gender::NonBinary && c.profile.personality.talk == 8);
    CHECK(c.face.skin == 5 && c.face.eyes == 2 && c.face.hair == 9 && c.face.color == 0);
    CHECK(c.taste == tastes && c.outfit == 1 && c.wardrobe == 3);
    CHECK(t.character(1).profile.name == "Leo" && t.character(1).wardrobe == 1);
    CHECK(c.snacks[0] == 1 && c.snacks[1] == 0 && c.snacks[2] == 2 && t.portions(1) == 1);
    CHECK(restored.eatGift(0) && c.tasted == 2 && t.portions(1) == 1 && c.snacks[0] == 0);
    CHECK(restored.eatGift(0) && restored.eatGift(0) && !restored.eatGift(0));
    CHECK(restored.giftFood(0, 4) && !restored.eatGift(0) && c.snacks[0] == 4);
    CHECK(restored.wear(0, 0) && restored.wear(0, 1) && !restored.wear(1, 1));

    Town sim(11);
    sim.add({"Ana"}); sim.add({"Leo"});
    CHECK(sim.chat(0,1));
    const int score = sim.friendship(0,1);
    CHECK(sim.editProfile(0, profile, face));
    CHECK(sim.friendship(0,1) == score && sim.age(1) == 20);
    CHECK(sim.giftFood(0, 0));
    sim.catchUp(9);
    CHECK(sim.character(0).snacks[0] == 0);
    sim.passHour();
    CHECK(sim.character(0).snacks[0] == -1 && sim.character(0).hunger == 25);
    CHECK(sim.character(0).tasted == 1 && sim.portions(0) == 1);
}

static void birthdaysAndTastes() {
    CHECK(ageOn(20000712, 20270711) == 26 && ageOn(20000712, 20270712) == 27);
    CHECK(ageOn(20000229, 20270228) == 26 && ageOn(20000229, 20270301) == 27);
    CHECK(ageOn(20000229, 20280229) == 28 && ageOn(20000229, 20280228) == 27);
    CHECK(!validDate(19000229) && validDate(20000229) && !validDate(20000431));
    CHECK(!validDate(20000012) && !validDate(20001301) && !validDate(20010100));
    CHECK(ageOn(20270102, 20270101) == -1);
    Game g(5), other(17);
    CHECK(g.setToday(20271230) && !g.setToday(20270229));
    Profile p{"Lua"}; p.birthDate=20271231;
    CHECK(g.addCharacter(p) == -1);
    p.birthDate=20051231;
    CHECK(g.addCharacter(p)==0 && g.town().age(0)==21);
    CHECK(g.editProfile(0,p,{8,6,25,6}));
    CHECK(!g.editProfile(0,p,{8,6,26,6}));
    CHECK(g.editProfile(0,p,{8,6,28,5}));
    g.catchUp(72); // Simulated hours never advance the real calendar.
    CHECK(g.town().age(0)==21);
    CHECK(other.setToday(20271231) && other.load(g.save()));
    CHECK(other.town().age(0)==22 && other.town().character(0).profile.birthDate==20051231);
    CHECK(other.town().character(0).face.hair==28 && other.town().character(0).face.color==5);

    int hates=0, dislikes=0, total=0, noHates=0;
    for (int run=0; run<180; ++run) {
        Town t(397u*run+1);
        for (int i=0; i<kMaxCharacters; ++i) CHECK(t.add({"Lia"})==i);
        for (int f=0; f<kFoodCount; ++f) {
            if (f && f % kMealsPerDay == 0) for (int h=0; h<24; ++h) t.passHour();
            for (int i=0; i<kMaxCharacters; ++i) CHECK(t.feed(i, f));
        }
        for (int i=0; i<kMaxCharacters; ++i) {
            bool likes=false, hatesAny=false;
            for (int f=0; f<kFoodCount; ++f) {
                const int v = t.reaction(i,f);
                likes |= v>0;
                hatesAny |= v==-2;
                hates += v==-2;
                dislikes += v==-1;
                ++total;
            }
            noHates += !hatesAny;
            CHECK(likes);
        }
    }
    CHECK(noHates>0 && 9*total<hates*100 && hates*100<11*total);
    CHECK(19*total<dislikes*100 && dislikes*100<21*total);
}

static void firstBite() {
    bool different = false, loved = false, neutral = false;
    for (int seed=1; seed<=100; ++seed) {
        Game g(seed), copy;
        g.addCharacter({"Sol"}); g.addCharacter({"Leo"});
        const int dish = g.invent("Crema", 0, 1);
        CHECK(dish == kFoodCount && g.giftFood(0, dish));
        CHECK(g.town().character(0).tasted == 0 && !g.feed(1,dish));
        CHECK(g.eatGift(0));
        const int score = g.town().reaction(0,dish);
        CHECK(g.town().character(0).tasted == (1 << dish));
        CHECK(g.town().character(1).tasted == 0);
        CHECK(copy.load(g.save()));
        CHECK(copy.town().character(0).tasted == (1 << dish));
        CHECK(copy.town().reaction(0,dish) == score);
        CHECK(copy.feed(0,0) && copy.feed(0,1));
        const int sum = copy.town().reaction(0,0) + copy.town().reaction(0,1);
        different |= sum >= -2 && sum <= 2 && sum != score;
        loved |= score == 2;
        neutral |= score == 0;
        CHECK(copy.town().reaction(0,dish) == score);
    }
    CHECK(different && loved && neutral);
    Town t(42);
    t.add({"Sol"}); t.add({"Leo"});
    const int f = t.invent("Bizcocho", 0, 1);
    CHECK(t.feed(0,f));
    const int first = t.reaction(0,f);
    CHECK(t.feed(0,f) && t.feed(0,f) && !t.feed(0,1));
    CHECK(t.reaction(0,f) == first && t.character(0).tasted == (1 << f));
    for (int h=0; h<24; ++h) t.passHour();
    CHECK(t.serve(0,f) && t.reaction(0,f) == first);
}

static void unobservedVisits() {
    Game g(71);
    for (const char* name : {"Ada","Leo","Paz","Sol","Noa"}) g.addCharacter({name});
    Game offline = g;
    offline.catchUp(6);
    for (int n=0; n<6*kTicksPerHour; ++n) g.tick();
    CHECK(offline.town().hour() == g.town().hour());
    for (int i=0;i<g.town().size();++i) {
        CHECK(offline.actor(i).pos == g.actor(i).pos && offline.actor(i).inside == g.actor(i).inside);
        CHECK(offline.town().character(i).tasted == g.town().character(i).tasted);
    }
    offline.catchUp(10);
    for (int i=0;i<g.town().size();++i) CHECK(offline.actor(i).inside == offline.home(i));
    offline.catchUp(7);
    for (int i=0;i<30;++i) offline.tick();
    for (int i=0;i<g.town().size();++i) CHECK(offline.actor(i).inside != offline.home(i));

    int outside=0, daytime=0, greeted=0, finished=0, interrupted=0;
    for (int n=0; n<10*24*kTicksPerHour; ++n) {
        g.tick();
        for (int i=0; i<g.town().size(); ++i) {
            const auto& v = g.visit(i);
            if (!g.town().sleepingHours()) {
                ++daytime;
                outside += g.actor(i).inside == kNoObject;
            } else CHECK(v.host == -1);
            if (v.host < 0) continue;
            const int host = v.host;
            CHECK(g.actor(i).inside == g.home(host) && g.actor(host).inside == g.home(host));
            for (int j=0; j<i; ++j) CHECK(g.visit(j).host != host);
            if (v.elapsed == Game::kApproach && v.chatted) ++greeted;
            if (v.elapsed == Game::kEnd-1) ++finished;
            if (v.elapsed == Game::kApproach && v.chatted && !interrupted) {
                Game loaded;
                CHECK(loaded.load(g.save()) && loaded.save()==g.save());
                const int before = loaded.town().friendship(host,i);
                loaded.tick();
                CHECK(loaded.visit(i).elapsed == Game::kApproach+1);
                CHECK(loaded.town().friendship(host,i)==before);
                if (loaded.travel(host)) {
                    ++interrupted;
                    CHECK(loaded.actor(i).inside == kNoObject && loaded.visit(i).host < 0);
                }
            }
        }
    }
    CHECK(2*outside > daytime && greeted>0 && finished>=greeted && interrupted);
}

static void indoorPlacement() {
    Game g(71);
    g.addCharacter({"Sol"}); g.addCharacter({"Leo"});
    int i=-1;
    for(int t=0;t<700 && i<0;++t) {
        g.tick();
        for(int j=0;j<2;++j) if(g.actor(j).inside>=0) i=j;
    }
    CHECK(i>=0);
    if(i<0) return;
    const int room=g.actor(i).inside;
    CHECK(!g.lift(i)); // no geometry yet
    std::string mask(Game::kRoomCols*Game::kRoomRows,'1');
    mask[10*Game::kRoomCols+10]='0';
    g.roomFloor(room,mask);
    CHECK(g.lift(i));
    CHECK(!g.canDrop(i,{80,80}) && !g.canDrop(i,{224,272}));
    CHECK(!g.canDrop(i,{128,257}) && !g.canDrop(i,{456,104}));
    CHECK(g.canDrop(i,{160,160}));
    g.roomBody(1-i,{183,160});
    CHECK(!g.canDrop(i,{160,160}));
    Game exit=g;
    CHECK(!exit.carryOutside(1-i));
    CHECK(exit.carryOutside(i) && exit.lifted()==i && exit.actor(i).inside==kNoObject);
    const Point street=exit.actor(i).pos;
    CHECK(exit.canDrop(i,street) && !exit.carryOutside(i));
    Game resume;
    CHECK(resume.load(exit.save()) && resume.lifted()==-1 && resume.actor(i).pos==street);
    CHECK(!exit.drop(i,street,false) && exit.actor(i).inside==kNoObject);
    CHECK(!g.drop(i,{160,160},true) && g.actor(i).inside==room);
    CHECK(g.lift(i) && g.drop(i,{96,160},true) && g.actor(i).inside==room);
    CHECK(g.lift(i));
    g.roomBody(i,{96,160});
    g.roomBody(1-i,{96,160}); // occupied while the character was held
    CHECK(!g.drop(i,{80,80},true) && g.restoredCell()>=0);
    const Point fallback{g.restoredCell()%Game::kRoomCols*8,g.restoredCell()/Game::kRoomCols*8};
    CHECK(g.lift(i) && g.canDrop(i,fallback) && !g.drop(i,fallback,false));
}

static void roomEncounters() {
    // Wait for a real visit. A new manual meeting must not replay the host's greeting.
    Game g(71);
    g.addCharacter({"Nina"}); g.addCharacter({"Leo"}); g.addCharacter({"Sol"});
    int guest=-1;
    for (int n=0; n<4000 && guest<0; ++n) {
        g.tick();
        for(int i=0;i<3;++i) if(g.visit(i).host>=0) guest=i;
    }
    CHECK(guest>=0);
    if (guest<0) return;
    const int host=g.visit(guest).host, room=g.actor(guest).inside;
    std::string mask(Game::kRoomCols*Game::kRoomRows,'1');
    for(int j=0;j<Game::kRoomRows;++j) mask[j*Game::kRoomCols+24]='0';
    g.roomFloor(room,mask);
    g.roomBody(host,{208,160});
    CHECK(g.lift(guest) && g.drop(guest,{160,160},true));
    CHECK(!g.encounter(host)); // 48 pixels apart but a wall in between
    CHECK(g.visit(guest).host<0);
    mask.assign(mask.size(),'1');
    g.roomFloor(room,mask);
    g.roomBody(host,{208,160});
    CHECK(g.lift(guest) && g.drop(guest,{160,160},true));
    CHECK(g.encounter(host)!=nullptr && g.encounter(guest)!=nullptr);
    const int before=g.town().friendship(host,guest);
    int changes=0, last=before;
    for(int j=0;j<300; ++j) { // reload before every tick
        Game copy;
        CHECK(copy.load(g.save()) && copy.save()==g.save());
        g=copy; g.tick();
        if (g.encounter(host) && g.town().friendship(host,guest)!=last) ++changes;
        last=g.town().friendship(host,guest);
    }
    CHECK(changes<=1);
    CHECK(!g.encounter(host) && !g.encounter(guest) && g.visit(guest).host<0);
}

static void arrangedMeetings() {
    for (int seed=1; seed<=8; ++seed) {
        Game g(seed);
        g.addCharacter({"Ana"}); g.addCharacter({"Rafa"}); g.addCharacter({"Isa"});
        CHECK(g.travel(2));
        CHECK(g.lift(0));
        Point p=g.actor(1).pos;
        Point at{p.x,p.y+1};
        if (!g.canDrop(0,at)) at={p.x-1,p.y};
        CHECK(g.drop(0,at,true));
        CHECK(g.encounter(0) && g.encounter(0)==g.encounter(1));
        const int start=g.map().xp();
        int k=0;
        for(; k<300 && g.encounter(0); ++k) {
            g.tick();
            Game copy;
            CHECK(copy.load(g.save()) && copy.save()==g.save());
            g=copy;
            CHECK(!(g.actor(0).pos==g.actor(1).pos) || !g.encounter(0) || g.encounter(0)->walking());
            if (k < 2) CHECK(g.map().xp()==start); // they look at each other first
        }
        CHECK(k>6 && !g.encounter(0) && g.map().xp()>start);
        // Placing the same pair again gives a short hello and no second reward.
        const int xp=g.map().xp(), bond=g.town().friendship(0,1);
        for (int n=0; n<2; ++n) {
            if (g.actor(0).inside>=0 || g.actor(1).inside>=0) break;
            CHECK(g.lift(0));
            Point q=g.actor(1).pos; Point to{q.x,q.y+1};
            if (!g.canDrop(0,to)) to={q.x-1,q.y};
            if (!g.canDrop(0,to)) { g.drop(0,to,false); continue; }
            CHECK(g.drop(0,to,true));
            for (int j=0; j<40; ++j) g.tick();
        }
        CHECK(g.map().xp()==xp && g.town().friendship(0,1)==bond);
    }
}

namespace isla {
struct GameTestAccess {
    static void enter(Game& g, int id, int room) { g.walkers_[id].actor.inside = room; }
    static void fed(Game& g, int id, int hunger) { g.town_.people_[id].hunger = hunger; }
    static void know(Game& g, int a, int b, int friendship) {
        g.town_.pair(a,b).met = true;
        g.town_.link(a,b).friendship = g.town_.link(b,a).friendship = friendship;
    }
    static void quarrel(Game& g, int a, int b) { know(g,a,b,0); g.town_.pair(a,b).fighting = true; }
    static void hungry(Game& g, int id) { g.town_.people_[id].hunger = 95; } // an emergency
    static void sad(Game& g, int id) { g.town_.people_[id].worried = true; }
    static void place(Game& g, int id, Point p) {
        g.walkers_[id].actor = {p, kNoObject};
        g.walkers_[id].path.clear();
        g.walkers_[id].goal = kNoObject;
        g.walkers_[id].outside = 60;
    }
    static void pair(Game& g, int a, int b, bool manual) {
        g.start(a, b, g.actor(a).pos, g.actor(b).pos,
                manual ? Game::Meeting::Near : Game::Meeting::Spontaneous);
    }
    static bool join(Game& g, int third, Point seat, bool placed) {
        g.walkers_[third].actor.pos = seat; // already walked up to them
        const bool done = g.consider(g.encounters_.front(), third, seat,
                                     placed ? Game::Meeting::Near : Game::Meeting::Spontaneous);
        g.hold(-1);
        return done;
    }
};
}
using Access = GameTestAccess;

// Three residents on the promenade, away from everybody's door.
static Game gathering(int seed) {
    Game g(seed);
    g.addCharacter({"Ana"}); g.addCharacter({"Leo"}); g.addCharacter({"Mara"});
    Access::place(g,0,{9,13}); Access::place(g,1,{10,13}); Access::place(g,2,{15,13});
    return g;
}
static bool has(const Game& g, int id, Game::Line line) {
    const auto* e=g.encounter(id);
    if (!e) return false;
    for (const auto& b : e->script) if (b.line==line) return true;
    return false;
}
// Runs to the end, checking that steps are single, on land and survive a reload.
static void playOut(Game& g) {
    for (int k=0; k<300 && (g.encounter(0) || g.encounter(1) || g.encounter(2)); ++k) {
        std::vector<Point> before;
        for (int i=0;i<3;++i) before.push_back(g.actor(i).pos);
        Game copy; // play on from a reload every time
        CHECK(copy.load(g.save()) && copy.save()==g.save());
        g=copy; g.tick();
        for (int i=0;i<3;++i) {
            if (g.actor(i).inside!=kNoObject) continue;
            CHECK(g.map().walkable(g.actor(i).pos));
            CHECK(std::abs(before[i].x-g.actor(i).pos.x)+std::abs(before[i].y-g.actor(i).pos.y)<=1);
        }
    }
    CHECK(!g.encounter(0) && !g.encounter(1));
}

static void thirdNeighbour() {
    int joins=0, intros=0, waves=0, invited=0, walks=0, early=0;
    for (int seed=1; seed<=60; ++seed) {
        const bool placed = seed%2;
        { // knows both well
            Game g=gathering(seed);
            Access::know(g,0,1,40); Access::know(g,0,2,40); Access::know(g,1,2,40);
            Access::pair(g,0,1,placed);
            g.hold(2); // no walking in before the case under test
            g.tick(); g.tick(); g.tick(); // somebody is speaking
            const auto said=g.encounter(0)->current();
            CHECK(Access::join(g,2,{11,13},placed));
            const auto now=g.encounter(0)->current();
            CHECK(said.who==now.who && said.line==now.line); // not interrupted
            CHECK(!Access::join(g,2,{11,13},placed));
            joins += has(g,2,Game::Line::Welcome);
            playOut(g);
        }
        { // friend of one, unknown to the other
            Game g=gathering(seed);
            Access::know(g,0,1,40); Access::know(g,0,2,40);
            Access::pair(g,0,1,placed);
            g.hold(2); // no walking in before the case under test
            const int xp=g.map().xp();
            CHECK(Access::join(g,2,{11,13},placed));
            if (has(g,2,Game::Line::Introduce)) {
                ++intros;
                playOut(g);
                CHECK(g.town().bond(1,2)!=Bond::Strangers && g.map().xp()>xp);
            } else playOut(g);
        }
        { // strangers to both: a wave, or an invitation, never a forced bond
            Game g=gathering(seed);
            Access::know(g,0,1,40);
            Access::pair(g,0,1,placed);
            g.hold(2); // no walking in before the case under test
            if (Access::join(g,2,{11,13},placed)) {
                if (has(g,2,Game::Line::Wave)) {
                    ++waves;
                    for (int k=0;k<12;++k) g.tick();
                    CHECK(!g.encounter(2));
                    CHECK(g.town().bond(0,2)==Bond::Strangers && g.town().bond(1,2)==Bond::Strangers);
                } else invited += has(g,2,Game::Line::Welcome);
            }
            playOut(g);
        }
        { // a quarrel keeps them apart
            Game g=gathering(seed);
            Access::know(g,0,1,40); Access::quarrel(g,0,2); Access::know(g,1,2,80);
            Access::pair(g,0,1,placed);
            g.hold(2); // no walking in before the case under test
            CHECK(!Access::join(g,2,{11,13},placed) && !g.encounter(2));
        }
        { // in a hurry: greets and goes; privacy is respected
            Game g=gathering(seed);
            Access::know(g,0,1,40); Access::know(g,0,2,40); Access::know(g,1,2,40);
            Access::hungry(g,2);
            Access::pair(g,0,1,placed);
            g.hold(2); // no walking in before the case under test
            CHECK(Access::join(g,2,{11,13},placed)==placed);
            CHECK(!has(g,2,Game::Line::Welcome));
            Game h=gathering(seed);
            Access::know(h,0,1,40); Access::sad(h,0);
            Access::pair(h,0,1,placed);
            h.hold(2);
            CHECK(has(h,0,Game::Line::Worry) && has(h,0,Game::Line::Comfort));
            Access::join(h,2,{11,13},placed);
            CHECK(!has(h,2,Game::Line::Welcome) && !has(h,2,Game::Line::Introduce));
        }
        { // walking together, and the leader being picked up
            Game g=gathering(seed);
            Access::know(g,0,1,90); Access::know(g,0,2,90); Access::know(g,1,2,90);
            Access::pair(g,0,1,false);
            CHECK(Access::join(g,2,{11,13},false) || true);
            const bool trio=g.encounter(2)!=nullptr;
            int k=0;
            while (k++<60 && g.encounter(0) && !g.encounter(0)->walking()) g.tick();
            if (g.encounter(0)) {
                ++walks;
                for (int n=0;n<3;++n) g.tick();
                const int lead=g.encounter(0) ? g.encounter(0)->leader : -1;
                if (lead>=0 && trio && g.encounter(2) && g.encounter(2)->members.size()==3) {
                    CHECK(g.lift(lead));
                    const int other=(lead+1)%3;
                    CHECK(!g.encounter(lead) && g.encounter(other) && g.encounter(other)->members.size()==2);
                    CHECK(g.encounter(other)->leader!=lead);
                    g.drop(lead,g.actor(lead).pos,false);
                    ++early;
                }
            }
            playOut(g);
        }
    }
    std::printf("social: join %d intro %d wave %d invited %d walk %d leader-left %d\n",
                joins,intros,waves,invited,walks,early);
    CHECK(joins>30 && intros>20 && waves>15 && invited>0 && walks>30 && early>10);
}

static int count(const Game::Encounter* e, Game::Line line) {
    int n=0;
    if (e) for (const auto& b : e->script) n += b.line==line;
    return n;
}

// Third and fourth arrive mid-conversation: nothing pending is thrown away.
static void continuity() {
    int checked=0;
    for (int seed=1; seed<=200; ++seed) {
        Game g=gathering(seed);
        g.addCharacter({"Sol"}); Access::place(g,3,{16,13});
        for (int a=0;a<4;++a) for (int b=a+1;b<4;++b) Access::know(g,a,b,60);
        Access::pair(g,0,1,false);
        g.hold(3);
        for (int k=0;k<9;++k) g.tick();
        if (!g.encounter(0) || g.encounter(2)) continue;
        const auto before=g.encounter(0)->script;
        if (!Access::join(g,2,{11,13},false)) continue;
        const auto after=g.encounter(0)->script;
        std::size_t at=0;
        for (const auto& b : before) {
            while (at<after.size() && !(after[at].who==b.who && after[at].line==b.line)) ++at;
            CHECK(at<after.size()); // every pending beat survives, in order
            ++at;
        }
        if (!has(g,2,Game::Line::Wave) && Access::join(g,3,{8,13},false)) {
            if (count(g.encounter(0),Game::Line::Wave)==0) {
                CHECK(g.encounter(0)->members.size()==4);
                ++checked;
            }
        }
    }
    CHECK(checked>20);
}

// Runs a gathering to its end, reloading on every step. Returns its length.
static int finishTalking(Game& g, int id) {
    int n=0;
    while (g.encounter(id) && n<400) {
        const auto data=g.save();
        Game copy(9);
        CHECK(copy.load(data) && copy.save()==data);
        g.tick(); ++n;
    }
    CHECK(n<400);
    return n;
}

// Letting go on top of somebody: they make room and the two of them talk.
static void onTop() {
    int talked=0, strangers=0;
    for (int seed=1; seed<=60; ++seed) {
        Game g=gathering(seed);
        const Point spot=g.actor(1).pos;
        CHECK(g.lift(0) && g.dropKind(0,spot)==2);
        CHECK(g.actor(1).pos==spot); // nothing moves while still in the hand
        CHECK(g.drop(0,spot,true));
        CHECK(g.actor(0).pos==spot && !(g.actor(1).pos==spot));
        CHECK(std::abs(g.actor(1).pos.x-spot.x)+std::abs(g.actor(1).pos.y-spot.y)==1);
        CHECK(g.map().walkable(g.actor(1).pos));
        const auto* e=g.encounter(0);
        CHECK(e && e->member(1) && e->meeting==Game::Meeting::Stacked);
        CHECK(!has(g,0,Game::Line::Wave));
        talked += count(e,Game::Line::Decide)>0;
        ++strangers;
        // A third and a fourth onto a member join the same talk; a fifth cannot.
        g.addCharacter({"Sol"}); g.addCharacter({"Rui"});
        Access::place(g,3,{4,13}); Access::place(g,4,{6,13});
        for (const int next : {2,3,4}) {
            Access::place(g,next,{15,13});
            if (!g.lift(next)) continue;
            const Point on=g.actor(0).pos;
            if (!g.encounter(0) || !g.drop(next,on,true)) { g.drop(next,on,false); continue; }
            CHECK(!(g.actor(next).pos==g.actor(0).pos) && !(g.actor(next).pos==g.actor(1).pos));
            CHECK(g.encounter(0) && g.encounter(0)->members.size()<=4);
            CHECK(!g.encounter(next) || g.encounter(next)==g.encounter(0));
        }
    }
    CHECK(talked>45 && strangers==60);
    // Cancelling changes nothing at all.
    Game g=gathering(1);
    const Point a=g.actor(0).pos, b=g.actor(1).pos;
    CHECK(g.lift(0));
    g.drop(0,b,false);
    CHECK(g.actor(0).pos==a && g.actor(1).pos==b && !g.encounter(0));
    // Anywhere on the island, people never end up stacked or off the ground.
    for (int y=0; y<g.map().height(); ++y) for (int x=0; x<g.map().width(); ++x) {
        Game h=gathering(2);
        if (!h.map().walkable({x,y})) continue;
        Access::place(h,1,{x,y});
        if (!h.lift(0) || !h.drop(0,{x,y},true)) continue;
        CHECK(!(h.actor(0).pos==h.actor(1).pos));
        CHECK(h.map().walkable(h.actor(0).pos) && h.map().walkable(h.actor(1).pos));
    }
}

// Moderate hunger waits for its turn; only starvation cuts a visit short.
static void needs() {
    int early=0;
    for (int seed=1; seed<=40; ++seed) {
        Game g=gathering(seed);
        Access::know(g,0,1,60); Access::fed(g,1,75);
        Access::pair(g,0,1,true);
        CHECK(!has(g,0,Game::Line::Hurry));
        int n=0; bool hurried=false;
        while (g.encounter(0) && n<300) { hurried = hurried || has(g,0,Game::Line::Hurry); g.tick(); ++n; }
        CHECK(!hurried);
        early += n<12 && !g.town().fighting(0,1);
        Game h=gathering(seed);
        Access::know(h,0,1,60); Access::pair(h,0,1,true);
        h.tick(); Access::fed(h,1,95);
        int m=0; bool left=false;
        while (h.encounter(0) && m<300) { left = left || has(h,0,Game::Line::Hurry); h.tick(); ++m; }
        CHECK(m<60);
    }
    CHECK(early<=4);
}

// Listening records a promise; only meeting and talking can mend things.
static void mediation() {
    int results[4]={0,0,0,0};
    for (int seed=1; seed<=200; ++seed) {
        Game g=gathering(seed);
        Access::know(g,0,1,seed%2 ? 60 : -10); Access::quarrel(g,0,1);
        CHECK(!g.mediate(0,2) && g.mediate(0,1) && g.mediating(1,0));
        const auto data=g.save();
        Game copy(3);
        CHECK(copy.load(data) && copy.mediating(0,1));
        for (int k=0;k<3;++k) copy.tick(); // nothing happens by itself
        CHECK(copy.town().fighting(0,1) && copy.mediating(0,1));
        const int before=g.town().friendship(0,1);
        CHECK(g.lift(1) && g.drop(1,g.actor(0).pos,true));
        const auto* e=g.encounter(0);
        CHECK(e && e->meeting==Game::Meeting::Mediation && e->outcome>=0);
        const int outcome=e->outcome;
        ++results[outcome];
        CHECK(g.town().fighting(0,1) && g.town().friendship(0,1)==before); // not before the answer
        // Nobody barges in.
        CHECK(!Access::join(g,2,{g.actor(0).pos.x,g.actor(0).pos.y+1},true));
        int paid=0, last=before;
        while (g.encounter(0) && g.encounter(0)->meeting==Game::Meeting::Mediation && paid<2 &&
               g.save().size()) {
            const auto saved=g.save(); Game again(4); CHECK(again.load(saved) && again.save()==saved);
            g.tick();
            if (g.town().friendship(0,1)!=last) { ++paid; last=g.town().friendship(0,1); }
        }
        CHECK(paid<=1);
        finishTalking(g,0);
        const bool mended = outcome==static_cast<int>(Game::Outcome::Reconciled);
        CHECK(g.town().fighting(0,1)!=mended && g.mediating(0,1)!=mended);
        if (!mended) CHECK(g.town().friendship(0,1)<=before+4);
        if (!mended) { // retrying at once is not another mediation
            if (g.lift(1) && g.drop(1,g.actor(0).pos,true) && g.encounter(0))
                CHECK(g.encounter(0)->meeting!=Game::Meeting::Mediation);
        }
    }
    std::printf("mediation: made up %d need time %d not ready %d failed %d\n",
                results[0],results[1],results[2],results[3]);
    for (const int n : results) CHECK(n>10);
}

// Dropping someone next to a pair, lifting an outsider, or arriving mid-stroll.
static void handsAndStrolls() {
    int dropped=0, strolling=0;
    for (int seed=1; seed<=200; ++seed) {
        Game g=gathering(seed);
        g.addCharacter({"Sol"}); Access::place(g,3,{16,13});
        for (int a=0;a<4;++a) for (int b=a+1;b<4;++b) Access::know(g,a,b,90);
        Access::pair(g,0,1,false);
        g.tick(); g.tick(); g.tick();
        if (!g.encounter(0) || g.encounter(2) || g.encounter(3)) continue;
        CHECK(g.lift(3)); // somebody else entirely
        CHECK(g.encounter(0) && g.encounter(0)->member(1));
        g.drop(3,g.actor(3).pos,false);
        if (g.lift(2) && g.drop(2,{11,13},true)) {
            CHECK(g.encounter(0) && g.encounter(0)->member(1));
            dropped += g.encounter(2) != nullptr;
        }
        Game h=gathering(seed);
        for (int a=0;a<3;++a) for (int b=a+1;b<3;++b) Access::know(h,a,b,90);
        h.hold(2);
        Access::pair(h,0,1,false);
        int k=0;
        while (k++<120 && h.encounter(0) && !h.encounter(0)->walking()) h.tick();
        if (!h.encounter(0) || !h.encounter(0)->walking()) continue;
        h.hold(-1);
        const Point beside{h.actor(0).pos.x, h.actor(0).pos.y+1};
        if (!h.map().walkable(beside) || beside==h.actor(1).pos || h.encounter(2)) continue;
        if (!Access::join(h,2,beside,false) || count(h.encounter(0),Game::Line::Wave)) continue;
        CHECK(count(h.encounter(0),Game::Line::Walk)==1); // the stroll resumes
        ++strolling;
    }
    std::printf("hands: dropped %d strolling %d\n", dropped, strolling);
    CHECK(dropped>30 && strolling>20);
}

// Length follows trust; long ones stroll more than once and drift apart in turns.
static void pacing() {
    int chats=0, outings=0, legs2=0, staggered=0, shortest=1000, longest=0;
    long close=0, distant=0;
    for (int seed=1; seed<=80; ++seed) {
        for (const int trust : {10, 90}) {
            Game g=gathering(seed);
            for (int a=0;a<3;++a) for (int b=a+1;b<3;++b) Access::know(g,a,b,trust);
            g.hold(2);
            Access::pair(g,0,1,false);
            if (!has(g,0,Game::Line::Decide) || g.encounter(0)->span==0) continue; // only a hello
            const bool outing=g.encounter(0)->outing;
            const auto fell = [&g] { return g.town().fighting(0,1); };
            int length=0, legs=0; bool walking=false;
            while (g.encounter(0) && length<300) {
                const bool now=g.encounter(0)->walking();
                legs += now && !walking; walking=now;
                g.tick(); ++length;
            }
            CHECK(length<300);
            (trust>=90 ? close : distant) += length;
            if (outing) { ++outings; legs2 += legs>=2; longest=std::max(longest,length); }
            else { ++chats; if (!fell()) shortest=std::min(shortest,length); CHECK(legs==0); } // an argument ends it
        }
        Game g=gathering(seed);
        for (int a=0;a<3;++a) for (int b=a+1;b<3;++b) Access::know(g,a,b,90);
        Access::pair(g,0,1,false);
        if (!Access::join(g,2,{11,13},false) || has(g,2,Game::Line::Wave)) continue;
        // From three, one leaves and two carry on.
        bool two=false; std::size_t most=3;
        for (int k=0;k<300 && g.encounter(0);++k) {
            g.tick();
            if (g.encounter(0)) { most=std::max(most,g.encounter(0)->members.size()); two = two || g.encounter(0)->members.size()==2; }
        }
        staggered += two;
    }
    std::printf("pacing: chats %d outings %d twice %d shortest %d longest %d close %ld distant %ld staggered %d\n",
                chats,outings,legs2,shortest,longest,close,distant,staggered);
    CHECK(shortest>=18 && longest<=Game::Pacing{}.outingMax+90 && legs2>20 && close>distant && staggered>10);
}

// Nobody touches anything: they still find each other.
static void onTopIndoors() {
    Game g=gathering(5);
    int house=-1;
    for (const auto& o : g.map().objects()) if (o.kind==Kind::House) { house=o.id; break; }
    Access::enter(g,0,house); Access::enter(g,1,house);
    const std::string open(Game::kRoomCols*Game::kRoomRows,'1');
    // Free floor, against each wall and in a corner.
    for (const Point at : {Point{160,160}, Point{0,160}, Point{448,160}, Point{0,0}, Point{448,288}}) {
        g.roomFloor(house,open); g.roomBody(1,at);
        CHECK(g.lift(0) && g.dropKind(0,at)==2);
        CHECK(g.drop(0,at,true));
        const auto* e=g.encounter(0);
        CHECK(e && e->member(1));
        const Point a=e->member(0)->seat, b=e->member(1)->seat;
        CHECK(a==at && (std::abs(a.x-b.x)>=32 || std::abs(a.y-b.y)>=32));
        CHECK(b.x>=0 && b.y>=0 && b.x<=448 && b.y<=288);
        while (g.encounter(0)) g.tick();
        Access::enter(g,0,house); Access::enter(g,1,house);
    }
    // No room to step aside anywhere: nothing is placed on top of them.
    std::string narrow(Game::kRoomCols*Game::kRoomRows,'0');
    narrow[20*Game::kRoomCols+20]='1';
    g.roomFloor(house,narrow); g.roomBody(1,{160,160});
    CHECK(g.lift(0) && g.dropKind(0,{160,160})==0);
    CHECK(!g.drop(0,{160,160},true) && !g.encounter(0));
}

// Whatever they or the player do, two residents never share a tile outdoors.
static void nobodyOnTop() {
    for (int seed=1; seed<=40; ++seed) {
        Game g(seed);
        for (const char* name : {"Ana","Leo","Mara","Sol"}) g.addCharacter({name});
        for (int k=0;k<1500;++k) {
            g.tick();
            if (k%37==0) {
                const int a=(k/37+seed)%4, b=(a+1+k%3)%4;
                if (g.actor(a).inside==kNoObject && g.actor(b).inside==kNoObject && g.lift(a))
                    g.drop(a,g.actor(b).pos,true);
                g.tick();
            }
            for (int a=0;a<4;++a) for (int b=a+1;b<4;++b)
                if (g.actor(a).inside==kNoObject && g.actor(b).inside==kNoObject &&
                    !g.town().character(a).away && !g.town().character(b).away &&
                    g.actor(a).pos==g.actor(b).pos) {
                    CHECK(!"two residents on one tile");
                    return;
                }
        }
    }
}

// Bedtime is 23:00 to 04:00 on the host's clock, whatever the island hour says.
static void realClock() {
    Game g=gathering(3);
    for (const int minute : {4*60, 11*60+35, 22*60+59}) {
        g.setClock(minute); g.tick();
        CHECK(!g.town().sleepingHours() && g.town().want(0)!=Want::Rest);
    }
    for (const int minute : {23*60, 0, 3*60+59}) {
        g.setClock(minute); g.tick();
        CHECK(g.town().sleepingHours() && g.town().want(0)==Want::Rest && !g.lift(0));
    }
    const auto data=g.save();
    g.setClock(12*60);
    CHECK(g.load(data) && g.town().clock()==12*60 && !g.town().sleepingHours()); // never from the file
    g.catchUp(20);
    CHECK(g.town().clock()==12*60);
}

static void onTheirOwn() {
    int met=0, grouped=0; long busyTicks=0, total=0;
    for (int seed=1; seed<=20; ++seed) {
        Game g(seed);
        for (const char* name : {"Ana","Leo","Mara","Sol"}) g.addCharacter({name});
        for (int k=0;k<2000;++k) {
            g.tick();
            const auto* e=g.encounter(0);
            for (int i=0;i<4;++i) { busyTicks += g.encounter(i)!=nullptr; ++total; }
            if (e) { ++met; grouped += e->members.size()>2; }
        }
    }
    std::printf("alone: met %d grouped %d busy %ld%%\n", met, grouped, busyTicks*100/total);
    CHECK(met>500 && grouped>0 && busyTicks*100/total<60);
}

// A one tile corridor: they cannot walk side by side nor cross the water.
static void narrowPath() {
    int walked=0;
    for (int seed=1; seed<=40; ++seed) {
        Game g(seed);
        g.addCharacter({"Ana"}); g.addCharacter({"Leo"}); g.addCharacter({"Mara"});
        CHECK(g.travel(2));
        for (int x=0;x<g.map().width();++x) {
            g.paint({x,14},Tile::Water);
            g.paint({x,12},Tile::Water);
        }
        Access::know(g,0,1,90);
        Access::place(g,0,{9,13}); Access::place(g,1,{10,13});
        Access::pair(g,0,1,false);
        bool stroll=false;
        for (int k=0;k<300 && g.encounter(0);++k) {
            stroll = stroll || g.encounter(0)->walking();
            const Point a=g.actor(0).pos, b=g.actor(1).pos;
            g.tick();
            CHECK(g.map().walkable(g.actor(0).pos) && g.map().walkable(g.actor(1).pos));
            CHECK(std::abs(a.x-g.actor(0).pos.x)+std::abs(a.y-g.actor(0).pos.y)<=1);
            CHECK(std::abs(b.x-g.actor(1).pos.x)+std::abs(b.y-g.actor(1).pos.y)<=1);
        }
        walked+=stroll;
        CHECK(!g.encounter(0));
    }
    CHECK(walked>10);
}

static void pressed() {
    Game g(12);
    g.addCharacter({"Nina"}); g.addCharacter({"Mateo"});
    for (int n=0;n<5;++n) g.tick();
    if (g.actor(0).inside!=kNoObject) return;
    const Point at=g.actor(0).pos;
    g.hold(0);
    for (int n=0;n<40;++n) { g.tick(); CHECK(g.actor(0).pos==at && g.actor(0).inside==kNoObject); }
    g.hold(-1);
    bool moved=false;
    for (int n=0;n<80;++n) { g.tick(); moved = moved || !(g.actor(0).pos==at); }
    CHECK(moved);
}

static void placement() {
    Game g(31);
    g.addCharacter({"Nina"}); g.addCharacter({"Mateo"});
    const Point from=g.actor(0).pos;
    CHECK(!g.lift(-1) && g.lift(0) && !g.lift(1));
    CHECK(!g.canDrop(0,{-1,0}) && g.dropKind(0,g.actor(1).pos)>=2);
    for (const auto& o : g.map().objects()) {
        if (info(o.kind).hasDoor) CHECK(g.dropKind(0,Map::door(o))!=1); // never onto the doorway
    }
    for (int j=0; j<6; ++j) g.tick();
    CHECK(g.actor(0).pos == from && g.lifted()==0);
    Game copy;
    CHECK(copy.load(g.save()) && copy.lifted()==-1 && copy.actor(0).pos==from);
    CHECK(!g.drop(0, {-1,-1},true) && g.lifted()==-1);
    CHECK(g.lift(0));
    Point target{6,6};
    if (!g.canDrop(0,target)) target={8,8};
    CHECK(g.canDrop(0,target) && g.drop(0,target,true));
    CHECK(g.actor(0).pos==target && !g.drop(0,from,true));
    CHECK(copy.load(g.save()) && copy.actor(0).pos==target);
    CHECK(g.lift(0) && !g.drop(0,from,false) && g.actor(0).pos==target);
    CHECK(g.lift(0));
    g.catchUp(15);
    CHECK(g.lifted()==-1 && !g.drop(0,target,true));
}

// Offering help is not an outcome. Only the reply can end a quarrel,
// and replaying a manual meeting cannot reroll the daily result.
static void peacefulIntroductions() {
    int truces=0;
    for (int seed=1; seed<=40; ++seed) {
        Game g=gathering(seed);
        Access::quarrel(g,0,1);
        Access::pair(g,0,1,true);
        CHECK(g.town().fighting(0,1) && has(g,0,Game::Line::TenseReply));
        playOut(g);
        if (!g.town().fighting(0,1)) { ++truces; continue; }
        Access::place(g,0,{9,13}); Access::place(g,1,{10,13});
        Access::pair(g,0,1,true);
        playOut(g);
        CHECK(g.town().fighting(0,1));
    }
    CHECK(truces>0 && truces<40);
}

static void fourthGuest() {
    int accepted=0;
    for (int seed=1;seed<=36;++seed) {
        Game g=gathering(seed);
        CHECK(g.addCharacter({"Luz"})==3 && g.addCharacter({"Rui"})==4);
        Access::place(g,2,{10,14}); Access::place(g,3,{9,14}); Access::place(g,4,{9,15});
        for (int i=0;i<4;++i)
            for (int j=0;j<i;++j) Access::know(g,i,j,70);
        Access::pair(g,0,1,true);
        if (!Access::join(g,2,{10,14},true) || has(g,2,Game::Line::Wave)) continue;
        Game blocked=g;
        Access::quarrel(blocked,2,3);
        CHECK(!Access::join(blocked,3,{9,14},true));
        CHECK(Access::join(g,3,{9,14},true));
        CHECK(g.encounter(0)->members.size()==4 && g.encounter(3)==g.encounter(0));
        CHECK(!Access::join(g,4,{9,15},true));
        Game restored;
        CHECK(restored.load(g.save()) && restored.encounter(0)->members.size()==4);
        CHECK(g.lift(1) && g.encounter(3)->members.size()==3);
        if (!has(restored,3,Game::Line::Wave)) ++accepted;
        playOut(restored);
    }
    CHECK(accepted>0);
}

int main() {
    peacefulIntroductions();
    fourthGuest();
    placement();
    pressed();
    indoorPlacement();
    arrangedMeetings();
    thirdNeighbour();
    narrowPath();
    continuity();
    handsAndStrolls();
    onTop();
    needs();
    mediation();
    onTopIndoors();
    nobodyOnTop();
    realClock();
    pacing();
    onTheirOwn();
    roomEncounters();
    firstBite();
    unobservedVisits();
    birthdaysAndTastes();
    profilesAndGifts();
    visitProfile();
    belongings();
    Game g(3);
    CHECK(g.map().xp() == 0);
    CHECK(g.map().objects().size() == 11);
    for (const char* n : {"Uno", "Dos con espacio", "Tres:3"}) CHECK(g.addCharacter({n}) >= 0);

    CHECK(g.editCharacter(1, "Nueva", 7));
    CHECK(g.town().character(1).profile.name == "Nueva" && g.town().character(1).profile.look == 7);
    CHECK(g.editCharacter(1, "Dos con espacio", 7));
    CHECK(!g.editCharacter(1, "", 7) && !g.editCharacter(3, "X", 0) && !g.editCharacter(0, "X", 99));
    CHECK(g.home(0) != g.home(1) && g.home(1) != g.home(2) && g.home(0) != g.home(2));
    CHECK(g.map().width() == 24 && g.map().height() == 16);
    for (const Point door : {Point{5,6}, Point{12,6}, Point{19,6}, Point{4,13}, Point{13,12}}) {
        std::vector<Point> route;
        CHECK(g.map().findPath({5,6},door,route));
    }
    const auto beforePreview = g.save();
    CHECK(g.preview(Game::Edit::Place, {5,6}, static_cast<int>(Kind::House)) == Result::Occupied);
    CHECK(g.preview(Game::Edit::Move, {0,0}, 0, {13,9}) == Result::Locked);
    CHECK(g.preview(Game::Edit::Paint, {0,0}, static_cast<int>(Tile::Path)) == Result::Ok);
    CHECK(g.save() == beforePreview && g.undo() == Result::NothingToUndo);
    // Relocation is not erase + place: the house, its resident and XP survive.
    const int home = g.home(0);
    const Point from = g.map().objectAt({5,5})->pos;
    bool relocated = false;
    for (int y = 0; !relocated && y < g.map().height(); ++y)
        for (int x = 0; !relocated && x < g.map().width(); ++x) {
            const Point to{x,y};
            if (g.preview(Game::Edit::Move,to,0,from) != Result::Ok) continue;
            CHECK(g.relocate(from,to) == Result::Ok);
            CHECK(g.map().objectAt(to)->id == home && g.home(0) == home && g.map().xp() == 0);
            CHECK(g.undo() == Result::Ok);
            CHECK(g.map().objectAt(from)->id == home && g.home(0) == home && g.map().xp() == 0);
            relocated = true;
        }
    CHECK(relocated);
    CHECK(g.erase({13,9}) == Result::Locked);
    int visits = 0;
    for (int i = 0; i < 20000; ++i) {
        g.tick();
        for (int c = 0; c < 3; ++c) {
            const Actor& a = g.actor(c);
            CHECK(a.inside != kNoObject || g.map().walkable(a.pos));
            // Nobody stays in someone else's house without its owner.
            for (int o = 0; o < 3; ++o) {
                if (o != c && a.inside == g.home(o)) {
                    CHECK(g.actor(o).inside == a.inside);
                    ++visits;
                }
            }
        }
    }
    CHECK(g.map().xp() > 0);
    CHECK(visits > 0);
    CHECK(g.town().bond(0, 1) != Bond::Strangers);

    const auto top = g.town().closest(0);
    CHECK(top[0] != -1 && top[0] != 0);
    if (top[1] >= 0)
        CHECK(top[1] != top[0] && g.town().friendship(0,top[1]) <= g.town().friendship(0,top[0]));
    CHECK(top[2] == -1);
    const std::string data = g.save();
    Game other(99);
    CHECK(other.load(data));
    CHECK(other.save() == data);
    CHECK(other.town().character(1).profile.name == "Dos con espacio");

    Game untouched(5);
    const std::string before = untouched.save();
    CHECK(!untouched.load("basura"));
    CHECK(!untouched.load(data.substr(0, data.size() / 2)));
    CHECK(untouched.save() == before);

    std::printf(failures ? "%d failures\n" : "All tests passed\n", failures);
    return failures ? 1 : 0;
}
