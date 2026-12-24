#include "transportpark/domain.hpp"
#include <cmath>
#include <stdexcept>
#include <utility>

namespace transportpark {

void Load::validate() const {
    if (!std::isfinite(cargo_kg) || cargo_kg < 0.0)
        throw std::invalid_argument("Cargo must be finite and non-negative");
}

Route::Route(std::string id, std::string origin, std::string destination, double distance_km)
    : id_(std::move(id)), origin_(std::move(origin)), destination_(std::move(destination)), distance_km_(distance_km) {
    if (id_.empty() || origin_.empty() || destination_.empty())
        throw std::invalid_argument("Route fields must not be empty");
    if (!std::isfinite(distance_km) || distance_km <= 0.0)
        throw std::invalid_argument("Distance must be finite and positive");
}

Driver::Driver(std::string id, std::string name, std::set<LicenseCategory> categories)
    : id_(std::move(id)), name_(std::move(name)), categories_(std::move(categories)) {
    if (id_.empty() || name_.empty() || categories_.empty())
        throw std::invalid_argument("Driver needs ID, name and at least one category");
    for (auto category : categories_) {
        if (category != LicenseCategory::B && category != LicenseCategory::C && category != LicenseCategory::D)
            throw std::invalid_argument("Unknown driver category");
    }
}

bool Driver::can_drive(LicenseCategory category) const noexcept {
    return categories_.find(category) != categories_.end();
}

std::string_view to_string(TripStatus status) noexcept {
    switch (status) {
    case TripStatus::Planned: return "planned";
    case TripStatus::InProgress: return "in_progress";
    case TripStatus::Completed: return "completed";
    case TripStatus::Cancelled: return "cancelled";
    }
    return "unknown";
}

Trip::Trip(std::string id, std::string vehicle_id, std::string driver_id, Route route, Load load, Quote quote)
    : id_(std::move(id)), vehicle_id_(std::move(vehicle_id)), driver_id_(std::move(driver_id)),
      route_(std::move(route)), load_(load), quote_(quote) {}

void Trip::start() {
    if (status_ != TripStatus::Planned) throw InvalidTripState("Only planned trips can start");
    status_ = TripStatus::InProgress;
}
void Trip::complete() {
    if (status_ != TripStatus::InProgress) throw InvalidTripState("Only running trips can complete");
    status_ = TripStatus::Completed;
}
void Trip::cancel() {
    if (status_ != TripStatus::Planned) throw InvalidTripState("Only planned trips can cancel");
    status_ = TripStatus::Cancelled;
}

} // namespace transportpark
