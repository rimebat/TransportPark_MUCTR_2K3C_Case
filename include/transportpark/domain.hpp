#pragma once

#include "transportpark/powertrain.hpp"
#include <cstddef>
#include <set>
#include <string>
#include <string_view>

namespace transportpark {

// Educational fleet permissions, not a complete legal licensing model.
enum class LicenseCategory { B, C, D };

struct Load {
    std::size_t passengers = 0; // Driver is excluded.
    double cargo_kg = 0.0;
    void validate() const;
};

class Route final {
public:
    Route(std::string id, std::string origin, std::string destination, double distance_km);
    [[nodiscard]] const std::string& id() const noexcept { return id_; }
    [[nodiscard]] const std::string& origin() const noexcept { return origin_; }
    [[nodiscard]] const std::string& destination() const noexcept { return destination_; }
    [[nodiscard]] double distance_km() const noexcept { return distance_km_; }
private:
    std::string id_;
    std::string origin_;
    std::string destination_;
    double distance_km_;
};

class Driver final {
public:
    Driver(std::string id, std::string name, std::set<LicenseCategory> categories);
    [[nodiscard]] const std::string& id() const noexcept { return id_; }
    [[nodiscard]] const std::string& name() const noexcept { return name_; }
    [[nodiscard]] bool can_drive(LicenseCategory category) const noexcept;
private:
    std::string id_;
    std::string name_;
    std::set<LicenseCategory> categories_;
};

struct Quote {
    EnergyEstimate energy;
    Money service_cost;
    Money total;
    double load_factor = 1.0;
    Money service_per_km{};
};

enum class TripStatus { Planned, InProgress, Completed, Cancelled };
[[nodiscard]] std::string_view to_string(TripStatus status) noexcept;

/// Immutable booking data and price snapshot. Only Fleet may change status.
class Trip final {
public:
    [[nodiscard]] const std::string& id() const noexcept { return id_; }
    [[nodiscard]] const std::string& vehicle_id() const noexcept { return vehicle_id_; }
    [[nodiscard]] const std::string& driver_id() const noexcept { return driver_id_; }
    [[nodiscard]] const Route& route() const noexcept { return route_; }
    [[nodiscard]] const Load& load() const noexcept { return load_; }
    [[nodiscard]] const Quote& quote() const noexcept { return quote_; }
    [[nodiscard]] TripStatus status() const noexcept { return status_; }
private:
    friend class Fleet;
    Trip(std::string id, std::string vehicle_id, std::string driver_id, Route route, Load load, Quote quote);
    void start();
    void complete();
    void cancel();
    std::string id_;
    std::string vehicle_id_;
    std::string driver_id_;
    Route route_;
    Load load_;
    Quote quote_;
    TripStatus status_ = TripStatus::Planned;
};

} // namespace transportpark
