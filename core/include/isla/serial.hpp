#pragma once
#include <cstdlib>
#include <string>

namespace isla {

// Tiny text format for save files: space separated numbers, "length:bytes" strings.
class Writer {
public:
    void put(long long value) { data += std::to_string(value) + ' '; }
    void text(const std::string& value) { data += std::to_string(value.size()) + ':' + value; }
    std::string data;
};

// Never reads out of range: any bad value marks the whole load as failed.
class Reader {
public:
    explicit Reader(const std::string& data) : data_(data) {}

    long long get(long long low, long long high) {
        const char* start = data_.c_str() + at_;
        char* end = nullptr;
        const long long value = std::strtoll(start, &end, 10);
        if (!ok_ || end == start || value < low || value > high) return fail(low);
        at_ += static_cast<std::size_t>(end - start);
        if (at_ < data_.size() && data_[at_] == ' ') ++at_;
        return value;
    }

    std::string text() {
        const std::size_t colon = data_.find(':', at_);
        if (!ok_ || colon == std::string::npos) return fail(0), std::string();
        const long size = std::strtol(data_.c_str() + at_, nullptr, 10);
        if (size < 0 || size > 64 || colon + 1 + size > data_.size()) return fail(0), std::string();
        at_ = colon + 1 + size;
        return data_.substr(colon + 1, size);
    }

    bool ok() const { return ok_; }
    bool done() const { return at_ == data_.size(); }

private:
    long long fail(long long fallback) {
        ok_ = false;
        return fallback;
    }
    const std::string& data_;
    std::size_t at_ = 0;
    bool ok_ = true;
};

} // namespace isla
