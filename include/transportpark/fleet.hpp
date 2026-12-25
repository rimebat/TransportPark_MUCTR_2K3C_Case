#pragma once

#include "transportpark/vehicle.hpp"
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace transportpark {

struct FleetReport {
    std::size_t vehicles = 0;
    std::size_t available_vehicles = 0;
    std::size_t drivers = 0;
    std::size_t routes = 0;
    std::size_t planned = 0;
    std::size_t in_progress = 0;
    std::size_t completed = 0;
    std::size_t cancelled = 0;
    Money completed_cost;
};

/// Single-threaded application service. Owns resources and protects reservations.
class Fleet final {
public:
    void add_vehicle(std::unique_ptr<Vehicle> vehicle);
    void add_driver(Driver driver);
    void add_route(Route route);
    /// Vehicle/driver with any trip history cannot be removed.
    void remove_vehicle(const std::string& id);
    void remove_driver(const std::string& id);
    /// Trips retain their own route value after registry removal.
    void remove_route(const std::string& id);
    [[nodiscard]] const Vehicle& vehicle(const std::string& id) const;
    [[nodiscard]] const Driver& driver(const std::string& id) const;
    [[nodiscard]] const Route& route(const std::string& id) const;
    [[nodiscard]] const Trip& trip(const std::string& id) const;
    [[nodiscard]] std::vector<std::reference_wrapper<const Vehicle>> vehicles() const;
    [[nodiscard]] std::vector<std::reference_wrapper<const Driver>> drivers() const;
    [[nodiscard]] std::vector<std::reference_wrapper<const Route>> routes() const;
    [[nodiscard]] std::vector<std::reference_wrapper<const Trip>> trips() const;
    [[nodiscard]] bool vehicle_available(const std::string& id) const;
    [[nodiscard]] bool driver_available(const std::string& id) const;
    [[nodiscard]] FleetReport report() const;
    const Trip& plan_trip(std::string id, const std::string& vehicle_id, const std::string& driver_id,
                          Route route, Load load);
    const Trip& plan_trip(std::string id, const std::string& vehicle_id, const std::string& driver_id,
                         const std::string& route_id, Load load);
    void start_trip(const std::string& id);
    void complete_trip(const std::string& id);
    void cancel_trip(const std::string& id);
private:
    std::map<std::string, std::unique_ptr<Vehicle>> vehicles_;
    std::map<std::string, Driver> drivers_;
    std::map<std::string, Route> routes_;
    std::map<std::string, Trip> trips_;
};

} // namespace transportpark
