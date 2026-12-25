# Архитектура и проектные решения

## Слои и зависимости

Ядро не зависит от браузера, файлов, JSON, HTTP и внешних сервисов. `app/main.cpp` выбирает режим запуска; `app/console.cpp` разбирает ввод, создаёт конкретные объекты и вызывает `Fleet`. Сервис владеет ресурсами и управляет жизненным циклом поездки. Ввод сразу изменяет состояние процесса, а отчёты читают это же состояние.

```mermaid
classDiagram
    class Vehicle {
        <<abstract>>
        -string id_
        -string model_
        -unique_ptr~IPowertrain~ powertrain_
        -Money service_per_km_
        +quote(Route, Load) Quote
        +required_category()* LicenseCategory
        +passenger_capacity()* size_t
        +cargo_capacity_kg()* double
        #load_factor(Load)* double
    }
    class Car {
        -size_t passenger_capacity_
        -double cargo_capacity_kg_
    }
    class Truck {
        -double cargo_capacity_kg_
    }
    class Bus {
        -size_t passenger_capacity_
    }
    class IPowertrain {
        <<interface>>
        +estimate(distance_km, load_factor)* EnergyEstimate
        +name()* string_view
    }
    class CombustionEngine {
        -double liters_per_100km_
        -Money price_per_liter_
    }
    class ElectricMotor {
        -double kwh_per_100km_
        -Money price_per_kwh_
        -double usable_battery_kwh_
    }
    class Fleet {
        -map vehicles_
        -map drivers_
        -map trips_
        -map routes_
        +add_route(Route)
        +remove_vehicle(id)
        +remove_driver(id)
        +remove_route(id)
        +report() FleetReport
        +plan_trip(...) Trip
        +start_trip(id)
        +complete_trip(id)
        +cancel_trip(id)
    }
    class Trip {
        -string vehicle_id_
        -string driver_id_
        -TripStatus status_
        -Quote quote_
    }
    class Driver {
        -set~LicenseCategory~ categories_
        +can_drive(category) bool
    }
    class Route {
        -string origin_
        -string destination_
        -double distance_km_
    }
    class Load {
        +size_t passengers
        +double cargo_kg
        +validate()
    }
    class Money {
        -int64_t kopecks_
        +scaled(quantity) Money
    }
    class Console
    class FleetReport
    class Quote
    class EnergyTariff
    EnergyEstimate *-- "0..1" EnergyTariff
    class EnergyEstimate
    Vehicle <|-- Car
    Vehicle <|-- Truck
    Vehicle <|-- Bus
    IPowertrain <|-- CombustionEngine
    IPowertrain <|-- ElectricMotor
    Vehicle "1" *-- "1" IPowertrain
    Fleet "1" *-- "0..*" Vehicle
    Fleet "1" *-- "0..*" Driver
    Fleet "1" *-- "0..*" Trip
    Fleet "1" *-- "0..*" Route : registry
    Console "1" *-- "1" Fleet
    Fleet --> FleetReport
    Trip "1" *-- "1" Route : snapshot
    Trip "1" *-- "1" Load
    Trip "1" *-- "1" Quote
    Trip --> Vehicle : vehicle_id
    Trip --> Driver : driver_id
    Quote *-- EnergyEstimate
    Quote *-- Money
    Vehicle --> Money
```

## Состояния поездки

```mermaid
stateDiagram-v2
    [*] --> Planned: plan_trip
    Planned --> InProgress: start_trip
    InProgress --> Completed: complete_trip
    Planned --> Cancelled: cancel_trip
    Completed --> [*]
    Cancelled --> [*]
```

`Planned` и `InProgress` резервируют оба ресурса. `Completed` и `Cancelled` — конечные состояния. Доступность вычисляется из поездок, поэтому нет второго флага `busy`, который может рассинхронизироваться с бронированием. До единственной вставки в `map` `plan_trip` проверяет ID, существование ресурсов, разрешение водителя, отсутствие конфликта, нагрузку, энергию и сумму. При любой ошибке новое бронирование не появляется.

## ADR-001: две независимые оси вместо ElectricVehicle

Назначение представлено наследованием `Vehicle → Car/Truck/Bus`; привод представлен композицией `Vehicle → IPowertrain`. Один `ElectricMotor` применим к легковому автомобилю, грузовику и автобусу с разными параметрами. Плюс — нет комбинаторного роста классов. Цена — дополнительная аллокация и виртуальный вызов, приемлемые для учебного диспетчерского приложения.

`ElectricCar : Car` здесь не добавляет поведения; `Car` помечен `final`. LSP обеспечивается общим контрактом `Vehicle::quote`: ограничения публикуются методами вместимости, а несовместимые запросы отклоняются установленными исключениями. Из самого факта наследования соблюдение LSP не следует; соответствие проверяется поведением и тестами.

## ADR-002: владение через unique_ptr

`Fleet` — единственный владелец транспорта, `Vehicle` — единственный владелец привода. `shared_ptr` не требуется: совместного владения нет. Виртуальные деструкторы обеспечивают корректное уничтожение производных объектов. `Vehicle` нельзя копировать или перемещать как объект: это предотвращает slicing и изменение идентичности; перемещается владеющий `unique_ptr`.

