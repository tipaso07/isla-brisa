#pragma once
#include <string>
#include <vector>

#include "isla/town.hpp"

namespace isla {

// A text code that carries characters between the web and the device.
std::string encodeProfiles(const std::vector<Profile>& profiles);
// False (and `out` untouched) if the code is mistyped or incomplete.
bool decodeProfiles(const std::string& code, std::vector<Profile>& out);

} // namespace isla
