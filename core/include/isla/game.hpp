#pragma once
#include <string>
#include <vector>

#include "isla/map.hpp"
#include "isla/town.hpp"

namespace isla {

constexpr int kTicksPerHour = 60; // one tick is one walking step
constexpr int kRoomCapacity = 4;

// Joins the map and the town: characters walk, meet and use buildings.
class Game {
public:
    explicit Game(std::uint32_t seed = 1); // lays out the starting island

    int addCharacter(const Profile& profile);
    bool editCharacter(int id, const std::string& name, int look) { return town_.edit(id, name, look); }
    // One greeting per visit. The guest owns the clock, never the camera.
    static constexpr int kApproach = 11;
    static constexpr int kTurn = 3;
    static constexpr int kEnd = kApproach + 2 * kTurn;
    struct Visit {
        int host = -1;
        int elapsed = 0; // kEnd = already greeted on this visit
        bool chatted = false;
    };
    const Visit& visit(int id) const { return walkers_.at(id).visit; }
    // Picking someone up is transient. Their stable pose remains reserved until release.
    bool lift(int id);
    // Transfer the held resident to a reachable tile beside this room's exit.
    // Never release the hand, even for one simulation step.
    bool carryOutside(int id);
    int lifted() const { return lifted_; }
    // The player is pressing on someone: they wait in place (transient, never saved).
    void hold(int id) { held_ = id; }
    int restoredCell() const { return restoredCell_; }
    void clearBodies() { bodies_.clear(); }
    // 0 no, 1 plain spot, 2 onto somebody (who steps aside), 3 beside them instead.
    int dropKind(int id, Point to) const { return landing(id,to).kind; }
    bool canDrop(int id, Point to) const { return dropKind(id,to) != 0; }
    bool drop(int id, Point to, bool commit);
    // Web layouts use 8 pixel steps and a 32x32 body. Cells are reachability
    // from the door after applying the very same furniture used for drawing.
    static constexpr int kRoomCols = 60, kRoomRows = 40, kStride = 8;
    void roomFloor(int room, const std::string& mask);
    void roomBody(int id, Point p);

    // Residents talking together. The core decides who says what kind of thing,
    // where they stroll and who joins or leaves; the client only words and draws it.
    enum class Line : int {
        None, Hello, HelloFriend, Reply, HelloNew, ReplyNew, Chat, Worry, Comfort, Invite,
        Accept, Bye, Introduce, Meet, Welcome, Join, Wave, Hurry, Tense, TenseReply, Stroll,
        Walk, Decide, Farewell, Leave, // actions, never worded
        // An exchange about one subject; `about` is the subject.
        Topic, Answer, Opinion, React,
        // Mediation: what happened, the apology, the reply and how it ends.
        Upset, Listen, Sorry, Forgive, NeedTime, NotReady, Reject, Closing // `about` is the outcome
    };
    static constexpr int kTopics = 10;
    // How these residents came to be together.
    enum class Meeting : int { Spontaneous, Near, Stacked, Mediation };
    enum class Outcome : int { Reconciled, NeedTime, NotReady, Failed };
    // The player accepted to help `a` with `b`; bringing them together does the rest.
    bool mediate(int a, int b);
    bool mediating(int a, int b) const;
    static constexpr int kMediationRest = 180, kMediationTries = 3;
    struct Beat {
        int who = -1; // resident id, -1 for a silence
        Line line = Line::None;
        int about = -1;
        int ticks = 0;
    };
    // Seats are tiles outside and room pixels inside.
    struct Member { int id; Point seat; };
    struct Encounter {
        std::vector<Member> members; // two to four
        std::vector<Beat> script;    // the front one is happening now
        int t = 0, age = 0, stuck = 0;
        int leader = -1;
        Point goal{}, dir{};
        std::uint32_t asked = 0;     // residents who already decided about joining
        bool manual = false;         // placed by the player: one reward a day
        bool parted = false;         // somebody already left this gathering early
        int span = 0;                // age at which goodbyes begin
        int until = 0;               // keep talking on this spot until this age
        int last = -1;               // who had the latest turn
        bool outing = false;         // they mean to stroll between chats
        Meeting meeting = Meeting::Spontaneous;
        int topic = -1;              // latest subject, never twice in a row
        int outcome = -1;            // mediation only

        const Member* member(int id) const;
        bool walking() const { return !script.empty() && script.front().line == Line::Walk; }
        Beat current() const;        // what is being said right now
    };
    static constexpr int kMaxGroup = 4;
    static constexpr int kPairRest = 180;  // ticks before a pair stops again by itself
    static constexpr int kSocialRest = 40; // ticks walking alone after any gathering
    // How long they like to stay together, in ticks of 0.7 s. Trust,
    // temperament and mood choose a value inside each range. Not saved.
    struct Pacing {
        int chatMin = 29, chatMax = 64;      // about 20 to 45 s
        int closeMin = 43, closeMax = 86;    // friends: about 30 to 60 s
        int outingMin = 64, outingMax = 129; // about 45 to 90 s, now and then longer
        int blockMin = 14, blockMax = 28;    // talking between two strolls
    };
    void setPacing(const Pacing& p) { pacing_ = p; }
    const Encounter* encounter(int id) const;
    void tick();
    void catchUp(int hours);

