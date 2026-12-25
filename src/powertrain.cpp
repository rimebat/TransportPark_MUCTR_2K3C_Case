#include "transportpark/powertrain.hpp"
#include <cmath>
#include <stdexcept>

namespace transportpark {
namespace {
void require_positive(double value) {
    if (!std::isfinite(value) || value <= 0.0)
        throw std::invalid_argument("Energy parameters must be finite and positive");
}
double consumption(double rate, double distance, double factor) {
    require_positive(distance);
    require_positive(factor);
    const double units = (distance / 100.0) * rate * factor;
    if (!std::isfinite(units)) throw std::overflow_error("Energy calculation overflow");
    return units;
}
} // namespace

CombustionEngine::CombustionEngine(double liters_per_100km, Money price_per_liter)
    : liters_per_100km_(liters_per_100km), price_per_liter_(price_per_liter) {
    require_positive(liters_per_100km);
}

EnergyEstimate CombustionEngine::estimate(double distance_km, double load_factor) const {
    const double units = consumption(liters_per_100km_, distance_km, load_factor);
    return {units, "L", price_per_liter_.scaled(units),
            EnergyTariff{liters_per_100km_, price_per_liter_, std::nullopt}};
}

ElectricMotor::ElectricMotor(double kwh_per_100km, Money price_per_kwh, double usable_battery_kwh)
    : kwh_per_100km_(kwh_per_100km), price_per_kwh_(price_per_kwh), usable_battery_kwh_(usable_battery_kwh) {
    require_positive(kwh_per_100km);
    require_positive(usable_battery_kwh);
}

EnergyEstimate ElectricMotor::estimate(double distance_km, double load_factor) const {
    const double units = consumption(kwh_per_100km_, distance_km, load_factor);
    if (units > usable_battery_kwh_)
        throw InsufficientEnergyError("Route exceeds usable battery capacity");
    return {units, "kWh", price_per_kwh_.scaled(units),
            EnergyTariff{kwh_per_100km_, price_per_kwh_, usable_battery_kwh_}};
}

} // namespace transportpark
