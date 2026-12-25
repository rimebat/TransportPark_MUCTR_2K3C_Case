# API и контракты v1.0

Публичные заголовки находятся в `include/transportpark`, namespace — `transportpark`, CMake target — `TransportPark::core`. API однопоточный; const-метод сам по себе не означает потокобезопасность при параллельной модификации парка.

## Пример использования

```cpp
#include "transportpark/fleet.hpp"
#include <memory>

using namespace transportpark;

int main() {
    Fleet fleet;
    fleet.add_vehicle(std::make_unique<Car>(
        "EV-01", "Electric sedan",
        std::make_unique<ElectricMotor>(17.0, Money{900}, 60.0),
        Money{1000}));
    fleet.add_driver(Driver{"D-01", "Driver", {LicenseCategory::B}});

    const Route route{"R-01", "Center", "Station", 12.0};
    const Load load{2, 20.0};
    const Quote estimate = fleet.vehicle("EV-01").quote(route, load);
    (void)estimate; // 13983 kopecks = 139.83 RUB

    const Trip& trip = fleet.plan_trip("T-01", "EV-01", "D-01", route, load);
    fleet.start_trip(trip.id());
    fleet.complete_trip(trip.id());
}
```

## Value objects

| Тип / операция | Контракт |
|---|---|
| `Money(int64_t kopecks = 0)` | Неотрицательные копейки, одна валюта RUB; отрицательное значение — `invalid_argument` |
| `Money::scaled(double)` | Конечный неотрицательный множитель; округление половины вверх до целой копейки; переполнение — `overflow_error` |
| `Money + Money` | Сложение с проверкой переполнения |
| `Money::to_string()` | Строка вида `123.45`, без валютного суффикса |
| `Route(id, origin, destination, km)` | Непустые строки; конечная длина > 0; данные доступны через const-геттеры |
| `Load{passengers, cargo_kg}` | Пассажиры — `size_t`, без водителя; конечный груз ≥ 0; `validate()` вызывается при оценке |
| `Driver(id, name, set<LicenseCategory>)` | Непустые ID/имя/набор; только B/C/D; `can_drive()` проверяет точное наличие категории |
| `EnergyEstimate` | Количество единиц, собственная строка единицы, цена энергии; built-in приводы возвращают `L` или `kWh` и optional<EnergyTariff> с нормой на 100 км, ценой и необязательной доступной батареей |
| `Quote` | `energy`, `service_cost`, `total`; плюс load_factor и service_per_km. Оценка не бронирует ресурсы |

`Load`, `Quote`, `EnergyEstimate` — простые значения. Их поля открыты для чтения/конструирования, но изменённая внешняя копия не меняет парк. Валидность нагрузки проверяется на границе `Vehicle::quote`. Строки проверяются на непустоту, без нормализации и удаления пробелов. При вводе подписанных чисел адаптер обязан проверить их до преобразования в `size_t`.

## Привод и формулы

`CombustionEngine(liters_per_100km, price_per_liter)` и `ElectricMotor(kwh_per_100km, price_per_kwh, usable_battery_kwh)` требуют положительных конечных значений расхода и ёмкости. Нулевая денежная цена допустима. `estimate(distance_km, load_factor)` требует положительных конечных расстояния и коэффициента.

```text
energy_units = distance_km / 100 × consumption_per_100km × load_factor
energy_cost = round_to_kopeck(energy_units × price_per_unit)
service_cost = round_to_kopeck(distance_km × service_per_km)
total = energy_cost + service_cost
```

| Транспорт | Коэффициент нагрузки | Вместимость | Категория |
|---|---|---|---|
| Car | `1 + 0.03 × passengers + 0.10 × cargo_kg / cargo_capacity_kg` | 1–8 пассажирских мест; положительный лимит груза; defaults 4 и 100 кг | B |
| Truck | `1 + 0.40 × cargo_kg / cargo_capacity_kg` | 0 пассажиров; положительный лимит груза | C |
| Bus | `1 + 0.25 × passengers / passenger_capacity` | Положительное число мест; 0 кг отдельно учтённого груза | D |

Коэффициенты — явно заданная учебная модель, не физическая калибровка. Нагрузка ровно на границе допустима. Электромотор отклоняет `energy_units > usable_battery_kwh`; равенство допустимо. Сравнение использует `double` без скрытого допуска и не моделирует остаток после прошлой поездки.

