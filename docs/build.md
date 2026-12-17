# Build NAM Grid

NAM Grid builds `nam-grid.clap` and `nam-grid.vst3` with CMake. Its persistent
host identity is CLAP ID `io.github.fannon.nam-grid`, vendor **Simon Heimler**,
and VST3 plugin/manufacturer IDs `NGrd`/`Fann` (see
[`config.h`](../NeuralAmpModeler/config.h)). Hosts use these IDs to find the
plugin in saved projects; they must never change after a release.

## Dependencies

- Windows x64: Visual Studio 2022 C++ tools (v143), Windows SDK, CMake >= 3.20,
  Python >= 3.8, Git. Ninja is optional.
- macOS arm64: Xcode command-line tools, CMake, Python, Git. CI builds and tests
  this target; real-host acceptance is tracked in the [release checklist](release-checklist.md).
- Linux x64: GCC >= 12, CMake, Ninja, Python, Git and the X11, OpenGL, FreeType,
  Fontconfig and GTK 3 development packages. On Ubuntu 22.04, the oldest supported
  release base (glibc 2.35):

  ```sh
  sudo apt-get install g++-12 ninja-build pkg-config libfreetype-dev libfontconfig-dev     libx11-dev libxi-dev libxext-dev libxrender-dev libxrandr-dev libxfixes-dev     libxcursor-dev libxinerama-dev libxtst-dev libgl-dev libgtk-3-dev libasound2-dev libjack-jackd2-dev libpulse-dev xvfb libgl1-mesa-dri
  ```

  Configure with `CC=gcc-12 CXX=g++-12` and `-G Ninja`. Run CTest under
  `xvfb-run -a` on machines without a display; see [Linux](#linux).
- Recursive submodules pinned in this repository: iPlug2, NAM Core,
  AudioDSPTools, Eigen and, for the [MPC build](#mpc) only, the inMusic MPC plugin SDK.
- SDKs downloaded by `scripts/setup-deps.py`: CLAP 1.2.10 at `a47f6ba`, helpers at
  `29389e4`, and MIT-licensed VST3 3.8.1 at `3cdf9ca`. No WebView, JUCE, or prebuilt
  graphics libraries are needed for this build.

### Upstream pins and patches

NAM Grid's plugin shell started from
[NeuralAmpModelerPlugin](https://github.com/sdatkinson/NeuralAmpModelerPlugin), which
is not a submodule; check its releases and pull requests for fixes worth porting by hand.
The DSP libraries and framework are pinned submodules. `scripts/setup-deps.py` applies
each `patches/<prefix>-*.patch` stack in file-name order. If a checkout already has
some of the current patches, setup verifies those changes and applies the remaining
diff. Setup refuses unrelated tracked edits. The patch files are the reproducible
source of these changes.

| Submodule | Upstream and pin | Patches | Remove when |
| --- | --- | --- | --- |
| `NeuralAmpModelerCore` | [sdatkinson/NeuralAmpModelerCore](https://github.com/sdatkinson/NeuralAmpModelerCore) `a17870c` (`0.7.0`) | `nam-core-inherit-child-sample-rate`: inherit the enclosing model’s sample rate when a child omits it | When upstream inherits the enclosing sample rate |
| `nam-a2-engine` | [tone-3000/nam-a2-engine](https://github.com/tone-3000/nam-a2-engine) `69e58b7` (`v2.1.0`) | `nam-a2-engine-thread-safe-dispatch`: select the x86 kernel per instance without shared mutable state | When upstream dispatch is thread-safe |
| `AudioDSPTools` | [sdatkinson/AudioDSPTools](https://github.com/sdatkinson/AudioDSPTools) `v0.1.2` | `audio-dsp-001` WAV decoding safety, polarity and extensible files without a `fact` chunk, `002` resampler warm-up, `003` GCC build, `004` stereo IR loading, `005` macOS Lanczos table storage | `v0.2.0` covers `004` with a different stereo API ([#28](https://github.com/sdatkinson/AudioDSPTools/pull/28)) and the alias half of `003` ([#26](https://github.com/sdatkinson/AudioDSPTools/pull/26)); `001`/`002`/`005` are local |
| `iPlug2` | [iPlug2/iPlug2](https://github.com/iPlug2/iPlug2) `d54f690` | `iplug2-clap-enum-metadata`, `iplug2-clap-host-contract`, `iplug2-clap-latency-reporting` (CLAP adapter fixes), `iplug2-process-denormals` (scoped FTZ/DAZ guard around `IPlugCLAP::process` float32 conversion), `iplug2-vst3-process-denormals` (scope denormal handling around VST3 processing, float conversion and bypass), `iplug2-text-entry-keyboard`, `iplug2-text-entry-commit-once` (Windows text entry finishes before its completion handler runs, so a confirmation dialog cannot reopen from the display timer), `iplug2-macos-layer-ownership` (macOS layer/device lifetime fix from [upstream `7c4340e`](https://github.com/iPlug2/iPlug2/commit/7c4340e30)), `iplug2-macos-metal-prefix` (format-specific Metal class names from [upstream `96870c7`](https://github.com/iPlug2/iPlug2/commit/96870c713)), and on Linux only `iplug2-linux-support` from [iPlug2 PR #1336](https://github.com/iPlug2/iPlug2/pull/1336) | Each fix is upstream |
| `eigen` | [libeigen/eigen](https://gitlab.com/libeigen/eigen) `ed8cda3` | None | |
| `mpc-plugin-sdk` | [inmusic-software/mpc-plugin-builder-sdk](https://github.com/inmusic-software/mpc-plugin-builder-sdk) `0e1866d` (`v1.2`) | `mpc-sdk-transient-toggle-test`: check that Smart Gate Learn resets to Off on recall. `mpc-sdk-windows-host-sim`: portable stdin for the test host. | When each fix is upstream |

Core's own nested `Dependencies/eigen` and `Dependencies/AudioDSPTools` are not used;
the build includes the top-level `eigen` and `AudioDSPTools`.

To move a pin, check out the new upstream commit in the submodule, then rebase or drop
each patch: drop patches whose change upstream now contains, and regenerate the rest
against the new commit (for a pull-request backport, diff the PR head against its
merge base). Run `bash build.sh --setup` and the full tests. For Core, also compare
rendered captures and NAM CPU against the previous plugin, as for any DSP change.

## Single-command build

On Windows, install the standard tools from PowerShell:

```powershell
winget install --id Kitware.CMake --exact
winget install --id Microsoft.VisualStudio.2022.BuildTools --exact --override "--wait --passive --add Microsoft.VisualStudio.Workload.VCTools --includeRecommended"
```

Reopen the terminal after installation. Git and Python 3.8 or newer must also be
on `PATH`. A portable Git installation supplies Bash but does not supply the
compiler or CMake. If CMake was installed into the standard Program Files location,
the script can find it even in a terminal opened before installation.
The workload options follow Microsoft's [Visual Studio installation guidance](https://learn.microsoft.com/en-us/visualstudio/install/use-command-line-parameters-to-install-visual-studio).

After installing the platform prerequisites above, run this from the repository
root in Bash (Git Bash/portable Git on Windows, WSL2, macOS or Linux):

```sh
bash build.sh
```

The first run initializes submodules, downloads the pinned SDKs, applies dependency
patches, and builds Release CLAP and VST3 plugins. Later runs reuse dependencies and
compiled files. After pulling changes to dependencies or patches, run
`bash build.sh --setup` to refresh them. Internet access is needed for setup.
Failures stop the script and return a nonzero exit code.

Outputs are under `build/windows/release/out/`, `build/macos/release/out/` or
`build/linux/release/out/`. Git Bash builds Windows plugins using Visual Studio 2022
without needing a developer prompt. WSL2 builds Linux plugins using its Linux
compiler and dependencies; keep that checkout in the WSL file system. The script
uses Ninja on macOS/Linux when available, otherwise CMake's default generator.
An initialized Windows MSVC environment with `cl` and Ninja on `PATH` also uses
Ninja, including portable toolchains. Set `CMAKE_GENERATOR` to override the Windows
generator on the first configure. Otherwise the script uses Visual Studio 2022.
Use `CC=gcc-12 CXX=g++-12 bash build.sh` on Ubuntu 22.04.

Use `bash build.sh --jobs 6` to change the default of three parallel compiler jobs.
Run `bash build.sh --test` to also build and run the CTest and Python suites,
including the VST3 parameter contract on Windows. On headless Linux it uses
Xvfb automatically; install `xvfb-run` first. Run `bash build.sh --help` for options.
Focused test and packaging commands below remain available separately. Preserve
`ThirdPartyNotices.txt` and `notices/` from the output directory when sharing builds.

### Local directories

- `build/<platform>/release/`: the default CMake cache, compiler output and `out/`
  plugin artifacts, separate for Windows, macOS and Linux.
- `build/deps/`: downloaded SDK source caches.
- `build/<platform>/<purpose>/`: opt-in configurations such as sanitizer builds.
- `tmp/<task>/screenshots/`, `logs/` and `reports/`: temporary review artifacts.
  Only selected images maintained with the guides go in `docs/screenshots/`.

Each checkout/worktree owns its build and temporary directories. Prefer managed
worktrees when available; otherwise use the sibling `../nam-grid-worktrees/<task>/`
location described in [AGENTS.md](../AGENTS.md).

Older `build-grid`, `build-release`, `build-cli-*` and similar folders are legacy
caches. The shortcut does not migrate or delete them. CMake embeds absolute paths,
so configure a fresh build in the new layout rather than moving a cache. Remove
old folders only after checking that no DAW or other task still uses their plugins.

## Manual build

From the repository root:

```sh
build_dir=build/windows/release  # use build/macos/release or build/linux/release there
git submodule sync --recursive
git submodule update --init --recursive
python scripts/setup-deps.py
cmake -S . -B "$build_dir" -DCMAKE_BUILD_TYPE=Release
cmake --build "$build_dir" --config Release --target nam-grid-clap nam-grid-vst3 nam-stage-tests nam-aliasing-tests nam-plugin-tests nam-clap-smoke nam-tuner-tests nam-parameter-contract nam-library-tests nam-wav-tests nam-resampling-tests nam-ir-tests --parallel 3
ctest --test-dir "$build_dir" -C Release --output-on-failure
python -m unittest discover -s tests -p "test_*.py"
```

CI fetches Eigen from `eigen-mirror/eigen` on GitHub using a command-scoped URL
rewrite, including nested Eigen submodules. This avoids GitLab checkout outages
while retaining every pinned commit. For the same workaround locally, replace
the submodule-update command above with:

```sh
git -c "url.https://github.com/eigen-mirror/eigen.insteadOf=https://gitlab.com/libeigen/eigen" submodule update --init --recursive --depth=1
```

For MSVC without the Visual Studio generator, use an x64 developer command prompt
and add `-G Ninja` to the configure command.

Setup applies the patch stacks listed in [Upstream pins and patches](#upstream-pins-and-patches).
Do not reset those submodules after setup without applying the patches again.

The `iplug2-text-entry-keyboard.patch` patch gives drawn text entry keyboard ownership:
Windows entry raises/focuses the plugin window, releases mouse capture, and consumes
both key presses and releases while editing, including keys that do not change text.
On Windows a thread message hook, installed while an editor window is open, handles key
messages for the editor and its native text field as they are retrieved, because a host
loop can remove them without dispatching: Bitwig withholds every key once it believes a
modifier is held, which lasts after Alt+Tab away from a plugin window. Keys the UI does
not use stay in the queue for the host.
The native editor host checks foreground ownership and counts keys forwarded to its
host window. These checks cover CLAP and VST3; real DAWs can also intercept keys
before delivering them to a plugin and require separate acceptance testing.

The `iplug2-text-entry-commit-once.patch` patch finishes a Windows text edit before
running its completion handler. The handler can open a modal dialog, whose own message
loop delivers the display timer again: an unfinished edit then commits again inside the
first dialog, stacking another confirmation box, save or error notice per timer tick.
The CLAP smoke test keeps a replace-module-preset box open across timer ticks and
asserts that only one appears.

48 kHz A2-Lite and A2-Full captures use TONE3000's `nam-a2-engine` (`engines/simd`: NEON on
ARM64/ARMv7, runtime-dispatched AVX2+FMA/AVX/SSE2 on x86-64) registered through Core's
`nam::a2::set_factory` hook, with Core's built-in `A2FastModel` as fallback. Release stage
tests verify agreement (`ESR < -100 dB`), odd block sizes, constant-input `prewarm`, and
zero audio-thread allocations between both engines.

macOS uses AudioFFT's Apple Accelerate backend for cabinet IR convolution.
The Lanczos resampler reserves its runtime-generated tables in Mach-O zero-fill storage.
This reduces installed size while preserving their coefficients, alignment and runtime memory use.
`-DNAM_USE_ACCELERATE_FFT=OFF` selects the portable FFT backend for comparisons.
FFT rounding can differ between backends; convolution tests check the direct
reference, variable blocks, silence/tails and processing allocations.

Output:

- Windows CLAP: `build/windows/release/out/nam-grid.clap`
- Windows VST3: `build/windows/release/out/nam-grid.vst3/Contents/x86_64-win/nam-grid.vst3`
- macOS CLAP/VST3: bundles under `build/macos/release/out`.
- Linux CLAP: the single file `build/linux/release/out/nam-grid.clap`, with the font embedded.
  VST3: the `build/linux/release/out/nam-grid.vst3` bundle (`Contents/x86_64-linux/nam-grid.so`).
  The build also leaves loose `resources/` copies in `out/`; the plugins do not need them.
- `ThirdPartyNotices.txt` and `notices/` accompany the binaries. Preserve them when sharing artifacts.


Automatic deployment is disabled. Point your DAW at `build/<platform>/release/out` for local
evaluation, or copy the artifact to a separate test location, then rescan plugins.
Use `-DNAM_FORMATS=CLAP` to build only CLAP. Requested formats fail configuration if
their SDKs are absent.

## CI and releases

To trigger release builds yourself from PowerShell or Bash, with GitHub CLI
installed and authenticated:

```sh
gh workflow run release-native.yml -R Fannon/nam-grid -f tag=v0.2.1
gh run list -R Fannon/nam-grid --workflow release-native.yml --limit 5
```

Replace the tag with the existing version you intend to release. This builds and
tests that tagged commit on Windows x64, macOS Apple Silicon and Linux x64; it does
not include uncommitted local changes. The workflow creates a draft release when
none exists, or replaces the archives on the existing release while preserving its
publication status. It requires repository workflow permissions and uses hosted
runner minutes. macOS bundles are ad-hoc signed, not Developer ID signed or notarized.
Use the manual **Build Native** workflow when you only want development artifacts
without creating or updating a release:

```sh
gh workflow run build-native.yml -R Fannon/nam-grid
```

`.github/workflows/build-test.yml` builds and tests the plugin. Hosted minutes are
billed for this private repository (Linux x1, Windows x2, macOS x10), so the workflow is the
merge gate rather than a post-merge check:

- Pull requests build and test Windows x64 only; documentation-only changes
  (`docs/**`, Markdown, `LICENSE`) do not build. A new push cancels the running build.
- `main` is not rebuilt after merging.
- macOS arm64 and Linux x64 build in the weekly **Build Native** run, on manual runs
  and for releases, which all build every platform.
- sccache caches compiled objects in the GitHub Actions cache (Ninja + MSVC on
  Windows), so unchanged dependencies are not recompiled. A 45-minute job timeout
  stops hung editor tests; pull request artifacts are kept for 3 days, others for 14.

A manual **Build self-hosted** workflow (`self-hosted.yml`) runs the Linux
build and tests on a self-hosted runner. Provision it once with
`sudo scripts/setup-selfhosted-linux.sh`; the workflow checks for the compiler,
CMake, Ninja, X11/GTK and Xvfb dependencies before starting. This lane is
validation-only: the runner may use a newer glibc than the release base, so its
binaries are not published. Release Linux archives remain built on
`ubuntu-22.04` by `build-test.yml`. The workflow is manual-only; do not attach a
self-hosted runner to public pull-request workflows.

The weekly **Build Native** run and the release workflow reuse that job. Release archives are
`nam-grid-windows-x64.zip`, `nam-grid-macos-arm64.zip` and `nam-grid-linux-x64.zip`; each
contains CLAP, VST3, `ThirdPartyNotices.txt` and `notices/`. `scripts/package-release.py`
creates them and fails if a required notice is missing. Archives are created before
artifact upload to retain executable permissions.

To release, set the version in `config.h` (`PLUG_VERSION_STR`, `PLUG_VERSION_HEX`,
`PLUG_VERSION_RC`) and both `resources/nam-grid-*-Info.plist` files, then push a
matching tag such as `v0.1.0`. Alternatively, open **Actions → Release Native → Run
workflow** with an existing tag. The workflow resolves the tag to a commit, rejects
it unless every version string in that commit matches, builds and tests the commit on
all three platforms, and creates a draft release with the archives and
[release notes](release-notes.md). Review and publish the draft from GitHub Releases.
Publishing a release also triggers the builds and attaches the archives; re-running
the workflow replaces its archives without changing the release notes or publication
status. Manual **Build Native** runs only produce build artifacts.

macOS builds ad-hoc sign each complete plugin bundle after linking. They are not
Developer ID signed or notarized. The [README](../README.md) explains how users
clear the download quarantine.

## Documentation deployment

Pull requests build and check the docs without publishing them. GitHub Pages
updates when a release is published, using that release's tagged source. Pushes
to main and draft releases do not deploy the site.

To publish docs explicitly, run **Deploy docs** in GitHub Actions. Its
`source-ref` input accepts a branch, tag or commit and defaults to `main`.
The workflow's **Use workflow from** selector chooses the workflow definition;
`source-ref` chooses the documentation source to publish. For example:

```sh
gh workflow run deploy-docs.yml -R Fannon/nam-grid -f source-ref=main
```

## Linux

The pinned iPlug2 has no Linux backend. On Linux only, setup applies
`patches/iplug2-linux-support.patch`: the X11/GLX NanoVG backend, CLAP and VST3
integration from [iPlug2 PR #1336](https://github.com/iPlug2/iPlug2/pull/1336), rebased
onto the pinned commit after the CLAP patches. Windows and macOS sources are unchanged.
The patch also lets hosts without CLAP timer support keep the editor's own render thread,
and tracks the registered X11 file descriptor. When upstream merges Linux support,
update the iPlug2 pin and remove the patch.

The editor uses X11 (XWayland on Wayland desktops). File dialogs load GTK 3 at runtime.
CLAP hosts drive the editor through their timer and the X11 connection's file descriptor;
the `clap-smoke` test does the same in an X11 parent window, renders the editor, clicks
through the X server, and reopens it. Without a display those editor checks are skipped,
so run CTest under `xvfb-run -a -s "-screen 0 1920x1080x24"`. The VST3 controller test is
Windows only.

Build releases on Ubuntu 22.04 so they run on that glibc and newer. On Windows, a
dedicated WSL distribution works without changing others:
`wsl --install Ubuntu-22.04 --name nam-linux-build`, then build in its Linux file system,
not under `/mnt/c`.

## MPC

The [MPC plugins](mpc.md) are separate VST2-ABI plugins for Akai MPC standalones, built
with the `mpc-plugin-sdk` submodule's framework and tools rather than CMake. Each folder
under `mpc/plugins/` is one plugin. After initializing the submodules, run
`python scripts/setup-deps.py` to apply the pinned dependency patches. Use
`--plugin amp` to build just NG Amp.

```sh
python mpc/build.py                     # native libraries, arm64, skins, SDK validation
python mpc/build.py --target native --test   # MPC plugin tests and the SDK host simulator
python mpc/build.py --test --arm-tests arm64 --emulate   # also the arm64 library under qemu (Linux)
```

The script drives zig with the SDK's 64-bit target (`aarch64-linux-gnu.2.31`/`cortex_a55`),
C++20, `-fsigned-char` for WDL, and `-z nodelete` for the ELF libraries. It compiles
incrementally into `build/<platform>/mpc/obj/` (shared DSP objects once per target), lays out
each page from the plugin's `pages.json` in four Q-Link columns, generates `Plugin Skins/` with
the SDK's `gen_ui.py` through `mpc/skins.py` (column panels, headings and fitted focus
rectangles), replaces the kit graphics with the desktop editor's look (`mpc/nam_kit.py`, cached
per build), and runs `validate.py`. The SDK infers
parameter kinds by probing display text, so each plugin writes a manifest of its menus and
module-dependent controls (`NAM_GRID_MPC_MANIFEST`) that the build merges into `params.json`. Only 64-bit MPCs are supported, so
`plugin.json` has no `file32`; the build accepts the validator's error about that alone. The first run installs zig into
`mpc-plugin-sdk/.sdk-tools/` (ignored by the SDK). `--test` runs
[`mpc/tests/mpc_tests.cpp`](../mpc/tests/mpc_tests.cpp) through the VST2 entry point:
every plugin's module layouts and curves, names, voice and type changes, state round trips,
library folders and files, Smart Gate profiles, programs and dry passthrough. It then runs
the SDK's `host_sim test` on each plugin, which mimics the
MPC host's load sequence, block sizes, parameter quirks, chunks and in-place processing.
The MPC tests also enforce the original host/control contract and load the saved-state
fixtures in `mpc/tests/fixtures/`; do not regenerate them to make a change pass.
Object cache receipts include compiler flags and toolchain identity, so changing
`--debug`, definitions or compiler versions rebuilds the affected sources.

Add `--gallery tmp/<task>/gallery` to capture a deterministic SVG gallery from live
plugin states, including every voice and synced layout plus file/error and empty states.
Open its `index.svg` for visual review. It uses the skin's geometry and assets without
opening an editor or requiring a browser; hardware fonts and touch still need MPC testing.

`--arm-tests arm64` builds the tests and `host_sim` for the shipped arm64 library;
`--emulate` runs them under `qemu-aarch64 -L /usr/aarch64-linux-gnu` (Ubuntu packages
`qemu-user` and `libc6-arm64-cross`). The `linux64` target is the same Linux/glibc
configuration on x86-64, for running them natively in WSL or CI. Run the script inside
Linux (on Windows, the `nam-linux-build` WSL distribution with `ZIG` pointing at a Python
that has `ziglang`); it writes to `build/linux/mpc/`. Emulated timing says nothing about
MPC CPU use.

To install on an MPC over the network, switch on developer mode (see the SDK's
`mpc-plugin-deploy` skill) and run, for each folder in `build/<platform>/mpc/out/`,
`python mpc-plugin-sdk/tools/mpc_remote.py <ip> update "<folder>" --drive 1 --yes --no-color`,
then `restart --yes` once the project on the MPC is saved (the MPC only scans plugins when it
starts). On Windows, set `PYTHONUTF8=1` first: the tool prints characters the console code page
cannot encode when its output is captured.
The tool only lists drives under `/media` and `/nvme`; on models whose internal storage it does
not list (such as the MPC One G2), install over USB into the internal drive's `VST2 Plugins`
instead. A second copy on the card makes every plugin appear twice in the MPC's browser.

## Manual releases

Without GitHub Actions, build, test and package each platform locally from the tagged
commit, then upload the archives:

```sh
git checkout v0.1.0 && git submodule update --init --recursive && python scripts/setup-deps.py
cmake -S . -B build/macos/release -DCMAKE_BUILD_TYPE=Release   # add -G Ninja on Windows and Linux
cmake --build build/macos/release --config Release --target nam-grid-clap nam-grid-vst3 nam-stage-tests nam-aliasing-tests nam-plugin-tests nam-clap-smoke nam-tuner-tests nam-parameter-contract nam-library-tests nam-wav-tests nam-resampling-tests nam-ir-tests --parallel 3
ctest --test-dir build/macos/release -C Release --output-on-failure   # xvfb-run -a ... on Linux
python scripts/package-release.py --build-dir build/macos/release --platform macos-arm64
gh release upload v0.1.0 build/macos/release/nam-grid-macos-arm64.zip --repo Fannon/nam-grid
```

`--platform` is `windows-x64`, `macos-arm64` or `linux-x64`. Create the draft release
once, with `gh release create v0.1.0 --draft --verify-tag --title "NAM Grid v0.1.0"
--notes-file docs/release-notes.md --repo Fannon/nam-grid`, and publish it from GitHub
Releases after all archives are attached and inspected. Check the version strings first,
as the release workflow does. On Windows, also add `nam-vst3-parameter-contract` to the
build targets.

## Tests

During local fixes, build and run only the affected tests. The focused runner uses
an already configured build and never opens the native editor:

```sh
python scripts/test-focused.py --build-dir build/windows/release --suite library
python scripts/test-focused.py --build-dir build/windows/release --suite state
python scripts/test-focused.py --build-dir build/windows/release --list-stage-cases
python scripts/test-focused.py --build-dir build/windows/release --stage-case pedal-comp,spring-tank
python scripts/test-focused.py --build-dir build/windows/release --stage-domain reverbs
python scripts/test-focused.py --build-dir build/windows/release --module butter-comp
python scripts/test-focused.py --build-dir build/windows/release --clap-case pedal-comp
python scripts/test-focused.py --build-dir build/windows/release --changed
```

Suites include `library`, `state`, `dsp`, `ir`, `resampling` and `parity`. The state suite
forces headless CLAP smoke and includes the VST3 parameter contract on Windows.
`--module <name>` runs the exact stage cases plus a filtered `nam-aliasing-tests --module <name>`
check for a module (use `--list-modules` to discover names). `--stage-case a,b,c` runs
comma-separated stage groups; `--stage-domain <domain>` runs one parallel CTest bucket
(`core`, `dynamics`, `drives`, `eq`, `delays`, `reverbs`, `mod-pitch`, `clicks-trails`);
`--clap-case <section>` runs specific headless sections of `nam-clap-smoke`; and `--changed`
auto-selects minimal affected tests from `git diff --name-only`. Existing specialized stage
flags remain supported.

CTest labels support selection with `-L headless`, `-L library`, `-L dsp`, or
exclusion with `-LE ui`. The `ui` label includes the full CLAP smoke test, which
also contains DSP/state checks; use the focused state suite or `--clap-case` to run that
coverage without an editor. UI tests share a `RESOURCE_LOCK native-editor` within one
`ctest --parallel` invocation, while each test uses a private `NAM_GRID_HOME` directory.
Full validation still runs every test via `bash build.sh --test` as the final step,
preferably in CI.

| CTest | Coverage |
| --- | --- |
| `ir-convolution` | Adaptive direct/FFT cabinet convolution against the direct processor, variable blocks, resampling and allocation checks |
| `capture-library` | Library scanning, metadata, search, menus and atomic preference writes |
| `library-startup` | Background library startup, index recovery and library availability after plugin initialization |
| `ir-profile` | Offline WAV profiling, stereo magnitudes, energy timing and sidecar filenames |
| `wav-decoder` | WAV decoding and malformed-file rejection |
| `macos-lanczos-storage-clap`, `macos-lanczos-storage-vst3` | macOS only: Lanczos tables reserve zero-filled memory in the plugin executable |
| `resampling` | Resampler warm-up with exact WDL allocations |
| `aliasing` | Every module through stereo slot DSP, coherent spectral analysis, zero reported built-in latency and pedal alias rejection; [extended audit](dsp-aliasing.md) |
| `stages-<domain>` | Parallel DSP domain buckets (`core`, `dynamics`, `drives`, `eq`, `delays`, `reverbs`, `mod-pitch`, `clicks-trails`) covering every DSP module, slot stages, grid routing, realtime allocation checks, cross-module invariants (cross-rate delay capacity, 8.0 s synced tempo window, float32 denormal timing, low-E gate stability, +18 dB saturation monotonicity), click/pop & trails sweeps, and ARM planar/portable A2 bit identity |
| `plugin-lifecycle` | Headless rig transitions, host resets, latency changes and state load/save regressions |
| `reference-parity` | Opt-in: one NAM capture through NAM Grid and the official NeuralAmpModelerPlugin shell with neutral settings, compared sample by sample at 48 and 44.1 kHz with two block sizes; `reference-parity-hot` repeats it at +20 dB input and output, and `reference-parity-lite` repeats the A2 Lite check. Needs `-DNAM_REFERENCE_CLAP=<path>` |
| `clap-smoke` | The real CLAP plugin: state recall and rejection, automation, every catalog control, presets, library browser and native editor checks |
| `clap-denormal-probe` | Headless real CLAP `data32` float32 denormal guard and timing regression probe (re-enables host denormals before every callback to verify `iplug2-process-denormals.patch` and catch `>2×` slowdowns) |
| `tuner` | Tuner detection, mute and automation through CLAP |
| `parameter-contract` | Frozen host IDs, names, ranges, mappings, module/algorithm IDs and plugin identity; CLAP host-contract regressions (text buffers, stepped text, short writes/reads, rescans, port configurations) |
| `docs-controls` | Module control tables against compiled ranges, units and insertion defaults, including the plugin's display rounding |
| `vst3-denormal-probe` | Windows x64 only. Tests the real float32 processor and host bypass with subnormal input and checks that the host FTZ/DAZ settings are restored. |
| `vst3-parameter-contract` | Windows only: the built VST3 controller's IDs, class ID, automation flags and normalization |
| `editor-host` | Windows only: CLAP and VST3 native editor bounds at the active monitor scale, decimal/negative value entry, Escape cancellation, tooltips and editor reopening |

The Python unit tests cover the on-demand report and audit scripts and check that
every in-repo Markdown heading link resolves on both GitHub and the VitePress site.
They also exercise the module-table parser with deliberately wrong ranges,
defaults, units and missing rows. `docs-controls` obtains fresh metadata from
`nam-parameter-contract`; it never reads or rewrites the compatibility fixture.
Module-guide changes run the build workflow too, so table-only edits receive this check.
See the [compatibility contract](development.md#parameter-and-project-compatibility)
before changing controls, modules or saved state.

The `reference-parity` audit needs the official shell as an external binary, so it is
not part of the default CI configuration. Configure with
`-DNAM_REFERENCE_CLAP=/path/to/NeuralAmpModeler.clap`, build `nam-reference-parity`
and run `ctest --test-dir <build> -C Release -R '^reference-parity$'`. It uses Core's
WaveNet, LSTM and A2 example captures, sets both plugins to one NAM slot with unity
gain, no gate or EQ, Raw output and the full-size model, and fails on a difference
above 1e-6 (or a relative difference above 140 dB). `reference-parity-hot` repeats the
matrix at +20 dB input and output, the common limit of both shells. At non-zero gain,
Grid computes slot gain with `pow(10, dB/20)` while the official shell uses its slightly
truncated `IAMP_DB` constant; the two gains differ by about 5e-14 relative at +20 dB,
which only changes float rounding inside the model. `reference-parity-lite` repeats the
A2 capture with Grid's Full Quality off against the reference's Slim at its smallest
submodel. Pass repeated `--model`, `--rate` and `--buffer` arguments to audit other
captures; `--json` records peaks, gain, latency and error. `--grid-only` renders Grid
without the reference, for stress levels outside the official gain ranges.

For DSP/state regression checks without opening the native editor, set
`NAM_GRID_HEADLESS_SMOKE=1` when running `nam-clap-smoke`. This includes Smart Gate
learning, host automation, routing/modulation and cached-control checks in every
slot. `NAM_GRID_CACHE_SMOKE=1` limits the later checks to cached slot automation.
Unset these variables for the normal complete CLAP/editor smoke test.

WAV regression tests can run under sanitizers: configure a separate build with
`-DNAM_WAV_ASAN=ON`, build `nam-wav-tests`, and run
`ctest --test-dir <build> -C Release -R wav-decoder --output-on-failure`.
Resampler warm-up regressions work the same way with `-DNAM_RESAMPLING_ASAN=ON`,
target `nam-resampling-tests` and `-R '^resampling$'`. On Windows run both build and
test inside the same x64 developer command prompt so the compiler's
`clang_rt.asan_dynamic-x86_64.dll` is on `PATH`. Ordinary builds leave these options
off and do not need that DLL.

The [release checklist](release-checklist.md) also asks for the plugin validators.
CI runs both validators on every build via `scripts/validate-plugins.py`, which
isolates `NAM_GRID_HOME` and enforces the release checklist's `Noise Learn`-only
deviation rule on `clap-validator`'s `state-reproducibility-*` checks. To run
them locally, build the VST3 SDK validator from the setup cache (on macOS with
command-line tools only, pass `XCODE_VERSION=16` in the environment and cache):

```sh
XCODE_VERSION=16 cmake -S build/deps/VST3_SDK -B build/macos/vst3-validator -DCMAKE_BUILD_TYPE=Release \
  -DSMTG_ENABLE_VSTGUI_SUPPORT=OFF -DSMTG_ADD_VST3_PLUGINS_SAMPLES=OFF -DXCODE_VERSION=16
cmake --build build/macos/vst3-validator --target validator
python scripts/validate-plugins.py \
  --clap build/macos/release/out/nam-grid.clap --clap-validator /path/to/clap-validator \
  --vst3 build/macos/release/out/nam-grid.vst3 --vst3-validator build/macos/vst3-validator
```

For CPU, deadline and waveform-equivalence reports covering every built-in FX mode,
NAM and IR loading, see [fx-performance.md](fx-performance.md). Those tools are
opt-in and run separately from CTest.

## Windows editor and display scaling

`bash build.sh --test` includes `editor-host`, a small native host for both formats.
It checks the active monitor's actual DPI, opens each editor twice, enters `-3.5`
into the global Input value after double-click selection, cancels a second edit with
Escape, checks focus with a separate host window foreground, verifies browser typing
on open, counts forwarded host keys, tests VST3 key callbacks, reads the native
tooltip, and checks that the value survives reopening. It isolates user settings.

For a display-scale check, set Windows **Settings > System > Display > Scale** to
125%, 150%, or 200%, then run the following with the corresponding `--scale`
value (`1.25`, `1.5`, or `2`). The command fails if the requested scale is not
active on the primary display; a host scale argument alone does not simulate a
different monitor DPI. Example for Ninja (add `Release/` before the executable
when using Visual Studio):

```sh
build/windows/release/NeuralAmpModeler/nam-editor-host-tests.exe build/windows/release/out/nam-grid.clap build/windows/release/out/nam-grid.vst3/Contents/x86_64-win/nam-grid.vst3 --scale 1.25 --screenshots tmp/editor-scaling/125
```

Repeat for each scale and inspect the captured frames for clipped labels or
misaligned value fields. These protocol-host checks complement real DAW testing:
in a CLAP host and a VST3 host, check typed negative and decimal values, Enter and
Escape, the full description tooltip, both Cosmic Echo graph tooltips, opening
and closing the editor, and moving it between monitors with different DPI. Reopen
the saved project and confirm its values and sound are retained. Restore your
usual Windows scale after the checks.

## Editor screenshots

For focused routing and frequency-hover checks on Windows, set
`NAM_GRID_ROUTING_SMOKE=1` when running `nam-clap-smoke`. It checks opening Routing
without changing mode, switching modes on the page, and state preservation while
hovering module frequency charts and the Signal Monitor. An optional absolute
screenshot-directory argument captures both routing modes and the hover readouts.

For focused native mode-selector checks on Windows, set `NAM_GRID_MODE_SMOKE=1`
when running `nam-clap-smoke`. It checks every dropdown choice, the current-item
checkmark, cancellation, unchanged selection, recall and two-choice toggles, then
exits before the remaining editor checks. An optional screenshot directory captures
the closed selectors for visual review. Unset it for the complete smoke test.

The README gallery comes from the opt-in `nam-readme-gallery` target on Windows
and macOS; see [screenshots/README.md](screenshots/README.md).

For browser UI iteration on Windows, set `NAM_GRID_BROWSER_SMOKE=1` when running
`nam-clap-smoke`. This retains the DSP/state setup and the browser/preset interaction
checks, skipping the large slot-edit matrix and subsequent unrelated editor checks.
An optional fourth argument names a screenshot directory; captures come from the
plugin's own OpenGL surface. The native test runs in a private temporary
`NAM_GRID_HOME`, so it never reads or changes your own settings or library folders,
even if it aborts.

For a native FX visualization sweep, set `NAM_GRID_FX_VISUALS=1` instead. It
retains the DSP/state setup, then renders every catalog module at musical defaults
with audio and at minimum/maximum control values. Supply the optional screenshot
directory to review `fx-<effect ID>-default/min/max.bmp` artifacts. It exits before
the unrelated browser/menu matrix. See [ui.md](ui.md) for display semantics.
Dynamics modules also get a `-heavy.bmp` frame for reviewing the 16 dB overrange
markers with live audio.
For a targeted iteration, `NAM_GRID_FX_VISUALS_ONLY=11,14` limits the sweep to the
listed module IDs (Digital Delay and Room here); unset it for all modules.
