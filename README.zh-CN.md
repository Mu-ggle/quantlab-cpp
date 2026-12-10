# QuantLab 中文项目文档

这是一个 C++17 金融时间序列分析小项目，包含简单收益率、移动平均、
年化样本波动率和最大回撤四个批量函数，以及逐行分析 CSV 的命令行工具。
项目将源码、测试、性能基准和文档分开放置，并通过 GitHub Actions
自动执行构建、测试、测速和文档发布。

- [公开仓库](https://github.com/Mu-ggle/quantlab-cpp)
- [CI 运行记录和性能输出](https://github.com/Mu-ggle/quantlab-cpp/actions/workflows/ci.yml)
- [Doxygen 在线文档](https://Mu-ggle.github.io/quantlab-cpp/)
- [俄语项目文档](README.md)

## 流式分析命令行工具

新命令读取 `date,close` 文件或标准输入，逐行校验、计算和输出指标 CSV。
旧的四个批量函数和 `quantlab_demo` 不变。八个输出包括简单/对数收益率、
SMA、EMA、Wilder RSI、年化样本波动率、当前回撤和最大回撤。
年化波动率用截至当前的全部收益率计算；未明确设置频率或样本不够时留空。

```powershell
.\build\Release\quantlab_cli.exe --csv examples/prices.csv --sma 3 --ema 3 --rsi 2 --periods 252 --max-gap-days 4 --out indicators.csv
```

单配置生成器下去掉路径里的 `Release`；Linux 使用 `./build/quantlab_cli`。
例如前 3 个收盘价 100、102、101，第三天 SMA 和 EMA 都是 101，
RSI 约 66.67。输出中回撤用小数表示。CSV 行有错时，程序会向 stderr 报原始行号并返回非零。stdout 可能已有部分结果；
`--out` 则先写临时文件，全部成功才更换目标文件，也避免旧版 PowerShell
重定向生成 UTF-16LE。绘图前确认命令成功。

`--periods 252 --max-gap-days 4` 表示一年按 252 期计算、相邻观测最多容许
相差 4 个日历日。超过上限后，年化列从缺口处起留空，其他指标照常输出。
这不是交易日历校验；门槛需要按数据来源选择。

俄文 [需求验收](docs/requirements.md) 对应实际测试；
[架构图和决策](docs/architecture.md) 说明为何让计算核心只接触输入/输出接口，
而不直接读取 CSV。算法不缓存整个时序，核心只为 SMA 保留一个窗口。

## 本地运行

需要 CMake 3.22 或更新版本、支持 C++17 的编译器。首次配置会下载固定版本的 doctest
和 Google Benchmark，需要联网。文档生成另外需要 Doxygen。

```powershell
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
```

Windows 下如果使用 MinGW，建议在新的构建目录显式指定生成器，避免
CMake 默认选择 Visual Studio：

```powershell
cmake -S . -B build-mingw -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release
cmake --build build-mingw --parallel
ctest --test-dir build-mingw --output-on-failure
```

部分旧版 MinGW 或 CMake 无法正确处理带中文、俄文的路径。遇到此类
问题时，使用纯 ASCII 项目路径，例如 `C:\dev\quantlab-cpp`，并重新
配置新的构建目录。已有构建目录不能直接换生成器。下面的程序路径
以 `build` 为例；如果采用 `build-mingw`，相应替换目录名。

使用 MinGW 时，可运行：

```powershell
.\build\quantlab_demo.exe
.\build\benchmarks\quantlab_benchmark.exe --benchmark_min_time=0.05s
```

使用 Visual Studio 生成器时，可执行文件多一层 `Release`：

```powershell
.\build\Release\quantlab_demo.exe
.\build\benchmarks\Release\quantlab_benchmark.exe --benchmark_min_time=0.05s
```

如果编译器尚未加入 PATH，需要先在对应的开发者终端中运行上述命令。
Linux 下把路径改为 `./build/quantlab_demo` 和
`./build/benchmarks/quantlab_benchmark`。

本地生成文档：

```powershell
cmake -S . -B build -DQUANTLAB_BUILD_DOCS=ON
cmake --build build --target docs
```

之后用浏览器打开 `build/docs/html/index.html`。

## 批量 API

| 函数 | 定义与输出 |
| :--- | :--- |
| `simple_returns` | 相邻价格的比例减 1。100 涨到 110 的收益率是 0.1，即 10%。n 个价格得到 n-1 个收益率。 |
| `moving_average` | 对每个完整窗口求平均。窗口大小为 w 时输出 n-w+1 个结果；通过移除旧值、加入新值把复杂度降到 O(n)。 |
| `sample_volatility` | 对中心化、缩放后的数据使用 Welford 算法计算样本方差，分母是 n-1，再恢复尺度并年化。默认一年 252 期，需要与数据频率一致。 |
| `maximum_drawdown` | 按时间顺序记录历史最高价格，计算当前价格相对该峰值的跌幅，并取最大值。输出 0.2 表示最大回撤 20%。 |

价格必须为正且有限；不接受 NaN 和无穷大。移动平均的窗口至少为 1，
且不能大于输入长度。样本波动率至少需要两个收益率，年化期数必须是
有限正数。无效参数会抛出 `std::invalid_argument`；无法用有限 `double`
表示的结果会抛出 `std::overflow_error`。

年化乘以平方根是模型约定，不表示真实收益一定独立、稳定，也不是预测。
项目没有交易接口，演示使用固定数据，不需要账户或密钥。

实现先减去参考值进行中心化，减少“大数附近的小幅变化”带来的精度
损失；再缩放后计算，降低直接平方导致中间值溢出的风险。最终返回的
数学量仍是样本标准差乘以 `sqrt(periods_per_year)`。这些措施改善数值
表现，不意味着浮点运算没有舍入误差。

## 测试、性能与文档

- **测试：** doctest 验证计算与输入边界，CTest 同时运行单元测试和 CLI 端到端测试。
- **性能：** Google Benchmark 在 Release 构建下测量算法；端到端脚本另外测量 CSV 读取、计算与文件输出。不同机器的绝对耗时不能直接比较。
- **文档：** Doxygen 从 API 注释生成 HTML，GitHub Actions 在自动检查通过后发布到 GitHub Pages。
- **复现：** [快速验收](README.md#быстрая-приёмка) 提供正常计算与错误输入保护两个用例；[事后分析](docs/post-analysis.md) 包含手算对照、失败案例和适用边界。

## AI 使用说明

开发及文档编写中使用了 AI 辅助。`AGENTS.md` 记录项目结构、构建与测试命令及代码维护约定。
