#pragma once

#include <cstdint>
#include <string>

namespace transportpark {

/// Non-negative amount in kopecks. Arithmetic throws on overflow.
class Money final {
public:
    explicit Money(std::int64_t kopecks = 0);
    [[nodiscard]] std::int64_t kopecks() const noexcept { return kopecks_; }
    [[nodiscard]] std::string to_string() const;
    /// Round a non-negative quantity times this price to nearest kopeck, half up.
    [[nodiscard]] Money scaled(double quantity) const;
    friend Money operator+(Money lhs, Money rhs);
    friend bool operator==(Money lhs, Money rhs) noexcept { return lhs.kopecks_ == rhs.kopecks_; }
private:
    std::int64_t kopecks_;
};

} // namespace transportpark
