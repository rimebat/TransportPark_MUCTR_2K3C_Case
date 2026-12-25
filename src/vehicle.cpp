#include "transportpark/vehicle.hpp"
#include <cmath>
#include <stdexcept>
#include <utility>

namespace transportpark {
namespace {
void require_capacity(double capacity) {
    if (!std::isfinite(capacity) || capacity <= 0.0)
        throw std::invalid_argument("Capacity must be finite and positive");
}
} // namespace

Vehicle::Vehicle(std::string id, std::string model, std::unique_ptr<IPowertrain> powertrain, Money service_per_km)
    : id_(std::move(id)), model_(std::move(model)), powertrain_(std::move(powertrain)), service_per_km_(service_per_km) {
    if (id_.empty() || model_.empty() || !powertrain_)
        throw std::invalid_argument("Vehicle needs ID, model and powertrain");
}

Quote Vehicle::quote(const Route& route, const Load& load) const {
    load.validate();
    if (load.passengers > passenger_capacity() || load.cargo_kg > cargo_capacity_kg())
        throw OverloadError("Load exceeds vehicle capacity");
    const double factor = load_factor(load);
    const auto energy = powertrain_->estimate(route.distance_km(), factor);
    const auto service = service_per_km_.scaled(route.distance_km());
    return {energy, service, energy.cost + service, factor, service_per_km_};
}

Car::Car(std::string id, std::string model, std::unique_ptr<IPowertrain> powertrain, Money service_per_km,
         std::size_t passenger_capacity, double cargo_capacity_kg)
    : Vehicle(std::move(id), std::move(model), std::move(powertrain), service_per_km),
      passenger_capacity_(passenger_capacity), cargo_capacity_kg_(cargo_capacity_kg) {
    if (passenger_capacity == 0 || passenger_capacity > 8)
        throw std::invalid_argument("Car capacity must be between 1 and 8 passengers");
    require_capacity(cargo_capacity_kg);
}
double Car::load_factor(const Load& load) const noexcept {
    return 1.0 + 0.03 * static_cast<double>(load.passengers) + 0.10 * load.cargo_kg / cargo_capacity_kg_;
}

Truck::Truck(std::string id, std::string model, std::unique_ptr<IPowertrain> powertrain,
             Money service_per_km, double cargo_capacity_kg)
    : Vehicle(std::move(id), std::move(model), std::move(powertrain), service_per_km), cargo_capacity_kg_(cargo_capacity_kg) {
    require_capacity(cargo_capacity_kg);
}
double Truck::load_factor(const Load& load) const noexcept {
    return 1.0 + 0.40 * load.cargo_kg / cargo_capacity_kg_;
}

Bus::Bus(std::string id, std::string model, std::unique_ptr<IPowertrain> powertrain,
         Money service_per_km, std::size_t passenger_capacity)
    : Vehicle(std::move(id), std::move(model), std::move(powertrain), service_per_km), passenger_capacity_(passenger_capacity) {
    if (passenger_capacity == 0) throw std::invalid_argument("Bus needs passenger seats");
}
double Bus::load_factor(const Load& load) const noexcept {
    return 1.0 + 0.25 * static_cast<double>(load.passengers) / static_cast<double>(passenger_capacity_);
}

} // namespace transportpark
