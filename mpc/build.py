#!/usr/bin/env python3
"""Build the NAM Grid MPC plugins into deployable "Simon Heimler - VST - <Name>" folders.

Usage:
    python mpc/build.py [--target all|native|arm64|linux64] [--plugin amp ...] [--test]
                        [--arm-tests arm64 linux64] [--emulate] [--jobs N] [--debug] [--verbose]

Each folder under mpc/plugins/ is one plugin (plugin.json, pages.json and its source).
Output goes to build/<platform>/mpc/:
    native/   libraries for this computer, tested with the SDK's host simulator
    obj/      object files per target (incremental, with dependency files)
    out/Simon Heimler - VST - <Name>/   the folders to copy into <drive>/VST2 Plugins/

The SDK's own build.py builds one folder of C++17 sources. These plugins need C++20, the
shared DSP sources and the upstream dependencies, so this script drives zig directly with
the SDK's 64-bit target and flags, then reuses the SDK's skin generator and validator.
"""

import argparse
import concurrent.futures
import glob
import hashlib
import importlib.util
import json
import os
import platform
import shutil
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
MPC = os.path.join(ROOT, "mpc")
SDK = os.path.join(ROOT, "mpc-plugin-sdk")
SDK_TOOLS = os.path.join(SDK, "tools")
sys.path.insert(0, SDK_TOOLS)
_sdk_spec = importlib.util.spec_from_file_location("nam_grid_mpc_sdk_build", os.path.join(SDK_TOOLS, "build.py"))
sdk = importlib.util.module_from_spec(_sdk_spec)
_sdk_spec.loader.exec_module(sdk)
sys.path.insert(0, os.path.join(ROOT, "mpc"))
import skins  # noqa: E402  (the SDK's gen_ui.py with grouped columns)
import nam_kit  # noqa: E402  (the desktop editor's look for knobs, faders and switches)

# The desktop editor's colours (grid_ui): background, text and the label colour per plugin.
BACKGROUND, TEXT = "ff0e1013", "ffe8ebef"

PLATFORM = "windows" if os.name == "nt" else "macos" if sys.platform == "darwin" else "linux"
BUILD = os.path.join(ROOT, "build", PLATFORM, "mpc")
OUT = os.path.join(BUILD, "out")

SHARED_SOURCES = [os.path.join(ROOT, "NeuralAmpModeler", "AdaptiveIR.cpp"),
                  os.path.join(ROOT, "NeuralAmpModeler", "third_party", "fftconvolver", "FFTConvolver.cpp"),
                  os.path.join(ROOT, "NeuralAmpModeler", "third_party", "fftconvolver", "AudioFFT.cpp"),
                  os.path.join(ROOT, "NeuralAmpModeler", "third_party", "fftconvolver", "Utilities.cpp"),
                  os.path.join(ROOT, "AudioDSPTools", "dsp", "dsp.cpp"),
                  os.path.join(ROOT, "AudioDSPTools", "dsp", "RecursiveLinearFilter.cpp"),
                  os.path.join(ROOT, "AudioDSPTools", "dsp", "ImpulseResponse.cpp"),
                  os.path.join(ROOT, "AudioDSPTools", "dsp", "wav.cpp")]
for _folder in ("NAM", os.path.join("NAM", "wavenet"), os.path.join("NAM", "standard", "a2")):
    _d = os.path.join(ROOT, "NeuralAmpModelerCore", _folder)
    SHARED_SOURCES += sorted(os.path.join(_d, f) for f in os.listdir(_d) if f.endswith(".cpp"))

A2_ENGINE = os.path.join(ROOT, "nam-a2-engine")
A2_SIMD = os.path.join(A2_ENGINE, "engines", "simd")
SHARED_SOURCES += [os.path.join(A2_ENGINE, "adapters", "nam-core", "a2_engine_dsp.cpp"),
                   os.path.join(A2_SIMD, "a2lite", "nam_a2lite.c"),
                   os.path.join(A2_SIMD, "a2full", "nam_a2full.c")]