Пример: ДВС 8 л/100 км, 65 ₽/л, легковая машина с 2 пассажирами и 50 кг груза при лимите 100 кг, маршрут 100 км, обслуживание 10 ₽/км. Коэффициент = 1.11, расход = 8.88 л, энергия = 577.20 ₽, обслуживание = 1000 ₽, сумма = 1577.20 ₽.

`Vehicle::quote(route, load) const` сначала валидирует нагрузку, затем вызывает виртуальный привод и считает стоимость. Вызов не изменяет ресурсы и разрешён для уже занятой машины; бронирование выполняется отдельно. `kind()` и `IPowertrain::name()` нужны для представления, не для выбора формулы.

При добавлении привода `estimate()` должен возвращать конечные неотрицательные значения и собственную строку единицы; `name()` возвращает строку со сроком жизни не меньше срока жизни объекта. При добавлении транспорта ограничения публикуются через методы вместимости/категории, а коэффициент должен быть конечным и положительным на допустимых нагрузках.

## Fleet

| Метод | Эффект / ошибки |
|---|---|
| `add_vehicle(unique_ptr<Vehicle>)` | Передаёт владение; null — `invalid_argument`; дубликат — `DuplicateIdError`; при ошибке переданный объект уже потреблён и уничтожается |
| `add_driver(Driver)`, `add_route(Route)` | Сохраняют значения; дубликат ID — `DuplicateIdError` |
| `vehicle(id)`, `driver(id)`, `route(id)`, `trip(id)` | Возвращают `const T&`; неизвестный ID — соответствующий `*NotFound` |
| `vehicles()`, `drivers()`, `routes()`, `trips()` | Векторы `reference_wrapper<const T>`, отсортированные по ID; не продлевают жизнь объектов |
| `remove_vehicle(id)`, `remove_driver(id)` | Удаляют только ресурс без любой истории поездок; иначе `ResourceInUseError` |
| `remove_route(id)` | Удаляет запись реестра; копии маршрута внутри поездок остаются прежними |
| `vehicle_available(id)`, `driver_available(id)` | Нет брони в Planned/InProgress; неизвестный ID — соответствующий `*NotFound` |
| `plan_trip(id, vehicle_id, driver_id, Route, Load)` | Создаёт Planned и резервирует оба ресурса; возвращает `const Trip&`; неуспех не меняет парк |
| `plan_trip(id, vehicle_id, driver_id, route_id, Load)` | То же, но маршрут берётся из реестра; отсутствующий ID — `RouteNotFound` |
| `start_trip(id)` | Planned → InProgress |
| `complete_trip(id)` | InProgress → Completed; освобождает оба ресурса |
| `cancel_trip(id)` | Planned → Cancelled; освобождает оба ресурса |
| `report()` | Число ресурсов/состояний, доступные машины, сумма Completed; переполнение — `overflow_error` |

Добавление в `map` не инвалидирует ссылки; удаление записи инвалидирует ссылки на неё. Изменения статуса доступны только через Fleet. Любая история, включая отменённую поездку, защищает машину/водителя от удаления. Маршрут и цена внутри Trip — независимые значения: удаление/повторная регистрация маршрута не меняет старую поездку.

## Исключения

Все предметные ошибки наследуются от `FleetError : std::runtime_error`. Их можно ловить общим обработчиком или различать по типу.

| Тип | Ситуация |
|---|---|
| `VehicleNotFound`, `DriverNotFound`, `RouteNotFound`, `TripNotFound` | Неизвестный ID соответствующей сущности |
| `DuplicateIdError` | ID уже зарегистрирован |
| `OverloadError` | Превышение вместимости |
| `InsufficientEnergyError` | Поездка превышает доступную ёмкость батареи |
| `DriverCategoryError` | У водителя нет нужной категории |
| `ResourceBusyError` | Машина или водитель уже зарезервированы |
| `ResourceInUseError` | Попытка удалить машину/водителя с историей поездок |
| `InvalidTripState` | Недопустимый переход состояния |
| `std::invalid_argument` | Невалидные числа/строки, пустой ID, null-привод/машина, ошибка синтаксиса CLI |
| `std::overflow_error` | Переполнение энергии или денег |
| `std::bad_alloc` | Стандартная ошибка выделения памяти; не маскируется |

