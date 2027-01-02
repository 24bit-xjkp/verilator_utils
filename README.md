# verilator_utils

基于 doctest 与 Verilator 的 Verilog/SystemVerilog 测试激励框架。

## 简介

`verilator_utils` 是一个基于 C++26 的 Verilator 工具库，旨在为 Verilator C++ 测试激励提供一套现代化的接口与实用工具。
项目以 C++20 模块组织核心代码，使用 C++ 协程表述测试任务与仿真调度，使用 doctest（以 C++20 模块形式接入）作为单元测试框架，
使 RTL 的 C++ 测试激励与普通单元测试共用统一的断言、报告与命令行体验。

项目还提供 Python 包 `verilator_utils_rtl`：由 Python 脚本生成测试所需的 SystemVerilog 源文件与激励数据，并对仿真结果进行可视化。因此**运行测试需要可用的 Python 环境**。

> 项目仍处于早期开发阶段，接口与功能在快速演进中，请以源码注释为准。

## 特性

- 基于协程的仿真调度器：任务挂起/恢复、仿真时间推进、时钟边沿等待、仿真超时与协作式取消
- 集成 doctest 单元测试框架，RTL 集成测试与框架单元测试使用同一套断言体系
- DUT 上下文封装：统一管理 `VerilatedContext`、DUT 实例与调度器，支持 VCD / FST / SAIF 波形记录
- 覆盖率收集：RTL 覆盖率（配合 Verilator `--coverage`）与 C++ 代码覆盖率（LLVM 工具链，见下文“覆盖率收集”）；断言失败时自动记录随机种子便于回归复现
- 信号包装与数据格式：`bit_slice` / `vector_slice` / `format_wrapper`，支持二进制、十六进制、十进制、定点数、布尔等格式
- 常用激励辅助：时钟/复位生成、边沿等待与校验、仿真时间限制、并发任务池
- 同步原语：事件（event）、邮箱（mailbox）、信号量（semaphore）等
- Python 模块 `verilator_utils_rtl`：生成 SystemVerilog 测试源文件与激励数据，绘制波形、频谱等可视化图表
- 框架单元测试统一通过 `unit_test` 模块（`test/common.cpp`）获得公共测试环境，并适配不同 Verilator 版本的内部接口
- 彩色输出支持，并适配 doctest 的 `--force-colors` / `--no-colors` 选项
- 断言失败时包含栈回溯信息

## 目录结构

```text
├── src/      # 框架核心代码（C++20 模块）
│             # assert / context / scheduler / task / utils / wrapper / verilator / internal
├── test/     # 测试代码：框架单元测试（doctest）与基于 rtl/ 的集成测试
│             # verilator_utils_rtl/ 为 Python 包自身的 pytest 单元测试
├── rtl/      # 集成测试用的示例 SystemVerilog 模块（counter、FIFO、双口 RAM 等）
│             # verilator_utils_rtl/ 为 Python 包：生成源文件、激励数据与可视化图表
├── script/   # xmake 包定义、构建脚本与 Python 依赖扫描脚本
├── pyproject.toml # Python 工程与 uv 配置
└── xmake.lua # 顶层构建脚本
```

## 构建

依赖：xmake、支持 C++20 模块与 C++26 的编译器、Verilator，以及 FST 波形支持所需的 zlib / lz4（可选）。

工具链与 C++ 标准库的首选组合为 clang + libc++，也支持 clang + libstdc++ 与 gcc + libstdc++（gcc 只能搭配 libstdc++）：

| 组合 | xmake 配置选择 |
| --- | --- |
| clang + libc++（首选） | `--toolchain=clang --runtimes=c++_shared` |
| clang + libstdc++ | `--toolchain=clang --runtimes=stdc++_shared` |
| gcc + libstdc++ | `--toolchain=gcc`（无需指定 `--runtimes`） |

例如切换工具链与运行时：

```bash
xmake f --toolchain=clang --runtimes=stdc++_shared   # clang + libstdc++
xmake f --toolchain=gcc                              # gcc + libstdc++
```

注意：`xmake f` 在本次命令中未重述的旧配置会回落为默认值（例如 mode 回到 release、sanitizer 关闭）；需要保留 mode、sanitizer、标准库加固或测试开关等设置时，请在切换组合的命令中一并重述。

C++ 代码覆盖率只在工具链支持 LLVM 覆盖率选项（`-fprofile-instr-generate`、`-fcoverage-mapping`、`-fcoverage-mcdc`）时启用，当前支持的组合中只有 clang 满足；gcc 下配置会自动关闭覆盖率并打印提示，这是预期行为。