INCLUDES = [os.path.join(MPC, "src"), os.path.join(SDK, "framework"), os.path.join(ROOT, "NeuralAmpModeler"),
            os.path.join(ROOT, "eigen"), os.path.join(ROOT, "NeuralAmpModelerCore", "Dependencies", "nlohmann"),
            os.path.join(ROOT, "iPlug2", "IPlug"), os.path.join(ROOT, "iPlug2", "WDL"),
            os.path.join(ROOT, "NeuralAmpModelerCore"), os.path.join(A2_SIMD, "a2lite"), os.path.join(A2_SIMD, "a2full")]
DEFINES = ["NAM_ENABLE_A2_FAST", "NOMINMAX", "EIGEN_RUNTIME_NO_MALLOC", "NDEBUG"]
# -fsigned-char: WDL requires a signed char, which ARM does not use by default.
COMMON = ["-fPIC", "-fsigned-char", "-fvisibility=hidden", "-ffunction-sections", "-fdata-sections",
          "-Wno-deprecated-declarations", "-Wno-unused-value", "-Wno-switch"]
CXX = ["c++", "-std=c++20", "-fvisibility-inlines-hidden", "-Wno-deprecated-enum-enum-conversion"]
C = ["cc", "-std=c99"]

# Test/gallery capture fixture (not bundled in shipped plugin folders; users bring their own captures).
TEST_CAPTURE = os.path.join(ROOT, "tests", "fixtures", "gallery", "riffsmith-clean.nam")


VERBOSE = False


def native_target():
    if os.name != "nt":
        return []
    return ["-target", "aarch64-windows-gnu" if platform.machine().lower() in ("arm64", "aarch64") else "x86_64-windows-gnu"]


TARGET_FLAGS = {
    "native": native_target(),
    "arm64": ["-target", "aarch64-linux-gnu.2.31", "-mcpu=cortex_a55"],
    # Diagnostics: the MPC binary's Linux/glibc setup on x86-64, runnable in WSL or CI.
    "linux64": ["-target", "x86_64-linux-gnu.2.31"],
}
# Emulators for --emulate: qemu-user with the Ubuntu cross C library.
EMULATORS = {"arm64": ["qemu-aarch64", "-L", "/usr/aarch64-linux-gnu"], "linux64": []}


class Plugin:
    def __init__(self, folder):
        self.dir = folder
        self.id = os.path.basename(folder)
        with open(os.path.join(folder, "plugin.json"), encoding="utf-8") as fh:
            self.manifest = json.load(fh)
        with open(os.path.join(folder, "pages.json"), encoding="utf-8") as fh:
            self.pages = json.load(fh)
        self.name = self.manifest["name"]
        self.slug = os.path.basename(self.manifest["file64"]).replace("-arm64.so", "")
        self.folder_name = "%s - VST - %s" % (self.manifest["manufacturer"], self.name)
        self.out = os.path.join(OUT, self.folder_name)
        self.sources = sorted(glob.glob(os.path.join(folder, "*.cpp")))
        self.work = os.path.join(BUILD, self.slug)
        self.uses_captures = self.id == "amp"

    def library(self, target):
        if target == "native":
            ext = ".dll" if os.name == "nt" else ".dylib" if sys.platform == "darwin" else ".so"
            return os.path.join(BUILD, "native", self.slug + ext)
        if target == "arm64":
            return os.path.join(self.out, "VST", self.slug + "-arm64.so")
        return os.path.join(BUILD, target, self.slug + ".so")


def all_plugins():
    return [Plugin(d) for d in sorted(glob.glob(os.path.join(MPC, "plugins", "*"))) if os.path.isdir(d)]


def log(msg=""):
    print(msg, flush=True)


def run(argv, env=None, timeout=None):
    p = subprocess.run(argv, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, env=env, timeout=timeout)
    return p.returncode, p.stdout.decode("utf-8", errors="replace")


def display_path(path):
    try:
        return os.path.relpath(path, ROOT)
    except ValueError:
        return os.path.abspath(path)


