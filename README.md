# OpenTOPAS SMK / OSMK scorers

- [`SMK/`](SMK/) 实现 Inaniwa 与 Kanematsu (2018) 的 SMK 体素计分，输出细胞存活分数、参考辐射等效剂量或 RBE。 [论文 DOI](https://doi.org/10.1088/1361-6560/aabede)
- [`OSMK/`](OSMK/) 提供 Inaniwa 等 (2021) 的 OSMK 所需的三个剂量加权分子 `Ad`、`AdStar`、`AnStar`。氧分压修正和存活率计算在 OSMK 后处理中应用。 [论文 DOI](https://doi.org/10.1088/1361-6560/ac29cc)

## 编译进 OpenTOPAS

准备 OpenTOPAS 源码、该版本支持的 Geant4 和其他依赖，以及 CMake 和 Ninja。将扩展路径设为**仓库根目录**，让 OpenTOPAS 同时编译两个源码目录。SMK 使用 OSMK 目录中的公共计分器。

```bash
git clone https://github.com/vvuvv31/topas_SMK_scorer_extension.git
extension_dir="$PWD/topas_SMK_scorer_extension"
topas_src="$HOME/topas/OpenTOPAS-4.2.3"
geant4_cmake="/path/to/geant4/lib/cmake/Geant4"
build_dir="$HOME/topas/build-smk"

cmake -G Ninja -S "$topas_src" -B "$build_dir" \
  -DCMAKE_BUILD_TYPE=Release \
  -DGeant4_DIR="$geant4_cmake" \
  -DTOPAS_EXTENSIONS_DIR="$extension_dir"
cmake --build "$build_dir" --parallel 4
```

配置时应看到 CMake 识别 `Ad`、`AdStar`、`AnStar` 和 `SMK`。按本机 OpenTOPAS 和 Geant4 安装配置 Qt 等可选依赖。使用需要显式启用 Qt 的 OpenTOPAS 构建时，可在配置命令中加入 `-DTOPAS_USE_QT=ON`。有其他扩展时，可将多个扩展目录用分号分隔。 [OpenTOPAS 扩展编译文档](https://opentopas.readthedocs.io/en/main/extension-docs/intro.html)

```bash
export TOPAS_G4_DATA_DIR="/path/to/Geant4/data"
cd /path/to/simulation
"$build_dir/topas" run.txt
```

## 用 pyMKM 生成 `SMK_table.txt`

用 pyMKM 的 `MKTableParameters(use_stochastic_model=True, ...)` 生成所选细胞系和离子成分的表。设定与模型拟合一致的域半径、细胞核半径和饱和参数 `z0`。按需选择阻止本领数据和径迹模型。运行 `MKTable.compute(...)`，再用 `MKTable.write_txt(params=..., filename="SMK_table.txt", model="stochastic")` 导出。仓库使用 pyMKM 的导出格式，系数表由使用者生成。 [pyMKM 用法](https://github.com/BeppeMagro/pymkm) · [导出接口](https://beppemagro.github.io/pymkm/_modules/pymkm/mktable/core.html) · [Magro 等 (2025)](https://doi.org/10.3390/computation13110264)

pyMKM 的 stochastic 格式包含 `Fragment H`、`Fragment C` 等段标题，每行依次为 **能量（MeV/u）**、**域比能 (z_{d,D})**、**饱和修正域比能 (z^*_{d,D})** 和 **核比能 (z_{n,D})**。三个比能列以 Gy 为单位。还可读带显式原子序数的五列格式 `Z E zd zdStar zn`，以及各离子共用一张表的四列格式 `E zd zdStar zn`。每个能量表至少需要两个不同能量点。

## SMK (2018)

把下面的参数加入已有 TOPAS 模拟，将 `WaterPhantom` 改为实际计分组件。示例系数仅用于说明输入格式。正式计算使用与系数表配套的 `Alpha0`、`Beta0` 和参考辐射 LQ 参数。

```text
s:Sc/CellSurvival/Quantity = "SMK"
s:Sc/CellSurvival/Component = "WaterPhantom"
s:Sc/CellSurvival/SMKTableFile = "SMK_table.txt"
s:Sc/CellSurvival/Result = "Survival"
u:Sc/CellSurvival/Alpha0PerGy = 0.12
u:Sc/CellSurvival/Beta0PerGy2 = 0.043
s:Sc/CellSurvival/OutputType = "csv"
s:Sc/CellSurvival/OutputFile = "cell_survival"
```

`Result` 默认为 `Survival`，也可设为 `BiologicalDose`（Gy）或 `RBE`。后两者还需要 `u:Sc/CellSurvival/AlphaRefPerGy` 与 `u:Sc/CellSurvival/BetaRefPerGy2`，对应参考辐射的 LQ 系数。用独立 scorer 可同时输出多个结果。TOPAS 的 `Sum` 列写出每个体素的模型结果。SMK 是非线性模型，应先累计目标照射的物理剂量和分子，再求存活率。模拟剂量若需转换为实际交付剂量，给 SMK scorer 设置经过标定的 `OutputWeightingFactor`，使三个分子和剂量应用同一缩放。

SMK 在每个体素用 `DoseToMedium` 的总剂量归一化三个分子，再计算：

- $\alpha=\alpha_0+\beta_0\bar z^*_{d,D}$，$\beta=\beta_0\bar z^*_{d,D}/\bar z_{d,D}$。
- $\gamma=\bar z_{n,D}[\tfrac12(\alpha+2\beta D)^2-\beta]$，$S=\exp(-\alpha D-\beta D^2)(1+\gamma D)$。
- 参考等效剂量满足 αref Dref + βref Dref² = −ln S，RBE = Dref / D。

零剂量体素输出存活率 1、等效剂量 0 和 RBE 0。若体素有剂量却缺少有效域比能，或公式在该输入下无有效结果，输出 NaN。

## OSMK (2021) 的剂量加权输入

```text
s:Sc/OSMK_Dtotal/Quantity = "DoseToMedium"
s:Sc/OSMK_Dtotal/Component = "WaterPhantom"
s:Sc/OSMK_Dtotal/OutputType = "csv"
s:Sc/OSMK_Dtotal/OutputFile = "OSMK_Dtotal"

s:Sc/OSMK_Ad/Quantity = "Ad"
s:Sc/OSMK_Ad/Component = "WaterPhantom"
s:Sc/OSMK_Ad/SMKTableFile = "SMK_table.txt"
s:Sc/OSMK_Ad/OutputType = "csv"
s:Sc/OSMK_Ad/OutputFile = "OSMK_Ad"

s:Sc/OSMK_AdStar/Quantity = "AdStar"
s:Sc/OSMK_AdStar/Component = "WaterPhantom"
s:Sc/OSMK_AdStar/SMKTableFile = "SMK_table.txt"
s:Sc/OSMK_AdStar/OutputType = "csv"
s:Sc/OSMK_AdStar/OutputFile = "OSMK_AdStar"

s:Sc/OSMK_AnStar/Quantity = "AnStar"
s:Sc/OSMK_AnStar/Component = "WaterPhantom"
s:Sc/OSMK_AnStar/SMKTableFile = "SMK_table.txt"
s:Sc/OSMK_AnStar/OutputType = "csv"
s:Sc/OSMK_AnStar/OutputFile = "OSMK_AnStar"
```

`Ad`、`AdStar`、`AnStar` 分别为三列比能的剂量加权和。兼容的参数名 `AnStar` 读取的是 pyMKM 的**无星号核比能**列。对每个体素，用 `OSMK_Dtotal` 归一化三个分子。对多束或多个批次，先加总相应分子与剂量，再归一化。三个分子的物理单位为 Gy²，TOPAS CSV 以无单位数值输出。

### 两个模型共用的计分规则

- 离子步按步前的 (Z) 和 (E/A) 查表。离子直接产生的 δ 电子及其电子后代使用同一母离子在产生步的品质，在**实际沉积体素**计入分子。电子沉积使用该电子步的粒子权重。分母由 `DoseToMedium` 计量。同一笔能量沉积只计一次。
- `SMKTableFile` 的相对路径以启动 `topas` 的工作目录为准。独立电子或光子成分的辐射品质需要另外建模。离子查表覆盖范围之外的贡献也应在解释结果时考虑。
- `EnergyIsPerNucleon` 默认 `"True"`，设为 `"False"` 后能量列应使用总动能 MeV。`ClampEnergyToTableRange` 默认 `"True"`，设为 `"False"` 时跳过端点及表外能量。`AbortIfIonMissingFromTable` 默认 `"False"`，设为 `"True"` 时遇到未覆盖的元素即终止。原有实现将 (Z>10) 映射到 (Z=10)。

## 验证

- OpenTOPAS 4.2.3 和 Geant4 11.3.2 下，200 MeV/u 的质子、氦-4 和碳-12 分别穿过 0.1 mm 水层。电子产生阈值取 0.1、1、10 mm 时，三个分子除以总剂量所得的比能与本次测试表值的最大相对偏差为 0.0083%。
- 使用独立公式从总剂量和三个 OSMK 分子重算 4.28 Gy 质子和 3.62 Gy 碳-12 测试点的 SMK 存活率、等效剂量和 RBE。与 scorer CSV 对比，最大相对差异小于 $5\times10^{-8}$。

## 许可

本仓库代码采用 [MIT 许可](LICENSE)。
