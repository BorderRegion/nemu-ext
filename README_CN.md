# myCPU 模拟器项目

这是一个基于 NEMU 扩展的教学/研究型模拟器仓库，公开版内容聚焦于可复现的源码、示例脚本和设计文档。

当前仓库重点包含：

- RISC-V32 解释执行路径与基础调试器能力
- LoongArch32R / LoongArch64 的 ISA 扩展实现
- LoongArch64 Hybrid DBT 原型
- 面向系统模式实验的设备模型与验证脚本

## 仓库定位

这不是一个“只有自研代码”的全新工程，而是在 NEMU 基础代码树上继续扩展。项目自定义工作的主要位置在：

- `src/isa/riscv32`
- `src/isa/loongarch32r`
- `src/isa/loongarch64`
- `src/engine/hybrid_dbt`
- `src/device`
- `demos`
- `docs`

`x86`、`mips32` 等目录主要保留为底层框架兼容代码，不是本项目公开说明的重点。

## 主要特性

### RISC-V32

- RV32 解释器路径
- 基础特权寄存器与异常处理
- 监视器调试命令与示例程序
- 串口、定时器、键盘、VGA 等设备路径

### LoongArch

- LoongArch32R 基础指令与运行通路
- LoongArch64 指令、CSR、设备与 MMU 相关实验路径
- Hybrid DBT 原型与冒烟/验收脚本

## 快速开始

环境依赖：

- `make`
- GCC 或 Clang
- `SDL2`
- `readline`
- 构建 RISC-V 示例程序时需要 `riscv64-unknown-elf-gcc` 与 `riscv64-unknown-elf-objcopy`

### 构建 RISC-V32 版本

```bash
make riscv32-am_defconfig
make -j
./demos/build.sh
./demos/run_demo.sh
```

### 构建 LoongArch64 Hybrid DBT 版本

```bash
make loongarch64-hybrid_defconfig
make -j
./demos/run_loongarch64_acceptance.sh
```

## 文档导航

- [docs/README.md](docs/README.md)
- [docs/project-overview.md](docs/project-overview.md)
- [docs/loongarch-hybrid-dbt-design.md](docs/loongarch-hybrid-dbt-design.md)
- [docs/loongarch64-hybrid-status.md](docs/loongarch64-hybrid-status.md)

## 公开发布说明

本仓库已按公开发布场景做了文档和目录清理：

- 去除了个人/学校/教师占位信息
- 去除了本地绝对路径和助手工作流说明
- 默认不提交构建产物、临时配置和示例生成文件
- 对外应表述为“基于 NEMU 的非官方衍生仓库”，不要表述成上游官方发布版

## 许可证

仓库级许可证为 Mulan PSL v2，见 [LICENSE](LICENSE) 与 [NOTICE](NOTICE)。

其中，上游 NEMU 相关代码继续保留原始版权和免责声明；`tools/`、
`resource/` 等目录中的第三方组件也可能带有各自原始许可声明。
