#!/usr/bin/env python3
"""Fill a package: the launcher, and its kit with all that making the game from the player's WAD takes.

  make_kit.py linux|windows BUILD_DIR OUT_DIR --version V --llvm DIR [--cc DIR] --translator FILE --dtk FILE

BUILD_DIR is a finished native build; its objects made from generated/ (the game's) are left out, and the kit has only the rest.
--llvm is an llvm-mingw release that runs here; --cc, the one that runs on the player's system (the same release).
generated/ is read for which headers and libraries its files need: only those of the toolchain are packed.
"""
import argparse, hashlib, os, pathlib, re, shlex, shutil, subprocess, sys

ap = argparse.ArgumentParser()
ap.add_argument("system", choices=["linux", "windows"]); ap.add_argument("build"); ap.add_argument("out")
for a in ("version", "llvm", "translator", "dtk"): ap.add_argument("--" + a, required=True)
ap.add_argument("--cc")
o = ap.parse_args()
WIN = o.system == "windows"; EXE = ".exe" if WIN else ""
HERE = pathlib.Path(__file__).resolve().parent; PORT = HERE.parents[2]
BUILD, OUT, LLVM = (pathlib.Path(p).resolve() for p in (o.build, o.out, o.llvm))
CC = pathlib.Path(o.cc or o.llvm).resolve(); KIT = OUT / "kit"
TARGET = "x86_64-w64-windows-gnu" if WIN else "x86_64-linux-gnu"
TRIPLE = "x86_64-w64-mingw32"

def run(args, **k): return subprocess.run([str(a) for a in args], check=True, text=True, capture_output=True, **k).stdout
def put(src, dst):
    dst.parent.mkdir(parents=True, exist_ok=True); shutil.copyfile(src, dst)   # a link is followed
    if os.access(src, os.X_OK): dst.chmod(0o755)
if OUT.exists(): sys.exit(f"{OUT} is there already")
KIT.mkdir(parents=True)

# ---- the port's own objects and libraries, and the two command lines
commands = run(["ninja", "-C", BUILD, "-t", "commands", "cubello" + EXE]).splitlines()
shard = shlex.split(next(c for c in commands if "/base_common/shard_" in c and " -c " in c))
flags = ["--no-default-config", "-stdlib=libc++" if WIN else "-stdlib=libstdc++"]
skip = False
for a in shard[1:]:
    if skip: skip = False; continue
    if a in ("-Xclang", "-MT", "-MF", "-o", "-c"): skip = True; continue
    if a in ("-MD", "-Winvalid-pch") or a.startswith("-ffile-prefix-map="): continue
    if a.startswith("-I"):
        p = pathlib.Path(os.path.normpath(a[2:])); flags.append("-I" + (os.path.relpath(p, PORT))); continue
    flags.append(a)
(KIT / "cc.txt").write_text("\n".join(flags) + "\n")

link = shlex.split(re.split(r" && ", commands[-1])[1].replace("\\$ORIGIN", "$ORIGIN"))
names, line, used = {}, ["--no-default-config"], set()
line += ["-rtlib=compiler-rt", "-unwindlib=libunwind", "-stdlib=libc++"] if WIN else ["-rtlib=libgcc", "-unwindlib=libgcc", "-stdlib=libstdc++"]
line += ["-fuse-ld=lld", "-s"]
for a in link[1:]:
    if skip: skip = False; continue
    if a == "-o": skip = True; continue
    if a.startswith("-Wl,--out-implib") or a.startswith("-fuse-ld"): continue
    if a.startswith("-Wl,-rpath"): line.append("-Wl,-rpath,$ORIGIN"); continue
    if a.startswith("-"): line.append(a); continue
    if "/generated/" in a or re.search(r"(data_sections_init|guest_symbol_table)", a): continue
    f = (BUILD / a).resolve()
    if a not in names:
        n = f.name if a[0] != "/" else pathlib.Path(a).name
        while n in used: n = "_" + n
        names[a] = n; used.add(n); put(f, KIT / "native" / n)
    if f.name.endswith(".dll.a") and not (f.parent.name.startswith("dawn")): sys.exit(f"{f}: this DLL is not in the package")
    line.append(names[a])
