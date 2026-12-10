# OSMKScorer

OSMKScorer 为 OpenTOPAS 提供三个体积计分量。每个 scorer 将离子步的局部剂量乘以 SMK 表中的对应系数，再按计分区域累加。

| `Quantity` | SMK 表列 |
| --- | --- |
| `Ad` | `zd` |
| `AdStar` | `zdStar` |
| `AnStar` | `znStar` |

## 编译进 OpenTOPAS

准备 OpenTOPAS **源码**、该版本要求的 Geant4 和其他编译依赖，以及 CMake 和 Ninja。以下是 Linux 无图形界面的构建方式，配置和扩展编译已在 OpenTOPAS 4.2.3 与 Geant4 11.3.2 上验证。将路径改为实际位置，`geant4_cmake` 应指向包含 `Geant4Config.cmake` 的目录。如果已经检出 OSMKScorer，可跳过 `git clone`。

```bash
git clone https://github.com/vvuvv31/OSMKScorer.git "$HOME/OSMKScorer"

topas_src="$HOME/topas/OpenTOPAS-4.2.3"
geant4_cmake="/path/to/geant4/lib/cmake/Geant4"
osmk_src="$HOME/OSMKScorer"
build_dir="$HOME/topas/build-osmk"

cmake -G Ninja -S "$topas_src" -B "$build_dir" \
  -DCMAKE_BUILD_TYPE=Release \
  -DTOPAS_USE_QT=OFF \
  -DGeant4_DIR="$geant4_cmake" \
  -DTOPAS_EXTENSIONS_DIR="$osmk_src"
cmake --build "$build_dir" --parallel 4
```

配置时应看到 CMake 识别 `Ad`、`AdStar` 和 `AnStar`。如有其他扩展，将 `TOPAS_EXTENSIONS_DIR` 设为用分号分隔的目录列表，例如 `-DTOPAS_EXTENSIONS_DIR="$osmk_src;$HOME/my-other-extensions"`。同一份 OSMK 源码只应出现在搜索路径中一次。运行时使用本次构建的可执行文件，并按 OpenTOPAS 的要求配置 Geant4 数据目录。 [OpenTOPAS 扩展编译文档](https://opentopas.readthedocs.io/en/main/extension-docs/intro.html) · [OpenTOPAS 安装文档](https://opentopas.github.io/documentation.html)

```bash
export TOPAS_G4_DATA_DIR="/path/to/Geant4/data"
cd /path/to/simulation
"$build_dir/topas" run.txt
```

## 参数文件中的用法

把需要的 `Sc/...` 参数块加入已有的 OpenTOPAS 模拟参数文件。把 `WaterPhantom` 改为该模拟中已定义的计分组件名。每个 scorer 都需要 `SMKTableFile`，可以共用一张表。相对路径以启动 `topas` 时的工作目录为准，也可以使用绝对路径。以下配置分别输出三个 CSV。

```text
s:Sc/OSMK_Ad/Quantity = "Ad"
s:Sc/OSMK_Ad/Component = "WaterPhantom"
s:Sc/OSMK_Ad/SMKTableFile = "smk_table.txt"
s:Sc/OSMK_Ad/OutputType = "csv"
s:Sc/OSMK_Ad/OutputFile = "OSMK_Ad"

s:Sc/OSMK_AdStar/Quantity = "AdStar"
s:Sc/OSMK_AdStar/Component = "WaterPhantom"
s:Sc/OSMK_AdStar/SMKTableFile = "smk_table.txt"
s:Sc/OSMK_AdStar/OutputType = "csv"
s:Sc/OSMK_AdStar/OutputFile = "OSMK_AdStar"

s:Sc/OSMK_AnStar/Quantity = "AnStar"
s:Sc/OSMK_AnStar/Component = "WaterPhantom"
s:Sc/OSMK_AnStar/SMKTableFile = "smk_table.txt"
s:Sc/OSMK_AnStar/OutputType = "csv"
s:Sc/OSMK_AnStar/OutputFile = "OSMK_AnStar"
```

### SMK 系数表

为正式模拟提供与模型匹配的系数表。下列数值仅供验证文件格式和 scorer 是否能运行。默认能量列单位为 MeV/u，每个表或每个元素至少有两个不同的能量点。数值列可用空白或逗号分隔，注释以 `#` 或 `//` 开头。

```text
# E      zd    zdStar  znStar
1         1.0   2.0     3.0
200       1.0   2.0     3.0
```

四列格式 `E zd zdStar znStar` 对所有计分离子共用同一张表。若需按元素分别查表，可以用五列格式 `Z E zd zdStar znStar`，或在每组四列数据前加 `Fragment C` 这样的元素段标题。在同一文件中使用通用表或按元素分组表中的一种。代码将所有 `Z > 10` 的离子按 `Z = 10` 查表。

### 可选参数

在对应 scorer 的 `Sc/<名称>/` 下设置这些参数。布尔值示例为 `b:Sc/OSMK_Ad/EnergyIsPerNucleon = "True"`，无量纲数值示例为 `u:Sc/OSMK_Ad/OutputWeightingFactor = 1.0`。

| 参数 | 默认值 | 行为 |
| --- | --- | --- |
| `EnergyIsPerNucleon` | `"True"` | 以步前动能除以质量数查表（MeV/u）。设为 `"False"` 时以步前总动能（MeV）查表，表中的能量列也应使用 MeV。 |
| `ClampEnergyToTableRange` | `"True"` | 在能量范围两端采用端点系数。设为 `"False"` 时跳过能量小于等于最小值或大于等于最大值的步。 |
| `AbortIfIonMissingFromTable` | `"False"` | 按元素查表时，缺少对应的 `Z` 就跳过该步。设为 `"True"` 时终止模拟。 |
| `OutputWeightingFactor` | `1.0` | 额外乘在每步贡献上的无量纲倍率。 |

在表内，系数对正能量按对数能量坐标插值。每步贡献为局部剂量（以 Gy 计）乘以步前粒子权重、`OutputWeightingFactor` 和查得的系数。三个输出是加权累积量，OpenTOPAS 在输出中将它们标记为无单位。
