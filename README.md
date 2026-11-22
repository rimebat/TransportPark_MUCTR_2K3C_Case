# Transport Park: Fleet Management MUCTR 2K3C Casе

Учебный кейс на C++: проектирование расширяемой объектной модели транспортного парка логистической компании с использованием наследования, полиморфизма, RAII, умных указателей, STL и unit-тестов.

## Lead: Lengnick Martha 

## Содержание

- [О проекте](#о-проекте)
- [Ключевая идея](#ключевая-идея)
- [Архитектура и объектная модель](#архитектура-и-объектная-модель)
- [Диаграмма классов](#диаграмма-классов)
- [Структура проекта](#структура-проекта)
- [Сборка](#сборка)
- [Быстрый старт](#быстрый-старт)
- [Контракты и инварианты](#контракты-и-инварианты)
- [Обработка ошибок](#обработка-ошибок)
- [Тестирование](#тестирование)
- [Задание повышенной сложности](#задание-повышенной-сложности-рефакторинг-плохого-кода)
- [Проектные решения](#проектные-решения)
- [Требования](#требования)

---

## О проекте

Логистическая компания эксплуатирует парк транспорта: легковые автомобили, грузовики, автобусы и электромобили. Все они имеют общие характеристики (идентификатор, модель, расход, вместимость), но различаются:

- расчётом расхода топлива/энергии на поездку;
- допустимой нагрузкой и пассажировместимостью;
- стоимостью поездки;
- правилами эксплуатации (например, ограничение по дальности для электромобилей).

**Главный вопрос кейса:** как спроектировать объектную модель так, чтобы программа была расширяемой и использовала возможности C++ для ООП безопасно и осмысленно?

**Цель:** реализовать библиотеку/приложение с чистой иерархией типов, полиморфным расчётом стоимости, строгими контрактами классов, RAII-управлением ресурсами, const-correctness и покрытием ключевой логики unit-тестами.

---

## Ключевая идея

Расчёт стоимости и расхода поездки — это **поведение, зависящее от типа транспорта**. Вместо ветвлений `if/else` по типу используется **виртуальный интерфейс**:

```cpp
class Vehicle {
public:
    virtual ~Vehicle() = default;

    virtual double tripCost(const Route& route) const = 0;
    virtual double fuelConsumption(const Route& route) const = 0;
    virtual int capacity() const = 0;
    virtual bool canOperate(const Route& route) const = 0;
};
```

Добавление нового типа транспорта (например, `Motorcycle`) не требует изменения существующего кода — только новый наследник, реализующий контракт. Это принцип **Open/Closed**.

---

## Архитектура и объектная модель

### Базовые абстракции

| Класс | Назначение |
|---|---|
| `Vehicle` | Абстрактный базовый класс транспорта. Определяет общий контракт. |
| `Car` | Легковой автомобиль. |
| `Truck` | Грузовик. |
| `Bus` | Автобус. |
| `ElectricVehicle` | Электромобиль. |
| `Driver` | Водитель с категориями прав и доступностью. |
| `Route` | Маршрут: расстояние, нагрузка, число пассажиров. |
| `Trip` | Поездка: транспорт + водитель + маршрут + результат расчёта. |
| `Fleet` | Парк: владение транспортом, подбор и назначение поездок. |

### Общие и специализированные свойства

**Общие (в `Vehicle`):** идентификатор, марка/модель, базовая стоимость км.

**Специализированные:**

- `Truck` — грузоподъёмность, повышенный расход под нагрузкой;
- `Bus` — пассажировместимость, тариф на пассажира;
- `ElectricVehicle` — ёмкость батареи, запас хода, стоимость кВт·ч;
- `Car` — базовые тарифы, ограничение по пассажирам.

### Наследование «является»

`Car`, `Truck`, `Bus`, `ElectricVehicle` наследуют `Vehicle` — каждый является транспортом и обязан реализовать его контракт. Наследование используется только там, где отражает отношение «является», а не для переиспользования кода.

### Владение и RAII

- `Fleet` хранит транспорт в `std::vector<std::unique_ptr<Vehicle>>` — **эксклюзивное владение**, автоматическое освобождение при разрушении.
- `Trip` не владеет `Vehicle`/`Driver`, а ссылается на них (`Vehicle&`, `Driver&`) — **не владеющее наблюдение**.
- Динамические ресурсы обёрнуты в RAII-классы; ручных `new/delete` нет.

### STL

- `std::vector`, `std::unordered_map`, `std::optional`, `std::string`;
- алгоритмы: `std::find_if`, `std::sort`, `std::accumulate`, `std::transform`.

### const-correctness

Все методы-наблюдатели помечены `const`; параметры передаются по `const&`; изменяющие операции отделены от чтения.

---

## Диаграмма классов

```mermaid
classDiagram
    class Vehicle {
        <<abstract>>
        #string id_
        #string model_
        #double baseCostPerKm_
        +tripCost(Route) double*
        +fuelConsumption(Route) double*
        +capacity() int*
        +canOperate(Route) bool*
        +id() string
    }
    class Car {
        +tripCost(Route) double
        +fuelConsumption(Route) double
        +capacity() int
        +canOperate(Route) bool
    }
    class Truck {
        +tripCost(Route) double
        +fuelConsumption(Route) double
        +capacity() int
        +canOperate(Route) bool
    }
    class Bus {
        +tripCost(Route) double
        +fuelConsumption(Route) double
        +capacity() int
        +canOperate(Route) bool
    }
    class ElectricVehicle {
        +tripCost(Route) double
        +fuelConsumption(Route) double
        +capacity() int
        +canOperate(Route) bool
    }
    class Driver {
        +string name
        +licenseCategory category
        +bool available
    }
    class Route {
        +double distanceKm
        +double cargoWeight
        +int passengers
    }
    class Trip {
        +Vehicle& vehicle
        +Driver& driver
        +Route route
        +double cost
        +bool feasible
    }
    class Fleet {
        -vector~unique_ptr~Vehicle~~ vehicles_
        +addVehicle(unique_ptr~Vehicle~)
        +findSuitable(Route) Vehicle*
        +assignTrip(Driver&, Route) Trip
    }

    Vehicle <|-- Car
    Vehicle <|-- Truck
    Vehicle <|-- Bus
    Vehicle <|-- ElectricVehicle
    Fleet o-- Vehicle
    Trip --> Vehicle
    Trip --> Driver
    Trip --> Route
```

> UML-исходник (PlantUML) — в `docs/class-diagram.puml`.

---

## Структура проекта

```
fleet-management/
├── CMakeLists.txt
├── README.md
├── include/
│   └── fleet/
│       ├── vehicle.hpp
│       ├── car.hpp
│       ├── truck.hpp
│       ├── bus.hpp
│       ├── electric_vehicle.hpp
│       ├── driver.hpp
│       ├── route.hpp
│       ├── trip.hpp
│       ├── fleet.hpp
│       └── exceptions.hpp
├── src/
│   ├── vehicle.cpp
│   ├── car.cpp
│   ├── truck.cpp
│   ├── bus.cpp
│   ├── electric_vehicle.cpp
│   ├── driver.cpp
│   ├── route.cpp
│   ├── trip.cpp
│   └── fleet.cpp
├── app/
│   └── main.cpp
├── tests/
│   ├── CMakeLists.txt
│   ├── test_car.cpp
│   ├── test_truck.cpp
│   ├── test_bus.cpp
│   ├── test_electric_vehicle.cpp
│   └── test_fleet.cpp
└── docs/
    ├── class-diagram.puml
    ├── api.md
    └── report.md
```

---

## Сборка

Требуется CMake ≥ 3.16 и компилятор с поддержкой C++17.

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```

Запуск приложения:

```bash
./build/fleet_app
```

Запуск тестов:

```bash
ctest --test-dir build --output-on-failure
```

---

## Быстрый старт

```cpp
#include "fleet/fleet.hpp"
#include "fleet/truck.hpp"
#include "fleet/car.hpp"

using namespace fleet;

int main() {
    Fleet fleet;
    fleet.addVehicle(std::make_unique<Truck>("T-01", "Volvo FH", 2.5, 20000.0));
    fleet.addVehicle(std::make_unique<Car>("C-01", "Toyota Corolla", 0.8));

    Route route{120.0, 15000.0, 0};
    Driver driver{"Иван Петров", LicenseCategory::C, true};

    auto trip = fleet.assignTrip(driver, route);
    std::cout << "Стоимость поездки: " << trip.cost() << " руб.\n";
    std::cout << "Расход: " << trip.fuelUsed() << " л/кВт·ч\n";
}
```

---

## Контракты и инварианты

**Vehicle**
- `id_` непустой и уникален в рамках `Fleet`;
- `baseCostPerKm_ >= 0`.

**Route**
- `distanceKm > 0`;
- `cargoWeight >= 0`;
- `passengers >= 0`.

**Truck**
- `cargoWeight <= payloadCapacityKg()`, иначе `CapacityExceededError`;
- расход растёт с нагрузкой.

**Bus**
- `passengers <= seatCount()`, иначе `CapacityExceededError`.

**ElectricVehicle**
- `distanceKm <= rangeKm()`, иначе `RangeExceededError`.

**Fleet**
- не содержит `nullptr`;
- идентификаторы транспорта уникальны (иначе `DuplicateVehicleError`).

---

## Обработка ошибок

```cpp
class FleetError : public std::runtime_error { ... };
class InvalidArgumentError : public FleetError { ... };
class CapacityExceededError : public FleetError { ... };
class RangeExceededError : public FleetError { ... };
class DuplicateVehicleError : public FleetError { ... };
class NoSuitableVehicleError : public FleetError { ... };
```

Правила:

- ошибки входных данных — `InvalidArgumentError` в конструкторе;
- бизнес-ограничения (груз/пассажиры/запас хода) — специализированные исключения;
- «нет подходящего транспорта» — `std::optional<Vehicle*>` либо `NoSuitableVehicleError`.

Исключения не используются для управления потоком в штатном сценарии.

---

## Тестирование

Unit-тесты на **Catch2** покрывают:

- корректность `tripCost` и `fuelConsumption` для каждого типа;
- граничные случаи: нулевой груз, максимальная загрузка, превышение вместимости;
- инварианты `Route` и валидацию аргументов;
- полиморфизм: единый вызов через `Vehicle&`;
- `Fleet`: добавление, дубликаты, подбор транспорта, `assignTrip`;
- поведение при исключениях (`REQUIRE_THROWS_AS`).

```
Test project .../build
    Start 1: test_car ............... Passed
    Start 2: test_truck ............. Passed
    Start 3: test_bus ............... Passed
    Start 4: test_electric_vehicle .. Passed
    Start 5: test_fleet ............. Passed
100% tests passed
```

---

## Задание повышенной сложности: рефакторинг «плохого» кода

В `docs/legacy/bad_fleet.cpp` приведена намеренно плохая реализация:

```cpp
// АНТИПАТТЕРН: тип зашит в условие, нарушает Open/Closed
double tripCost(const std::string& type, const Route& r) {
    if (type == "car")   return r.distanceKm * 0.8;
    else if (type == "truck") return r.distanceKm * 2.5 + r.cargoWeight * 0.01;
    else if (type == "bus")   return r.distanceKm * 1.5 + r.passengers * 30;
    else if (type == "electric") return r.distanceKm * 0.3;
}
```

**Недостатки:**

1. Нарушение Open/Closed: новый тип требует правки существующего кода.
2. Нет инкапсуляции: данные и поведение разделены.
3. Нет проверки инвариантов.
4. Строковые «типы» не типобезопасны.
5. Невозможно расширить поведение извне.
6. Дублирование условий в разных функциях.

**Рефакторинг:** введён абстрактный `Vehicle` с виртуальными методами; каждый тип — отдельный наследник. Логика расчёта и валидации перенесена в наследники. Функция `tripCost` заменена полиморфным вызовом `vehicle.tripCost(route)`.

---

## Проектные решения

| Решение | Обоснование |
|---|---|
| Абстрактный `Vehicle` с чистыми виртуальными методами | Единый контракт, полиморфизм, расширяемость. |
| `unique_ptr<Vehicle>` в `Fleet` | RAII, эксклюзивное владение, отсутствие утечек. |
| Ссылки в `Trip` на `Vehicle`/`Driver` | Поездка не владеет участниками. |
| Виртуальный деструктор в базе | Корректное удаление через указатель на базу. |
| `override` в наследниках | Защита от ошибок сигнатур. |
| Исключения для контрактов, `optional` для «не найдено» | Разделение ошибок и штатного результата. |
| `const`-методы для наблюдателей | Безопасность и ясность API. |
| Catch2 для тестов | Лёгкая интеграция с CMake/CTest. |

---

## Требования

- **C++17**;
- **CMake ≥ 3.16**;
- **Catch2 v3** (через `FetchContent`);
- GCC ≥ 9 / Clang ≥ 10 / MSVC ≥ 2019.

---

## Лицензия

Учебный проект. Свободно используется в образовательных целях.
