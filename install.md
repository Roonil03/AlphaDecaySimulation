# Installation and building

## Windows

Download `AlphaDecay-Windows.zip` from the [v1.0.0 release](https://github.com/Roonil03/AlphaDecaySimulation/releases/tag/v1.0.0) and extract it. The archive contains `AlphaDecay.exe` and `CREDITS.md`. Run `AlphaDecay.exe` directly. It includes its catalog, report data and dependency notices. The viewer needs a working OpenGL 3.3 graphics driver. `AlphaDecay.exe --self-test` checks embedded numerical cases and `AlphaDecay.exe --credits` prints dependency notices.

For a source build install Git, CMake 3.21+, Rust/Cargo 1.75+ and Visual Studio with the C++ desktop workload, then:

```powershell
cmake -S . -B build
cmake --build build --config Release --parallel 2
ctest --test-dir build -C Release --output-on-failure
.\build\Release\AlphaDecay.exe
```

## Linux

Download `AlphaDecay-linux.tar.gz` from the [v1.0.0 release](https://github.com/Roonil03/AlphaDecaySimulation/releases/tag/v1.0.0). It contains `AlphaDecay` and `CREDITS.md` and preserves the executable permission. The tested binary target is Ubuntu 24.04 x86-64 with glibc 2.39 or newer, X11, and OpenGL 3.3. Install X11/OpenGL runtime libraries and a suitable GPU or Mesa driver. Run these commands from the directory containing the downloaded archive.

```sh
tar -xzf AlphaDecay-linux.tar.gz
./AlphaDecay --self-test
./AlphaDecay
```

For an Ubuntu 24.04 source build, install Git, CMake, a C++20 compiler, Rust/Cargo 1.75+ and graphics development libraries:

```sh
sudo apt-get install git cmake g++ libgl1-mesa-dev libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
./build/AlphaDecay
```

CMake fetches the pinned GLFW, Dear ImGui and nlohmann/json revisions on first configuration. The default build includes the Rust Numerov solver. `-DALPHA_ENABLE_NUMEROV=OFF` disables it. On either platform, Python 3 is optional for building. It must be available at CMake configure time to register all Python-based CTest cases. See [their registrations in CMakeLists.txt](CMakeLists.txt). If Python was unavailable, install it and rerun configuration before running the full test suite. The viewer needs a graphical session. `--run` and `--self-test` need no display. An Xvfb display with Mesa can run `--render-preview` in a headless environment.

## Development workflow downloads

For a development build, use the [Tests workflow](https://github.com/Roonil03/AlphaDecaySimulation/actions/workflows/ci.yml). Choose a successful run for the desired commit. Download `AlphaDecay-Windows` or `AlphaDecay-Linux`. Workflow artifacts require repository artifact access. On Windows, unzip the download to get `AlphaDecay.exe` and `CREDITS.md`. On Linux, unzip the workflow download, then run the Linux tar and launch commands above.

## Optional research and Python compatibility tools

Download `research-windows.zip` or `research-linux.tar.gz` from the [v1.0.0 release](https://github.com/Roonil03/AlphaDecaySimulation/releases/tag/v1.0.0). You can also use the source tree. Each bundle contains the Go scheduler and research sources. Download the native executable separately. For development builds, use the [Research tools workflow](https://github.com/Roonil03/AlphaDecaySimulation/actions/workflows/research.yml). It provides `AlphaDecay-research-Windows` and `AlphaDecay-research-Linux` artifacts for the selected commit. Unzip the workflow download to get the research archive. The [research setup guide](research/README.md) covers Python virtual environments, Elixir, Lean, examples and data sources. Run the compatibility CLI from the repository root or the extracted `AlphaDecay-research` directory.

```sh
python -m observatory --core /absolute/path/to/AlphaDecay
python -m observatory --core /absolute/path/to/AlphaDecay --validate
python -m observatory --core /absolute/path/to/AlphaDecay --validate-holdout
```

On Windows use the full path to `AlphaDecay.exe`, or set `ALPHADECAY_CORE` to that path. `--validate` compares the 13-channel benchmark. `--validate-holdout` compares two channels separately. Both report the WKB baseline, Qi's empirical law and Ren's shell-corrected estimate. The [holdout assumptions and sources](observatory/HOLDOUT.md) explain the sample's conditional exclusion from Ren's fit and its limits. The comparison metrics do not propagate input uncertainties. Seeded survival samples describe independent decays for one channel. See the [native input limits](native/README.md) and [external model assumptions](docs/external-model.md) before interpreting results.
