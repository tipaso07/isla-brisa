#include "isla/code.hpp"

#include <cstdint>

namespace isla {
namespace {

long long checksum(const std::string& s) { // FNV-1a, catches typos
    std::uint32_t h = 2166136261u;
    for (const char c : s) h = (h ^ static_cast<unsigned char>(c)) * 16777619u;
    return h;
}

const char kPrefix[] = "IB3:"; // IB2 profiles did not include dates.

} // namespace

std::string encodeProfiles(const std::vector<Profile>& profiles) {
    Writer body;
    body.put(static_cast<long long>(profiles.size()));
    for (const Profile& p : profiles) {
        body.text(p.name);
        for (const int v : {p.personality.energy, p.personality.talk, p.personality.expression,
                            p.personality.decision, static_cast<int>(p.gender),
                            static_cast<int>(p.openTo), p.look}) {
            body.put(v);
        }
        body.put(p.birthDate);
    }
    Writer head;
    head.put(checksum(body.data));
    return kPrefix + head.data + body.data;
}

bool decodeProfiles(const std::string& pasted, std::vector<Profile>& out) {
    // Copying often adds or drops blanks at the ends.
    const std::size_t first = pasted.find_first_not_of(" \n\r\t");
    if (first == std::string::npos) return false;
    const std::string code = pasted.substr(first, pasted.find_last_not_of(" \n\r\t") - first + 1) + " ";
    const bool legacy = code.rfind("IB2:", 0) == 0;
    if (!legacy && code.rfind(kPrefix, 0) != 0) return false;
    const std::string rest = code.substr(sizeof(kPrefix) - 1);
    Writer head;
    {
        Reader first(rest);
        head.put(first.get(0, 4294967295LL));
        if (!first.ok()) return false;
    }
    if (rest.rfind(head.data, 0) != 0) return false;
    const std::string body = rest.substr(head.data.size());
    Writer expected;
    expected.put(checksum(body));
    if (expected.data != head.data) return false;

    Reader in(body);
    const int count = static_cast<int>(in.get(1, kMaxCharacters));
    std::vector<Profile> profiles;
    for (int i = 0; i < count && in.ok(); ++i) {
        Profile p;
        p.name = in.text();
        p.personality.energy = static_cast<int>(in.get(1, 8));
        p.personality.talk = static_cast<int>(in.get(1, 8));
        p.personality.expression = static_cast<int>(in.get(1, 8));
        p.personality.decision = static_cast<int>(in.get(1, 8));
        p.gender = static_cast<Gender>(in.get(0, 2));
        p.openTo = static_cast<std::uint8_t>(in.get(0, 7));
        p.look = static_cast<int>(in.get(0, kLooks - 1));
        if (!legacy) p.birthDate = static_cast<int>(in.get(0, 99991231));
        if (p.name.empty() || (p.birthDate && !validDate(p.birthDate))) return false;
        profiles.push_back(p);
    }
    if (!in.ok() || !in.done()) return false;
    out = profiles;
    return true;
}

} // namespace isla