`Driver`, `Route`, `Load`, `Money`, `Quote` — значения. `Trip` хранит ID машины и водителя, копию маршрута и цены. Это предотвращает циклы владения и зависимость истории от будущих изменений тарифа. `EnergyEstimate::unit` — собственная строка, чтобы снимок не удерживал чужой `string_view`.

## ADR-003: Fleet как граница изменений

Из реестров выдаются только const-ссылки; статусы изменяет Fleet через закрытые методы Trip. В `map` стабильные ссылки при добавлении элементов и предсказуемый порядок обхода для демо. Поиск объекта — O(log N); проверка доступности — O(T) по числу поездок. Для небольшой учебной модели это проще и надёжнее отдельного индекса брони. При масштабировании индекс добавляется вместе с транзакционным обновлением и тестами согласованности.

Ссылки действуют до удаления соответствующей записи или уничтожения парка. Удаление других записей их не инвалидирует. Машины и водители с любой историей поездок защищены от удаления; маршрут можно удалить, так как Trip владеет его копией. `reference_wrapper<const T>` в списках не продлевает жизнь объектов. Сервис однопоточный; HTTP-адаптер сериализует изменения на уровне целого сценария.

## ADR-004: деньги в целых копейках

Физические величины хранятся в `double`, денежная сумма — в неотрицательном `int64_t`. Стоимость энергии и обслуживания округляется отдельно до копейки (половина вверх), затем безопасно складывается. NaN, бесконечность, отрицательные значения и переполнение отклоняются. Это фиксирует точность хранения; вычисление физического расхода всё ещё использует приближённую арифметику floating point.

## ADR-005: исключения и гарантии

Неуспешная конструкция не создаёт объект. `plan_trip` даёт сильную гарантию для состояния Fleet; неуспешный переход оставляет прежний статус. `add_vehicle` принимает владение по значению: при ошибке регистрации переданный объект уничтожается, прежнее содержимое парка сохраняется. Это важно учитывать вызывающему коду.

Для доменных отказов введён `FleetError : std::runtime_error`: `VehicleNotFound`, `DriverNotFound`, `RouteNotFound`, `TripNotFound`, `DuplicateIdError`, `OverloadError`, `InsufficientEnergyError`, `DriverCategoryError`, `ResourceBusyError`, `ResourceInUseError`, `InvalidTripState`. Числовые инварианты используют `invalid_argument` и `overflow_error`. Console перехватывает ожидаемые ошибки отдельно для каждой команды; `main` перехватывает оставшиеся `std::exception` и возвращает ненулевой код. Методы, способные выделять память или считать цену, не помечены `noexcept`.

## ADR-006: исполняемое приложение с живым состоянием

`fleet_app` владеет Console, а Console — Fleet. Парсинг и вывод отделены от домена; тесты передают строки через `istream`/`ostream`, а проверка процесса запускает настоящий executable. Создание объектов по текстовому имени типа находится только в фабрике консольного адаптера. Команды не содержат формул стоимости.

Доступны интерактивный режим, пустой старт, пакетное чтение stdin и автоматическая демонстрация. Сеанс продолжается после ошибочной команды; итоговый код сообщает об ошибках. Подготовленные JSON-файлы, браузер и HTTP-сервер не нужны.

В отчёте суммируется стоимость только Completed. Отменённые и активные поездки показываются отдельными счётчиками. При переполнении суммы отчёт отклоняется без изменения парка. История хранится в памяти до завершения приложения.

## ADR-007. Локальная диспетчерская

```mermaid
flowchart LR
  Browser[web] -->|POST /api| Server[dispatch.py]
  Server -->|команды через stdin| Bridge[fleet_bridge]
  Bridge --> Console
  Console --> Fleet
  Server -->|успех| Journal[shift.txt]
  Journal -->|повторное чтение| Server
```

Браузер передаёт действие и номер версии. Обработчик под блокировкой читает текущий журнал, проверяет версию и передаёт кандидата новому экземпляру C++ через stdin. При ошибке изменения временного парка отбрасываются. При успехе результат сериализуется в JSON, файл заменяется через временный файл в том же каталоге. Версия вычисляется по содержимому журнала. Устаревший запрос требует обновить вкладку. Один пользователь запускает один сервер для одного файла.

Команда compare передаёт маршрут и нагрузку без записи. C++ перебирает константные ссылки на транспорт и возвращает Quote или причину отказа отдельно для каждой машины. Снимок хранит коэффициент, норму, цены и батарею для объяснения суммы даже после завершения. Пользовательский интерфейс не назначает тариф задним числом.

Цена простоты — новый процесс и воспроизведение истории на запрос. Планирование T рейсов может потребовать квадратичного числа проверок брони. Это подходит для учебной смены. Для промышленной реализации нужны индекс активных броней, долговечное транзакционное хранилище и единый процесс управления состоянием.

## Осознанно отложено

Общая база данных, параллельное изменение Fleet, календарь бронирования, списание топлива/заряда, ремонт, настоящие документы водителя, интеграции, геоданные, платежи. `std::variant` также допустим для закрытого набора приводов, но виртуальный интерфейс лучше показывает требуемый в ТЗ полиморфизм и допускает добавление реализации без изменения центрального visitor.
