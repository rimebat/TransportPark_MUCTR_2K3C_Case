#include "transportpark/fleet.hpp"
#include "../examples/legacy_bad.hpp"
#include <cmath>
#include <functional>
#include <iostream>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

using namespace transportpark;

namespace {
#define CHECK(condition) do { if (!(condition)) throw std::runtime_error("Failed: " #condition); } while (false)

template<class Exception, class Action> void throws(Action action) {
    try { action(); } catch (const Exception&) { return; }
    throw std::runtime_error("Expected exception was not thrown");
}
void close(double actual, double expected) { CHECK(std::abs(actual - expected) < 1e-8); }
std::unique_ptr<Car> car(std::string id = "car") {
    return std::make_unique<Car>(std::move(id), "Sedan", std::make_unique<CombustionEngine>(8.0, Money{6500}), Money{1000});
}
Route route(double distance = 100.0) { return Route{"r", "A", "B", distance}; }
void populate(Fleet& fleet) {
    fleet.add_vehicle(car());
    fleet.add_vehicle(car("car2"));
    fleet.add_driver(Driver{"d", "Driver", {LicenseCategory::B}});
    fleet.add_driver(Driver{"d2", "Driver 2", {LicenseCategory::B}});
}

// A new drive implementation works through the existing Vehicle and Fleet API.
class TestDrive final : public IPowertrain {
public:
    explicit TestDrive(bool& destroyed) : destroyed_(destroyed) {}
    ~TestDrive() override { destroyed_ = true; }
    std::string_view name() const noexcept override { return "test"; }
    EnergyEstimate estimate(double, double) const override { return {2.0, "test-unit", Money{100}}; }
private:
    bool& destroyed_;
};
} // namespace

