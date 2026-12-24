// Replay the same command language as fleet_app, then export a read-only view.
// No transport-specific arithmetic or state machine is duplicated in the UI.
#include "console.hpp"
#include <charconv>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string_view>

namespace {
using namespace transportpark;
using std::cout;

void string_value(std::string_view text) {
    cout << '"';
    for (char c : text) {
        if (c == '"' || c == '\\') cout << '\\' << c;
        else if (static_cast<unsigned char>(c) < 32)
            cout << "\\u00" << std::hex << std::setfill('0') << std::setw(2) << static_cast<int>(c) << std::dec;
        else cout << c;
    }
    cout << '"';
}

template<class Range, class Write>
void array(const Range& items, Write write) {
    cout << '[';
    bool comma = false;
    for (const auto& item : items) {
        if (comma) cout << ',';
        write(item.get());
        comma = true;
    }
    cout << ']';
}

void route_view(const Route& r) {
    cout << R"({"id":)"; string_value(r.id());
    cout << R"(,"from":)"; string_value(r.origin());
    cout << R"(,"to":)"; string_value(r.destination());
    cout << R"(,"km":)" << r.distance_km() << '}';
}

void quote_view(const Quote& q) {
    cout << R"({"units":)" << q.energy.units << R"(,"unit":)"; string_value(q.energy.unit);
    cout << R"(,"energy":)" << q.energy.cost.kopecks()
         << R"(,"service":)" << q.service_cost.kopecks()
         << R"(,"total":)" << q.total.kopecks()
         << R"(,"factor":)" << q.load_factor
         << R"(,"perKm":)" << q.service_per_km.kopecks();
    if (q.energy.tariff) {
        const auto& tariff = *q.energy.tariff;
        cout << R"(,"rate":)" << tariff.rate_per_100km
             << R"(,"price":)" << tariff.price_per_unit.kopecks();
        if (tariff.battery_kwh) cout << R"(,"battery":)" << *tariff.battery_kwh;
    }
    cout << '}';
}

void compare(const Fleet& fleet, const Route& route, Load load) {
    load.validate();
    array(fleet.vehicles(), [&](const Vehicle& v) {
        cout << R"({"id":)"; string_value(v.id());
        try {
            const auto price = v.quote(route, load);
            cout << R"(,"quote":)"; quote_view(price);
        } catch (const OverloadError&) {
            cout << R"(,"error":"capacity")";
        } catch (const InsufficientEnergyError&) {
            cout << R"(,"error":"battery")";
        } catch (const std::overflow_error&) {
            cout << R"(,"error":"overflow")";
        }
        cout << '}';
    });
}

void snapshot(const Fleet& fleet) {
    const auto report = fleet.report();
    cout << R"({"vehicles":)";
    array(fleet.vehicles(), [&](const Vehicle& v) {
        cout << R"({"id":)"; string_value(v.id());
        cout << R"(,"name":)"; string_value(v.model());
        cout << R"(,"kind":)"; string_value(v.kind());
        cout << R"(,"drive":)"; string_value(v.powertrain().name());
        cout << R"(,"category":")" << "BCD"[static_cast<int>(v.required_category())] << '"'
             << R"(,"seats":)" << v.passenger_capacity() << R"(,"cargo":)" << v.cargo_capacity_kg()
             << R"(,"free":)" << fleet.vehicle_available(v.id()) << '}';
    });
    cout << R"(,"drivers":)";
    array(fleet.drivers(), [&](const Driver& d) {
        cout << R"({"id":)"; string_value(d.id());
        cout << R"(,"name":)"; string_value(d.name());
        cout << R"(,"categories":")";
        if (d.can_drive(LicenseCategory::B)) cout << 'B';
        if (d.can_drive(LicenseCategory::C)) cout << 'C';
        if (d.can_drive(LicenseCategory::D)) cout << 'D';
        cout << R"(","free":)" << fleet.driver_available(d.id()) << '}';
    });
    cout << R"(,"routes":)"; array(fleet.routes(), route_view);
    cout << R"(,"trips":)";
    array(fleet.trips(), [](const Trip& t) {
        cout << R"({"id":)"; string_value(t.id());
        cout << R"(,"vehicle":)"; string_value(t.vehicle_id());
        cout << R"(,"driver":)"; string_value(t.driver_id());
        cout << R"(,"route":)"; route_view(t.route());
        cout << R"(,"passengers":)" << t.load().passengers << R"(,"cargo":)" << t.load().cargo_kg;
        cout << R"(,"status":)"; string_value(to_string(t.status()));
        cout << R"(,"quote":)"; quote_view(t.quote());
        cout << '}';
    });
    cout << R"(,"report":{"free":)" << report.available_vehicles
         << R"(,"planned":)" << report.planned << R"(,"in_progress":)" << report.in_progress
         << R"(,"completed":)" << report.completed << R"(,"cancelled":)" << report.cancelled
         << R"(,"cost":)" << report.completed_cost.kopecks() << "}}";
}

Load parse_load(std::string_view seats, const std::string& cargo) {
    Load load;
    const auto result = std::from_chars(seats.begin(), seats.end(), load.passengers);
    std::size_t end = 0;
    load.cargo_kg = std::stod(cargo, &end);
    if (result.ec != std::errc{} || result.ptr != seats.end() || end != cargo.size())
        throw std::invalid_argument("Invalid load");
    return load;
}
} // namespace

int main(int argc, char** argv) {
    try {
        transportpark::app::Console console{false};
        std::ostringstream messages;
        if (console.run(std::cin, messages, std::cerr, false) != 0) return 1;
        std::cout << std::boolalpha << std::setprecision(15);
        const auto& fleet = console.fleet();
        if (argc == 1) snapshot(fleet);
        else if (argc == 5 && std::string_view(argv[1]) == "compare")
            compare(fleet, fleet.route(argv[2]), parse_load(argv[3], argv[4]));
        else return 2;
        std::cout << '\n';
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
