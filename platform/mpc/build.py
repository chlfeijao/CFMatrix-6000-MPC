import os
# SPDX-License-Identifier: GPL-3.0-only
# CFMatrix build adapted from InfeKt-MPC

import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, "..", ".."))
SDK = os.path.join(ROOT, "third_party", "mpc-plugin-sdk")
ENGINE = os.path.join(ROOT, "app","engine")
PROJECT = os.path.join(HERE, "CFMatrix")

# The engine's build options. The C++ wrapper sees the same ones (sy_synth's layout depends on them).
ENGINE_DEFINES=["SY_MAX_VOICES=4","HYB_RV_BITS=32","SY_FX_REST=0","SY_OSC_CLEAN=0","SY_DELAY_FRAMES=65536"]
ENGINE_CFLAGS = ["-std=gnu99", "-O2", "-fPIC", "-ffunction-sections", "-fdata-sections",
                 "-fvisibility=hidden", "-ffp-contract=off", "-fno-math-errno", "-w"]

sys.path.insert(0, os.path.join(SDK, "tools"))
import build as sdk  # noqa: E402  (the SDK's tools/build.py)


def engine_sources():
    return [os.path.join(HERE,'infekt',x+'.c') for x in ('adapter','sy_fx','sy_dist_tab','sy_cln_rv')] + [os.path.join(ENGINE,f+'.c') for f in 'mx_board mx_cem mx_synth os os_tables os_voice ../ui/presets_data ../ui/perform ../ui/arp ../ui/chord ../ui/seq'.split()]

def compile_engine(cxx_argv, label, obj_dir):
    """Compiles engine/*.c with the compiler of cxx_argv (zig c++ ... -target T -mcpu=C ...)."""
    if "c++" not in cxx_argv:
        raise sdk.BuildError("platform/mpc/build.py supports the zig toolchain only (the default)")
    i = cxx_argv.index("c++")
    cc = cxx_argv[:i] + ["cc"]
    target = []
    for j, a in enumerate(cxx_argv):
        if a == "-target" and j + 1 < len(cxx_argv):
            target += ["-target", cxx_argv[j + 1]]
        elif a.startswith("-mcpu=") or a in ("-g", "-O0"):
            target.append(a)
    os.makedirs(obj_dir, exist_ok=True)
    objs = []
    for src in engine_sources():
        obj = os.path.join(obj_dir, os.path.basename(src)[:-2] + ".o")
        argv = cc + ENGINE_CFLAGS + target + ["-I" + ENGINE] + ["-D" + d for d in ENGINE_DEFINES] + ["-c", src, "-o", obj]
        p = subprocess.run(argv, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
        if p.returncode != 0:
            sdk.log(p.stdout)
            raise sdk.BuildError("engine build (%s) failed on %s" % (label, os.path.basename(src)))
        objs.append(obj)
    sdk.log("  [%s] engine: %d C files" % (label, len(objs)))
    return objs


_orig_compile = sdk.Builder.compile


def compile_with_engine(self, label, argv, output, allow_version_script_retry=False):
    obj_dir = os.path.join(PROJECT, "build", "engine-obj", label.replace(" ", "_").replace("/", "_"))
    objs = compile_engine(argv, label, obj_dir)
    i = argv.index("c++") + 1
    argv = argv[:i] + ["-I" + ENGINE] + argv[i:] + objs
    return _orig_compile(self, label, argv, output, allow_version_script_retry)


sdk.Builder.compile = compile_with_engine


def main():
    gen = os.path.join(HERE, "generate.py")
    subprocess.check_call([sys.executable, gen])
    args = [PROJECT] + sys.argv[1:]
    for d in ENGINE_DEFINES:
        args += ["--define", d]
    return sdk.main(args)


if __name__ == "__main__":
    sys.exit(main())
