#pragma once

#include <stdexcept>

namespace transportpark {

/// Expected domain failures. Invalid numeric inputs still use invalid_argument.
class FleetError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

class VehicleNotFound final : public FleetError { public: using FleetError::FleetError; };
class DriverNotFound final : public FleetError { public: using FleetError::FleetError; };
class RouteNotFound final : public FleetError { public: using FleetError::FleetError; };
class TripNotFound final : public FleetError { public: using FleetError::FleetError; };
class DuplicateIdError final : public FleetError { public: using FleetError::FleetError; };
class OverloadError final : public FleetError { public: using FleetError::FleetError; };
class InsufficientEnergyError final : public FleetError { public: using FleetError::FleetError; };
class DriverCategoryError final : public FleetError { public: using FleetError::FleetError; };
class ResourceBusyError final : public FleetError { public: using FleetError::FleetError; };
class ResourceInUseError final : public FleetError { public: using FleetError::FleetError; };
class InvalidTripState final : public FleetError { public: using FleetError::FleetError; };

} // namespace transportpark
