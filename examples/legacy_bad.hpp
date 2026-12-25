#pragma once

#include <string>

// Deliberately bad teaching example. Do not use in production or core.
namespace legacy_bad {
inline double cost_rubles(const std::string& type, double km, unsigned passengers, double cargo_kg) {
    if (type == "car") {
        return km / 100.0 * 8.0 * (1.0 + 0.03 * passengers + 0.10 * cargo_kg / 100.0) * 65.0 + km * 12.0;
    } else if (type == "truck") {
        return km / 100.0 * 22.0 * (1.0 + 0.40 * cargo_kg / 5000.0) * 70.0 + km * 25.0;
    } else if (type == "bus") {
        return km / 100.0 * 30.0 * (1.0 + 0.25 * passengers / 40.0) * 70.0 + km * 30.0;
    } else if (type == "electric") {
        return km / 100.0 * 17.0 * (1.0 + 0.03 * passengers + 0.10 * cargo_kg / 100.0) * 9.0 + km * 10.0;
    }
    return 0.0;
}
} // namespace legacy_bad