(KIT / "link.txt").write_text("\n".join(line) + "\n")
deps = run(["ninja", "-C", BUILD, "-t", "deps"])
for block in deps.split("\n\n"):                                  # nothing packed was made from the game
    obj = block.split(":")[0]
    if "/generated/" in block.replace("/generated/RuntimeConfig.h", "") and obj in names: sys.exit(f"{obj} is made from the game")
for f in (KIT / "native").iterdir():
    if f.suffix in (".a", ".o", ".obj"): subprocess.run([LLVM / "bin/llvm-strip", "--strip-debug", f], check=False, stderr=subprocess.DEVNULL)

# ---- the recipe and the sources it names
def tree(src, dst):
    for f in sorted(src.rglob("*")):
        if f.is_file(): put(f, dst / f.relative_to(src))
for d in ("runtime/src", "runtime/include", "aurora-main/include"): tree(PORT / d, KIT / "port" / d)
for f in ("recomp.yml", "MAP.txt", "CATCHES.txt"): put(PORT / "projects/cubello" / f, KIT / "port/projects/cubello" / f)
put(o.translator, KIT / "bin" / ("translator" + EXE)); put(o.dtk, KIT / "bin" / ("dtk" + EXE))
for f in KIT.joinpath("bin").iterdir(): f.chmod(0o755)

# ---- what goes beside the game
for f in ["dsp_coef.bin"] + (["webgpu_dawn.dll", "dxcompiler.dll", "dxil.dll", "libc++.dll", "libunwind.dll"] if WIN else []): put(BUILD / f, KIT / "files" / f)
tree(BUILD / "wii_bootstrap", KIT / "files/wii_bootstrap")
if not WIN:
    put(next((BUILD / "_deps/png-build").glob("libpng16.so.16")), KIT / "files/libpng16.so.16")
    put(pathlib.Path("/lib/x86_64-linux-gnu/libz.so.1"), KIT / "files/libz.so.1")

# ---- the toolchain: the programs, and of its headers and libraries those that are read
real = LLVM / "bin/clang-22"
clang = [real, "--driver-mode=g++", "--target=" + TARGET]
if WIN: clang.append("--sysroot=" + str(LLVM))
if WIN:
    put(CC / "bin/clang-22.exe", KIT / "cc/bin/clang++.exe")
    for f in ("ld.lld.exe", "libLLVM-22.dll", "libclang-cpp.dll", "libc++.dll", "libunwind.dll"): put(CC / "bin" / f, KIT / "cc/bin" / f)
else:
    put(real, KIT / "cc/bin/clang++"); put(CC / "bin/lld", KIT / "cc/bin/ld.lld")
    for f in ("libLLVM.so.22.1", "libclang-cpp.so.22.1"): put(CC / "lib" / f, KIT / "cc/lib" / f)
    for f in ("libz.so.1", "libzstd.so.1", "libstdc++.so.6", "libgcc_s.so.1", "libssl.so.3", "libcrypto.so.3"): put(pathlib.Path("/lib/x86_64-linux-gnu") / f, KIT / "cc/lib" / f)
gen = PORT / "generated"
sources = [PORT / "runtime/include/mkw_pch.h", *gen.glob("*.cpp"), *gen.glob("build_shards/base_*/*.cpp")]
reads = set()
from concurrent.futures import ThreadPoolExecutor
def headers(s):
    t = run(clang + ["@" + str(KIT / "cc.txt"), "-M", "-x", "c++", s], cwd=PORT)
    return shlex.split(t.replace("\\\n", " "))[1:]
with ThreadPoolExecutor(8) as ex:
    for h in ex.map(headers, sources): reads |= {os.path.normpath(os.path.join(PORT, x)) for x in h}
resource = os.path.realpath(LLVM / "lib/clang/22")
def toolchain(p):                                                  # a file of the toolchain to its place in the kit
    p = pathlib.Path(p)
    for base, to in ((resource, "lib/clang/22"), (LLVM / "lib/clang/22", "lib/clang/22"), *([(LLVM, "sysroot")] if WIN else [("/usr", "sysroot/usr"), ("/lib", "sysroot/lib"), ("/lib64", "sysroot/lib64")])):
        if p.is_relative_to(base): put(p, KIT / "cc" / to / p.relative_to(base)); return True
    return False