int main() {
    static_assert(std::has_virtual_destructor_v<Vehicle>);
    static_assert(std::has_virtual_destructor_v<IPowertrain>);
    static_assert(!std::is_copy_constructible_v<Car>);
    static_assert(std::is_same_v<decltype(std::declval<const Fleet&>().vehicle("x")), const Vehicle&>);

    const std::vector<std::pair<std::string, std::function<void()>>> tests{
        {"money arithmetic and rounding", [] {
            CHECK(Money{12345}.to_string() == "123.45");
            CHECK(Money{1}.scaled(0.5) == Money{1});
            CHECK(Money{123}.scaled(0.0) == Money{0});
            CHECK(Money{120} + Money{80} == Money{200});
            CHECK(Money{std::numeric_limits<std::int64_t>::max()}.scaled(1.0).kopecks() == std::numeric_limits<std::int64_t>::max());
        }},
        {"money rejects invalid values and overflow", [] {
            throws<std::invalid_argument>([] { (void)Money{-1}; });
            throws<std::invalid_argument>([] { (void)Money{1}.scaled(-1.0); });
            throws<std::invalid_argument>([] { (void)Money{1}.scaled(std::numeric_limits<double>::quiet_NaN()); });
            throws<std::invalid_argument>([] { (void)Money{1}.scaled(std::numeric_limits<double>::infinity()); });
            throws<std::overflow_error>([] { (void)(Money{std::numeric_limits<std::int64_t>::max()} + Money{1}); });
            throws<std::overflow_error>([] { (void)Money{100}.scaled(1e300); });
        }},
        {"route and load invariants", [] {
            for (double bad : {0.0, -1.0, std::numeric_limits<double>::infinity(), std::numeric_limits<double>::quiet_NaN()})
                throws<std::invalid_argument>([bad] { (void)route(bad); });
            throws<std::invalid_argument>([] { (void)Route{"", "A", "B", 1.0}; });
            throws<std::invalid_argument>([] { Load{0, -1.0}.validate(); });
            throws<std::invalid_argument>([] { Load{0, std::numeric_limits<double>::quiet_NaN()}.validate(); });
        }},
        {"drive constructor and input validation", [] {
            throws<std::invalid_argument>([] { (void)CombustionEngine{0.0, Money{10}}; });
            throws<std::invalid_argument>([] { (void)ElectricMotor{10.0, Money{10}, -1.0}; });
            const CombustionEngine engine{8.0, Money{6500}};
            throws<std::invalid_argument>([&] { (void)engine.estimate(100.0, 0.0); });
            throws<std::invalid_argument>([&] { (void)engine.estimate(-1.0, 1.0); });
            throws<std::overflow_error>([&] { (void)engine.estimate(1e308, 1e308); });
        }},
        {"combustion reference calculation", [] {
            const auto result = CombustionEngine{8.0, Money{6500}}.estimate(100.0, 1.0);
            close(result.units, 8.0);
            CHECK(result.cost == Money{52000});
            CHECK(result.unit == "L");
        }},
        {"electric reference calculation and exact range boundary", [] {
            const ElectricMotor engine{20.0, Money{1000}, 40.0};
            const auto result = engine.estimate(200.0, 1.0);
            close(result.units, 40.0);
            CHECK(result.cost == Money{40000});
            throws<FleetError>([&] { (void)engine.estimate(200.01, 1.0); });
        }},
        {"car quote includes load and service", [] {
            const auto value = car()->quote(route(), Load{2, 50.0});
            close(value.energy.units, 8.88);
            CHECK(value.energy.cost == Money{57720});
            CHECK(value.service_cost == Money{100000});
            CHECK(value.total == Money{157720});
        }},
        {"tariffs and load factor are captured in the booking", [] {
            Fleet f;
            f.add_driver(Driver{"d", "Driver", {LicenseCategory::B}});
            f.add_vehicle(std::make_unique<Car>("ev", "EV", std::make_unique<ElectricMotor>(
                17.0, Money{900}, 60.0), Money{1000}));
            const Quote& q = f.plan_trip("t", "ev", "d", route(12.0), Load{2, 20.0}).quote();
            CHECK(q.energy.tariff.has_value());
            close(q.energy.tariff->rate_per_100km, 17.0);
            CHECK(q.energy.tariff->price_per_unit == Money{900});
            close(q.energy.tariff->battery_kwh.value(), 60.0);
            close(q.load_factor, 1.08);
            CHECK(q.service_per_km == Money{1000});
            CHECK(q.total == Money{13983});
            CHECK(!car()->quote(route(), {}).energy.tariff->battery_kwh);
        }},
        {"truck full load and passenger restrictions", [] {
            const Truck truck{"t", "Truck", std::make_unique<CombustionEngine>(20.0, Money{7000}), Money{2000}, 5000.0};
            const auto value = truck.quote(route(), Load{0, 5000.0});
            close(value.energy.units, 28.0);
            CHECK(value.total == Money{396000});
            throws<FleetError>([&] { (void)truck.quote(route(), Load{0, 5000.01}); });
            throws<FleetError>([&] { (void)truck.quote(route(), Load{1, 0.0}); });
        }},
        {"bus passenger load and cargo restrictions", [] {
            const Bus bus{"b", "Bus", std::make_unique<ElectricMotor>(100.0, Money{1000}, 200.0), Money{3000}, 40};
            close(bus.quote(route(), Load{40, 0.0}).energy.units, 125.0);
            throws<FleetError>([&] { (void)bus.quote(route(), Load{41, 0.0}); });
            throws<FleetError>([&] { (void)bus.quote(route(), Load{0, 1.0}); });
        }},
        {"car capacity boundaries", [] {
            const auto vehicle = car();
            (void)vehicle->quote(route(), Load{4, 100.0});
            throws<FleetError>([&] { (void)vehicle->quote(route(), Load{5, 0.0}); });
            throws<FleetError>([&] { (void)vehicle->quote(route(), Load{0, 100.01}); });
            throws<std::invalid_argument>([&] { (void)vehicle->quote(route(), Load{0, -1.0}); });
        }},
        {"vehicle construction invariants", [] {
            throws<std::invalid_argument>([] { (void)Car{"c", "M", nullptr, Money{0}}; });
            throws<std::invalid_argument>([] { (void)car(""); });
            throws<std::invalid_argument>([] { (void)Truck{"t", "T", std::make_unique<CombustionEngine>(10, Money{1}), Money{1}, 0}; });
            throws<std::invalid_argument>([] { (void)Bus{"b", "B", std::make_unique<CombustionEngine>(10, Money{1}), Money{1}, 0}; });
            throws<std::invalid_argument>([] { (void)Car{"c", "C", std::make_unique<CombustionEngine>(10, Money{1}), Money{1}, 9}; });
        }},
        {"driver category invariants", [] {
            throws<std::invalid_argument>([] { (void)Driver{"d", "D", {}}; });
            throws<std::invalid_argument>([] { (void)Driver{"d", "D", {static_cast<LicenseCategory>(99)}}; });
            const Driver d{"d", "D", {LicenseCategory::B, LicenseCategory::D}};
            CHECK(d.can_drive(LicenseCategory::D));
            CHECK(!d.can_drive(LicenseCategory::C));
        }},
        {"registry rejects null and duplicate IDs", [] {
            Fleet fleet; populate(fleet);
            throws<std::invalid_argument>([&] { fleet.add_vehicle(nullptr); });
            throws<DuplicateIdError>([&] { fleet.add_vehicle(car()); });
            throws<DuplicateIdError>([&] { fleet.add_driver(Driver{"d", "Duplicate", {LicenseCategory::B}}); });
            CHECK(fleet.vehicles().size() == 2);
            CHECK(fleet.driver("d").name() == "Driver");
        }},
        {"unknown IDs fail explicitly", [] {
            Fleet fleet;
            throws<FleetError>([&] { (void)fleet.vehicle("none"); });
            throws<FleetError>([&] { (void)fleet.driver("none"); });
            throws<FleetError>([&] { (void)fleet.trip("none"); });
            throws<FleetError>([&] { (void)fleet.vehicle_available("none"); });
            throws<FleetError>([&] { (void)fleet.driver_available("none"); });
        }},
        {"planning reserves vehicle and driver", [] {
            Fleet fleet; populate(fleet);
            const auto& trip = fleet.plan_trip("t", "car", "d", route(), Load{});
            CHECK(trip.status() == TripStatus::Planned);
            CHECK(!fleet.vehicle_available("car"));
            CHECK(!fleet.driver_available("d"));
            throws<FleetError>([&] { fleet.plan_trip("t2", "car", "d2", route(), Load{}); });
            throws<FleetError>([&] { fleet.plan_trip("t3", "car2", "d", route(), Load{}); });
            CHECK(fleet.trips().size() == 1);
        }},
        {"completion releases both resources", [] {
            Fleet fleet; populate(fleet);
            const auto& trip = fleet.plan_trip("t", "car", "d", route(), Load{});
            const auto price = trip.quote().total;
            fleet.start_trip("t");
            CHECK(!fleet.vehicle_available("car"));
            fleet.complete_trip("t");
            CHECK(trip.status() == TripStatus::Completed);
            CHECK(trip.quote().total == price);
            CHECK(fleet.vehicle_available("car"));
            CHECK(fleet.driver_available("d"));
            fleet.plan_trip("t2", "car", "d", route(), Load{});
        }},
        {"cancellation releases resources and is terminal", [] {
            Fleet fleet; populate(fleet);
            fleet.plan_trip("t", "car", "d", route(), Load{});
            fleet.cancel_trip("t");
            CHECK(fleet.vehicle_available("car"));
            CHECK(fleet.driver_available("d"));
            throws<InvalidTripState>([&] { fleet.start_trip("t"); });
            throws<InvalidTripState>([&] { fleet.complete_trip("t"); });
            throws<InvalidTripState>([&] { fleet.cancel_trip("t"); });
        }},
        {"invalid transitions preserve status", [] {
            Fleet fleet; populate(fleet);
            fleet.plan_trip("t", "car", "d", route(), Load{});
            throws<InvalidTripState>([&] { fleet.complete_trip("t"); });
            CHECK(fleet.trip("t").status() == TripStatus::Planned);
            fleet.start_trip("t");
            throws<InvalidTripState>([&] { fleet.start_trip("t"); });
            throws<InvalidTripState>([&] { fleet.cancel_trip("t"); });
            CHECK(fleet.trip("t").status() == TripStatus::InProgress);
            fleet.complete_trip("t");
            throws<InvalidTripState>([&] { fleet.start_trip("t"); });
            throws<InvalidTripState>([&] { fleet.complete_trip("t"); });
            throws<InvalidTripState>([&] { fleet.cancel_trip("t"); });
        }},
        {"rejected booking does not reserve anything", [] {
            Fleet fleet; populate(fleet);
            throws<FleetError>([&] { fleet.plan_trip("t", "car", "d", route(), Load{9, 0.0}); });
            CHECK(fleet.trips().empty());
            CHECK(fleet.vehicle_available("car"));
            CHECK(fleet.driver_available("d"));
            fleet.plan_trip("t", "car", "d", route(), Load{});
        }},
        {"driver permissions checked before planning", [] {
            Fleet fleet; populate(fleet);
            fleet.add_vehicle(std::make_unique<Bus>("b", "Bus", std::make_unique<CombustionEngine>(20, Money{7000}), Money{2000}, 30));
            throws<FleetError>([&] { fleet.plan_trip("t", "b", "d", route(), Load{}); });
            CHECK(fleet.trips().empty());
            CHECK(fleet.driver_available("d"));
        }},
        {"trip ID validation preserves original booking", [] {
            Fleet fleet; populate(fleet);
            throws<std::invalid_argument>([&] { fleet.plan_trip("", "car", "d", route(), Load{}); });
            fleet.plan_trip("t", "car", "d", route(), Load{});
            throws<DuplicateIdError>([&] { fleet.plan_trip("t", "car2", "d2", route(), Load{}); });
            CHECK(fleet.trip("t").vehicle_id() == "car");
            CHECK(fleet.vehicle_available("car2"));
        }},
        {"electric range rejection is atomic", [] {
            Fleet fleet; populate(fleet);
            fleet.add_vehicle(std::make_unique<Car>("ev", "EV", std::make_unique<ElectricMotor>(20, Money{1000}, 10), Money{1000}));
            throws<FleetError>([&] { fleet.plan_trip("t", "ev", "d", route(), Load{}); });
            CHECK(fleet.trips().empty());
            CHECK(fleet.vehicle_available("ev"));
            CHECK(fleet.driver_available("d"));
        }},
        {"refactoring preserves supported legacy calculations", [] {
            std::vector<std::pair<std::string, std::unique_ptr<Vehicle>>> vehicles;
            vehicles.emplace_back("car", std::make_unique<Car>("c", "C", std::make_unique<CombustionEngine>(8, Money{6500}), Money{1200}));
            vehicles.emplace_back("truck", std::make_unique<Truck>("t", "T", std::make_unique<CombustionEngine>(22, Money{7000}), Money{2500}, 5000));
            vehicles.emplace_back("bus", std::make_unique<Bus>("b", "B", std::make_unique<CombustionEngine>(30, Money{7000}), Money{3000}, 40));
            vehicles.emplace_back("electric", std::make_unique<Car>("e", "E", std::make_unique<ElectricMotor>(17, Money{900}, 60), Money{1000}));
            for (const auto& entry : vehicles) {
                const double previous = legacy_bad::cost_rubles(entry.first, 100.0, 0, 0.0);
                const double current = static_cast<double>(entry.second->quote(route(), Load{}).total.kopecks()) / 100.0;
                close(current, previous);
            }
        }},
        {"refactoring fixes silent invalid input acceptance", [] {
            CHECK(legacy_bad::cost_rubles("electirc", 100, 0, 0) == 0.0);
            CHECK(legacy_bad::cost_rubles("car", 100, 100, 0) > 0.0);
            throws<FleetError>([] { (void)car()->quote(route(), Load{100, 0.0}); });
            throws<std::invalid_argument>([] { (void)route(-100); });
        }},
        {"quote overflow leaves fleet unchanged", [] {
            Fleet fleet; populate(fleet);
            fleet.add_vehicle(std::make_unique<Car>("expensive", "E", std::make_unique<CombustionEngine>(1, Money{0}), Money{std::numeric_limits<std::int64_t>::max()}));
            throws<std::overflow_error>([&] { fleet.plan_trip("t", "expensive", "d", route(), Load{}); });
            CHECK(fleet.trips().empty());
            CHECK(fleet.driver_available("d"));
            CHECK(fleet.vehicle_available("expensive"));
        }},
        {"route registry and booking by route ID", [] {
            Fleet fleet; populate(fleet);
            fleet.add_route(route(12));
            CHECK(fleet.routes().size() == 1);
            CHECK(fleet.drivers().size() == 2);
            close(fleet.route("r").distance_km(), 12);
            throws<DuplicateIdError>([&] { fleet.add_route(route(50)); });
            throws<RouteNotFound>([&] { fleet.plan_trip("t", "car", "d", "missing", Load{}); });
            CHECK(fleet.trips().empty());
            fleet.plan_trip("t", "car", "d", "r", Load{});
            close(fleet.trip("t").route().distance_km(), 12);
        }},
        {"unused records can be removed and re-registered", [] {
            Fleet fleet; populate(fleet);
            fleet.add_route(route());
            fleet.remove_vehicle("car2");
            fleet.remove_driver("d2");
            fleet.remove_route("r");
            CHECK(fleet.vehicles().size() == 1);
            CHECK(fleet.drivers().size() == 1);
            CHECK(fleet.routes().empty());
            throws<VehicleNotFound>([&] { fleet.remove_vehicle("car2"); });
            throws<DriverNotFound>([&] { fleet.remove_driver("d2"); });
            throws<RouteNotFound>([&] { fleet.remove_route("r"); });
            fleet.add_vehicle(car("car2"));
            fleet.add_driver(Driver{"d2", "New driver", {LicenseCategory::B}});
            fleet.add_route(route());
        }},
        {"removal preserves active and completed trip references", [] {
            Fleet fleet; populate(fleet);
            fleet.plan_trip("t", "car", "d", route(), Load{});
            throws<ResourceInUseError>([&] { fleet.remove_vehicle("car"); });
            throws<ResourceInUseError>([&] { fleet.remove_driver("d"); });
            fleet.start_trip("t");
            fleet.complete_trip("t");
            throws<ResourceInUseError>([&] { fleet.remove_vehicle("car"); });
            throws<ResourceInUseError>([&] { fleet.remove_driver("d"); });
            CHECK(fleet.vehicle("car").model() == "Sedan");
            CHECK(fleet.driver("d").name() == "Driver");
        }},
        {"removing route does not change historical route or price", [] {
            Fleet fleet; populate(fleet);
            fleet.add_route(route(12));
            const auto& trip = fleet.plan_trip("t", "car", "d", "r", Load{});
            const auto price = trip.quote().total;
            fleet.remove_route("r");
            fleet.add_route(route(50));
            close(trip.route().distance_km(), 12);
            CHECK(trip.quote().total == price);
            fleet.start_trip("t");
            fleet.complete_trip("t");
        }},
        {"report aggregates statuses and only completed costs", [] {
            Fleet fleet; populate(fleet);
            const auto price = fleet.plan_trip("done", "car", "d", route(), Load{}).quote().total;
            fleet.start_trip("done");
            fleet.complete_trip("done");
            fleet.plan_trip("cancelled", "car", "d", route(), Load{});
            fleet.cancel_trip("cancelled");
            fleet.plan_trip("running", "car", "d", route(), Load{});
            fleet.start_trip("running");
            fleet.plan_trip("planned", "car2", "d2", route(), Load{});
            const auto report = fleet.report();
            CHECK(report.vehicles == 2 && report.available_vehicles == 0 && report.drivers == 2);
            CHECK(report.planned == 1 && report.in_progress == 1 && report.completed == 1 && report.cancelled == 1);
            CHECK(report.completed_cost == price);
        }},
        {"specific error types remain catchable through FleetError", [] {
            Fleet fleet; populate(fleet);
            throws<VehicleNotFound>([&] { (void)fleet.vehicle("none"); });
            throws<DriverNotFound>([&] { (void)fleet.driver("none"); });
            throws<TripNotFound>([&] { fleet.start_trip("none"); });
            throws<TripNotFound>([&] { fleet.complete_trip("none"); });
            throws<TripNotFound>([&] { fleet.cancel_trip("none"); });
            throws<OverloadError>([&] { (void)fleet.vehicle("car").quote(route(), Load{99, 0}); });
            throws<InsufficientEnergyError>([] { (void)ElectricMotor{20, Money{100}, 1}.estimate(100, 1); });
            fleet.plan_trip("t", "car", "d", route(), Load{});
            throws<ResourceBusyError>([&] { fleet.plan_trip("t2", "car", "d2", route(), Load{}); });
        }},
        {"RAII and extension through polymorphic interfaces", [] {
            bool destroyed = false;
            {
                Fleet fleet;
                fleet.add_vehicle(std::make_unique<Car>("custom", "Custom", std::make_unique<TestDrive>(destroyed), Money{10}));
                fleet.add_driver(Driver{"d", "D", {LicenseCategory::B}});
                const auto& trip = fleet.plan_trip("t", "custom", "d", route(), Load{});
                CHECK(trip.quote().total == Money{1100});
                CHECK(trip.quote().energy.unit == "test-unit");
                CHECK(!destroyed);
            }
            CHECK(destroyed);
        }}
    };
    std::size_t failed = 0;
    for (const auto& test : tests) {
        try { test.second(); std::cout << "PASS " << test.first << '\n'; }
        catch (const std::exception& error) { ++failed; std::cerr << "FAIL " << test.first << ": " << error.what() << '\n'; }
    }
    std::cout << tests.size() - failed << '/' << tests.size() << " tests passed\n";
    return failed == 0 ? 0 : 1;
}
