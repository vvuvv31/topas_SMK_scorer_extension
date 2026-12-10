# TOPAS SMK Scorer Extension

An [OpenTOPAS](https://github.com/OpenTOPAS/OpenTOPAS) scorer extension for the **Stochastic Microdosimetric Kinetic (SMK)** model (Inaniwa & Kanematsu, 2018) and the **Oxygen-effect-incorporated SMK (OSMK)** model (Inaniwa et al., 2021).

This extension provides three additive dose-weighted specific-energy numerator scorers:

| Scorer Quantity | Physical Quantity | Meaning | Output Value Units |
| --- | --- | --- | --- |
| `Ad` | $A_d = \sum \Delta D_i\,\bar{z}_{d,D,i}$ | Dose-weighted domain specific energy numerator | $\mathrm{Gy}^2$ (unitless in TOPAS output) |
| `AdStar` | $A_d^* = \sum \Delta D_i\,\bar{z}_{d,D,i}^*$ | Dose-weighted saturation-corrected domain specific energy numerator | $\mathrm{Gy}^2$ (unitless in TOPAS output) |
| `An` | $A_n = \sum \Delta D_i\,\bar{z}_{n,D,i}$ | Dose-weighted cell-nucleus specific energy numerator | $\mathrm{Gy}^2$ (unitless in TOPAS output) |

Paired with OpenTOPAS's built-in `DoseToMedium` scorer ($D = \sum \Delta D_i$ in $\mathrm{Gy}$), these four voxel-wise maps are strictly linear and additive across spots, beams, and batches. Survival fraction, biological dose, RBE, and voxel-wise oxygen-effect corrections (OSMK 2021) are intentionally left to post-processing or treatment plan optimization.

## Repository Layout

```text
include/
  TsScoreSMKBase.hh   # Shared table lookup, delta-electron tracking, and accumulation logic
  TsScoreAd.hh        # Scorer for Ad
  TsScoreAdStar.hh    # Scorer for AdStar
  TsScoreAn.hh        # Scorer for An
src/
  TsScoreSMKBase.cc
  TsScoreAd.cc
  TsScoreAdStar.cc
  TsScoreAn.cc
```

## Building into OpenTOPAS

Point `-DTOPAS_EXTENSIONS_DIR` to the repository root when configuring OpenTOPAS:

```bash
git clone https://github.com/vvuvv31/topas_SMK_scorer_extension.git
extension_dir="$PWD/topas_SMK_scorer_extension"
topas_src="/path/to/OpenTOPAS"
geant4_cmake="/path/to/geant4/lib/cmake/Geant4"
build_dir="/path/to/build-smk"

cmake -G Ninja -S "$topas_src" -B "$build_dir" \
  -DCMAKE_BUILD_TYPE=Release \
  -DGeant4_DIR="$geant4_cmake" \
  -DTOPAS_EXTENSIONS_DIR="$extension_dir"
cmake --build "$build_dir" --parallel 4
```

During CMake configuration, OpenTOPAS should register the three scorers `Ad`, `AdStar`, and `An`. Add optional flags such as `-DTOPAS_USE_QT=ON` according to your local OpenTOPAS/Geant4 installation, or separate multiple extension directories with semicolons. See the [OpenTOPAS extension documentation](https://opentopas.readthedocs.io/en/main/extension-docs/intro.html) for details.

```bash
export TOPAS_G4_DATA_DIR="/path/to/Geant4/data"
cd /path/to/simulation
"$build_dir/topas" run.txt
```

## Generating `SMK_table.txt` with pyMKM

Microdosimetric lookup tables are not bundled in this repository and should be generated for your target cell line and stopping-power dataset using [pyMKM](https://github.com/BeppeMagro/pymkm) (Magro et al., 2025):

1. Configure `MKTableParameters(use_stochastic_model=True, ...)` with your model's `domain_radius`, `nucleus_radius`, and saturation parameter `z0` (plus track-structure and stopping-power settings).
2. Run `MKTable.compute(...)`.
3. Export with `MKTable.write_txt(params=..., filename="SMK_table.txt", model="stochastic")`.

The exported `pyMKM` stochastic table contains per-element sections (`Fragment H`, `Fragment He`, ..., `Fragment Ne`, up to `Zn`) with four columns per row:

```text
energy [MeV/u]   z_bar_domain [Gy]   z_bar_star_domain [Gy]   z_bar_nucleus [Gy]
```

These map directly to `Ad`, `AdStar`, and `An` respectively (`z_bar_nucleus` is the unsaturated single-event dose-mean cell-nucleus specific energy $\bar{z}_{n,D}$).

The table loader also accepts:
- **5-column per-Z tables**: `Z  E  zd  zdStar  zn`
- **4-column generic tables** (shared across all ions): `E  zd  zdStar  zn`

Each ion table must contain at least two distinct energy points. Lines beginning with `#` or `//` and non-numeric metadata headers (such as `Parameter ...` lines from `pyMKM`) are ignored.

## Usage

### Standard Scoring

```text
s:Sc/SMK_Dtotal/Quantity   = "DoseToMedium"
s:Sc/SMK_Dtotal/Component  = "WaterPhantom"
s:Sc/SMK_Dtotal/OutputType = "csv"
s:Sc/SMK_Dtotal/OutputFile = "SMK_Dtotal"

s:Sc/SMK_Ad/Quantity       = "Ad"
s:Sc/SMK_Ad/Component      = "WaterPhantom"
s:Sc/SMK_Ad/SMKTableFile   = "SMK_table.txt"
s:Sc/SMK_Ad/OutputType     = "csv"
s:Sc/SMK_Ad/OutputFile     = "SMK_Ad"

s:Sc/SMK_AdStar/Quantity     = "AdStar"
s:Sc/SMK_AdStar/Component    = "WaterPhantom"
s:Sc/SMK_AdStar/SMKTableFile = "SMK_table.txt"
s:Sc/SMK_AdStar/OutputType   = "csv"
s:Sc/SMK_AdStar/OutputFile   = "SMK_AdStar"

s:Sc/SMK_An/Quantity       = "An"
s:Sc/SMK_An/Component      = "WaterPhantom"
s:Sc/SMK_An/SMKTableFile   = "SMK_table.txt"
s:Sc/SMK_An/OutputType     = "csv"
s:Sc/SMK_An/OutputFile     = "SMK_An"
```

### Per-Spot Output for Treatment Plan Optimization

When simulating one pencil-beam spot per TOPAS run (e.g., via Time Features) to build influence matrices, enable per-run output without cross-run accumulation on all four scorers (set `OutputType = "binary"` for binary workflows):

```text
s:Sc/SMK_Dtotal/Quantity                       = "DoseToMedium"
s:Sc/SMK_Dtotal/Component                      = "WaterPhantom"
s:Sc/SMK_Dtotal/OutputType                     = "binary"
s:Sc/SMK_Dtotal/OutputFile                     = "SMK_Dtotal"
b:Sc/SMK_Dtotal/OutputAfterRun                 = "True"
b:Sc/SMK_Dtotal/OutputAfterRunShouldAccumulate = "False"

s:Sc/SMK_Ad/Quantity                           = "Ad"
s:Sc/SMK_Ad/Component                          = "WaterPhantom"
s:Sc/SMK_Ad/SMKTableFile                       = "SMK_table.txt"
s:Sc/SMK_Ad/OutputType                         = "binary"
s:Sc/SMK_Ad/OutputFile                         = "SMK_Ad"
b:Sc/SMK_Ad/OutputAfterRun                     = "True"
b:Sc/SMK_Ad/OutputAfterRunShouldAccumulate     = "False"

s:Sc/SMK_AdStar/Quantity                       = "AdStar"
s:Sc/SMK_AdStar/Component                      = "WaterPhantom"
s:Sc/SMK_AdStar/SMKTableFile                   = "SMK_table.txt"
s:Sc/SMK_AdStar/OutputType                     = "binary"
s:Sc/SMK_AdStar/OutputFile                     = "SMK_AdStar"
b:Sc/SMK_AdStar/OutputAfterRun                 = "True"
b:Sc/SMK_AdStar/OutputAfterRunShouldAccumulate = "False"

s:Sc/SMK_An/Quantity                           = "An"
s:Sc/SMK_An/Component                          = "WaterPhantom"
s:Sc/SMK_An/SMKTableFile                       = "SMK_table.txt"
s:Sc/SMK_An/OutputType                         = "binary"
s:Sc/SMK_An/OutputFile                         = "SMK_An"
b:Sc/SMK_An/OutputAfterRun                     = "True"
b:Sc/SMK_An/OutputAfterRunShouldAccumulate     = "False"
```

Arrange the per-spot outputs into four voxel-by-spot matrices $\mathbf{D}$, $\mathbf{A}_d$, $\mathbf{A}_d^*$, and $\mathbf{A}_n$ (using the same per-spot history normalization across all four matrices). For a spot-weight vector $\mathbf{x}$, compute the mixed-field dose and dose-mean specific energies element-wise:

$$D = \mathbf{D}\mathbf{x}, \qquad \bar{z}_{d,D} = \frac{\mathbf{A}_d\mathbf{x}}{D}, \qquad \bar{z}_{d,D}^* = \frac{\mathbf{A}_d^*\mathbf{x}}{D}, \qquad \bar{z}_{n,D} = \frac{\mathbf{A}_n\mathbf{x}}{D}$$

## Parameters

| Parameter | Type | Default | Description |
| --- | --- | --- | --- |
| `SMKTableFile` | string | *(required)* | Path to the microdosimetric lookup table (relative paths resolve from the working directory where `topas` is launched). |
| `EnergyIsPerNucleon` | bool | `"True"` | Interpret the table energy column as kinetic energy per nucleon (MeV/u). Set to `"False"` for total kinetic energy (MeV). |
| `ClampEnergyToTableRange` | bool | `"True"` | Clamp out-of-range energies to the table endpoints. Set to `"False"` to skip steps outside the table energy bounds. |
| `AbortIfIonMissingFromTable` | bool | `"False"` | Abort the session if an ion's atomic number $Z$ is absent from a per-$Z$ table. When `"False"`, ions heavier than the highest tabulated $Z$ clamp to the highest tabulated $Z$ (e.g., $Z > 10 \to \mathrm{Ne}$ for an H–Ne table). |
| `OutputWeightingFactor` | unitless | `1.0` | Optional scalar multiplier applied to scored deposits. |

## Scoring Rules and Physics Notes

- **Ion steps**: Evaluated using pre-step $(Z, E/A)$ with log-linear interpolation in energy (linear fallback if an energy endpoint is $\le 0$).
- **Secondary ($\delta$) electron attribution**: Secondary electrons produced by ions (and their descendant electrons) inherit the creating ion's $(Z, E/A)$ at the production step and contribute $\Delta D_e \times z_q(Z_{\mathrm{ion}}, E_{\mathrm{ion}}/A)$ in the voxel where the electron deposits energy, weighted by the electron step's particle weight. Because track-structure radial dose models already treat $\delta$ electrons as part of the ion track, including them in both the numerator and `DoseToMedium` eliminates dependence on Geant4's electron production cut (`CutForElectron`).
- **Independent electron/photon beams**: Electrons not descending from an ion are not assigned ion table values and score `0` in `Ad`, `AdStar`, and `An`.
- **Thread safety**: Parent-ion attribution is stored in a per-worker stepping-action wrapper (`TsSMKSteppingAction`) attached to each worker thread's `G4TrackingManager`, supporting multi-threaded OpenTOPAS runs (`Ts/NumberOfThreads > 1`).

## Post-Processing for SMK (2018) and OSMK (2021 / 2023)

From the voxel-wise $(D,\, \bar{z}_{d,D},\, \bar{z}_{d,D}^*,\, \bar{z}_{n,D})$:

- **SMK (Inaniwa & Kanematsu, 2018)**:
  $$\alpha_{\mathrm{SMK}} = \alpha_0 + \beta_0 \bar{z}_{d,D}^*, \qquad \beta_{\mathrm{SMK}} = \frac{\bar{z}_{d,D}^*}{\bar{z}_{d,D}} \beta_0$$
  $$S(D) = \exp\!\left(-\alpha_{\mathrm{SMK}} D - \beta_{\mathrm{SMK}} D^2\right) \left[1 + D\left(-\beta_{\mathrm{SMK}} + \frac{1}{2}\left(\alpha_{\mathrm{SMK}} + 2\beta_{\mathrm{SMK}} D\right)^2\right)\bar{z}_{n,D}\right]$$

- **OSMK (Inaniwa et al., 2021)**:
  Because OSMK (2021) keeps $r_d$ and $z_0$ fixed to the normoxic table, the **exact same four scored maps** support voxel-wise hypoxia post-processing for arbitrary 3D $\mathrm{pO}_2$ distributions:
  $$R(\bar{z}_{d,D}, \mathrm{pO}_2) = \frac{\mathrm{pO}_2 + K}{\mathrm{pO}_2 + K\,\dfrac{(\bar{z}_{d,D}/z_R)^\gamma + 1}{(\bar{z}_{d,D}/z_R)^\gamma + R_m}}$$
  $$\alpha_{\mathrm{OSMK}} = \alpha_L + \frac{\alpha_S}{R} + \frac{\beta_0 \bar{z}_{d,D}^*}{R^2}, \qquad \beta_{\mathrm{OSMK}} = \frac{\bar{z}_{d,D}^*}{\bar{z}_{d,D}} \frac{\beta_0}{R^2}$$
  followed by the same survival equation as SMK with $(\alpha_{\mathrm{OSMK}}, \beta_{\mathrm{OSMK}})$.

- **OSMK (Inaniwa et al., 2023)**:
  - For a **uniform $\mathrm{pO}_2$**, generate the oxygen-scaled table with `pyMKM` (`apply_oxygen_effect=True`) and run this extension unchanged.
  - For **3D heterogeneous $\mathrm{pO}_2$** under OSMK (2023), $r_{d,\mathrm{eff}}(\mathrm{pO}_2)$ and $z_{0,\mathrm{eff}}(\mathrm{pO}_2)$ vary per voxel and require $\mathrm{pO}_2$-dependent multi-table lookup during transport, which is outside the scope of this single-table scorer.

## Verification

Verified on OpenTOPAS 4.2.3 with Geant4 11.3.2:

- **$\delta$-electron cut invariance**: 200 MeV/u H, $^4\mathrm{He}$, and $^{12}\mathrm{C}$ beams traversing a 0.1 mm water slab across `CutForElectron` = 0.1, 1, and 10 mm reproduced tabulated $(\bar{z}_{d,D},\, \bar{z}_{d,D}^*,\, \bar{z}_{n,D})$ within `< 0.01%` relative deviation after dividing by `DoseToMedium`.
- **Independent electron beam**: A primary electron beam scored `0` in `Ad`, `AdStar`, and `An`.
- **Multi-threading**: Multi-threaded execution (`Ts/NumberOfThreads > 1`) produced consistent results and exited cleanly.
- **Per-spot output**: Sequential multi-run spot scoring (`OutputAfterRun = "True"`, `OutputAfterRunShouldAccumulate = "False"`) verified in both `csv` and `binary` formats.

## References

- Inaniwa T. & Kanematsu N. (2018), *Adaptation of stochastic microdosimetric kinetic model for charged-particle therapy treatment planning*, Phys. Med. Biol. 63, 095011. [DOI: 10.1088/1361-6560/aabede](https://doi.org/10.1088/1361-6560/aabede)
- Inaniwa T. et al. (2021), *Adaptation of stochastic microdosimetric kinetic model to hypoxia for hypo-fractionated multi-ion therapy treatment planning*, Phys. Med. Biol. 66, 205007. [DOI: 10.1088/1361-6560/ac29cc](https://doi.org/10.1088/1361-6560/ac29cc)
- Magro G. et al. (2025), *pyMKM: An Open-Source Python Package for Microdosimetric Kinetic Model Calculation in Research and Clinical Applications*, Computation 13(11), 264. [DOI: 10.3390/computation13110264](https://doi.org/10.3390/computation13110264)

## License

MIT License — see [LICENSE](LICENSE).
