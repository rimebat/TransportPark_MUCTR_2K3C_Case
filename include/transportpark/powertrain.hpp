#pragma once

#include "transportpark/money.hpp"
#include "transportpark/errors.hpp"
#include <optional>
#include <string>
#include <string_view>

namespace transportpark {

// Built-in drives disclose the assumptions used for a particular quote.
// Non-linear drives may omit these values.
struct EnergyTariff {
    double rate_per_100km;
    Money price_per_unit;
    std::optional<double> battery_kwh;
};

struct EnergyEstimate {
    double units;
    std::string unit;
    Money cost;
    std::optional<EnergyTariff> tariff = std::nullopt;
};

/// Independent extension axis: consumption, energy cost and range policy.
class IPowertrain {
public:
    virtual ~IPowertrain() = default;
    [[nodiscard]] virtual std::string_view name() const noexcept = 0;
    [[nodiscard]] virtual EnergyEstimate estimate(double distance_km, double load_factor) const = 0;
};

class CombustionEngine final : public IPowertrain {
public:
    CombustionEngine(double liters_per_100km, Money price_per_liter);
    [[nodiscard]] std::string_view name() const noexcept override { return "combustion"; }
    [[nodiscard]] EnergyEstimate estimate(double distance_km, double load_factor) const override;
private:
    double liters_per_100km_;
    Money price_per_liter_;
};

class ElectricMotor final : public IPowertrain {
public:
    ElectricMotor(double kwh_per_100km, Money price_per_kwh, double usable_battery_kwh);
    [[nodiscard]] std::string_view name() const noexcept override { return "electric"; }
    [[nodiscard]] EnergyEstimate estimate(double distance_km, double load_factor) const override;
private:
    double kwh_per_100km_;
    Money price_per_kwh_;
    double usable_battery_kwh_;
};

} // namespace transportpark
