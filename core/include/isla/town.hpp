#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "isla/serial.hpp"

namespace isla {

constexpr int kMaxCharacters = 12;
constexpr int kLooks = 20;        // ready-made appearances
constexpr int kFoodCount = 12;
constexpr int kChatsPerDay = 3;   // per pair
constexpr int kMealsPerDay = 3;   // per character
constexpr int kMaxOfflineHours = 72;
constexpr int kMaxRecipes = 8;    // dishes invented by the player
constexpr int kOutfits = 5; // 0 = the common starting outfit
constexpr int kGifts = kOutfits - 1 + 2; // four outfits, a plant and a keepsake
constexpr int kTripXp = 10;

enum class Group : std::uint8_t { Calm, Spark, Leader, Dreamer }; // Tranqui, Chispa, Líder, Soñador
enum class Gender : std::uint8_t { Female, Male, NonBinary };
enum class Bond : std::uint8_t { Strangers, Enemies, Acquaintances, Friends, BestFriends, Couple };
enum class Want : std::uint8_t { Wander, Eat, Company, Rest };
enum class EventType : std::uint8_t {
    Met, BestFriends, Fight, MadeUp, Confession, Rejected, Couple, BreakupRisk, Breakup, Worry, Departed, Returned
};

constexpr std::uint8_t bit(Gender g) { return static_cast<std::uint8_t>(1u << static_cast<int>(g)); }

// Each slider goes from 1 to 8.
struct Personality {
    int energy = 4;
    int talk = 4;
    int expression = 4;
    int decision = 4;
};

Group groupOf(const Personality& p);

bool validDate(int date);
int ageOn(int birth, int today);

struct Profile {
    std::string name;
    Personality personality;
    Gender gender = Gender::Female;
    std::uint8_t openTo = 0; // bit() mask; 0 means no romance
    int look = 0;            // 0 .. kLooks-1
    int birthDate = 0; // YYYYMMDD; 0 for old creation codes without a date
};

// Keep v6–8 preset numbers valid, but edit the four sprite layers independently.
constexpr int kSkins = 9, kEyes = 7, kHairstyles = 29;
constexpr int hairColors(int cut) { return cut < 26 ? 7 : 6; }
struct Appearance {
    int skin = 0;
    int eyes = 0;
    int hair = 0;
    int color = 0;
};

inline Appearance preset(int look) { return {look % 6, look % 4, look / 2, look % 2}; }
constexpr int kSnackSlots = 3;

struct Character {
    Profile profile;
    Appearance face;
    std::array<int, kSnackSlots> snacks{{-1, -1, -1}}; // FIFO; -1 means free
    int outfit = 0;
    int wardrobe = 1; // bit 0 is always owned, independently of the look
    int hunger = 20;    // 0 full .. 100 starving
    int happiness = 60; // 0 .. 100
    bool worried = false;
    int mealsToday = 0;
    int away = 0;           // hours left on a trip; 0 means on the island
    bool travelled = false; // one trip per day
    std::array<int, kFoodCount + kMaxRecipes> taste{}; // -2 hates .. 2 loves
    int tasted = 0; // bits for eaten foods, including player recipes
};

// A new dish mixes two base foods.
struct Recipe {
    std::string name;
    int first;
    int second;
};

struct Event {
    EventType type;
    int a;
    int b; // -1 when only one character is involved
    int hour;
};

class Town {
public:
    explicit Town(std::uint32_t seed = 1);

    // Returns the new id, or -1 if the town is full or the profile is invalid.
    int add(const Profile& profile);
    int size() const { return static_cast<int>(people_.size()); }
    const Character& character(int id) const { return people_.at(id); }
    // Changes name and appearance only; everything else about the character stays.
    bool edit(int id, const std::string& name, int look);
    bool editProfile(int id, const Profile& profile, Appearance face);
    bool setToday(int date);
    int today() const { return today_; }
    int age(int id) const { return ageOn(character(id).profile.birthDate, today_); }

