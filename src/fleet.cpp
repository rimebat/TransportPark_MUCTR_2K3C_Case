#include "transportpark/fleet.hpp"
#include <algorithm>
#include <stdexcept>
#include <utility>

namespace transportpark {
namespace {
bool reserves_resources(const Trip& trip) noexcept {
    return trip.status() == TripStatus::Planned || trip.status() == TripStatus::InProgress;
}
} // namespace

void Fleet::add_vehicle(std::unique_ptr<Vehicle> vehicle) {
    if (!vehicle) throw std::invalid_argument("Cannot register null vehicle");
    const auto id = vehicle->id();
    if (vehicles_.find(id) != vehicles_.end()) throw DuplicateIdError("Duplicate vehicle ID: " + id);
    vehicles_.emplace(id, std::move(vehicle));
}
void Fleet::add_driver(Driver driver) {
    const auto id = driver.id();
    if (drivers_.find(id) != drivers_.end()) throw DuplicateIdError("Duplicate driver ID: " + id);
    drivers_.emplace(id, std::move(driver));
}
void Fleet::add_route(Route route) {
    const auto id = route.id();
    if (routes_.find(id) != routes_.end()) throw DuplicateIdError("Duplicate route ID: " + id);
    routes_.emplace(id, std::move(route));
}
const Vehicle& Fleet::vehicle(const std::string& id) const {
    const auto found = vehicles_.find(id);
    if (found == vehicles_.end()) throw VehicleNotFound("Vehicle not found: " + id);
    return *found->second;
}
const Driver& Fleet::driver(const std::string& id) const {
    const auto found = drivers_.find(id);
    if (found == drivers_.end()) throw DriverNotFound("Driver not found: " + id);
    return found->second;
}
const Route& Fleet::route(const std::string& id) const {
    const auto found = routes_.find(id);
    if (found == routes_.end()) throw RouteNotFound("Route not found: " + id);
    return found->second;
}
const Trip& Fleet::trip(const std::string& id) const {
    const auto found = trips_.find(id);
    if (found == trips_.end()) throw TripNotFound("Trip not found: " + id);
    return found->second;
}

void Fleet::remove_vehicle(const std::string& id) {
    (void)vehicle(id);
    if (std::any_of(trips_.begin(), trips_.end(), [&id](const auto& entry) { return entry.second.vehicle_id() == id; }))
        throw ResourceInUseError("Vehicle is referenced by trip history: " + id);
    vehicles_.erase(id);
}
void Fleet::remove_driver(const std::string& id) {
    (void)driver(id);
    if (std::any_of(trips_.begin(), trips_.end(), [&id](const auto& entry) { return entry.second.driver_id() == id; }))
        throw ResourceInUseError("Driver is referenced by trip history: " + id);
    drivers_.erase(id);
}
void Fleet::remove_route(const std::string& id) {
    (void)route(id);
    routes_.erase(id);
}

std::vector<std::reference_wrapper<const Vehicle>> Fleet::vehicles() const {
    std::vector<std::reference_wrapper<const Vehicle>> result;
    result.reserve(vehicles_.size());
    for (const auto& entry : vehicles_) result.emplace_back(*entry.second);
    return result;
}
std::vector<std::reference_wrapper<const Trip>> Fleet::trips() const {
    std::vector<std::reference_wrapper<const Trip>> result;
    result.reserve(trips_.size());
    for (const auto& entry : trips_) result.emplace_back(entry.second);
    return result;
}
std::vector<std::reference_wrapper<const Driver>> Fleet::drivers() const {
    std::vector<std::reference_wrapper<const Driver>> result;
    result.reserve(drivers_.size());
    for (const auto& entry : drivers_) result.emplace_back(entry.second);
    return result;
}
std::vector<std::reference_wrapper<const Route>> Fleet::routes() const {
    std::vector<std::reference_wrapper<const Route>> result;
    result.reserve(routes_.size());
    for (const auto& entry : routes_) result.emplace_back(entry.second);
    return result;
}

FleetReport Fleet::report() const {
    FleetReport result;
    result.vehicles = vehicles_.size();
    result.drivers = drivers_.size();
    result.routes = routes_.size();
    for (const auto& entry : vehicles_) {
        if (vehicle_available(entry.first)) ++result.available_vehicles;
    }
    for (const auto& entry : trips_) {
        switch (entry.second.status()) {
        case TripStatus::Planned: ++result.planned; break;
        case TripStatus::InProgress: ++result.in_progress; break;
        case TripStatus::Completed:
            ++result.completed;
            result.completed_cost = result.completed_cost + entry.second.quote().total;
            break;
        case TripStatus::Cancelled: ++result.cancelled; break;
        }
    }
    return result;
}
bool Fleet::vehicle_available(const std::string& id) const {
    (void)vehicle(id); // Unknown ID is an error, not an available resource.
    return std::none_of(trips_.begin(), trips_.end(), [&id](const auto& entry) {
        return reserves_resources(entry.second) && entry.second.vehicle_id() == id;
    });
}
bool Fleet::driver_available(const std::string& id) const {
    (void)driver(id);
    return std::none_of(trips_.begin(), trips_.end(), [&id](const auto& entry) {
        return reserves_resources(entry.second) && entry.second.driver_id() == id;
    });
}

const Trip& Fleet::plan_trip(std::string id, const std::string& vehicle_id, const std::string& driver_id,
                             Route route, Load load) {
    if (id.empty()) throw std::invalid_argument("Trip ID must not be empty");
    if (trips_.find(id) != trips_.end()) throw DuplicateIdError("Duplicate trip ID: " + id);
    const auto& selected_vehicle = vehicle(vehicle_id);
    const auto& selected_driver = driver(driver_id);
    if (!selected_driver.can_drive(selected_vehicle.required_category()))
        throw DriverCategoryError("Driver category does not match vehicle");
    if (!vehicle_available(vehicle_id) || !driver_available(driver_id))
        throw ResourceBusyError("Vehicle or driver already reserved");
    const auto quote = selected_vehicle.quote(route, load);
    // All checks precede the single insertion: a failure leaves the fleet unchanged.
    Trip planned{id, vehicle_id, driver_id, std::move(route), load, quote};
    return trips_.emplace(std::move(id), std::move(planned)).first->second;
}
const Trip& Fleet::plan_trip(std::string id, const std::string& vehicle_id, const std::string& driver_id,
                            const std::string& route_id, Load load) {
    return plan_trip(std::move(id), vehicle_id, driver_id, route(route_id), load);
}
void Fleet::start_trip(const std::string& id) { (void)trip(id); trips_.at(id).start(); }
void Fleet::complete_trip(const std::string& id) { (void)trip(id); trips_.at(id).complete(); }
void Fleet::cancel_trip(const std::string& id) { (void)trip(id); trips_.at(id).cancel(); }

} // namespace transportpark