def object_path(target, source):
    """A stable object name per source: its path in the repository, or, for a source elsewhere
    (another Windows drive makes relpath fail), its file name and a hash of its absolute path."""
    source = os.path.abspath(source)
    try:
        rel = os.path.relpath(source, ROOT)
    except ValueError:
        rel = None
    if rel is None or rel == ".." or rel.startswith(".." + os.sep):
        digest = hashlib.sha1(os.path.normcase(source).encode("utf-8")).hexdigest()[:12]
        rel = "external_%s_%s" % (digest, os.path.basename(source))
    return os.path.join(BUILD, "obj", target, rel.replace(os.sep, "_").replace(":", "_") + ".o")


def up_to_date(obj, dep):
    if not (os.path.isfile(obj) and os.path.isfile(dep)):
        return False
    stamp = os.path.getmtime(obj)
    with open(dep, "r", encoding="utf-8", errors="replace") as fh:
        text = fh.read().replace("\\\n", " ")
    # "target: deps"; Windows drive letters ("C:\...") have no space after their colon.
    _, _, deps = text.partition(": ")
    files, current = [], ""
    for token in deps.split():
        # Make depfiles escape spaces with a backslash.
        if token.endswith("\\") and not token.endswith("\\\\"):
            current += token[:-1] + " "
            continue
        files.append(current + token)
        current = ""
    return bool(files) and not current and all(os.path.isfile(f) and os.path.getmtime(f) <= stamp for f in files)


def compiler_identity(zig):
    code, version = run(zig + ["version"])
    if code != 0 or not version.strip():
        raise sdk.BuildError("Cannot identify the zig compiler: " + version)
    executable = shutil.which(zig[0]) or zig[0]
    stat = os.stat(executable) if os.path.isfile(executable) else None
    return {"command": zig, "version": version.strip(), "executable": os.path.realpath(executable),
            "modified": stat.st_mtime_ns if stat else None, "size": stat.st_size if stat else None}


def matching_command(path, signature):
    try:
        with open(path, encoding="utf-8") as fh:
            return json.load(fh) == signature
    except (OSError, ValueError):
        return False


def is_elf(target):
    return target != "native" or PLATFORM == "linux"


def compile_sources(zig, target, sources, args, label, extra_defines=(), obj_target=None):
    """Compiles changed sources to objects; returns False on failure."""
    opt = ["-O0", "-g"] if args.debug else ["-O2"]
    flags = TARGET_FLAGS[target] + COMMON + opt + ["-I" + i for i in INCLUDES]
    flags += ["-D" + d for d in list(DEFINES) + list(extra_defines)]
    if is_elf(target):
        flags.append("-D_LARGEFILE64_SOURCE")  # readdir64/stat64 for the library scan
    compiler = compiler_identity(zig)
    jobs = []
    for source in sources:
        obj = object_path(obj_target or target, source)
        dep = obj[:-2] + ".d"
        language = C if source.endswith(".c") else CXX
        argv = zig + language + flags + ["-c", source, "-o", obj, "-MMD", "-MF", dep]
        receipt = obj + ".command.json"
        signature = {"compiler": compiler, "argv": argv}
        if up_to_date(obj, dep) and matching_command(receipt, signature):
            continue
        os.makedirs(os.path.dirname(obj), exist_ok=True)
        # A failed compiler can leave an object behind. It must never acquire a valid receipt.
        if os.path.isfile(receipt):
            os.remove(receipt)
        jobs.append((source, argv, receipt, signature))
    if jobs:
        log("[%s] compiling %d of %d %s sources" % (target, len(jobs), len(sources), label))
    failures = []
    with concurrent.futures.ThreadPoolExecutor(max_workers=args.jobs) as pool:
        for (source, _, receipt, signature), (code, out) in zip(jobs, pool.map(lambda j: run(j[1]), jobs)):
            if code != 0:
                failures.append((source, out))
            else:
                with open(receipt, "w", encoding="utf-8", newline="\n") as fh:
                    json.dump(signature, fh, sort_keys=True)
                if VERBOSE and out.strip():
                    log(out.rstrip())
    for source, out in failures:
        log("ERROR compiling %s:\n%s" % (display_path(source), out.rstrip()))
    return not failures


