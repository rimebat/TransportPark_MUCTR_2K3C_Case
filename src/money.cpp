#include "transportpark/money.hpp"
#include <cmath>
#include <iomanip>
#include <limits>
#include <sstream>
#include <stdexcept>

namespace transportpark {

Money::Money(std::int64_t kopecks) : kopecks_(kopecks) {
    if (kopecks < 0) throw std::invalid_argument("Money must be non-negative");
}

std::string Money::to_string() const {
    std::ostringstream out;
    out << kopecks_ / 100 << '.' << std::setfill('0') << std::setw(2) << kopecks_ % 100;
    return out.str();
}

Money Money::scaled(double quantity) const {
    if (!std::isfinite(quantity) || quantity < 0.0)
        throw std::invalid_argument("Quantity must be finite and non-negative");
    if (quantity == 0.0 || kopecks_ == 0) return Money{0};
    if (quantity == 1.0) return *this;
    const long double rounded = std::round(static_cast<long double>(kopecks_) * quantity);
    // Exclusive 2^63 bound stays safe even where long double == double.
    if (!std::isfinite(rounded) || rounded >= std::ldexp(1.0L, 63))
        throw std::overflow_error("Money multiplication overflow");
    return Money{static_cast<std::int64_t>(rounded)};
}

Money operator+(Money lhs, Money rhs) {
    if (rhs.kopecks_ > std::numeric_limits<std::int64_t>::max() - lhs.kopecks_)
        throw std::overflow_error("Money addition overflow");
    return Money{lhs.kopecks_ + rhs.kopecks_};
}

} // namespace transportpark
