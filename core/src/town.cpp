#include "isla/town.hpp"

#include <algorithm>

namespace isla {
namespace {

constexpr int kChatXp = 5;
constexpr int kMealXp = 5;
constexpr int kWorryXp = 15;
constexpr int kMilestoneXp = 50;

int clamp(int v, int low, int high) { return std::max(low, std::min(v, high)); }

bool sameRecipe(const Recipe& r, const std::string& name, int first, int second) {
    return r.name == name && ((r.first == first && r.second == second) ||
                             (r.first == second && r.second == first));
}

bool validSlider(int v) { return v >= 1 && v <= 8; }

} // namespace

Group groupOf(const Personality& p) {
    const bool social = p.talk + p.expression >= 9;
    const bool driven = p.energy + p.decision >= 9;
    if (driven) return social ? Group::Spark : Group::Leader;
    return social ? Group::Calm : Group::Dreamer;
}

// Civil dates use YYYYMMDD, independent of the accelerated simulation clock.
bool validDate(int date) {
    if (date < 10000101 || date > 99991231) return false;
    const int y = date / 10000, m = date / 100 % 100, d = date % 100;
    const bool leap = y % 4 == 0 && (y % 100 != 0 || y % 400 == 0);
    constexpr int days[] = {0,31,28,31,30,31,30,31,31,30,31,30,31};
    return m >= 1 && m <= 12 && d >= 1 && d <= days[m] + (m == 2 && leap);
}

// A Feb 29 resident turns a year older on March 1 in non-leap years.
int ageOn(int birth, int today) {
    if (!validDate(birth) || !validDate(today) || birth > today) return -1;
    return today / 10000 - birth / 10000 - (today % 10000 < birth % 10000);
}

bool Town::setToday(int date) {
    if (!validDate(date)) return false;
    today_ = date;
    return true;
}

bool validFace(Appearance face) {
    return face.skin >= 0 && face.skin < kSkins && face.eyes >= 0 && face.eyes < kEyes &&
           face.hair >= 0 && face.hair < kHairstyles && face.color >= 0 && face.color < hairColors(face.hair);
}

Town::Town(std::uint32_t seed) : rng_(seed ? seed : 1) { people_.reserve(kMaxCharacters); stock(true); }

int Town::random(int n) {
    // xorshift32: same seed, same story, on the board and on the web.
    rng_ ^= rng_ << 13;
    rng_ ^= rng_ >> 17;
    rng_ ^= rng_ << 5;
    return static_cast<int>(rng_ % static_cast<std::uint32_t>(n));
}

int Town::add(const Profile& profile) {
    const Personality& p = profile.personality;
    const int birth = profile.birthDate ? profile.birthDate : fromAge(20);
    const int years = ageOn(birth, today_);
    if (years < 0 || years > 120 || size() >= kMaxCharacters || profile.name.empty() || !validSlider(p.energy) ||
        !validSlider(p.talk) || !validSlider(p.expression) || !validSlider(p.decision) || profile.look < 0 ||
        profile.look >= kLooks) {
        return -1;
    }
    Character c;
    c.profile = profile;
    c.profile.birthDate = birth;
    c.face = preset(profile.look);
    people_.push_back(c);
    return size() - 1;
}

bool Town::edit(int id, const std::string& name, int look) {
    if (!valid(id) || name.empty() || name.size() > 48 || look < 0 || look >= kLooks) return false;
    people_[id].profile.name = name;
    if (people_[id].profile.look != look) people_[id].face = preset(look);
    people_[id].profile.look = look;
    return true;
}

bool Town::editProfile(int id, const Profile& profile, Appearance face) {
    const int years = ageOn(profile.birthDate, today_);
    const auto& p = profile.personality;
    if (!valid(id) || profile.name.empty() || profile.name.size() > 48 ||
        profile.name.find_first_not_of(" \t\r\n") == std::string::npos ||
        !validSlider(p.energy) || !validSlider(p.talk) || !validSlider(p.expression) ||
        !validSlider(p.decision) || static_cast<int>(profile.gender) > 2 || profile.openTo > 7 ||
        years < 0 || years > 120 || !validFace(face)) return false;

    // Never recreate an islander or overwrite a link, an outfit or a discovery.
    Character& c = people_[id];
    c.profile.name = profile.name;
    c.profile.personality = p;
    c.profile.gender = profile.gender;
    c.profile.openTo = profile.openTo;
    c.profile.birthDate = profile.birthDate;
    c.face = face;
    return true;
}

bool Town::valid(int a, int b) const { return valid(a) && valid(b) && a != b; }

Town::Pair& Town::pair(int a, int b) {
    return pairs_[std::min(a, b) * kMaxCharacters + std::max(a, b)];
}
const Town::Pair& Town::pair(int a, int b) const {
    return pairs_[std::min(a, b) * kMaxCharacters + std::max(a, b)];
}

int Town::friendship(int a, int b) const { return valid(a, b) ? link(a, b).friendship : 0; }
int Town::romance(int a, int b) const { return valid(a, b) ? link(a, b).romance : 0; }
bool Town::fighting(int a, int b) const { return valid(a, b) && pair(a, b).fighting; }

int Town::partner(int id) const {
    for (int other = 0; other < size(); ++other) {
        if (valid(id, other) && pair(id, other).couple) return other;
    }
    return -1;
}

Bond Town::bond(int a, int b) const {
    if (!valid(a, b) || !pair(a, b).met) return Bond::Strangers;
    if (pair(a, b).couple) return Bond::Couple;
    const int low = std::min(link(a, b).friendship, link(b, a).friendship);
    if (low <= -30) return Bond::Enemies;
    if (low >= 70) return Bond::BestFriends;
    if (low >= 30) return Bond::Friends;
    return Bond::Acquaintances;
}

Want Town::want(int id) const {
    if (!valid(id)) return Want::Wander;
    const Character& c = people_[id];
    if (sleepingHours()) return Want::Rest;
    if (c.hunger >= 60 && c.mealsToday < kMealsPerDay) return Want::Eat;
    return c.happiness < 40 ? Want::Company : Want::Wander;
}

bool Town::urgent(int id) const {
    return valid(id) && (sleepingHours() || people_[id].hunger >= kStarving);
}

bool Town::attracted(int from, int to) const {
    return (people_[from].profile.openTo & bit(people_[to].profile.gender)) != 0;
}

void Town::news(EventType type, int a, int b) { news_.push_back({type, a, b, hour_}); }

void Town::checkMilestones(int a, int b) {
    Pair& p = pair(a, b);
    if (!p.paidBest && bond(a, b) == Bond::BestFriends) {
        p.paidBest = true;
        xp_ += kMilestoneXp;
        news(EventType::BestFriends, a, b);
    }
    if (p.couple && !p.breakup &&
        std::min(link(a, b).friendship, link(b, a).friendship) <= 0) {
        p.breakup = true;
        news(EventType::BreakupRisk, a, b);
    }
}

bool Town::chat(int a, int b) {
    if (!valid(a, b) || people_[a].away || people_[b].away) return false;
    Pair& p = pair(a, b);
    if (p.fighting || p.chatsToday >= kChatsPerDay) return false;
    ++p.chatsToday;
    if (!p.met) {
        p.met = true;
        news(EventType::Met, a, b);
    }
    const bool alike = groupOf(people_[a].profile.personality) ==
                       groupOf(people_[b].profile.personality);
    xp_ += kChatXp;

    if (random(100) < (alike ? 5 : 12)) {
        link(a, b).friendship = clamp(link(a, b).friendship - 15, -100, 100);
        link(b, a).friendship = clamp(link(b, a).friendship - 15, -100, 100);
        p.fighting = true;
        news(EventType::Fight, a, b);
        checkMilestones(a, b);
        return true;
    }

    for (const auto& side : {std::array<int, 2>{a, b}, std::array<int, 2>{b, a}}) {
        const int from = side[0];
        const int to = side[1];
        Link& l = link(from, to);
        l.friendship = clamp(l.friendship + (alike ? 8 : 5) + random(4), -100, 100);
        people_[from].happiness = clamp(people_[from].happiness + 3, 0, 100);

        const bool single = partner(from) < 0 && partner(to) < 0;
        if (single && l.friendship >= 30 && attracted(from, to) && attracted(to, from)) {
            l.romance = clamp(l.romance + random(10), 0, 100);
            if (!l.confessing && !link(to, from).confessing && l.romance >= 50 &&
                l.friendship >= 40) {
                l.confessing = true;
                news(EventType::Confession, from, to);
            }
        }
    }
    checkMilestones(a, b);
    return true;
}

// A daily delivery is a floor, not a stack of supplies earned by reloading.
void Town::stock(bool initial) {
    if (initial) {
        pantry_.fill(0);
        gifts_.fill(0);
    }
    for (int i = 0; i < kFoodCount; ++i)
        pantry_[i] = std::max(pantry_[i], initial ? 2 : 1);
    for (int i = 0; i < static_cast<int>(recipes_.size()); ++i)
        pantry_[kFoodCount + i] = std::max(1, pantry_[kFoodCount + i]);
    for (int i = 0; i < kGifts; ++i)
        gifts_[i] = std::max(gifts_[i], initial ? 2 : 1);
}

bool Town::serve(int id, int food) {
    if (food < 0 || food >= kFoodCount + static_cast<int>(recipes_.size()) || pantry_[food] == 0)
        return false;
    if (!feed(id, food)) return false;
    --pantry_[food];
    return true;
}

bool Town::giftFood(int id, int food) {
    if (!valid(id) || people_[id].away || food < 0 ||
        food >= kFoodCount + static_cast<int>(recipes_.size()) || !pantry_[food]) return false;
    for (int& slot : people_[id].snacks) {
        if (slot != -1) continue;
        slot = food;
        --pantry_[food];
        return true;
    }
    return false;
}

bool Town::eatGift(int id) {
    if (!valid(id)) return false;
    auto& box = people_[id].snacks;
    if (box[0] < 0 || !feed(id, box[0])) return false;
    for (int n = 1; n < kSnackSlots; ++n) box[n-1] = box[n];
    box.back() = -1;
    return true;
}

bool Town::give(int id, int gift) {
    if (!valid(id) || gift < 0 || gift >= kGifts || !gifts_[gift] || people_[id].away) return false;
    Character& c = people_[id];
    if (gift < kOutfits - 1) {
        const int bit = 1 << (gift + 1);
        if (c.wardrobe & bit) return false;
        c.wardrobe |= bit;
    } else {
        if (c.happiness == 100) return false;
        c.happiness = clamp(c.happiness + (gift == kOutfits - 1 ? 8 : 12), 0, 100);
    }
    --gifts_[gift];
    return true;
}

bool Town::wear(int id, int outfit) {
    if (!valid(id) || outfit < 0 || outfit >= kOutfits || people_[id].away) return false;
    Character& c = people_[id];
    if (!(c.wardrobe & (1 << outfit))) return false;
    c.outfit = outfit;
    return true;
}

int Town::discover(Character& c, int food) {
    if (c.tasted & (1 << food)) return c.taste[food];

    // Draw a guaranteed favourite lazily, without choosing its ID in advance.
    // Every remaining base dish has an equal chance until the favourite is found.
    int left = kFoodCount;
    bool favorite = false;
    for (int i = 0; i < kFoodCount; ++i) {
        if (!(c.tasted & (1 << i))) continue;
        --left;
        favorite |= c.taste[i] == 2;
    }
    int score;
    if (food < kFoodCount && !favorite && random(left) == 0) {
        score = 2;
    } else if (food < kFoodCount) {
        // Scale the remaining draws to preserve 10% hates and 20% dislikes.
        constexpr int range = 10 * (kFoodCount - 1);
        const int roll = random(range);
        score = roll < kFoodCount ? -2 : roll < 3*kFoodCount ? -1 :
                roll < (range + 3*kFoodCount)/2 ? 0 : 1;
    } else {
        // A cooked dish has its own verdict, unrelated to either ingredient.
        const int roll = random(100);
        score = roll < 10 ? -2 : roll < 30 ? -1 : roll < 60 ? 0 : roll < 90 ? 1 : 2;
    }
    c.tasted |= 1 << food;
    return c.taste[food] = score;
}

int Town::reaction(int id, int food) const {
    if (!valid(id) || food < 0 || food >= kFoodCount + static_cast<int>(recipes_.size())) return 0;
    const auto& c = people_[id];
    return c.tasted & (1 << food) ? c.taste[food] : 0;
}

// Higher scores first. Stable ties keep catalogue order (or character ID).
namespace {
template<class Score>
std::array<int,3> topThree(int count, Score score) {
    std::array<int,3> best{{-1,-1,-1}};
    for (int i = 0; i < count; ++i) {
        int candidate = i;
        for (int& slot : best) {
            if (slot < 0 || score(candidate) > score(slot)) std::swap(slot, candidate);
            if (candidate < 0) break;
        }
    }
    return best;
}
}

std::array<int,3> Town::favorites(int id) const {
    auto best = topThree(kFoodCount + static_cast<int>(recipes_.size()),
                         [&](int food) { return reaction(id, food); });
    for (int& food : best) if (reaction(id, food) <= 0) food = -1;
    return best;
}

std::array<int,3> Town::closest(int id) const {
    // The relationship is seen from this character, not the island's average.
    const auto score = [&](int other) {
        return bond(id, other) == Bond::Strangers ? -101 : friendship(id, other);
    };
    auto best = topThree(size(), score);
    for (int& other : best) if (other >= 0 && score(other) == -101) other = -1;
    return best;
}

bool Town::feed(int id, int food) {
    const int foods = kFoodCount + static_cast<int>(recipes_.size());
    if (!valid(id) || food < 0 || food >= foods) return false;
    Character& c = people_[id];
    if (c.away || c.mealsToday >= kMealsPerDay) return false;
    ++c.mealsToday;
    const int taste = discover(c, food);
    c.hunger = clamp(c.hunger - 35, 0, 100);
    c.happiness = clamp(c.happiness + 8 * taste, 0, 100);
    xp_ += kMealXp;
    return true;
}

bool Town::solveWorry(int id) {
    if (!valid(id) || !people_[id].worried || people_[id].away) return false;
    people_[id].worried = false;
    people_[id].happiness = clamp(people_[id].happiness + 15, 0, 100);
    xp_ += kWorryXp;
    return true;
}

bool Town::reconcile(int a, int b) {
    if (!valid(a, b) || !pair(a, b).fighting) return false;
    pair(a, b).fighting = false;
    link(a, b).friendship = clamp(link(a, b).friendship + 8, -100, 100);
    link(b, a).friendship = clamp(link(b, a).friendship + 8, -100, 100);
    news(EventType::MadeUp, a, b);
    return true;
}

bool Town::travel(int id) {
    if (!valid(id) || people_[id].away || people_[id].travelled) return false;
    Character& c = people_[id];
    c.travelled = true;
    c.away = 4 + random(5);
    news(EventType::Departed, id);
    return true;
}

int Town::invent(const std::string& name, int first, int second) {
    if (name.empty() || name.size() > 20 ||
        first < 0 || first >= kFoodCount || second < 0 || second >= kFoodCount || first == second) {
        return -1;
    }
    for (const Recipe& r : recipes_) {
        if (sameRecipe(r, name, first, second)) return kDuplicateRecipe;
    }
    if (static_cast<int>(recipes_.size()) >= kMaxRecipes) return -1;
    pantry_[kFoodCount + recipes_.size()] = 1;
    recipes_.push_back({name, first, second});
    return kFoodCount + static_cast<int>(recipes_.size()) - 1;
}

bool Town::confessionPending(int a, int b) const { return valid(a, b) && link(a, b).confessing; }

bool Town::answerConfession(int a, int b, bool encourage) {
    if (!confessionPending(a, b)) return false;
    link(a, b).confessing = false;
    if (!encourage) {
        link(a, b).romance /= 2;
        return true;
    }
    const bool accepted = link(b, a).romance >= 30 && partner(a) < 0 && partner(b) < 0 &&
                          !pair(a, b).fighting;
    if (!accepted) {
        link(a, b).romance /= 2;
        people_[a].happiness = clamp(people_[a].happiness - 20, 0, 100);
        news(EventType::Rejected, a, b);
        return true;
    }
    Pair& p = pair(a, b);
    p.couple = true;
    // Any other pending confession involving either of them is dropped.
    for (int other = 0; other < size(); ++other) {
        link(a, other).confessing = link(other, a).confessing = false;
        link(b, other).confessing = link(other, b).confessing = false;
    }
    if (!p.paidCouple) {
        p.paidCouple = true;
        xp_ += kMilestoneXp;
    }
    news(EventType::Couple, a, b);
    return true;
}

bool Town::breakupPending(int a, int b) const { return valid(a, b) && pair(a, b).breakup; }

bool Town::answerBreakup(int a, int b, bool saveCouple) {
    if (!breakupPending(a, b)) return false;
    Pair& p = pair(a, b);
    p.breakup = false;
    if (saveCouple) {
        p.fighting = false;
        link(a, b).friendship = std::max(link(a, b).friendship, 20);
        link(b, a).friendship = std::max(link(b, a).friendship, 20);
        news(EventType::MadeUp, a, b);
    } else {
        p.couple = false;
        link(a, b).romance = link(b, a).romance = 0;
        news(EventType::Breakup, a, b);
    }
    return true;
}

void Town::passHour() {
    ++hour_;
    const bool newDay = hour_ % 24 == 0;
    if (newDay) stock(false);
    for (int i = 0; i < size(); ++i) {
        Character& c = people_[i];
        if (newDay) {
            c.mealsToday = 0;
            c.travelled = false;
        }
        if (c.away) { // fed and carefree while travelling
            if (--c.away == 0) {
                c.happiness = clamp(c.happiness + 15, 0, 100);
                c.hunger = 20;
                xp_ += kTripXp;
                news(EventType::Returned, i);
            }
            continue;
        }
        c.hunger = clamp(c.hunger + 4, 0, 100);
        if (c.hunger >= 60 && c.snacks[0] >= 0) eatGift(i);
        if (c.hunger >= 80) c.happiness = clamp(c.happiness - 1, 0, 100);
        if (!c.worried && random(100) < 3) {
            c.worried = true;
            news(EventType::Worry, i);
        }
    }
    if (!newDay) return;
    for (int a = 0; a < size(); ++a) {
        for (int b = a + 1; b < size(); ++b) {
            Pair& p = pair(a, b);
            p.chatsToday = 0;
            if (p.fighting) { // unresolved fights keep hurting
                link(a, b).friendship = clamp(link(a, b).friendship - 5, -100, 100);
                link(b, a).friendship = clamp(link(b, a).friendship - 5, -100, 100);
                checkMilestones(a, b);
            }
        }
    }
}

void Town::catchUp(int hours) {
    const int xpBefore = xp_;
    for (int h = 0; h < clamp(hours, 0, kMaxOfflineHours); ++h) {
        passHour();
        if (size() > 1 && random(100) < 25) {
            const int a = random(size());
            chat(a, (a + 1 + random(size() - 1)) % size());
        }
    }
    limitOfflineXp(hours, xpBefore);
}

void Town::limitOfflineXp(int hours, int xpBefore) {
    // Chats while away earn nothing; milestones and finished trips still count.
    int milestones = 0;
    int trips = 0;
    for (const Event& e : news_) {
        if (e.type == EventType::BestFriends && e.hour > hour_ - clamp(hours, 0, kMaxOfflineHours)) {
            ++milestones;
        }
        if (e.type == EventType::Returned && e.hour > hour_ - clamp(hours, 0, kMaxOfflineHours)) {
            ++trips;
        }
    }
    xp_ = xpBefore + milestones * kMilestoneXp + trips * kTripXp;
}

int Town::takeXp() {
    const int xp = xp_;
    xp_ = 0;
    return xp;
}

std::vector<Event> Town::takeNews() {
    std::vector<Event> out;
    out.swap(news_);
    return out;
}

// Append the new fields after all v6 data so earlier saves remain readable.
void Town::saveItems(Writer& out) const {
    for (int i = 0; i < kFoodCount + static_cast<int>(recipes_.size()); ++i) out.put(pantry_[i]);
    for (int n : gifts_) out.put(n);
    for (const auto& c : people_) {
        out.put(c.wardrobe);
        out.put(c.outfit);
    }
    for (const auto& c : people_) out.put(c.tasted);
    out.put(8); // v8 terminator
    for (const auto& c : people_) {
        out.put(c.profile.birthDate);
        for (int part : {c.face.skin, c.face.eyes, c.face.hair, c.face.color}) out.put(part);
        for (int food : c.snacks) out.put(food);
    }
    out.put(10); // end of v10
    for (const auto& c : people_)
        for (int i = 0; i < static_cast<int>(recipes_.size()); ++i)
            out.put(c.taste[kFoodCount + i]);
}

bool Town::loadItems(Reader& in, int version) {
    stock(true);
    for (auto& c : people_) c.tasted = 0;
    if (version == 6) {
        for (auto& c : people_) c.taste.fill(0);
        return in.ok();
    }
    for (int i = 0; i < kFoodCount + static_cast<int>(recipes_.size()); ++i)
        pantry_[i] = static_cast<int>(in.get(0, 2));
    for (int& n : gifts_) n = static_cast<int>(in.get(0, 2));
    for (auto& c : people_) {
        c.wardrobe = static_cast<int>(in.get(1, (1 << kOutfits) - 1));
        c.outfit = static_cast<int>(in.get(0, kOutfits - 1));
        if (!(c.wardrobe & 1) || !(c.wardrobe & (1 << c.outfit))) return false;
    }
    if (version >= 8) {
        const int count = kFoodCount + static_cast<int>(recipes_.size());
        for (auto& c : people_) c.tasted = static_cast<int>(in.get(0, (1 << count) - 1));
        if (in.get(8, 8) != 8) return false;
    }
    if (version >= 9) {
        const int last = kFoodCount + static_cast<int>(recipes_.size()) - 1;
        for (auto& c : people_) {
            if (version == 9) c.profile.birthDate = fromAge(static_cast<int>(in.get(1, 120)));
            else c.profile.birthDate = static_cast<int>(in.get(10000101, 99991231));
            if (!validDate(c.profile.birthDate)) return false;
            c.face.skin = static_cast<int>(in.get(0, kSkins-1));
            c.face.eyes = static_cast<int>(in.get(0, kEyes-1));
            c.face.hair = static_cast<int>(in.get(0, kHairstyles-1));
            c.face.color = static_cast<int>(in.get(0, hairColors(c.face.hair)-1));
            bool empty = false;
            for (int& food : c.snacks) {
                food = static_cast<int>(in.get(-1, last));
                if (empty && food >= 0) return false;
                empty = food < 0;
            }
        }
        const int marker = version == 9 ? 9 : 10;
        if (in.get(marker, marker) != marker) return false;
    }
    for (auto& c : people_) {
        for (int i = 0; i < static_cast<int>(recipes_.size()); ++i) {
            const Recipe& r = recipes_[i];
            // Preserve only results already discovered in older saves, before
            // discarding the old hidden ingredient values.
            c.taste[kFoodCount + i] = version >= 11 ? static_cast<int>(in.get(-2, 2)) :
                clamp(c.taste[r.first] + c.taste[r.second], -2, 2);
        }
        for (int f = 0; f < kFoodCount + static_cast<int>(recipes_.size()); ++f)
            if (!(c.tasted & (1 << f))) c.taste[f] = 0;
    }
    return in.ok();
}

} // namespace isla

