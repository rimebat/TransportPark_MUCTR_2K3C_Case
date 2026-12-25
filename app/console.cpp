#include "console.hpp"
#include <charconv>
#include <cctype>
#include <cmath>
#include <iomanip>
#include <istream>
#include <locale>
#include <memory>
#include <ostream>
#include <set>
#include <sstream>
#include <stdexcept>
#include <system_error>
#include <utility>

namespace transportpark::app {
namespace {

std::vector<std::string> tokenize(const std::string& line) {
    std::istringstream input{line};
    std::vector<std::string> tokens;
    while (input >> std::ws && input.peek() != std::char_traits<char>::eof()) {
        std::string token;
        const bool quoted = input.peek() == '"';
        if (!(input >> std::quoted(token))) throw std::invalid_argument("Unclosed quoted string");
        if (quoted && input.peek() != std::char_traits<char>::eof() &&
            !std::isspace(static_cast<unsigned char>(input.peek())))
            throw std::invalid_argument("Expected whitespace after quoted string");
        tokens.push_back(std::move(token));
    }
    return tokens;
}

void arity(const std::vector<std::string>& args, std::size_t count) {
    if (args.size() != count) throw std::invalid_argument("Wrong argument count; type help");
}

template<class T> T integer(const std::string& text) {
    T value{};
    const auto parsed = std::from_chars(text.data(), text.data() + text.size(), value);
    if (parsed.ec != std::errc{} || parsed.ptr != text.data() + text.size())
        throw std::invalid_argument("Invalid integer: " + text);
    return value;
}

double real(const std::string& text) {
    std::istringstream input{text};
    input.imbue(std::locale::classic());
    double value = 0.0;
    if (!(input >> value) || input.peek() != std::char_traits<char>::eof() || !std::isfinite(value))
        throw std::invalid_argument("Invalid finite number: " + text);
    return value;
}

Money money(const std::string& text) { return Money{integer<std::int64_t>(text)}; }
Load load(const std::string& passengers, const std::string& cargo) {
    return {integer<std::size_t>(passengers), real(cargo)};
}

// Choosing concrete classes belongs here, never in the cost calculation.
std::unique_ptr<Vehicle> make_vehicle(const std::vector<std::string>& args) {
    if (args.size() < 4) throw std::invalid_argument("Incomplete vehicle command; type help");
    const bool electric = args[3] == "electric";
    if (!electric && args[3] != "combustion") throw std::invalid_argument("Drive must be combustion or electric");
    const std::size_t base_count = args[0] == "add-car" ? 9 : 8;
    arity(args, base_count + (electric ? 1U : 0U));
    std::unique_ptr<IPowertrain> drive;
    if (electric) drive = std::make_unique<ElectricMotor>(real(args[4]), money(args[5]), real(args.back()));
    else drive = std::make_unique<CombustionEngine>(real(args[4]), money(args[5]));
    const auto service = money(args[6]);
    if (args[0] == "add-car")
        return std::make_unique<Car>(args[1], args[2], std::move(drive), service, integer<std::size_t>(args[7]), real(args[8]));
    if (args[0] == "add-truck")
        return std::make_unique<Truck>(args[1], args[2], std::move(drive), service, real(args[7]));
    return std::make_unique<Bus>(args[1], args[2], std::move(drive), service, integer<std::size_t>(args[7]));
}

std::set<LicenseCategory> categories(const std::string& text) {
    std::set<LicenseCategory> result;
    for (char category : text) {
        switch (category) {
        case 'B': result.insert(LicenseCategory::B); break;
        case 'C': result.insert(LicenseCategory::C); break;
        case 'D': result.insert(LicenseCategory::D); break;
        default: throw std::invalid_argument("Categories must contain only B, C, D, for example BC");
        }
    }
    return result;
}

void print_quote(const Quote& quote, std::ostream& output) {
    output << "Расход: " << quote.energy.units << ' ' << quote.energy.unit
           << " | Энергия: " << quote.energy.cost.to_string()
           << " | Обслуживание: " << quote.service_cost.to_string()
           << " | Итого: " << quote.total.to_string() << " RUB\n";
}

void seed(Fleet& fleet) {
    fleet.add_vehicle(std::make_unique<Car>("CAR-01", "Городской седан",
        std::make_unique<CombustionEngine>(8.0, Money{6500}), Money{1200}));
    fleet.add_vehicle(std::make_unique<Car>("EV-02", "Электроседан",
        std::make_unique<ElectricMotor>(17.0, Money{900}, 60.0), Money{1000}));
    fleet.add_vehicle(std::make_unique<Truck>("TRK-03", "Грузовой фургон",
        std::make_unique<CombustionEngine>(22.0, Money{7000}), Money{2500}, 5000.0));
    fleet.add_vehicle(std::make_unique<Bus>("BUS-04", "Электробус",
        std::make_unique<ElectricMotor>(95.0, Money{900}, 240.0), Money{3000}, 40));
    fleet.add_driver(Driver{"D-01", "Алексей", {LicenseCategory::B}});
    fleet.add_driver(Driver{"D-02", "Мария", {LicenseCategory::B}});
    fleet.add_driver(Driver{"D-03", "Иван", {LicenseCategory::C}});
    fleet.add_driver(Driver{"D-04", "Анна", {LicenseCategory::D}});
    fleet.add_route(Route{"R-01", "Центр", "Вокзал", 12.0});
    fleet.add_route(Route{"R-02", "Склад", "Терминал", 38.0});
    fleet.add_route(Route{"R-03", "Город", "Региональный хаб", 420.0});
}
} // namespace

Console::Console(bool demo_data) {
    if (demo_data) seed(fleet_);
}

void Console::print_help(std::ostream& output) {
    output << R"HELP(Команды TransportPark:
  vehicles | drivers | routes | trips | report
  add-car ID "Модель" DRIVE RATE PRICE SERVICE SEATS CARGO [BATTERY]
  add-truck ID "Модель" DRIVE RATE PRICE SERVICE CARGO [BATTERY]
  add-bus ID "Модель" DRIVE RATE PRICE SERVICE SEATS [BATTERY]
  add-driver ID "Имя" CATEGORIES
  add-route ID "Откуда" "Куда" KM
  remove-vehicle ID | remove-driver ID | remove-route ID
  quote VEHICLE ROUTE PASSENGERS CARGO
  plan TRIP VEHICLE DRIVER ROUTE PASSENGERS CARGO
  start TRIP | complete TRIP | cancel TRIP
  help | quit

DRIVE: combustion или electric. RATE: л/100 км или кВт·ч/100 км.
PRICE: копейки за л/кВт·ч; SERVICE: копейки за км; CARGO: кг.
SEATS/PASSENGERS не включают водителя. CATEGORIES: B, C, D или BC/BCD.
BATTERY (кВт·ч) обязателен только для electric. Дробные числа — с точкой.
Строки с пробелами заключайте в двойные кавычки. Строки с # — комментарии.
Примеры:
  add-car MY-EV "Мой электромобиль" electric 17 900 1000 4 100 60
  add-driver MY-D "Иван Петров" B
  add-route MY-R "Дом" "Вокзал" 12
  quote MY-EV MY-R 2 20
  plan MY-T MY-EV MY-D MY-R 2 20
  start MY-T
  complete MY-T
  report
)HELP";
}

