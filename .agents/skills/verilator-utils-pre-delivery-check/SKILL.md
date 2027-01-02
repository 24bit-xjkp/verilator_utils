---
name: verilator-utils-pre-delivery-check
description: 'Use when: finishing any C++ work in the verilator_utils repository and before reporting it as done — covers activating the Python environment for every xmake invocation, the preferred clang + libc++ flow that compiles all targets (to avoid stale BMI), regenerates the compile database with --lsp=clangd and runs clang-tidy/clang-format, the follow-up build-and-test flows with clang + libstdc++ and gcc + libstdc++, interpreting the clean baseline, and handling third-party clang-tidy warnings by proposing a .clang-tidy change.'
argument-hint: 'No arguments needed；如为第三方库告警，请给出告警文本与文件行号'
---

# verilator_utils 交付前检查

改动 `src/*.cppm` 或 `test/**.cpp*` 后，**在报告完成之前**必须执行本流程。这里是指定命令与判据的唯一出处，其他 skill 只引用本 skill，不重复命令细节。

流程分两个阶段，顺序不可交换：

1. **现有流程**：激活 Python 环境 → 编译全部目标并生成编译数据库 → clang-tidy → format，使用首选组合 clang + libc++（第 1–3 节）。必须全部通过。
2. **新增构建运行流程**：先用 clang + libstdc++，再用 gcc + libstdc++（第 4 节）。只在第 1 阶段通过后运行，前一个新流程通过后再运行下一个。

静态分析只在现有流程运行一次；第 4 节只做配置、构建和运行测试，不重复运行 clang-tidy，也不重新生成编译数据库。

## 1. 先激活 Python 环境

按 `AGENTS.md`：**运行任何 xmake 命令前先激活虚拟环境**，这样无需逐条判断命令是否依赖 Python。

```bash
uv sync --all-extras   # 首次或依赖变化时
source .venv/bin/activate
```

项目内有两条链路依赖 Python：Python 脚本规则（生成 SystemVerilog 源与激励数据、可视化）与 `script/scan_deps.py`（依赖扫描，生成编译数据库时会走到）。未激活环境时典型报错是 `ModuleNotFoundError: No module named 'depfinder'`。

## 2. 编译全部目标并生成编译数据库

现有流程使用首选组合 clang + libc++（xmake 配置为 `--toolchain=clang --runtimes=c++_shared`）。如果当前不是该组合，先切回并保留原有 mode、sanitizer、标准库加固、测试开关等交付配置。

先编译工作区中的全部目标，减少 BMI（模块接口）过时的可能：

```bash
xmake -a
```

- 这条命令属于构建入口（当前实现为 `xmake -a`），会编译工作区中的所有目标；其他目标构建出的 BMI 停留在旧状态时，clang-tidy 分析模块导入可能读到过期接口，产生假错误或假告警。
- 它必须放在生成编译数据库与运行 clang-tidy **之前**。

clang-tidy 依赖 `.vscode/compile_commands.json`，必须用下面这条命令生成：

```bash
xmake project -k compile_commands --lsp=clangd .vscode
```

- 一定要带 `--lsp=clangd`：它写入 clangd/clang-tidy 所需的完整编译参数（含 `-isystem`、`@*.requiresflags.txt` 等）。
- 文件为空或过期时，clang-tidy 会退化成 `Running without flags`，把模块导入报成 `expected template` / `unknown type name 'import'` 之类的**假错误**，并连带在第三方头文件上刷出大量**假告警**。
- **看到任何 clang-tidy 告警，先重跑第 2 节的 `xmake -a` 与编译数据库生成命令，再判断告警真假。**

## 3. 运行两条指定命令

```bash
xmake check clang.tidy --compdb=.vscode --configfile=.clang-tidy --quiet -f "src/*.cpp*:test/**.cpp*"
xmake format -af "src/*.cpp*:test/**.cpp*"
```

顺序：先 clang-tidy 后 format（format 会改写文件；若先 format，已分析的源码就不是最终内容）。

### 文件选择的语法

`-f` / `-af` 的取值是一组文件模式：

