#pragma once

#include "transportpark/domain.hpp"
#include <memory>
#include <string>
#include <string_view>

namespace transportpark {

/// A vehicle owns exactly one drive system. Non-copyable and identity-stable.
class Vehicle {
public:
    virtual ~Vehicle() = default;
    Vehicle(const Vehicle&) = delete;
    Vehicle& operator=(const Vehicle&) = delete;
    Vehicle(Vehicle&&) = delete;
    Vehicle& operator=(Vehicle&&) = delete;

    [[nodiscard]] const std::string& id() const noexcept { return id_; }
    [[nodiscard]] const std::string& model() const noexcept { return model_; }
    [[nodiscard]] const IPowertrain& powertrain() const noexcept { return *powertrain_; }
    [[nodiscard]] virtual std::string_view kind() const noexcept = 0;
    [[nodiscard]] virtual LicenseCategory required_category() const noexcept = 0;
    [[nodiscard]] virtual std::size_t passenger_capacity() const noexcept = 0;
    [[nodiscard]] virtual double cargo_capacity_kg() const noexcept = 0;
    /// Validates load and range, then produces a deterministic cost snapshot.
    [[nodiscard]] Quote quote(const Route& route, const Load& load) const;

protected:
    Vehicle(std::string id, std::string model, std::unique_ptr<IPowertrain> powertrain, Money service_per_km);
    [[nodiscard]] virtual double load_factor(const Load& load) const noexcept = 0;
private:
    std::string id_;
    std::string model_;
    std::unique_ptr<IPowertrain> powertrain_;
    Money service_per_km_;
};

class Car final : public Vehicle {
public:
    Car(std::string id, std::string model, std::unique_ptr<IPowertrain> powertrain,
        Money service_per_km, std::size_t passenger_capacity = 4, double cargo_capacity_kg = 100.0);
    [[nodiscard]] std::string_view kind() const noexcept override { return "car"; }
    [[nodiscard]] LicenseCategory required_category() const noexcept override { return LicenseCategory::B; }
    [[nodiscard]] std::size_t passenger_capacity() const noexcept override { return passenger_capacity_; }
    [[nodiscard]] double cargo_capacity_kg() const noexcept override { return cargo_capacity_kg_; }
protected:
    [[nodiscard]] double load_factor(const Load& load) const noexcept override;
private:
    std::size_t passenger_capacity_;
    double cargo_capacity_kg_;
};

class Truck final : public Vehicle {
public:
    Truck(std::string id, std::string model, std::unique_ptr<IPowertrain> powertrain,
          Money service_per_km, double cargo_capacity_kg);
    [[nodiscard]] std::string_view kind() const noexcept override { return "truck"; }
    [[nodiscard]] LicenseCategory required_category() const noexcept override { return LicenseCategory::C; }
    [[nodiscard]] std::size_t passenger_capacity() const noexcept override { return 0; }
    [[nodiscard]] double cargo_capacity_kg() const noexcept override { return cargo_capacity_kg_; }
protected:
    [[nodiscard]] double load_factor(const Load& load) const noexcept override;
private:
    double cargo_capacity_kg_;
};

class Bus final : public Vehicle {
public:
    Bus(std::string id, std::string model, std::unique_ptr<IPowertrain> powertrain,
        Money service_per_km, std::size_t passenger_capacity);
    [[nodiscard]] std::string_view kind() const noexcept override { return "bus"; }
    [[nodiscard]] LicenseCategory required_category() const noexcept override { return LicenseCategory::D; }
    [[nodiscard]] std::size_t passenger_capacity() const noexcept override { return passenger_capacity_; }
    [[nodiscard]] double cargo_capacity_kg() const noexcept override { return 0.0; }
protected:
    [[nodiscard]] double load_factor(const Load& load) const noexcept override;
private:
    std::size_t passenger_capacity_;
};

} // namespace transportpark