Диагностические тексты не являются машинными кодами протокола.

## Консольное приложение

`fleet_app` запускает интерактивный сеанс с 4 машинами, 4 водителями и 3 маршрутами. `--empty` создаёт пустой парк; `--batch` отключает приглашения и читает команды из stdin. Флаги можно совмещать. `--demo` выполняет демонстрацию и завершается; `--help` печатает справку. Эти два режима используются отдельно.

Каждая строка — одна команда. Строки с пробелами записываются в двойных кавычках; внутри допускается экранирование кавычки/обратной косой черты. Строка, первый непробельный символ которой `#`, является комментарием. Числа читаются целиком: отрицательное число пассажиров, переполнение, NaN/Inf, хвост вроде `12abc`, лишний аргумент и незакрытая кавычка отклоняются до изменения парка.

| Команда | Аргументы |
|---|---|
| `add-car` | `ID MODEL DRIVE RATE PRICE SERVICE SEATS CARGO [BATTERY]` |
| `add-truck` | `ID MODEL DRIVE RATE PRICE SERVICE CARGO [BATTERY]` |
| `add-bus` | `ID MODEL DRIVE RATE PRICE SERVICE SEATS [BATTERY]` |
| `add-driver` | `ID NAME CATEGORIES`, например `D1 Иван BC` |
| `add-route` | `ID ORIGIN DESTINATION KM` |
| `remove-vehicle`, `remove-driver`, `remove-route` | `ID` |
| `quote` | `VEHICLE ROUTE PASSENGERS CARGO` |
| `plan` | `TRIP VEHICLE DRIVER ROUTE PASSENGERS CARGO` |
| `start`, `complete`, `cancel` | `TRIP` |
| `vehicles`, `drivers`, `routes`, `trips`, `report`, `help`, `quit` | Без аргументов |

`DRIVE` — `combustion` или `electric`; `RATE` — л/100 км или кВт·ч/100 км; `PRICE` — копейки за единицу энергии; `SERVICE` — копейки за км; `CARGO` — кг; `BATTERY` обязателен только для electric и измеряется в кВт·ч. Пассажиры не включают водителя. Расстояния/вещественные параметры вводятся с точкой.

Ожидаемые ошибки перехватываются внутри командного цикла; после них можно продолжать работу. Возврат: 0 — все команды успешны; 1 — была ошибка команды или выполнения; 2 — неверные флаги запуска. EOF завершает сеанс нормально; повреждённый поток ввода — ошибка. В `--demo` специально показанный отказ по перегрузу считается успешной демонстрацией.

Команды вызывают библиотеку в текущем процессе и сразу меняют доступные данные. Постоянного хранения между запусками нет. Полный пример ввода — `examples/session.txt`.

## Локальный адаптер

Команда `fleet_bridge < examples/dispatch.txt` возвращает объект с массивами vehicles, drivers, routes, trips и полем report. `fleet_bridge compare R-01 2 20 < examples/dispatch.txt` возвращает массив оценок. Целочисленные суммы передаются в копейках. Стандартный вывод содержит JSON при успехе, при отказе диагностическое сообщение попадает в stderr и код возврата ненулевой.

`POST /api` принимает application/json на 127.0.0.1. Имена операций соответствуют CLI. Параметры передаются как массив отдельных строк. Кавычки и обратная косая черта экранируются адаптером. Объём запроса до 8191 байта. Номера создаются интерфейсом из заглавных латинских букв, цифр и дефиса.

| Запрос | Результат |
|---|---|
| `{"op":"state"}` | Состояние из C++ и revision текущего файла |
| `{"op":"compare","args":["R-01","2","20"]}` | prices с id и quote либо кодом capacity, battery, overflow |
| `{"op":"plan","args":["T-110","EV-02","D-02","R-01","2","20"],"revision":"…"}` | Новое состояние с бронью и следующая revision |
| start, complete, cancel | Один аргумент с номером рейса и текущая revision |
| add-*, remove-* | Аргументы консольной команды в прежнем порядке и текущая revision |
| reset | Восстановление исходной смены с проверкой revision |

Проверка версии и сохранение выполняются под одной блокировкой. Ошибка в данных возвращает HTTP 400 и поле error. Ошибка доступа к локальному процессу или файлу возвращает HTTP 500. Схема города использует условные линии, расстояние поступает только из Route.
