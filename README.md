# Alpha Decay Planetarium

Run the local 3D viewer to calculate alpha-decay half-lives and compare them with measurements. The models use illustrative assumptions. Their output does not estimate experimental uncertainty.

## Download and run

Download the viewer from the [v1.0.0 release](https://github.com/Roonil03/AlphaDecaySimulation/releases/tag/v1.0.0). On Windows, extract `AlphaDecay-Windows.zip`. It contains `AlphaDecay.exe` and `CREDITS.md`. Run `AlphaDecay.exe`. On Linux, extract `AlphaDecay-linux.tar.gz` once. Run `./AlphaDecay`. The Linux binary targets Ubuntu 24.04 x86-64 with glibc 2.39 or newer, X11 and OpenGL 3.3. Both viewers need an OpenGL 3.3 graphics driver. See [installation](install.md) for source builds and platform details.

For development builds, use the [Tests workflow](https://github.com/Roonil03/AlphaDecaySimulation/actions/workflows/ci.yml). Choose a successful run for the commit you want to test. Download `AlphaDecay-Windows` or `AlphaDecay-Linux`. These require access to the repository's workflow artifacts. Linux workflow downloads wrap `AlphaDecay-linux.tar.gz` in an additional artifact archive.

Choose an isotope and calculate its decay estimate. Drag the scene to orbit and scroll to zoom. The population view draws independently sampled nuclei with illustrative positions and sizes. **Single nucleus / barrier view** shows the inner boundary in blue and the outer turning radius as a gold wireframe. Deformed shapes show the nuclear surface. Their barrier and turning surfaces are schematic. The potential plot and half-life change with the selected model and inputs.

## Inside the viewer

![Po-212 population view at time zero, with 180 blue nuclei and the calculated and measured half-lives in the control panel.](docs/screenshots/po212-population.png)

For Po-212, the external barrier model gives **768 ns** with the inputs shown. The measured partial half-life for this decay channel is **295.1 ns**. Press **Play** to see the sampled population decay. The positions and sizes of the nuclei are illustrative.

![Po-212 single-nucleus view with a blue deformed nuclear surface inside a gold wireframe sphere.](docs/screenshots/po212-barrier.png)

With the **Woods-Saxon** potential and **Deformation and daughter channels** enabled, the blue surface shows the assumed nuclear shape. The gold wireframe marks the outer turning radius of the spherical reference calculation. The barrier drawing is schematic.

## Command-line example

The same C++ core also accepts one JSON [structured text] request through standard input. For example, in PowerShell from the folder containing the Windows executable:

```powershell
'{"schema_version":1,"parent_z":84,"parent_a":212,"q_mev":8.9542,"l":0,"radius_fm":9.0,"preformation":0.1,"assault_hz":1e21}' | .\AlphaDecay.exe --run
```

The response includes `log10_half_life_s`, the base-10 logarithm of the estimated half-life in seconds. An invalid request returns a JSON error on standard error and a nonzero exit status. `AlphaDecay --self-test` checks embedded reference calculations. The [native guide](native/README.md) describes the schema [request format], limits and status values.

## Models and sources

The [external model notes](docs/external-model.md) describe WKB, an approximation for quantum tunneling through the Coulomb and centrifugal barrier. The [spherical model notes](docs/spherical-models.md) cover finite well and Woods-Saxon potentials. Both include equations and research sources. See [deformed channel assumptions](docs/deformed-channels.md) for orientation and daughter states, and [solver comparisons and uncertainty](rust/numerov/README.md) for Numerov results. Catalog measurements are alpha partial half-lives where stated: the half-life for the specified alpha-decay channel alone.

The [Python compatibility client instructions](install.md#optional-research-and-python-compatibility-tools) show catalog comparisons with `--validate` and a separate two-channel comparison with `--validate-holdout`. These compare the WKB baseline with Qi's empirical law and Ren's shell-corrected estimate. The [holdout assumptions and sources](observatory/HOLDOUT.md) explain why exclusion from Ren's half-life fit depends on its published selection. This tiny sample does not establish general accuracy or independence from Qi's fit.

The optional [research tools and setup guide](research/README.md) cover a scheduler, campaign supervisor, calibration tools and proofs. Go workers and Python analysis tools call the native executable for physics predictions. The Lean proofs concern model properties. The [v1.0.0 release](https://github.com/Roonil03/AlphaDecaySimulation/releases/tag/v1.0.0) provides `research-windows.zip` and `research-linux.tar.gz`. Download the native executable separately. For development builds, use the [Research tools workflow](https://github.com/Roonil03/AlphaDecaySimulation/actions/workflows/research.yml). It provides `AlphaDecay-research-Windows` and `AlphaDecay-research-Linux` artifacts for the selected commit.

See [contributing](CONTRIBUTING.md) to propose changes, [security](SECURITY.md) to report a vulnerability, and [credits](CREDITS.md) for dependency notices.