    Bond bond(int a, int b) const;
    int friendship(int from, int to) const; // -100 .. 100, not symmetric
    int romance(int from, int to) const;    // 0 .. 100
    int partner(int id) const;              // -1 if single
    bool fighting(int a, int b) const;
    bool formerPartners(int a, int b) const {
        return valid(a,b) && pair(a,b).paidCouple && !pair(a,b).couple;
    }
    // Bedtime follows the host's real clock (minutes since midnight, Peru).
    // Hunger, trips and daily limits keep the faster island hours.
    static constexpr int kBedHour = 23, kWakeHour = 4;
    void setClock(int minute) { clock_ = minute >= 0 && minute < 1440 ? minute : -1; }
    int clock() const { return clock_; }
    bool sleepingHours() const {
        const int hour = clock_ >= 0 ? clock_ / 60 : hour_ % 24;
        return hour >= kBedHour || hour < kWakeHour;
    }
    Want want(int id) const;
    // Only this is worth walking out on company: bedtime or real starvation.
    static constexpr int kStarving = 90;
    bool urgent(int id) const;

    // The map calls this when two characters are next to each other.
    bool chat(int a, int b);
    // Autonomous shop meals do not come from the player's pantry.
    bool feed(int id, int food);
    bool serve(int id, int food);
    bool giftFood(int id, int food); // transfer; no meal or XP until eaten
    bool eatGift(int id);
    bool give(int id, int gift);
    bool wear(int id, int outfit);
    int reaction(int id, int food) const; // only reveals dishes already served
    std::array<int,3> favorites(int id) const;
    std::array<int,3> closest(int id) const;
    int portions(int food) const { return pantry_.at(food); }
    int presents(int gift) const { return gifts_.at(gift); }
    void saveItems(Writer& out) const;
    bool loadItems(Reader& in, int version);
    bool solveWorry(int id);
    bool reconcile(int a, int b);
    bool travel(int id);

    // Food id on success, -1 for invalid input/full book, -2 for a duplicate.
    // A recipe is its name plus an unordered pair of base foods.
    static constexpr int kDuplicateRecipe = -2;
    int invent(const std::string& name, int first, int second);
    const std::vector<Recipe>& recipes() const { return recipes_; }

    // Big moments wait for the player.
    bool confessionPending(int a, int b) const;
    bool answerConfession(int a, int b, bool encourage);
    bool breakupPending(int a, int b) const;
    bool answerBreakup(int a, int b, bool saveCouple);

    void passHour();
    void catchUp(int hours); // time away, capped at kMaxOfflineHours

    int hour() const { return hour_; }
    int takeXp(); // XP earned since the last call
    std::vector<Event> takeNews();

    void save(Writer& out) const;
    bool load(Reader& in);

private:
    int discover(Character& c, int food);
    friend class Game;
    friend struct GameTestAccess;
    void limitOfflineXp(int hours, int before);
    struct Link {
        int friendship = 0;
        int romance = 0;
        bool confessing = false;
    };
    struct Pair {
        bool met = false;
        bool fighting = false;
        bool couple = false;
        bool breakup = false;
        bool paidBest = false;
        bool paidCouple = false;
        int chatsToday = 0;
    };

    bool valid(int a, int b) const;
    bool valid(int id) const { return id >= 0 && id < size(); }
    Link& link(int from, int to) { return links_[from * kMaxCharacters + to]; }
    const Link& link(int from, int to) const { return links_[from * kMaxCharacters + to]; }
    Pair& pair(int a, int b);
    const Pair& pair(int a, int b) const;
    bool attracted(int from, int to) const;
    int random(int n); // 0 .. n-1
    void news(EventType type, int a, int b = -1);
    void checkMilestones(int a, int b);

    std::vector<Character> people_;
    std::array<Link, kMaxCharacters * kMaxCharacters> links_{};
    std::array<Pair, kMaxCharacters * kMaxCharacters> pairs_{};
    std::vector<Event> news_;
    std::vector<Recipe> recipes_;
    std::array<int, kFoodCount + kMaxRecipes> pantry_{};
    std::array<int, kGifts> gifts_{};
    void stock(bool initial);
    // The host sets the local day before creating/loading. Never persist the clock.
    int clock_ = -1; // never saved; without it the island hour decides
    int today_ = 20000101; // deterministic baseline for clockless clients
    int fromAge(int years) const { return (today_ / 10000 - years) * 10000 + 101; }
    std::uint32_t rng_;
    int hour_ = 8; // a new island starts in the morning
    int xp_ = 0;
};

} // namespace isla