运行测试还需要 Python 环境（生成测试源文件与可视化）。Python 环境由 [uv](https://docs.astral.sh/uv/) 管理：

```bash
uv sync --extra build-verilator --extra complete # 创建/更新虚拟环境 .venv
source .venv/bin/activate                        # 推荐：先激活虚拟环境
xmake f --toolchain=clang --runtimes=c++_shared  # 选择首选组合 clang + libc++
xmake                                            # 默认 release 构建（只编译 C++，不依赖 Python）
xmake test --output-on-failure                  # 运行测试（需要 Python 环境）
```

- `xmake test --output-on-failure` 会在测试结束后打印未通过用例的输出，便于定位失败原因；需要逐条实时查看输出时改用 `xmake test -v`
- `build-verilator` 可选包组提供从源码构建 Verilator 所需的 pip / setuptools / wheel，`complete` 可选包组提供命令行补全（argcomplete）
- 系统中没有 verilator 包时，`xmake config` 会从源码编译 Verilator，此时也需要 Python 环境：系统已有 python 可直接构建，否则请使用本项目的虚拟环境（需安装 `build-verilator` 可选包组）
- `xmake build` 只涉及 C++ 代码，无需 Python 环境；建议在运行 xmake 命令前先激活虚拟环境，这样无需判断某条命令是否依赖 Python

Python 包自身的单元测试由 pytest 驱动：

```bash
uv run pytest
```

仅支持 64 位平台，支持 `debug` / `release` / `releasedbg` 三种模式，`static` / `shared` 两种目标类型，可选配置项如下：

- `use_sanitizer`：启用地址/未定义行为消毒器
- `use_std_harden`：C++ 标准库加固
- `use_lto`：链接时优化
- `trace_support_fst`：FST 波形支持，需要 zlib / lz4
- `with_main`：构建单元测试主程序 (doctest 入口，`verilator_utils_main` 目标)
- `enable_test`：启用仓库中的测试目标，是所有测试的总开关；关闭后不再构建测试目标，也就不需要 Python 环境
- `enable_coverage`：在 debug 模式且启用测试时收集 C++ 代码覆盖率（默认开启）；工具链不支持 LLVM 覆盖率时会自动关闭
- `visualize`：允许 Python 脚本输出可视化图表
- `enable_fuzz`：启用模糊测试目标
- `fuzz_time`：模糊测试的最大运行时间
- `fuzz_parallel`：每个模糊测试目标使用的工作进程数

使用 `xmake f --help` 查看可选配置项的说明和默认值。

### 覆盖率收集

C++ 代码覆盖率在 debug 模式且 `enable_test`、`enable_coverage` 均启用时生效（`enable_coverage` 默认开启），并要求工具链支持 `-fprofile-instr-generate`、`-fcoverage-mapping`、`-fcoverage-mcdc`。当前支持的组合中只有 clang 满足；gcc 下配置阶段会打印提示并自动关闭覆盖率，测试目标仍可正常构建。

```bash
xmake f --toolchain=clang --runtimes=c++_shared \
    -m debug --enable_test=y --enable_coverage=y   # 覆盖率默认开启，可省略 --enable_coverage
xmake test --output-on-failure -g "unit_test*"     # 运行测试并写出 profraw
xmake llvm-profdata --target=unit_test             # 合并 <target>*.profraw 为 <target>.profdata
xmake llvm-cov --task=report --targets=unit_test   # 文本报告
xmake llvm-cov --task=show --targets=unit_test     # HTML 报告，默认输出到 unit_test_coverage/
xmake llvm-cov --task=export --targets=unit_test   # lcov 报告，默认输出到 unit_test_coverage/lcov.info
```

- `llvm-profdata` 的 `--target` 与 `llvm-cov` 的 `--targets` 指向产生 profraw 的目标：`unit_test` 对应框架单元测试，RTL 集成测试使用各自的目标名（如 `unit_test_rtl_counter`）
- `llvm-cov` 的第一个 `--targets` 用于定位 profdata 与主程序；`--mcdc`、`--branch`、`--expansion`、`--format`、`--output` 等选项见 `xmake llvm-cov --help`
- 关闭覆盖率：在配置命令中加 `--enable_coverage=n`，并按上文提醒重述 mode、`enable_test` 等配置
- debug 下启用覆盖率时模糊测试目标也会写出 profraw，可用 `xmake clean-fuzz-profraw` 清理

### 模糊测试目标组

在 `libFuzzer` 模糊测试框架可用时，本项目会启用**一组独立的目标**用于模糊测试。模糊测试可以和普通测试在同一次配置中共存。

```bash
xmake f --fuzz_time=120 --fuzz_parallel=2       # 配置模糊测试的最大运行时间和并行度
xmake test --output-on-failure -g fuzz_test     # 模糊测试
xmake update-corpus                             # 精简语料并更新语料库
```

- 每个 `test/fuzz/*.cpp` 对应一个 `fuzz_test_<文件名>` 目标，公共支持代码位于 `fuzz_test_support` 目标的 `fuzz_support` 模块
- `xmake update-corpus` 合并各目标的 `corpus/`、`seed/` 与 `artifacts/`，精简后重新打包语料库
- 精简语料以 `test/fuzz/corpus/<文件名>.tar.gz` 随仓库提供，与源码分开放置
- 目标目录（构建目录下的 `fuzz_test_<文件名>/`）中有四个子目录：
  - `corpus/`：运行时的可写语料，模糊测试发现的新输入累积在此
  - `seed/`：只读的种子语料，由 `xmake test` 首次运行时从打包的语料库中解压
  - `artifacts/`：触发崩溃的输入
  - `merged/`：`xmake update-corpus` 的精简结果，也是打包进语料库的内容
- `xmake clean fuzz_test_<文件名>` 会直接删除该目标的目标目录，一次清掉二进制、工作语料、种子语料与崩溃输入

## 许可证

[MIT](LICENSE)