- **`:` 分隔多个模式**（xmake 用环境变量式的路径分隔符切分，Linux 上即 `:`）。上面两条等价于"`src/*.cpp*` 一批 + `test/**.cpp*` 一批"。
- **`|` 表示从该模式中排除**，不是"或"。排除项按"去掉匹配目录前缀后的相对路径"匹配，通常是文件名级模式：

  ```bash
  # 只检查 src/*.cppm，但排除 assert.cppm
  xmake check clang.tidy --compdb=.vscode --configfile=.clang-tidy --quiet -f "src/*.cppm|assert.cppm"
  ```

  排除项要写到对应模式内部（`|` 之前是包含模式，之后是排除模式）。需要排除多个时，对每个模式分别写 `|`。

- 这两组模式只覆盖手写源码，不含 `build/` 下的 Verilator 生成代码（生成文件不参与 clang-tidy 与格式化）。

### 当前基线

在本仓库现有流程的配置（clang + libc++、debug、sanitizer + 标准库加固）下，第 3 节两条命令的预期结果是：

- `clang.tidy`：exit 0，**0 error、0 warning**；
- `format`：正常情况下不改动任何已格式化文件。

**0 error、0 warning 是基线**：任何新告警都需要解释或消除，不能默认"仓库本来就有告警"。

## 4. 现有流程通过后：运行新增构建运行流程

只有在第 2、3 节全部通过后，才运行新增组合。每个组合都按"切换配置 → 构建全部目标 → 运行常规测试组"的顺序执行，并通过后再进入下一个组合。

| 组合 | 用途 | xmake 配置选择 |
| --- | --- | --- |
| clang + libc++ | 首选组合、现有流程 | `--toolchain=clang --runtimes=c++_shared` |
| clang + libstdc++ | 新增构建运行流程 | `--toolchain=clang --runtimes=stdc++_shared` |
| gcc + libstdc++ | 新增构建运行流程 | `--toolchain=gcc`（gcc 只能搭配 libstdc++，不需要再选 `--runtimes`） |

### clang + libstdc++

```bash
xmake f --toolchain=clang --runtimes=stdc++_shared \
    --builddir=build/clang_libstdcxx \
    -m debug --use_sanitizer=y --use_std_harden=y --enable_test=y -k static -c -y
xmake -a
xmake test --output-on-failure -g "unit_test*"
```

### gcc + libstdc++

```bash
xmake f --toolchain=gcc \
    --builddir=build/gcc \
    -m debug --use_sanitizer=y --use_std_harden=y --enable_test=y -k static -c -y
xmake -a
xmake test --output-on-failure -g "unit_test*"
```

- **必须重述交付配置**：切换工具链或运行时时，如果某次 `xmake f` 只写 `--toolchain`、`--runtimes` 或 `--builddir`，本次未重述的旧配置会回落为默认值（例如 mode 回到 release、sanitizer 与标准库加固关闭），新流程就不再与现有流程使用同一套交付配置。上面的命令显式给出 `-m debug --use_sanitizer=y --use_std_harden=y --enable_test=y -k static`；如果现有流程实际使用的配置不同，以实际配置为准并在新流程中重述。需要时再显式补上 `--trace_support_fst`、`--enable_fuzz` 等选项。
- **构建与运行入口**：`xmake -a` 是构建入口，编译当前配置下的全部目标；`xmake test --output-on-failure -g "unit_test*"` 是测试入口，运行框架单元测试与 RTL 集成测试，并在测试结束后打印未通过用例的输出。这里不运行独立的 `fuzz_test` 组（需要时用 `xmake test --output-on-failure -g fuzz_test` 单独运行）；gcc 不支持 libFuzzer 时不会生成 fuzz 目标。
- **构建目录隔离**：`--builddir=build/clang_libstdcxx` 与 `--builddir=build/gcc` 分别隔离两套新增组合的对象文件与 BMI，不覆盖现有流程使用的 `build/`；这两个目录位于已被 `.gitignore` 忽略的 `build/` 下。
- **静态分析只跑一次**：不要在新增组合上重新运行 `clang.tidy`、`format` 或生成编译数据库；它们只属于第 2、3 节的首选组合流程。
- **覆盖率**：gcc 不支持 LLVM 覆盖率选项，配置阶段会打印警告并自动关闭覆盖率，属预期行为；clang 流程在 debug 下默认开启覆盖率，可用 `--enable_coverage=n` 关闭，收集方法见 README 的“覆盖率收集”。
- **恢复首选配置**：两个新增流程都通过后，切回 clang + libc++ 与原来的构建目录，避免后续命令继续沿用最后一次的 gcc 配置：

  ```bash
  xmake f --toolchain=clang --runtimes=c++_shared --builddir=build \
      -m debug --use_sanitizer=y --use_std_harden=y --enable_test=y -k static -c -y
  ```

