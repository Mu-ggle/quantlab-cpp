# QuantLab: C++17 и автоматизация инженерного цикла

[![CI](https://github.com/Mu-ggle/quantlab-cpp/actions/workflows/ci.yml/badge.svg)](https://github.com/Mu-ggle/quantlab-cpp/actions/workflows/ci.yml)
[![C++17](https://img.shields.io/badge/C%2B%2B-17-blue.svg)](https://en.cppreference.com/w/cpp/17)

Учебная библиотека для анализа финансовых временных рядов: простые
доходности, скользящее среднее, выборочная годовая волатильность и
максимальная просадка. Демо использует фиксированный небольшой ряд цен,
поэтому не требует API-ключей, рыночных данных или внешних сервисов.

**[Документация Doxygen](https://Mu-ggle.github.io/quantlab-cpp/)** ·
**[Запуски CI и результаты benchmark](https://github.com/Mu-ggle/quantlab-cpp/actions/workflows/ci.yml)** ·
**[中文项目文档](README.zh-CN.md)**

## Быстрая приёмка

**Два сценария:** воспроизвести результат на примере и убедиться, что ошибка
во входных данных не повреждает уже сохранённый отчёт. Команды выполняются
из корня репозитория; оба сценария сохраняют отчёты только во временную папку.

Если CLI ещё не собран (нужны CMake ≥ 3.22 и компилятор C++17):

```text
cmake -S . -B build-acceptance -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF -DQUANTLAB_BUILD_BENCHMARKS=OFF
cmake --build build-acceptance --config Release --target quantlab_cli
```

<details>
<summary>Linux / macOS (sh)</summary>

```sh
(
  set -eu
  cli=./build-acceptance/quantlab_cli
  tmp=$(mktemp -d)
  report="$tmp/indicators.csv"

  "$cli" --csv examples/prices.csv --sma 3 --ema 3 --rsi 2 \
    --periods 252 --max-gap-days 4 --out "$report"
  sed -n '4p' "$report"

  cp "$report" "$tmp/before.csv"
  printf 'date,close\n2026-01-05,100\n2026-01-06,102\n2026-02-30,101\n' > "$tmp/bad.csv"
  status=0
  "$cli" --csv "$tmp/bad.csv" --periods 252 --max-gap-days 4 --out "$report" || status=$?
  test "$status" -eq 1
  cmp "$tmp/before.csv" "$report"
  printf 'OK: exit %s, report unchanged (%s)\n' "$status" "$report"
)
```

</details>

<details>
<summary>Windows (PowerShell)</summary>

```powershell
$cli = '.\build-acceptance\Release\quantlab_cli.exe'
if (-not (Test-Path -LiteralPath $cli)) { $cli = '.\build-acceptance\quantlab_cli.exe' }
$tmp = Join-Path ([IO.Path]::GetTempPath()) ('quantlab-acceptance-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $tmp | Out-Null
$report = Join-Path $tmp 'indicators.csv'

& $cli --csv examples/prices.csv --sma 3 --ema 3 --rsi 2 --periods 252 --max-gap-days 4 --out $report
if ($LASTEXITCODE -ne 0) { throw 'Valid example failed' }
Get-Content -LiteralPath $report -TotalCount 4 | Select-Object -Last 1

$before = (Get-FileHash -LiteralPath $report -Algorithm SHA256).Hash
$bad = Join-Path $tmp 'bad.csv'
[IO.File]::WriteAllText($bad, ('date,close','2026-01-05,100','2026-01-06,102','2026-02-30,101' -join [Environment]::NewLine))
& $cli --csv $bad --periods 252 --max-gap-days 4 --out $report
$status = $LASTEXITCODE
if ($status -ne 1 -or (Get-FileHash -LiteralPath $report -Algorithm SHA256).Hash -ne $before) {
    throw 'Expected exit code 1 and an unchanged report'
}
"OK: exit $status, report unchanged ($report)"
```

</details>

**Ожидаемый результат.** Для третьего наблюдения (`2026-01-07`):
SMA = 101, RSI ≈ 66,67, просадка ≈ 0,98 % (около `0.009804` в CSV).
Затем ожидается диагностика `CSV line 4`, код выхода 1 и строка
`OK: exit 1, report unchanged`. Эти сценарии также проверяются
[сквозным тестом CLI](tests/cli_checks.cmake).

## Второй этап: потоковый анализ цен

Первая работа настроила инженерный цикл. Теперь тот же репозиторий
содержит готовый сценарий: входной CSV → проверка наблюдений → обновление
индикаторов → CSV результата. Библиотека и старое демо сохранены.

```sh
./build/quantlab_cli --csv examples/prices.csv --sma 3 --ema 3 --rsi 2 --periods 252 --max-gap-days 4 --out indicators.csv
./build/quantlab_cli --demo --sma 3 --ema 3 --rsi 2
```

Для Windows с Visual Studio (PowerShell):

```powershell
.\build\Release\quantlab_cli.exe --csv examples/prices.csv --sma 3 --ema 3 --rsi 2 --periods 252 --max-gap-days 4 --out indicators.csv
if ($LASTEXITCODE -eq 0) { python scripts/plot_indicators.py indicators.csv examples/indicator-chart.svg }
```

`--out` сохраняет CSV в UTF-8 без перекодирования оболочкой. Если в Windows
PowerShell 5.1 нужен именно stdout, используйте `| Out-File -Encoding utf8 -FilePath indicators.csv`
вместо `>` и проверяйте `$LASTEXITCODE`. Ввод из stdin: `--csv -`.
Пример полностью синтетический.
Для 7 января 2026 г. входные цены 100, 102, 101 дают SMA и EMA 101,
RSI ≈ 66,67 и просадку ≈ 0,98 %. EMA и RSI не выдают данные до прогрева.

| Поле | Смысл |
|---|---|
| `simple_return`, `log_return` | Простая и логарифмическая доходность; пустые на первой строке |
| `sma`, `ema` | Среднее окна и экспоненциальное среднее, оба после полного начального окна |
| `rsi` | RSI Уайлдера; первое значение после окна изменений, 50 для плоского ряда |
| `annualized_volatility` | Расширяющееся выборочное стандартное отклонение простых доходностей, умноженное на корень из числа периодов; минимум две доходности, требуется явная настройка частоты |
| `drawdown`, `maximum_drawdown` | Текущая и максимальная просадка как доли (0,20 = 20 %) |

По умолчанию: SMA 20, EMA 20, RSI 14; столбец годовой волатильности пуст,
а в stderr выводится предупреждение. Чтобы включить расчёт, задайте
`--periods N` (наблюдений в году) и `--max-gap-days N` (наибольший допустимый
промежуток в календарных днях). `252` и `4` здесь выбраны для демонстрации
дневных данных, а не для любого рынка. При превышении заданного промежутка
CLI предупреждает один раз и оставляет годовую волатильность пустой с
этой даты до конца ряда; остальные показатели продолжают рассчитываться.
Этот порог не проверяет биржевой календарь и не обнаруживает каждый пропуск.

Коды выхода: 0 — успех, 1 — ошибка данных/ввода-вывода, 2 — неверные аргументы.
Ошибки данных содержат номер исходной строки CSV. stdout может содержать
частичный результат, тогда как `--out FILE` подменяет целевой файл только
после успешной обработки и закрытия временного. Не указывайте входной файл
в качестве выхода.

![Синтетические цены, SMA и EMA](examples/indicator-chart.svg)

Чтобы повторить график, выполните первую команду выше, затем
`python3 scripts/plot_indicators.py indicators.csv examples/indicator-chart.svg`
(Python нужен только для дополнительной визуализации).

[Требования и приёмка](docs/requirements.md) ·
[Архитектура C4](docs/architecture.md) ·
[Сравнение архитектур](docs/adr/0001-ports.md) ·
[Анализ производительности](docs/performance.md) ·
[Ревью и контроль изменений](docs/review-process.md) ·
[ADR 1](docs/adr/0001-ports.md) · [ADR 2](docs/adr/0002-stream.md) ·
[ADR 3](docs/adr/0003-csv.md) ·
[Пост-анализ и проверка результатов](docs/post-analysis.md)

## Структура

```text
include/quantlab/       Публичный API с комментариями Doxygen
src/                   Реализация библиотеки и консольное демо
app/                   Потоковый CLI и CSV-адаптеры
examples/              Синтетический входной ряд
cmake/                 Проверка границы ядра
tests/                 Unit- и сквозные тесты
benchmarks/            Измерения Google Benchmark
docs/                  Страница документации и шаблон Doxygen
.github/workflows/     Автоматическая сборка, проверки и публикация
scripts/               Публикация через GitHub CLI
CMakeLists.txt         Конфигурация сборки
AGENTS.md              Назначение, команды и ограничения ИИ-агента
```

## Быстрый старт

Требуются CMake 3.22 или новее, компилятор C++17 и доступ в интернет при первой
конфигурации для загрузки закрепленных версий тестовых зависимостей.
Для документации дополнительно требуется Doxygen.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
```

Запуск демо и benchmark на Linux или с одноконфигурационным генератором:

```sh
./build/quantlab_demo
./build/benchmarks/quantlab_benchmark --benchmark_min_time=0.05s
```

В Windows с Visual Studio используйте:

```powershell
.\build\Release\quantlab_demo.exe
.\build\benchmarks\Release\quantlab_benchmark.exe --benchmark_min_time=0.05s
```

Для MinGW пути: `build/quantlab_demo.exe` и
`build/benchmarks/quantlab_benchmark.exe`. В многоконфигурационных
генераторах `--config Release` выбирает оптимизированную сборку; с Make
или Ninja ее задает `-DCMAKE_BUILD_TYPE=Release` при конфигурации.

Если в Windows используется MinGW, задайте генератор явно в новом каталоге
сборки; иначе CMake может выбрать установленный Visual Studio:

```powershell
cmake -S . -B build-mingw -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release
cmake --build build-mingw --parallel
ctest --test-dir build-mingw --output-on-failure
```

Некоторые старые версии MinGW или CMake некорректно обрабатывают пути с
кириллицей или китайскими символами. В таком окружении используйте каталог
из ASCII-символов, например `C:\dev\quantlab-cpp`, и новый каталог сборки.
Не меняйте генератор внутри уже настроенного каталога `build`.

Сборка только библиотеки и демо без тестовых зависимостей:

```sh
cmake -S . -B build-minimal -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF -DQUANTLAB_BUILD_BENCHMARKS=OFF
cmake --build build-minimal --config Release --parallel
```

## API и численные соглашения

```cpp
#include <quantlab/analytics.hpp>

const std::vector<double> prices{100.0, 110.0, 99.0};
const auto returns = quantlab::simple_returns(prices);   // {0.1, -0.1}
const auto sma = quantlab::moving_average(prices, 2);     // {105, 104.5}
const double drawdown = quantlab::maximum_drawdown(prices); // 0.1 = 10%
const double annual_vol = quantlab::sample_volatility(returns, 252.0);
```

| Операция | Определение и ограничения |
| :--- | :--- |
| Доходности | `p[i+1] / p[i] - 1`; минимум две положительные конечные цены |
| Скользящее среднее | Среднее полного окна; `1 <= window <= values.size()`; результат содержит `n-window+1` значений |
| Волатильность | Выборочное стандартное отклонение с делителем `n-1`, умноженное на `sqrt(periods_per_year)`; минимум две конечные доходности |
| Максимальная просадка | Наибольшее падение относительно уже достигнутого пика; положительные конечные цены; непустой вход |

`periods_per_year` по умолчанию равен 252 и должен быть конечным
положительным числом. Для данных другой частоты параметр задается явно.
NaN, бесконечности и другие нарушения контрактов отклоняются через
`std::invalid_argument`. Непредставимый конечным `double` результат
приводит к `std::overflow_error`.

Все алгоритмы работают за `O(n)`. Для скользящего среднего используется
обновляемая компенсированная сумма окна; для дисперсии - метод Уэлфорда
на центрированных и масштабированных данных. Центрирование уменьшает
потерю точности при большом общем смещении, а масштабирование снижает риск
переполнения промежуточных квадратов. Подробные контракты, примеры и
справочник API доступны в документации Doxygen.

## Тесты и измерения

Unit-тесты используют **doctest**. Они проверяют
известные ответы, граничные случаи, численную устойчивость и обработку
некорректного входа. CTest регистрирует и запускает тестовый executable.

**Google Benchmark** измеряет все четыре функции на детерминированных
массивах нескольких размеров. Входные данные создаются до измеряемого
цикла; результаты защищены от удаления оптимизатором. Время создания
возвращаемых векторов входит в измерение. Команда с фильтром:

```sh
./build/benchmarks/quantlab_benchmark --benchmark_filter=MovingAverage --benchmark_min_time=0.05s
```

Смотрите реальные значения времени в журнале конкретного запуска CI.
Времена зависят от оборудования, компилятора и нагрузки; измерения на
разных CI runners нельзя считать строгим сравнением производительности.

## Документация и CI/CD

Workflow [`ci.yml`](.github/workflows/ci.yml) запускается при push,
pull request и вручную. Он собирает проект, запускает CTest и benchmark,
показывает измеренные времена в журнале и генерирует Doxygen HTML.
Отдельное задание [статического анализа](docs/review-process.md) запускает
clang-tidy и проверку границы ядра. Процесс ревью и правила указания использования
ИИ описаны там же, отдельно от автоматических тестов.
Публикация в GitHub Pages выполняется из ветки `main` после успешного
завершения проверок. После публикации badge выше показывает статус
workflow в удаленном репозитории.

Опубликованная документация:
<https://Mu-ggle.github.io/quantlab-cpp/>.

Локальная генерация:

```sh
cmake -S . -B build -DQUANTLAB_BUILD_DOCS=ON
cmake --build build --target docs
```

Результат: `build/docs/html/index.html`. Предупреждения Doxygen считаются
ошибками и останавливают проверку документации.

## Проверяемые материалы

| Компонент | Материалы для проверки |
| :--- | :--- |
| Сборка | `CMakeLists.txt`, шаг сборки в GitHub Actions |
| Модульные и сквозные тесты | `tests/`, отчёт CTest |
| Измерения производительности | `benchmarks/`, результаты Google Benchmark в журнале CI и отдельный `scripts/benchmark_cli.py` |
| Архитектура и ограничения | [C4 и ADR](docs/architecture.md), [требования](docs/requirements.md) |
| Проверка расчётов и обработка ошибок | [Пост-анализ](docs/post-analysis.md), раздел «Быстрая приёмка» выше |
| Справочник API | [Документация Doxygen](https://Mu-ggle.github.io/quantlab-cpp/) |

## Использование ИИ

При разработке и подготовке документации использовалась помощь ИИ.
Файл `AGENTS.md` описывает структуру проекта, команды проверки и правила
изменения кода. Результаты можно воспроизвести по исходному коду, тестам и
командам в этом README.