def link(zig, target, objects, output, args, shared=True):
    os.makedirs(os.path.dirname(output), exist_ok=True)
    argv = zig + ["c++"] + TARGET_FLAGS[target] + (["-shared"] if shared else []) + ["-o", output] + objects
    if shared and is_elf(target):
        # -z nodelete: zig's shared-library startup does not run __cxa_finalize on dlclose, so
        # static destructors registered by the C++ code would run from unmapped memory when the
        # host exits (a crash after the plugin is removed). Keep the library mapped after unload.
        argv.append("-Wl,-z,nodelete")
    if shared and target != "native":
        argv += ["-Wl,--gc-sections", "-Wl,--version-script=" + os.path.join(SDK_TOOLS, "exports.map")]
        if not args.debug:
            argv.append("-Wl,-s")
    code, out = run(argv)
    if code != 0:
        log("ERROR linking %s:\n%s" % (display_path(output), out.rstrip()))
        return False
    return True


def build_target(zig, target, plugins, args):
    if not compile_sources(zig, target, SHARED_SOURCES, args, "shared"):
        return False
    shared = [object_path(target, s) for s in SHARED_SOURCES]
    for plugin in plugins:
        if not compile_sources(zig, target, plugin.sources, args, plugin.name):
            return False
        library = plugin.library(target)
        if not link(zig, target, [object_path(target, s) for s in plugin.sources] + shared, library, args):
            return False
        log("[%s] %s (%s)" % (target, display_path(library), sdk.human_size(library)))
    return True


def host_sim(zig, target="native"):
    suffix = "" if target == "native" else "-" + target
    exe = os.path.join(BUILD, "tools", "host_sim" + suffix + (".exe" if os.name == "nt" and target == "native" else ""))
    src = os.path.join(SDK_TOOLS, "host-sim", "host_sim.cpp")
    args = argparse.Namespace(debug=False, jobs=1)
    objects = "host-sim-" + target
    if not compile_sources(zig, target, [src], args, "host simulator", obj_target=objects):
        return None
    if not link(zig, target, [object_path(objects, src)], exe, args, shared=False):
        return None
    return exe


def plugin_env(plugin, **extra):
    env = dict(os.environ)
    env["MPC_PLUGIN_FOLDER"] = plugin.out  # The native library finds Content/ in the assembled folder.
    env.update(extra)
    return env


def dump_params(sim, plugin):
    """Writes params.json: names as reported in static-name mode, menus from the plugin's manifest."""
    os.makedirs(plugin.work, exist_ok=True)
    manifest_path = os.path.join(plugin.work, "menus.json")
    if os.path.isfile(manifest_path):
        os.remove(manifest_path)
    p = subprocess.run([sim, plugin.library("native"), "dump"], stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                       env=plugin_env(plugin, NAM_GRID_MPC_STATIC_NAMES="1", NAM_GRID_MPC_MANIFEST=manifest_path),
                       timeout=300)
    if p.returncode != 0:
        log(p.stderr.decode("utf-8", errors="replace"))
        log("ERROR: host_sim dump failed for %s (exit %d)" % (plugin.name, p.returncode))
        return None
    data = json.loads(p.stdout.decode("utf-8", errors="replace"))
    with open(manifest_path, encoding="utf-8") as fh:
        manifest = json.load(fh)
    kinds = manifest["kinds"]
    plugin.show_output = manifest["showOutput"]
    plugin.shown = manifest["shown"]
    # host_sim infers kinds from the current display text: it misses menus over 16 entries and
    # takes module-dependent controls for fixed lists. The plugin's own description wins.
    for prm in data["params"]:
        kind = kinds.get(str(prm["index"]))
        if kind == "float":
            prm["kind"], prm["choices"] = "float", []
        elif kind == ["Off", "On"]:
            prm["kind"], prm["choices"] = "bool", kind  # A toggle, green when on.
        elif kind is not None:
            prm["kind"], prm["choices"] = "choice", kind
    path = os.path.join(plugin.work, "params.json")
    with open(path, "w", encoding="utf-8", newline="\n") as fh:
        json.dump(data, fh, indent=2)
        fh.write("\n")
    return path