## 5. 收尾

```bash
git diff --check
git status --short
```

- `xmake format` 会**就地改写**文件。确认这些改动属于纯格式化，没有引入语义变化；如果有非格式化的意外改动，需要逐一说明。
- 只应留下本次任务相关的文件改动。
- 报告验证结果时写明实际使用的目标与配置（包括实际验证过的工具链/运行时组合），不要凭单一配置断言广泛的移植性或完整回归覆盖。
- 运行测试时追加 `--output-on-failure`，失败用例的输出会在测试结束后打印。

## 第三方库告警的处理约定

当 clang-tidy 报出来自第三方库（doctest、cpptrace、Verilator 头等）的告警时，按以下顺序处理，**不要**通过修改业务代码、加 `NOLINT` 或改格式来"消音"：

1. **先排除编译数据库与 BMI 过时问题**：重跑第 2 节的 `xmake -a` 和编译数据库生成命令。第 3 节基线是干净的，多数"第三方告警"其实是编译数据库缺失或 BMI 过时造成的假象。
2. **确认是真实第三方告警后，提示用户修改 `.clang-tidy`，并给出可直接套用的方案**。方案至少包含：改哪里（`HeaderFilterRegex` 还是 `Checks`）、改动前后的确切文本、以及副作用。
3. 典型改法：

   ```yaml
   # 方案 A：收紧 HeaderFilterRegex（当前值 '^(?!.*\.(h)$).*' 只排除 .h，不排除 .hpp）
   # 改前
   HeaderFilterRegex: '^(?!.*\.(h)$).*'
   # 改后（同时排除 xmake 包目录下的第三方头）
   HeaderFilterRegex: '^(?!.*\.(h|hpp)$)(?!.*/\.xmake/).*'
   ```

   ```yaml
   # 方案 B：只关闭具体检查项（Checks 按顺序生效，'-' 开头的关闭项必须放在启用项之后）
   Checks: >
     ...
     -modernize-type-traits,
   ```

   方案 A 的副作用：更严格的 `HeaderFilterRegex` 会让工程自有头文件（`src/*.hpp`）也不再被检查，需确认是否可接受。

4. 任何 `.clang-tidy` 改动都要重跑 `xmake check clang.tidy`，确认目标告警消失且没有连带关掉自有代码的检查，并在报告中写明改了什么、为什么改。

## 检查清单

- 运行 xmake 前已 `source .venv/bin/activate`，且已用 `xmake -a` 编译全部目标。
- `.vscode/compile_commands.json` 是本次用 `--lsp=clangd` 生成的，生成前已运行 `xmake -a`。
- 两条指定命令均已运行，且 clang-tidy 输出仍是 0 error / 0 warning（或有明确解释）。
- `xmake format` 没有引入语义变化，`git diff --check` 通过。
- 现有流程全部通过后，依次完成 clang + libstdc++ 与 gcc + libstdc++ 的构建运行流程（`xmake -a` 与 `xmake test --output-on-failure -g "unit_test*"` 均通过），且没有在这两个组合上重复静态分析或生成编译数据库。
- 新流程中重述了现有交付配置，并在结束后切回 clang + libc++ 首选配置。
- 第三方告警已按上面的约定处理（先排查编译数据库；确认为真实告警时给出 `.clang-tidy` 修改方案，而不是消音）。
- 报告中写明了实际使用的目标与配置，以及三种工具链/运行时组合各自的验证结果。
