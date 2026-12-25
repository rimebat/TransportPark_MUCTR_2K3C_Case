#include "console.hpp"
#include <exception>
#include <iostream>
#include <locale>
#include <string_view>

int main(int argc, char** argv) {
    try {
        bool empty = false;
        bool batch = false;
        bool demo = false;
        for (int i = 1; i < argc; ++i) {
            const std::string_view option{argv[i]};
            if (option == "--empty" && !empty) empty = true;
            else if (option == "--batch" && !batch) batch = true;
            else if (option == "--demo" && !demo) demo = true;
            else if (option == "--help" && argc == 2) {
                std::cout << "Usage: fleet_app [--empty] [--batch] | --demo | --help\n";
                transportpark::app::Console::print_help(std::cout);
                return 0;
            } else {
                std::cerr << "Usage: fleet_app [--empty] [--batch] | --demo | --help\n";
                return 2;
            }
        }
        if (demo && (empty || batch)) {
            std::cerr << "--demo cannot be combined with --empty or --batch\n";
            return 2;
        }
        std::cout.imbue(std::locale::classic());
        if (demo) return transportpark::app::run_demo(std::cout, std::cerr);
        transportpark::app::Console console{!empty};
        if (!batch) {
            std::cout << "TransportPark — управление транспортным парком\n"
                      << (empty ? "Создан пустой парк.\n" : "Загружены 4 машины, 4 водителя и 3 маршрута. Поездок пока нет.\n")
                      << "help — команды и примеры; quit — выход. Данные живут до выхода из программы.\n";
        }
        return console.run(std::cin, std::cout, std::cerr, !batch);
    } catch (const std::exception& error) {
        std::cerr << "Критическая ошибка: " << error.what() << '\n';
        return 1;
    }
}