def widget(name, params):
    """The control for a parameter, by its static name and kind."""
    if name == "empty":
        return "empty"
    p = params[name]
    if name.endswith(" Type") or name.endswith(" Model"):
        return {"param": name, "widget": "knob", "overlay": "menu", "polarity": "unipolar"}
    # Settings that always mean the same thing are switches: on/off as a toggle, two to four
    # states as segments when their labels fit a segment (else a menu).
    fits = {2: 10, 3: 7, 4: 4}
    if p["kind"] == "bool" or (p["kind"] == "choice" and 2 <= len(p["choices"]) <= 4
                               and all(len(c) <= fits[len(p["choices"])] for c in p["choices"])):
        return {"param": name, "widget": "switch"}
    if p["kind"] == "choice":
        return {"param": name, "widget": "knob", "overlay": "menu", "polarity": "unipolar"}
    return {"param": name, "widget": "knob", "polarity": "unipolar"}


def section_columns(section, names, show_output):
    """A section's page: main knobs, more knobs, setup (Type, On, files, options), more options.
    Each column is a Q-Link group."""
    knobs = ["%s Knob %d" % (section, k) for k in range(1, 9)]
    second = knobs[4:]
    selector = section + (" Model" if section + " Model" in names else " Type")
    setup = [n for n in (selector, "%s On" % section, "%s Folder" % section, "%s File" % section) if n in names]
    options = ["%s Opt %d" % (section, o) for o in range(1, 26) if "%s Opt %d" % (section, o) in names]
    output = ["Output"] if show_output else []
    # The plugin-wide Output joins Mix in the second knob column when a knob place is free.
    if output and knobs[7] not in names:
        second = knobs[4:7] + output
        output = []
    rest = options + output
    while rest and len(setup) < 4:
        setup.append(rest.pop(0))
    if len(rest) > 4:
        raise SystemExit("ERROR: the %s page has no room for %s" % (section, rest))
    columns = [knobs[:4], second, setup, rest]
    # The first heading names the module, voice or style the section is playing.
    first = "@" + selector if selector in names else section.upper()
    third = "SETUP" if selector in names else "FILE" if "%s Folder" % section in names else "OPTIONS"
    headings = [first, "", third, "OPTIONS" if any(" Opt " in n for n in rest) else "OUTPUT"]
    return columns, headings


def column_anchor(column, shown):
    """The control whose visibility stands for its column's: shown whenever any of the column's
    controls is. None when the column always has something to show."""
    entries = [shown.get(n) for n in column if n != "empty"]
    if not entries or any(e is None for e in entries) or len({e["section"] for e in entries}) != 1:
        return None
    union = set().union(*(set(e["choices"]) for e in entries))
    for name in column:
        if name != "empty" and set(shown[name]["choices"]) >= union:
            return name
    return None


def page_layout(page, names, show_output, shown=None):
    """(controls in reading order, column headings, column anchors) for one page of pages.json."""
    if page.get("library"):
        return ["empty"] * 16, [""] * 4, [None] * 4
    if "columns" in page:
        columns = [list(c) for c in page["columns"]]
        missing = [n for column in columns for n in column if n != "empty" and n not in names]
        if missing:
            raise ValueError("Unknown controls on %s: %s" % (page["name"], ", ".join(missing)))
        headings = list(page.get("headings", [""] * 4))
    else:
        columns, headings = section_columns(page["section"], names, show_output)
    columns = [[n if n in names else "empty" for n in c] + ["empty"] * (4 - len(c)) for c in columns]
    columns += [["empty"] * 4] * (4 - len(columns))
    if any(len(c) > 4 for c in columns) or len(columns) > 4:
        raise SystemExit("ERROR: page %s has more than 4 x 4 controls" % page["name"])
    headings = (headings + [""] * 4)[:4]
    headings = [h if any(n != "empty" for n in columns[i]) else "" for i, h in enumerate(headings)]
    anchors = [column_anchor(c, shown or {}) for c in columns]
    return [widget(columns[c][r], names) for r in range(4) for c in range(4)], headings, anchors