    const Map& map() const { return map_; }
    const Town& town() const { return town_; }
    const Actor& actor(int id) const { return walkers_.at(id).actor; }
    int home(int id) const { return walkers_.at(id).home; } // house object id, or kNoObject
    std::vector<Event> takeNews() { return town_.takeNews(); }

    Result paint(Point p, Tile tile);
    Result place(Point p, Kind kind);
    Result erase(Point p);
    Result undo();
    Result relocate(Point from, Point to);
    // Preview the same validation as a real edit, without mutating the island.
    enum class Edit { Paint, Place, Erase, Move };
    Result preview(Edit action, Point at, int value, Point from = {}) const;

    bool feed(int id, int food);
    bool giftFood(int id, int food) { return town_.giftFood(id, food); }
    bool eatGift(int id) { return after(town_.eatGift(id)); }
    bool setToday(int date) { return town_.setToday(date); }
    void setClock(int minute) { town_.setClock(minute); }
    bool editProfile(int id, const Profile& profile, Appearance face) {
        return town_.editProfile(id, profile, face);
    }
    bool give(int id, int gift) { return town_.give(id, gift); }
    bool wear(int id, int outfit) { return town_.wear(id, outfit); }
    bool solveWorry(int id);
    bool travel(int id);
    int invent(const std::string& name, int first, int second) { return town_.invent(name, first, second); }
    bool answerConfession(int a, int b, bool encourage);
    bool answerBreakup(int a, int b, bool saveCouple);

    std::string save() const;
    bool load(const std::string& data); // leaves the game untouched on failure

private:
    friend struct GameTestAccess; // sets up relationships for the social tests
    struct Walker {
        Actor actor;
        std::vector<Point> path;
        int goal = kNoObject;
        int wait = 0;
        int outside = 0; // minimum walk before another daytime stop
        Visit visit;
        int home = kNoObject;
        int rest = 0; // no spontaneous gathering until it reaches zero
        int blocked = 0;      // ticks waiting for somebody to clear the way
        bool stepped = false; // already moved this tick
    };

    std::vector<Actor> actors() const;
    const Object* object(int id) const;
    void step();
    void meetings();
    void move(int id);
    void separate(); // nobody ends a tick on somebody else
    void decide(int id);
    void assignHomes();
    bool ownerInside(int house) const;
    void sendVisitorsOut();
    void forgetRoutes();
    Result after(Result result);
    bool after(bool done);
    void collectXp() { map_.addXp(town_.takeXp()); }
    int random(int n);

    struct Body { int id; Point pos; };
    bool available(int id) const;
    bool freeOutside(int id, Point to) const;
    bool clearFloor(Point to, int ignore = -1, int partner = -1) const;
    struct Landing { int kind = 0, partner = -1; Point self{}, other{}; };
    Landing landing(int id, Point to) const;
    void meet(int id, const Landing& spot);
    bool busy(int id) const;
    struct Memory { int a, b, rest, leader; };
    Memory& memory(int a, int b);
    void leave(int id);
    void finish(Encounter& e);
    void invite(int id, Point to);
    void start(int a, int b, Point first, Point second, Meeting meeting);
    bool consider(Encounter& e, int third, Point seat, Meeting how);
    struct Pledge { int a, b, wait, tries; }; // `a` asked for help
    std::vector<Pledge> pledges_;
    Pledge* pledge(int a, int b);
    void startMediation(Encounter& e, const Pledge& p);
    void settleMediation(Encounter& e);
    void conversations();
    void encounterTick(Encounter& e);
    void settleScript(Encounter& e);
    void stroll(Encounter& e);
    void plan(Encounter& e);
    void takeTurn(Encounter& e);
    Pacing pacing_;
    bool chooseStroll(Encounter& e);
    void pay(const Encounter& e, int a, int b);
    void crossings();
    void removeMember(Encounter& e, int id);
    bool approach(int id, int other, Point to, Point& first, Point& second) const;
    std::vector<Encounter> encounters_;
    std::vector<Memory> memory_;
    void interruptVisit(int id);
    void settle(int id, Point to);
    void restoreOrigin(int id);
    int restoredCell_ = -1;

    int lifted_ = -1, liftRoom_ = kNoObject;
    int held_ = -1;
    int floorRoom_ = kNoObject;
    std::string floor_;
    std::vector<Body> bodies_;
    Map map_;
    Town town_;
    std::vector<Walker> walkers_;
    std::uint32_t rng_;
    int ticks_ = 0;
    bool asleep_ = false; // to notice bedtime and wake-up
};

} // namespace isla
