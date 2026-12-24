#pragma once

#include "transportpark/fleet.hpp"
#include <iosfwd>
#include <string>
#include <vector>

namespace transportpark::app {

/// A thin command adapter; Fleet remains the sole owner of domain state.
class Console final {
public:
    explicit Console(bool demo_data = true);
    /// Continue after input/domain errors; return 1 if any command failed.
    int run(std::istream& input, std::ostream& output, std::ostream& errors, bool prompts = true);
    [[nodiscard]] const Fleet& fleet() const noexcept { return fleet_; }
    static void print_help(std::ostream& output);
private:
    bool execute(const std::vector<std::string>& args, std::ostream& output);
    void print_vehicles(std::ostream& output) const;
    void print_drivers(std::ostream& output) const;
    void print_routes(std::ostream& output) const;
    void print_trips(std::ostream& output) const;
    void print_report(std::ostream& output) const;
    Fleet fleet_;
};

int run_demo(std::ostream& output, std::ostream& errors);

} // namespace transportpark::app