for h in sorted(reads):
    if not toolchain(h) and not pathlib.Path(h).is_relative_to(PORT): sys.exit(f"where does {h} go?")
objects = [BUILD / a for a in link if "/generated/" in a or re.search(r"(data_sections_init|guest_symbol_table)", a)]
probe = OUT / ("probe" + EXE)
full = clang + [*objects, "@" + str(KIT / "link.txt"), "-o", probe]
env = dict(os.environ, PATH=f"{LLVM}/bin:" + os.environ["PATH"])
if WIN:
    said = shlex.split(subprocess.run([str(a) for a in full] + ["-###"], cwd=KIT / "native", env=env, text=True, capture_output=True, check=True).stderr.splitlines()[-1])
    dirs = [pathlib.Path(a[2:]) for a in said if a.startswith("-L")]
    for a in said:
        if a.startswith("-l"):
            toolchain(os.path.normpath(next(d / n for d in dirs for n in (f"lib{a[2:]}.dll.a", f"lib{a[2:]}.a") if (d / n).exists())))
        elif a.startswith("/") and a.endswith((".o", ".a")) and not a.startswith((str(BUILD), str(KIT))): toolchain(os.path.normpath(a))
else:
    d = OUT / "probe.d"
    run(full + ["-Wl,--dependency-file=" + str(d)], cwd=KIT / "native", env=env)
    for f in shlex.split(d.read_text().split("\n\n")[0].replace("\\\n", " "))[1:]:
        f = os.path.normpath(os.path.join(KIT / "native", f))
        if not f.startswith((str(BUILD), str(KIT))) and not toolchain(f): sys.exit(f"where does {f} go?")
    probe.unlink(); d.unlink()
    for f in ('crtbegin.o', 'crtend.o'): toolchain('/usr/lib/gcc/x86_64-linux-gnu/12/' + f)   # by these clang knows the folder

# ---- the launcher
sdl = [BUILD / "_deps/sdl-build/libSDL3.a"]
libs = ["-mwindows", "-static"] + ["-l" + l for l in "m kernel32 user32 gdi32 winmm imm32 ole32 oleaut32 version uuid advapi32 setupapi shell32 comdlg32 secur32".split()] if WIN else ["-lm", "-ldl", "-lpthread"]
res = [BUILD / "CMakeFiles/WiiCompiled.dir/app_icon.rc.res"] if WIN else []
run([real, *clang[2:], "--no-default-config", "-fuse-ld=lld", *(["-rtlib=compiler-rt", "-unwindlib=libunwind"] if WIN else ["-rtlib=libgcc"]), "-std=gnu17", "-O2", "-s", "-Wall",
     "-I", BUILD / "_deps/sdl-src/include", *sorted(HERE.glob("*.c")), *res, *sdl, *libs, "-o", OUT / ("Cubello.exe" if WIN else "launcher")], env=env)

# ---- licences, and the version
L = KIT / "licenses"
for f in ("LICENSE", "NOTICE.md", "THIRD-PARTY-NOTICES.md"): put(PORT / f, L / f)
tree(HERE / "licenses", L); put(CC / "LICENSE.TXT", L / "LLVM.txt")
here = str(PORT).encode()
for f in OUT.rglob("*"):
    if f.is_file() and here in f.read_bytes(): sys.exit(f"{f} names this computer's folder")
digest = hashlib.sha256()
for f in sorted(KIT.rglob("*")):
    if f.is_file(): digest.update(str(f.relative_to(KIT)).encode() + b"\0" + hashlib.sha256(f.read_bytes()).digest())
(KIT / "ID").write_text(f"{o.version} {digest.hexdigest()[:12]}\n")
print((KIT / "ID").read_text().strip(), sum(f.stat().st_size for f in OUT.rglob("*") if f.is_file()) >> 20, "MB")
