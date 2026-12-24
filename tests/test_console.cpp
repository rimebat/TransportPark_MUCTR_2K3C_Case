#include "console.hpp"
#include <functional>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

using transportpark::app::Console;

namespace {
void check(bool value, const std::string& detail) {
    if (!value) throw std::runtime_error(detail);
}
void contains(const std::string& text, const std::string& expected) {
    check(text.find(expected) != std::string::npos, "Missing output: " + expected + "\nActual: " + text);
}
struct Result { int code; std::string output; std::string errors; };
Result run(const std::string& commands, bool seeded = false) {
    Console console{seeded};
    std::istringstream input{commands};
    std::ostringstream output;
    std::ostringstream errors;
    const auto code = console.run(input, output, errors, false);
    return {code, output.str(), errors.str()};
}
} // namespace

int main() {
    const std::vector<std::pair<std::string, std::function<void()>>> tests{
        {"create all vehicle types and complete a user trip", [] {
            const auto r = run(
                "add-car EV \"Custom electric car\" electric 17 900 1000 4 100 60\n"
                "add-car C Sedan combustion 8 6500 1200 4 100\n"
                "add-truck T Truck combustion 22 7000 2500 5000\n"
                "add-bus B Bus electric 95 900 3000 40 240\n"
                "add-driver D \"Driver Name\" BCD\n"
                "add-route R \"Home street\" Station 12\n"
                "vehicles\ndrivers\nroutes\nquote EV R 2 20\n"
                "plan MY-TRIP EV D R 2 20\nstart MY-TRIP\ncomplete MY-TRIP\ntrips\nreport\nquit\n");
            check(r.code == 0 && r.errors.empty(), r.errors);
            contains(r.output, "Custom electric car");
            contains(r.output, "Driver Name | BCD");
            contains(r.output, "MY-TRIP: completed");
            contains(r.output, "139.83 RUB");
            contains(r.output, "Транспорт: 4, свободно: 4");
            contains(r.output, "Стоимость завершённых поездок: 139.83 RUB");
        }},
        {"bad numeric input cannot mutate the registry", [] {
            const auto r = run(
                "add-car A M combustion 8 6500 1200 -1 100\n"
                "add-car A M combustion 8 6500 1200 184467440737095516160 100\n"
                "add-car A M combustion 8 -1 1200 4 100\n"
                "add-car A M combustion 8 6500 1200 4 nan\n"
                "add-route R A B 12junk\n"
                "add-route R A B inf\n"
                "add-route R A B -1\nreport\n"
                "add-route VALID A B 12\nroutes\n");
            check(r.code == 1, "Expected nonzero after rejected input");
            contains(r.errors, "Ошибка ввода");
            contains(r.output, "Транспорт: 0, свободно: 0");
            contains(r.output, "Маршруты: 0");
            contains(r.output, "VALID | A — B | 12");
        }},
        {"domain errors are handled and later commands still work", [] {
            const auto r = run(
                "quote CAR-01 R-01 99 0\nquote EV-02 R-03 2 20\n"
                "plan BAD TRK-03 D-01 R-01 0 100\n"
                "plan GOOD CAR-01 D-01 R-01 2 20\n"
                "plan CONFLICT CAR-01 D-02 R-01 2 20\n"
                "complete GOOD\nstart GOOD\ncomplete GOOD\nreport\n", true);
            check(r.code == 1, "Expected error status");
            contains(r.errors, "Load exceeds vehicle capacity");
            contains(r.errors, "Route exceeds usable battery capacity");
            contains(r.errors, "Driver category does not match vehicle");
            contains(r.errors, "already reserved");
            contains(r.output, "completed: 1");
            contains(r.output, "Транспорт: 4, свободно: 4");
        }},
        {"parsing rejects extra arguments, malformed quoting and unsigned negatives", [] {
            const auto r = run(
                "add-route X \"unclosed\n"
                "add-route X \"A\"suffix B 1\n"
                "add-route X A B 12 extra\n"
                "quote CAR-01 R-01 -1 0\n"
                "plan BAD CAR-01 D-01 R-01 2 20 extra\n"
                "quit extra\nreport\n", true);
            check(r.code == 1, "Expected input failure");
            contains(r.errors, "Unclosed quoted string");
            contains(r.errors, "Expected whitespace");
            contains(r.errors, "Wrong argument count");
            contains(r.output, "Маршруты: 3");
            contains(r.output, "planned: 0, in_progress: 0, completed: 0, cancelled: 0");
        }},
        {"deletion and cancellation are exposed in the application", [] {
            const auto r = run(
                "remove-vehicle CAR-01\nremove-driver D-01\nremove-route R-03\n"
                "plan T EV-02 D-02 R-01 2 20\ncancel T\n"
                "remove-vehicle EV-02\nremove-driver D-02\n"
                "remove-route R-01\ntrips\nreport\n", true);
            check(r.code == 1, "Used resources must be protected");
            contains(r.errors, "referenced by trip history");
            contains(r.output, "T: cancelled");
            contains(r.output, "Центр — Вокзал | cancelled | 139.83 RUB");
            contains(r.output, "Транспорт: 3, свободно: 3");
            contains(r.output, "Стоимость завершённых поездок: 0.00 RUB");
        }},
        {"duplicates and unknown IDs do not crash the command loop", [] {
            const auto r = run(
                "add-route R-01 A B 2\nstart missing\nquote missing R-01 0 0\n"
                "plan T CAR-01 missing R-01 0 0\nquote CAR-01 missing 0 0\n"
                "nonsense\nreport\n", true);
            check(r.code == 1, "Expected errors");
            contains(r.errors, "Duplicate route ID");
            contains(r.errors, "Trip not found");
            contains(r.errors, "Vehicle not found");
            contains(r.errors, "Driver not found");
            contains(r.errors, "Route not found");
            contains(r.errors, "Unknown command");
            contains(r.output, "Маршруты: 3");
        }},
        {"EOF, comments and quit are clean exits", [] {
            const auto empty = run("");
            check(empty.code == 0 && empty.errors.empty(), "EOF must exit cleanly");
            const auto r = run("  # comment\n\n  \r\nhelp\nquit\nnonsense\n");
            check(r.code == 0 && r.errors.empty(), r.errors);
            contains(r.output, "add-car");
        }},
        {"state persists across commands and stream failures are fatal", [] {
            Console console{false};
            std::istringstream first{"add-route R A B 12\n"};
            std::istringstream second{"routes\n"};
            std::ostringstream output;
            std::ostringstream errors;
            check(console.run(first, output, errors, false) == 0, "first session");
            check(console.run(second, output, errors, false) == 0, "second session");
            contains(output.str(), "R | A — B | 12");
            std::istringstream broken;
            broken.setstate(std::ios::badbit);
            bool failed = false;
            try { (void)console.run(broken, output, errors, false); }
            catch (const std::runtime_error&) { failed = true; }
            check(failed, "I/O failure must not look like clean EOF");
        }}
    };
    std::size_t failed = 0;
    for (const auto& test : tests) {
        try { test.second(); std::cout << "PASS " << test.first << '\n'; }
        catch (const std::exception& error) { ++failed; std::cerr << "FAIL " << test.first << ": " << error.what() << '\n'; }
    }
    std::cout << tests.size() - failed << '/' << tests.size() << " CLI scenarios passed\n";
    return failed == 0 ? 0 : 1;
}