def make_skins(plugin, params_json):
    with open(params_json, encoding="utf-8") as fh:
        names = {p["name"]: p for p in json.load(fh)["params"]}
    shown = {p["name"]: plugin.shown[str(p["index"])] for p in names.values() if str(p["index"]) in plugin.shown}
    pages, headings, anchors, notes = [], {}, {}, {}
    for page in plugin.pages["pages"]:
        controls, page_headings, page_anchors = page_layout(page, names, plugin.show_output, shown)
        pages.append({"name": page["name"], "controls": controls})
        headings[page["name"]] = page_headings
        anchors[page["name"]] = page_anchors
        notes[page["name"]] = {"library": page.get("library", False)}
        if "empty" in page:
            hint = dict(page["empty"])
            hint["count"] = len(names[hint["param"]]["choices"])
            notes[page["name"]]["empty"] = hint
    ui_path = os.path.join(plugin.work, "ui.json")
    with open(ui_path, "w", encoding="utf-8", newline="\n") as fh:
        colour = plugin.pages["colour"]
        json.dump({"kit": "mono", "style": {"background": BACKGROUND, "text": TEXT, "muted": colour, "accent": colour},
                   "pages": pages}, fh, indent=2)
        fh.write("\n")
    out = os.path.join(plugin.out, "Plugin Skins")
    if os.path.isdir(out):
        shutil.rmtree(out)
    handles = {name: "Parameter %d" % p["index"] for name, p in names.items()}
    if not skins.generate(params_json, ui_path, out, BUILD, headings, handles, anchors, notes):
        log("ERROR: gen_ui.py failed for %s" % plugin.name)
        return False
    nam_kit.restyle(out, BUILD)
    return True


def validate(plugin):
    """The SDK validator, accepting the deliberate absence of a 32-bit binary."""
    code, out = run([sys.executable, os.path.join(SDK_TOOLS, "validate.py"), plugin.out, "--params",
                     os.path.join(plugin.work, "params.json")])
    errors = [line for line in out.splitlines() if line.startswith("ERROR")]
    # Only 64-bit MPCs are supported: without file32, 32-bit MPCs ignore the plugin.
    unexpected = [line for line in errors if "file32" not in line]
    if unexpected or (code != 0 and not errors):
        log(out.rstrip())
        log("ERROR: validate.py reported problems with %s (see above)." % plugin.folder_name)
        return False
    warnings = [line for line in out.splitlines() if line.startswith("WARN")]
    log("[validate] %s: ok%s" % (plugin.folder_name, "" if not warnings else " (%d warnings)" % len(warnings)))
    for line in warnings:
        log("  " + line)
    return True


def assemble(plugin):
    os.makedirs(plugin.out, exist_ok=True)
    shutil.copyfile(os.path.join(plugin.dir, "plugin.json"), os.path.join(plugin.out, "plugin.json"))
    shutil.copyfile(os.path.join(ROOT, "ThirdPartyNotices.txt"), os.path.join(plugin.out, "ThirdPartyNotices.txt"))
    shutil.copyfile(os.path.join(ROOT, "LICENSE"), os.path.join(plugin.out, "LICENSE.txt"))