int Console::run(std::istream& input, std::ostream& output, std::ostream& errors, bool prompts) {
    int result = 0;
    std::string line;
    while (true) {
        if (prompts) output << "fleet> " << std::flush;
        if (!std::getline(input, line)) {
            if (input.bad() || !input.eof()) throw std::runtime_error("Failed to read console input");
            break;
        }
        const auto first = line.find_first_not_of(" \t\r");
        if (first == std::string::npos || line[first] == '#') continue;
        try {
            if (!execute(tokenize(line), output)) break;
        } catch (const FleetError& error) {
            errors << "Ошибка парка: " << error.what() << '\n';
            result = 1;
        } catch (const std::invalid_argument& error) {
            errors << "Ошибка ввода: " << error.what() << '\n';
            result = 1;
        } catch (const std::overflow_error& error) {
            errors << "Ошибка расчёта: " << error.what() << '\n';
            result = 1;
        }
    }
    return result;
}

bool Console::execute(const std::vector<std::string>& args, std::ostream& output) {
    if (args.empty()) return true;
    const auto& command = args[0];
    if (command == "quit") { arity(args, 1); return false; }
    if (command == "help") { arity(args, 1); print_help(output); }
    else if (command == "vehicles") { arity(args, 1); print_vehicles(output); }
    else if (command == "drivers") { arity(args, 1); print_drivers(output); }
    else if (command == "routes") { arity(args, 1); print_routes(output); }
    else if (command == "trips") { arity(args, 1); print_trips(output); }
    else if (command == "report") { arity(args, 1); print_report(output); }
    else if (command == "add-car" || command == "add-truck" || command == "add-bus") {
        fleet_.add_vehicle(make_vehicle(args));
        output << "Добавлен транспорт: " << args[1] << '\n';
    } else if (command == "add-driver") {
        arity(args, 4);
        fleet_.add_driver(Driver{args[1], args[2], categories(args[3])});
        output << "Добавлен водитель: " << args[1] << '\n';
    } else if (command == "add-route") {
        arity(args, 5);
        fleet_.add_route(Route{args[1], args[2], args[3], real(args[4])});
        output << "Добавлен маршрут: " << args[1] << '\n';
    } else if (command == "remove-vehicle" || command == "remove-driver" || command == "remove-route") {
        arity(args, 2);
        if (command == "remove-vehicle") fleet_.remove_vehicle(args[1]);
        else if (command == "remove-driver") fleet_.remove_driver(args[1]);
        else fleet_.remove_route(args[1]);
        output << "Удалено: " << args[1] << '\n';
    } else if (command == "quote") {
        arity(args, 5);
        print_quote(fleet_.vehicle(args[1]).quote(fleet_.route(args[2]), load(args[3], args[4])), output);
    } else if (command == "plan") {
        arity(args, 7);
        const auto& trip = fleet_.plan_trip(args[1], args[2], args[3], args[4], load(args[5], args[6]));
        output << "Поездка " << trip.id() << ": planned\n";
        print_quote(trip.quote(), output);
    } else if (command == "start" || command == "complete" || command == "cancel") {
        arity(args, 2);
        if (command == "start") fleet_.start_trip(args[1]);
        else if (command == "complete") fleet_.complete_trip(args[1]);
        else fleet_.cancel_trip(args[1]);
        output << "Поездка " << args[1] << ": " << to_string(fleet_.trip(args[1]).status()) << '\n';
    } else throw std::invalid_argument("Unknown command: " + command + "; type help");
    return true;
}

