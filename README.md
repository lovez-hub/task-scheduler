# Task Scheduler

Планировщик зависимых вычислений на C++23. Метод `add` регистрирует задачу, а `getFutureResult` позволяет передать её будущий результат другой задаче. Можно запросить конкретный результат через `getResult` или выполнить все задачи через `executeAll`.

Решение учебной задачи ИТМО. Основной класс [TTaskScheduler](lib/scheduler.h) использует собственные [Any](lib/any.h) и [шаблоны для работы с типами](lib/type_traits.h).

## Сборка и запуск примера

Нужны CMake 3.20+ и компилятор C++23.

```sh
cmake -S . -B build
cmake --build build
./build/task-scheduler
```

Первые две задачи возвращают ширину и высоту прямоугольника. Третья перемножает результаты и возвращает площадь — `42`.

## Тесты

Для сборки тестов установите GoogleTest так, чтобы CMake находил пакет `GTest`.

```sh
cmake -S . -B build -DBUILD_TESTING=ON
cmake --build build
ctest --test-dir build --output-on-failure
```