def run_host_test(sim, plugin, seconds, target="native", runner=()):
    wav = os.path.join(plugin.work, "test%s.wav" % ("" if target == "native" else "-" + target))
    log("[%s] host_sim test %s (%g s, 128-frame blocks)" % (target, plugin.name, seconds))
    transient = ["--transient-toggle", "Learn", "--transient-toggle", "Rescan"] if plugin.id == "amp" else []
    p = subprocess.run(list(runner) + [sim, plugin.library(target), "test", "--seconds", str(seconds), "--wav", wav,
                       "--playing"] + transient, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, env=plugin_env(plugin),
                       timeout=3600)
    lines = [line for line in p.stdout.decode("utf-8", errors="replace").rstrip().splitlines()
             if "has an empty name" not in line]
    if p.returncode != 0 or VERBOSE:
        log(os.linesep.join(lines))
    else:
        log("  " + next((line for line in reversed(lines) if line.startswith("Result")), ""))
    return p.returncode == 0


def build_unit_tests(zig, args, target="native"):
    """Builds mpc/tests/mpc_tests.cpp (every plugin, without entry points) against the shared objects."""
    suffix = "" if target == "native" else "-" + target
    exe = os.path.join(BUILD, "tests", "mpc-tests" + suffix + (".exe" if os.name == "nt" and target == "native" else ""))
    source = os.path.join(MPC, "tests", "mpc_tests.cpp")
    if not compile_sources(zig, target, [source], args, "test", ["MPC_GRID_NO_ENTRY"], obj_target="tests" + suffix):
        return None
    objects = [object_path("tests" + suffix, source)] + [object_path(target, s) for s in SHARED_SOURCES]
    if not link(zig, target, objects, exe, args, shared=False):
        return None
    return exe


def stage_test_plugin_folder(parent):
    """Creates a temporary plugin folder with the test capture fixture under Content/Captures/."""
    folder = os.path.join(parent, "test-plugin-folder")
    dst = os.path.join(folder, "Content", "Captures", "riffsmith-clean.nam")
    os.makedirs(os.path.dirname(dst), exist_ok=True)
    shutil.copyfile(TEST_CAPTURE, dst)
    return folder


def run_unit_tests(zig, args, target="native", runner=()):
    exe = build_unit_tests(zig, args, target)
    if exe is None:
        return False
    log("[%s] mpc tests" % target)
    scratch = os.path.join(BUILD, "tests", "scratch-" + target)
    os.makedirs(scratch, exist_ok=True)
    env = dict(os.environ)
    env["MPC_PLUGIN_FOLDER"] = stage_test_plugin_folder(scratch)
    p = subprocess.run(list(runner) + [exe, scratch, os.path.join(MPC, "tests", "fixtures")], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, env=env,
                       timeout=3600)
    log(p.stdout.decode("utf-8", errors="replace").rstrip())
    return p.returncode == 0


def run_gallery(zig, args, destination, plugins):
    import gallery

    source = os.path.join(MPC, "tests", "inspect.cpp")
    exe = os.path.join(BUILD, "tools", "mpc-inspect" + (".exe" if os.name == "nt" else ""))
    if not compile_sources(zig, "native", [source], args, "gallery inspector", ["MPC_GRID_NO_ENTRY"], obj_target="inspect"):
        return False
    objects = [object_path("inspect", source)] + [object_path("native", s) for s in SHARED_SOURCES]
    if not link(zig, "native", objects, exe, args, shared=False):
        return False
    os.makedirs(destination, exist_ok=True)
    scratch_parent = os.path.join(BUILD, "tests")
    os.makedirs(scratch_parent, exist_ok=True)
    snapshot = os.path.abspath(os.path.join(destination, "states.json"))
    amp = next(p for p in all_plugins() if p.uses_captures)
    with tempfile.TemporaryDirectory(prefix="gallery-", dir=scratch_parent) as scratch:
        plugin_folder = stage_test_plugin_folder(scratch)
        env = plugin_env(amp, MPC_PLUGIN_FOLDER=plugin_folder, NAM_GRID_MPC_LIBRARY=scratch, NAM_GRID_MPC_DRIVES="")
        code, out = run([exe, "--gallery", snapshot], env=env, timeout=120)
        if code:
            log("ERROR capturing gallery: " + out)
            return False
    with open(snapshot, encoding="utf-8") as fh:
        count = gallery.generate(sys.modules[__name__], json.load(fh), destination, plugins)
    log("[gallery] %d previews: %s" % (count, os.path.abspath(os.path.join(destination, "index.svg"))))
    return True


