# Архитектура QuantLab (C4)

## L1. Контекст

```mermaid
flowchart LR
   U["Исследователь"] -->|"CSV цен / запуск демо"| Q["QuantLab"]
   Q -->|"CSV индикаторов и диагностика"| U
```

QuantLab работает локально, без учётных данных и внешних сервисов.

## L2. Контейнеры

```mermaid
flowchart LR
   D["Файл или stdin"] --> A["quantlab_cli (C++17)"]
   A -->|"связывает и вызывает"| L["libquantlab (C++17, static)"]
   A --> O["stdout: CSV; stderr: ошибки"]
   H["Старый quantlab_demo"] --> L
```

Старый demo по-прежнему вызывает пакетные функции. Новый CLI использует
потоковый интерфейс той же библиотеки.

## L3. Компоненты и направление зависимостей

```mermaid
flowchart LR
    subgraph CLI["quantlab_cli"]
        M["main / сборка зависимостей"]
        C["CsvSource"]
        O["CsvSink"]
        M --> C
        M --> O
    end
    subgraph CORE["libquantlab"]
        P["ObservationSource (порт)"]
        S["SignalSink (порт)"]
        R["process_series"]
        I["IndicatorStream"]
        B["Пакетный API analytics"]
        R --> P
        R --> I
        R --> S
    end
    M --> R
    C -->|"реализует"| P
    O -->|"реализует"| S
```

Один вызов `next()` возвращает наблюдение; движок проверяет вход и обновляет
состояние; `write()` получает вычисленную строку. Адаптеры зависят от
публичных интерфейсов, но ядро не знает о CSV, файлах и консоли. Цель
`check-architecture` защищает от прямых локальных include-путей в адаптеры;
это проверка соглашения о слоях, а не общий анализ связей.

Решения: [граница ядра и адаптеров](adr/0001-ports.md),
[потоковые расчёты и прогрев](adr/0002-stream.md),
[ошибки и ограничения ввода](adr/0003-csv.md).