void Console::print_vehicles(std::ostream& output) const {
    output << "ТРАНСПОРТ (по ID)\n";
    for (const Vehicle& vehicle : fleet_.vehicles()) {
        output << vehicle.id() << " | " << vehicle.model() << " | " << vehicle.kind()
               << " | " << vehicle.powertrain().name() << " | " << vehicle.passenger_capacity()
               << " пасс., " << vehicle.cargo_capacity_kg() << " кг | "
               << (fleet_.vehicle_available(vehicle.id()) ? "свободен" : "занят") << '\n';
    }
}
void Console::print_drivers(std::ostream& output) const {
    output << "ВОДИТЕЛИ (по ID)\n";
    for (const Driver& driver : fleet_.drivers()) {
        output << driver.id() << " | " << driver.name() << " | ";
        if (driver.can_drive(LicenseCategory::B)) output << 'B';
        if (driver.can_drive(LicenseCategory::C)) output << 'C';
        if (driver.can_drive(LicenseCategory::D)) output << 'D';
        output << " | " << (fleet_.driver_available(driver.id()) ? "свободен" : "занят") << '\n';
    }
}
void Console::print_routes(std::ostream& output) const {
    output << "МАРШРУТЫ (по ID)\n";
    for (const Route& route : fleet_.routes())
        output << route.id() << " | " << route.origin() << " — " << route.destination() << " | " << route.distance_km() << " км\n";
}
void Console::print_trips(std::ostream& output) const {
    output << "ПОЕЗДКИ (по ID)\n";
    for (const Trip& trip : fleet_.trips())
        output << trip.id() << " | " << trip.vehicle_id() << " | " << trip.driver_id()
               << " | " << trip.route().origin() << " — " << trip.route().destination()
               << " | " << to_string(trip.status()) << " | " << trip.quote().total.to_string() << " RUB\n";
}
void Console::print_report(std::ostream& output) const {
    const auto report = fleet_.report();
    output << "ОТЧЁТ ПАРКА\nТранспорт: " << report.vehicles << ", свободно: " << report.available_vehicles
           << "\nВодители: " << report.drivers << "\nМаршруты: " << report.routes
           << "\nplanned: " << report.planned << ", in_progress: " << report.in_progress
           << ", completed: " << report.completed << ", cancelled: " << report.cancelled
           << "\nСтоимость завершённых поездок: " << report.completed_cost.to_string() << " RUB\n";
}

int run_demo(std::ostream& output, std::ostream& errors) {
    Console console;
    std::istringstream valid{
        "vehicles\ndrivers\nroutes\nquote EV-02 R-01 2 20\n"
        "plan T-01 EV-02 D-02 R-01 2 20\nstart T-01\ncomplete T-01\n"
        "plan T-02 CAR-01 D-01 R-01 2 20\ncancel T-02\ntrips\nreport\n"};
    if (console.run(valid, output, errors, false) != 0) return 1;
    output << "\nПроверка ожидаемого отказа: перегруз легкового автомобиля.\n";
    std::istringstream invalid{"quote CAR-01 R-01 99 0\n"};
    // The domain failure is deliberately demonstrated, not ignored as success.
    return console.run(invalid, output, output, false) == 1 ? 0 : 1;
}

} // namespace transportpark::app