namespace isla {

void Town::save(Writer& out) const {
    out.put(static_cast<long long>(rng_));
    out.put(hour_);
    out.put(xp_);
    out.put(size());
    for (const Character& c : people_) {
        const Profile& p = c.profile;
        out.text(p.name);
        for (const int v : {p.personality.energy, p.personality.talk, p.personality.expression,
                            p.personality.decision, static_cast<int>(p.gender),
                            static_cast<int>(p.openTo), c.hunger, c.happiness,
                            static_cast<int>(c.worried), c.mealsToday, c.away,
                            static_cast<int>(c.travelled), p.look}) {
            out.put(v);
        }
        for (int f = 0; f < kFoodCount; ++f) out.put(c.taste[f]);
    }
    out.put(static_cast<long long>(recipes_.size()));
    for (const Recipe& r : recipes_) {
        out.text(r.name);
        out.put(r.first);
        out.put(r.second);
    }
    for (int a = 0; a < size(); ++a) {
        for (int b = 0; b < size(); ++b) {
            out.put(link(a, b).friendship);
            out.put(link(a, b).romance);
            out.put(link(a, b).confessing);
            if (b <= a) continue;
            const Pair& p = pair(a, b);
            for (const int v : {int(p.met), int(p.fighting), int(p.couple), int(p.breakup),
                                int(p.paidBest), int(p.paidCouple), p.chatsToday}) {
                out.put(v);
            }
        }
    }
}

bool Town::load(Reader& in) {
    rng_ = static_cast<std::uint32_t>(in.get(1, 4294967295LL));
    hour_ = in.get(0, 100000000);
    xp_ = in.get(0, 1000000);
    const int count = in.get(0, kMaxCharacters);
    people_.clear();
    links_ = {};
    pairs_ = {};
    news_.clear();
    for (int i = 0; i < count && in.ok(); ++i) {
        Character c;
        Profile& p = c.profile;
        p.name = in.text();
        p.personality.energy = in.get(1, 8);
        p.personality.talk = in.get(1, 8);
        p.personality.expression = in.get(1, 8);
        p.personality.decision = in.get(1, 8);
        p.gender = static_cast<Gender>(in.get(0, 2));
        p.openTo = static_cast<std::uint8_t>(in.get(0, 7));
        c.hunger = in.get(0, 100);
        c.happiness = in.get(0, 100);
        c.worried = in.get(0, 1) == 1;
        c.mealsToday = in.get(0, kMealsPerDay);
        c.away = in.get(0, 8);
        c.travelled = in.get(0, 1) == 1;
        p.look = in.get(0, kLooks - 1);
        c.face = preset(p.look);
        c.profile.birthDate = fromAge(20); // v6–8 had no birthday
        for (int f = 0; f < kFoodCount; ++f) c.taste[f] = in.get(-2, 2);
        people_.push_back(c);
    }
    recipes_.clear();
    const int dishes = in.get(0, kMaxRecipes);
    for (int i = 0; i < dishes && in.ok(); ++i) {
        Recipe r;
        r.name = in.text();
        r.first = in.get(0, kFoodCount - 1);
        r.second = in.get(0, kFoodCount - 1);
        // Earlier v6 saves may contain duplicate dishes; they had no tasting history.
        if (std::none_of(recipes_.begin(), recipes_.end(), [&](const Recipe& old) {
                return sameRecipe(old, r.name, r.first, r.second);
            })) {
            recipes_.push_back(r);
        }
    }
    for (int a = 0; a < size() && in.ok(); ++a) {
        for (int b = 0; b < size(); ++b) {
            link(a, b).friendship = in.get(-100, 100);
            link(a, b).romance = in.get(0, 100);
            link(a, b).confessing = in.get(0, 1) == 1;
            if (b <= a) continue;
            Pair& p = pair(a, b);
            p.met = in.get(0, 1) == 1;
            p.fighting = in.get(0, 1) == 1;
            p.couple = in.get(0, 1) == 1;
            p.breakup = in.get(0, 1) == 1;
            p.paidBest = in.get(0, 1) == 1;
            p.paidCouple = in.get(0, 1) == 1;
            p.chatsToday = in.get(0, kChatsPerDay);
        }
    }
    return in.ok();
}

} // namespace isla