def main(argv=None):
    global VERBOSE
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--target", choices=["all", "native", "arm64", "linux64"], default="all")
    ap.add_argument("--plugin", nargs="*", help="plugin folder names under mpc/plugins (default: all)")
    ap.add_argument("--test", action="store_true",
                    help="run the MPC plugin tests and the SDK host simulator against the native builds")
    ap.add_argument("--seconds", type=float, default=3.0, help="host_sim render length")
    ap.add_argument("--arm-tests", nargs="*", choices=["arm64", "linux64"], default=[],
                    help="also build the MPC tests and host_sim for these Linux targets")
    ap.add_argument("--emulate", action="store_true",
                    help="run the --arm-tests builds (Linux only; arm64 needs qemu-user and libc6-arm64-cross)")
    ap.add_argument("--jobs", type=int, default=os.cpu_count() or 4)
    ap.add_argument("--debug", action="store_true")
    ap.add_argument("--verbose", action="store_true")
    ap.add_argument("--gallery", metavar="DIR", help="capture live states and write a deterministic SVG UI gallery")
    args = ap.parse_args(argv)
    VERBOSE = args.verbose

    plugins = all_plugins()
    if args.plugin:
        unknown = set(args.plugin) - {p.id for p in plugins}
        if unknown:
            log("ERROR: unknown plugin(s) %s; choose from %s" % (", ".join(sorted(unknown)), ", ".join(p.id for p in plugins)))
            return 2
        plugins = [p for p in plugins if p.id in args.plugin]
    try:
        zig = sdk.find_zig()
    except sdk.BuildError as e:
        log("ERROR: %s" % e)
        return 1
    if hasattr(sdk, "sdk_version"):
        log("MPC Plugin SDK %s" % sdk.sdk_version())
    # The tests cover every plugin, and the Amp's factory capture.
    for plugin in (all_plugins() if args.test or args.arm_tests else plugins):
        assemble(plugin)
    targets = ["native", "arm64"] if args.target == "all" else [args.target]
    if "native" not in targets and (args.test or args.gallery or args.target == "all"):
        targets.insert(0, "native")
    targets += [t for t in args.arm_tests if t not in targets]
    for target in targets:
        if not build_target(zig, target, plugins, args):
            return 1
    sim = host_sim(zig)
    if sim is None:
        return 1
    if "native" in targets:
        for plugin in plugins:
            params = dump_params(sim, plugin)
            if params is None or not make_skins(plugin, params):
                return 1
            sdk.write_version_xml(plugin.out, plugin.manifest, True)
    if args.target == "all":
        for plugin in plugins:
            if not validate(plugin):
                return 1
        log("Plugin folders: %s" % OUT)
        log("Copy them into <drive>/VST2 Plugins/ on the MPC (MPC OS 3.10.1 or later, with Preferences >")
        log("Enhancements > Enable Enhancements and External Plugin Support switched on).")
    if args.test:
        if not run_unit_tests(zig, args):
            return 1
        for plugin in plugins:
            if not run_host_test(sim, plugin, args.seconds):
                return 1
    if args.gallery and not run_gallery(zig, args, args.gallery, plugins):
        return 1
    # The shipped Linux/ARM libraries, through the tests and host_sim built for the same target.
    for target in args.arm_tests:
        target_sim = host_sim(zig, target)
        if target_sim is None:
            return 1
        if not args.emulate:
            if build_unit_tests(zig, args, target) is None:
                return 1
            log("[%s] built the tests and %s" % (target, display_path(target_sim)))
            continue
        runner = EMULATORS[target]
        if runner and shutil.which(runner[0]) is None:
            log("ERROR: --emulate needs %s (Ubuntu: qemu-user, libc6-arm64-cross)" % runner[0])
            return 1
        if not run_unit_tests(zig, args, target, runner):
            return 1
        for plugin in plugins:
            if not run_host_test(target_sim, plugin, 1., target, runner):
                return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
