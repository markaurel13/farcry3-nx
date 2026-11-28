#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"

JOBS="${JOBS:-$(nproc)}"
SWITCH_ONLY=0
FORCE_SHADERS=0
UAM_FLAGS="${UAM_FLAGS:-77247}"

for arg in "$@"; do
  case "$arg" in
    --switch-only) SWITCH_ONLY=1 ;;
    --shaders) FORCE_SHADERS=1 ;;
    -h|--help)
      echo "Usage: $0 [--switch-only] [--shaders]"
      echo "  --switch-only : Skip Stage 1 PC build & host shader prep; rebuild Switch NRO only."
      echo "  --shaders     : Force regenerate deko3d GLSL package + DKSH cache."
      exit 0
      ;;
    *) echo "Unknown option: $arg"; exit 1 ;;
  esac
done

echo "=== FC3-NX Build (jobs=$JOBS, switch_only=$SWITCH_ONLY, force_shaders=$FORCE_SHADERS, uam_flags=$UAM_FLAGS) ==="

# 1. DXC for XenosRecomp (use v1.8.2505.1 if host GLIBC < 2.38, e.g. devkita64 Debian/Ubuntu 22.04)
DXC_BIN="app/thirdparty/reblue-XenosRecomp/thirdparty/dxc-bin/bin/x64/dxc-linux"
DXC_LIB="app/thirdparty/reblue-XenosRecomp/thirdparty/dxc-bin/lib/x64/libdxcompiler.so"
HOST_GLIBC="$(ldd --version 2>/dev/null | head -n1 | grep -oE '[0-9]+\.[0-9]+$' | head -n1 | tr -d '\r\n' || echo 2.34)"
NEED_DXC=0
if [ ! -x "$DXC_BIN" ] || [ ! -f "$DXC_LIB" ]; then
  NEED_DXC=1
elif ! python3 -c "import sys; sys.exit(0 if tuple(map(int, '$HOST_GLIBC'.split('.'))) >= (2, 38) else 1)" && nm -D "$DXC_LIB" 2>/dev/null | grep -q 'GLIBC_2\.3[89]'; then
  echo "Existing libdxcompiler.so requires GLIBC >= 2.38 (host has $HOST_GLIBC); replacing with GLIBC-2.34 compatible DXC..."
  NEED_DXC=1
fi
if [ "$NEED_DXC" = "1" ]; then
  echo "[1/5] Installing DXC Linux binaries (host GLIBC $HOST_GLIBC)..."
  mkdir -p "$(dirname "$DXC_BIN")" "$(dirname "$DXC_LIB")"
  if python3 -c "import sys; sys.exit(0 if tuple(map(int, '$HOST_GLIBC'.split('.'))) >= (2, 38) else 1)"; then
    DXC_URL="https://github.com/microsoft/DirectXShaderCompiler/releases/download/v1.9.2609/linux_dxc_2026_09_28.x86_x64.tar.gz"
  else
    DXC_URL="https://github.com/microsoft/DirectXShaderCompiler/releases/download/v1.8.2505.1/linux_dxc_2025_07_14.x86_64.tar.gz"
  fi
  curl -sL "$DXC_URL" -o /tmp/dxc.tar.gz
  tar -xzf /tmp/dxc.tar.gz -C /tmp ./lib/libdxcompiler.so ./bin/dxc
  mv /tmp/lib/libdxcompiler.so "$DXC_LIB"
  mv /tmp/bin/dxc "$DXC_BIN"
  chmod +x "$DXC_BIN"
  rm -rf /tmp/dxc.tar.gz /tmp/lib /tmp/bin
fi

if [ "$SWITCH_ONLY" = "0" ]; then
  # 2. Assets & shader capture
  mkdir -p app/assets out
  if [ -f app/shader_capture.tar.gz ] && [ ! -d app/out/pc/shader_capture ]; then
    echo "[2/5] Extracting app/shader_capture.tar.gz..."
    mkdir -p app/out/pc/shader_capture
    tar -xzf app/shader_capture.tar.gz -C app/out/pc/shader_capture
  fi
  if [ -f assets/game_root/default.xex ]; then
    if [ ! -e app/assets/default.xex ] || ! cmp -s assets/game_root/default.xex app/assets/default.xex; then
      cp -f assets/game_root/default.xex app/assets/default.xex
    fi
    if [ -f assets/game_root/shadersobj.dat ]; then
      if [ ! -e app/assets/shadersobj.dat ] || ! cmp -s assets/game_root/shadersobj.dat app/assets/shadersobj.dat; then
        cp -f assets/game_root/shadersobj.dat app/assets/shadersobj.dat
      fi
    fi
  elif [ ! -f app/assets/default.xex ]; then
    if command -v gh >/dev/null 2>&1 && gh release view xex-assets >/dev/null 2>&1; then
      echo "Downloading default.xex from private release 'xex-assets'..."
      gh release download xex-assets -p "default.xex" -D app/assets
      gh release download xex-assets -p "shadersobj.dat" -D app/assets || true
    else
      echo "ERROR: app/assets/default.xex not found. Copy default.xex into app/assets/ or authenticate 'gh auth login'."
      exit 1
    fi
  fi

  # 3. Stage 1 PC build (needed for codegen + spirv + shader_cache_switch)
  echo "[3/5] Configuring & building Stage 1 (PC Linux renut)..."
  if ! command -v clang-20 >/dev/null 2>&1 && ! command -v clang-19 >/dev/null 2>&1 && ! command -v clang-18 >/dev/null 2>&1; then
    CLANG_VER="$(clang --version 2>/dev/null | sed -nE 's/.*clang version ([0-9]+).*/\1/p' | head -n1 || echo 0)"
    if [ "${CLANG_VER:-0}" -lt 18 ]; then
      echo "Installing Clang 20 + LLD 20 (ReXGlue requires Clang >= 18)..."
      SUDO=""; [ "$(id -u)" -ne 0 ] && SUDO="sudo"
      $SUDO apt-get update
      $SUDO apt-get install -y --no-install-recommends lsb-release software-properties-common gnupg wget
      curl -fsSL https://apt.llvm.org/llvm.sh -o /tmp/llvm.sh
      $SUDO bash /tmp/llvm.sh 20
      $SUDO apt-get install -y --no-install-recommends clang-20 lld-20
      rm -f /tmp/llvm.sh
    fi
  fi
  CC_BIN="$(command -v clang-20 || command -v clang-19 || command -v clang-18 || command -v clang)"
  CXX_BIN="$(command -v clang++-20 || command -v clang++-19 || command -v clang++-18 || command -v clang++)"
  LD_FLAG=""
  if command -v lld-20 >/dev/null 2>&1; then
    LD_FLAG="-fuse-ld=lld-20"
  elif command -v lld-19 >/dev/null 2>&1; then
    LD_FLAG="-fuse-ld=lld-19"
  elif command -v lld-18 >/dev/null 2>&1; then
    LD_FLAG="-fuse-ld=lld-18"
  elif command -v ld.lld >/dev/null 2>&1; then
    LD_FLAG="-fuse-ld=lld"
  fi
  GLSLANG_BIN="$(command -v glslangValidator)"

  git -c safe.directory='*' checkout -- app/generated/rexglue.cmake 2>/dev/null || true
  if [ -f app/generated/sources.cmake ]; then
    touch app/generated/codegen.build.stamp
  fi

  export CCACHE_DIR="$ROOT/.ccache"
  export CCACHE_SLOPPINESS="${CCACHE_SLOPPINESS:-pch_defines,time_macros}"
  export REXGLUE_DUMP_IMAGE="$ROOT/out/renut_image.bin"

  cmake -B app/out/pc -S app -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_C_COMPILER="$CC_BIN" \
    -DCMAKE_CXX_COMPILER="$CXX_BIN" \
    -DCMAKE_C_FLAGS="-march=x86-64-v2" \
    -DCMAKE_CXX_FLAGS="-march=x86-64-v2 -Xclang -fno-pch-timestamp" \
    ${LD_FLAG:+-DCMAKE_EXE_LINKER_FLAGS="$LD_FLAG" -DCMAKE_SHARED_LINKER_FLAGS="$LD_FLAG"} \
    -DCMAKE_C_COMPILER_LAUNCHER=ccache \
    -DCMAKE_CXX_COMPILER_LAUNCHER=ccache \
    -DBANJO_RENUT_RENDERER=ON \
    -DREXGLUE_RECOMP_DEBUG_INFO=none \
    -DBANJO_GLSLANG_VALIDATOR="$GLSLANG_BIN" \
    -DPython3_EXECUTABLE=/usr/bin/python3 \
    -DPYTHON_EXECUTABLE=/usr/bin/python3 \
    -DREXSDK_DIR="$ROOT/sdk"

  if [ ! -f app/generated/sources.cmake ]; then
    cmake --build app/out/pc --target renut_codegen -j"$JOBS"
    cmake -B app/out/pc -S app -G Ninja \
      -DCMAKE_BUILD_TYPE=Release \
      -DCMAKE_C_COMPILER="$CC_BIN" \
      -DCMAKE_CXX_COMPILER="$CXX_BIN" \
      -DCMAKE_C_FLAGS="-march=x86-64-v2" \
      -DCMAKE_CXX_FLAGS="-march=x86-64-v2 -Xclang -fno-pch-timestamp" \
      ${LD_FLAG:+-DCMAKE_EXE_LINKER_FLAGS="$LD_FLAG" -DCMAKE_SHARED_LINKER_FLAGS="$LD_FLAG"} \
      -DCMAKE_C_COMPILER_LAUNCHER=ccache \
      -DCMAKE_CXX_COMPILER_LAUNCHER=ccache \
      -DBANJO_RENUT_RENDERER=ON \
      -DREXGLUE_RECOMP_DEBUG_INFO=none \
      -DBANJO_GLSLANG_VALIDATOR="$GLSLANG_BIN" \
      -DPython3_EXECUTABLE=/usr/bin/python3 \
      -DPYTHON_EXECUTABLE=/usr/bin/python3 \
      -DREXSDK_DIR="$ROOT/sdk"
  fi

  if [ -f app/generated/codegen.stamp ]; then
    NEED_RECODEGEN=0
    if ! grep -q "0x823EDED8" app/generated/renut_init.cpp 2>/dev/null; then
      echo "overrides.toml updated; forcing rexglue codegen..."
      NEED_RECODEGEN=1
    else
      for _cg_in in app/overrides.toml app/config/renut_crt.toml app/renut_config.toml app/renut_manifest.toml app/assets/default.xex; do
        if [ -f "$_cg_in" ] && [ "$_cg_in" -nt app/generated/codegen.stamp ]; then
          echo "$_cg_in is newer than codegen.stamp; forcing rexglue codegen..."
          NEED_RECODEGEN=1
          break
        fi
      done
    fi
    if [ "$NEED_RECODEGEN" = "1" ]; then
      rm -f app/generated/codegen.stamp app/generated/codegen.build.stamp
    fi
  fi

  DID_CODEGEN=0
  DID_POST_CODEGEN=0
  if [ ! -f app/generated/codegen.stamp ]; then
    cmake --build app/out/pc --target rexglue -j"$JOBS"
    (cd app && "$ROOT/sdk/out/linux-amd64/rexglue" codegen "$ROOT/app/renut_manifest.toml" --ignore-stamp)
    DID_CODEGEN=1
  fi

  if [ "$DID_CODEGEN" = "1" ] || [ ! -f app/generated/.tu5_tail_patched ] || [ app/generated/codegen.stamp -nt app/generated/.tu5_tail_patched ]; then
    python3 - <<'PY'
import glob, re
files = sorted(glob.glob("app/generated/renut_recomp.*.cpp"))
tu5_tail = None
for path in files:
    txt = open(path, "r", encoding="utf-8").read()
    m = re.search(r"DEFINE_REX_FUNC\(sub_834AFDF0\)\s*\{.*?\n\}", txt, re.S)
    if m and "loc_834B003C:" in m.group(0):
        idx = m.group(0).index("loc_834B003C:")
        tu5_tail = m.group(0)[idx:]
        break

for path in files:
    txt = open(path, "r", encoding="utf-8").read()
    m = re.search(r"DEFINE_REX_FUNC\(sub_834AFC08\)\s*\{.*?\n\}", txt, re.S)
    if tu5_tail and m and "goto loc_834B003C;" in m.group(0):
        block = m.group(0)
        changed = False
        # Strip any old/duplicate epilogue or tail before cleanly appending tu5_tail
        locs_f = re.findall(r"^(loc_F[0-9A-Fa-f]+):", block, re.M)
        if ("loc_834B00DC:" in block and (block.count("loc_834B00DC:") > 1 or "loc_834B003C:" not in block)) or len(locs_f) != len(set(locs_f)):
            block = re.sub(r"\treturn;\n(?:loc_834B00DC:|loc_834B003C:).*\n\}$", "}", block, flags=re.S)
            changed = True
        if "loc_834B003C:" not in block:
            unique_tail = re.sub(r"\bloc_F([0-9A-Fa-f]+)\b", r"loc_F9\1", tu5_tail)
            block = block[:-1] + "\treturn;\n" + unique_tail
            changed = True
        if changed:
            txt = txt[:m.start()] + block + txt[m.end():]
        # Ensure forward declarations for calls inside tu5_tail
        for callee in ("sub_8347B2F8", "sub_834AB420"):
            decl = f"DECLARE_REX_FUNC({callee});"
            if decl not in txt:
                txt = txt.replace("DEFINE_REX_FUNC(sub_834AFC08)", f"{decl}\nDEFINE_REX_FUNC(sub_834AFC08)", 1)
                changed = True
        if changed:
            open(path, "w", encoding="utf-8").write(txt)
            print(f"Patched sub_834AFC08 tail (loc_834B003C..) in {path}")
    if "goto loc_83494048;" in txt and "loc_83494048:" not in txt:
        m = re.search(r"DEFINE_REX_FUNC\(sub_83493B70\)\s*\{.*?\n\}", txt, re.S)
        if m:
            block = m.group(0)
            epilogue = (
                "\treturn;\n"
                "loc_83494044:\n"
                "\tREX_STORE_D_U8(r21.u32, 0, r19.u8);\n"
                "loc_83494048:\n"
                "\tctx.r1.s64 = ctx.r1.s64 + 656;\n"
                "\tf30.u64 = REX_LOAD_D_U64(ctx.r1.u32, -128);\n"
                "\tf31.u64 = REX_LOAD_D_U64(ctx.r1.u32, -120);\n"
                "\treturn;\n}"
            )
            txt = txt[:m.start()] + block[:-1] + epilogue + txt[m.end():]
            open(path, "w", encoding="utf-8").write(txt)
            print(f"Patched sub_83493B70 epilogue in {path}")
PY
    touch app/generated/.tu5_tail_patched
  fi

  if [ "$DID_CODEGEN" = "1" ] || [ ! -f app/generated/codegen.times.json ] || [ app/generated/codegen.stamp -nt app/generated/codegen.times.json ]; then
    REXSDK_DIR="$ROOT/sdk" python3 tools/post_codegen.py
    DID_POST_CODEGEN=1
  fi

  if [ "$DID_POST_CODEGEN" = "0" ] && [ -f app/generated/codegen.times.json ]; then
    if find app/src app/config -type f -newer app/generated/codegen.times.json -print -quit 2>/dev/null | grep -q .; then
      python3 tools/direct_calls.py --redo
      python3 tools/direct_calls.py --check
    fi
  fi
  [ -f app/generated/sources.cmake ] && touch app/generated/codegen.build.stamp

  mkdir -p out/deko3d_shaders/spirv
  export BANJO_DEKO3D_SPIRV_DIR="$ROOT/out/deko3d_shaders/spirv"
  if [ "$DID_POST_CODEGEN" = "1" ]; then
    rm -f app/out/pc/CMakeFiles/*/cmake_pch.hxx.pch app/out/switch/CMakeFiles/*/cmake_pch.hxx.pch
  else
    for _pch in app/out/pc/CMakeFiles/*/cmake_pch.hxx.pch app/out/switch/CMakeFiles/*/cmake_pch.hxx.pch; do
      if [ -f "$_pch" ] && [ app/generated/renut_pch.h -nt "$_pch" ]; then
        rm -f "$_pch"
      fi
    done
  fi
  cmake --build app/out/pc --target renut -j"$JOBS"

  # 4. Deko3D host tools & Switch shaders
  echo "[4/5] Preparing Deko3D tools & Switch shaders..."
  if [ ! -f out/deko3d_tools/spirv-cross-build/spirv-cross ] || [ ! -f out/deko3d_tools/uam-build/uam ]; then
    if [ ! -d out/deko3d_tools/SPIRV-Cross ]; then
      git clone --depth 1 https://github.com/KhronosGroup/SPIRV-Cross.git out/deko3d_tools/SPIRV-Cross
    fi
    bash tools/deko3d_build_tools.sh out/deko3d_tools/SPIRV-Cross
  fi

  DKSH_NAME="deko3d_shaders.bin"
  if [ "$UAM_FLAGS" != "1471" ]; then
    DKSH_NAME="deko3d_shaders_f${UAM_FLAGS}.bin"
  fi

  if [ "$FORCE_SHADERS" = "1" ] || [ ! -f app/out/renut_switch/deko3d_glsl_switch.cpp ] || [ ! -f app/out/renut_switch/shader_cache_switch.cpp ]; then
    python3 tools/deko3d_shaders.py --spirv out/deko3d_shaders/spirv --out out/deko3d_shaders --jobs "$JOBS" --no-uam
    python3 tools/deko3d_glsl_opt.py --in out/deko3d_shaders/glsl --out out/deko3d_shaders/glsl_opt --jobs "$JOBS"
    python3 tools/deko3d_shader_package.py --glsl out/deko3d_shaders/glsl_opt --out app/out/renut_switch
    python3 tools/renut_switch_shader_cache.py --pc app/out/pc
  fi

  PIPELINE_LIST=""
  for _pl in out/pipeline_list.bin app/config/pipeline_list.bin out/switch_sd/switch/fc3-nx/pipeline_list.bin; do
    if [ -f "$_pl" ]; then
      PIPELINE_LIST="$_pl"
      break
    fi
  done

  NEED_DKSH=0
  if [ "$FORCE_SHADERS" = "1" ] || [ ! -f "app/out/renut_switch/$DKSH_NAME" ]; then
    NEED_DKSH=1
  elif [ -n "$PIPELINE_LIST" ] && [ "$PIPELINE_LIST" -nt "app/out/renut_switch/$DKSH_NAME" ]; then
    NEED_DKSH=1
  fi

  if [ "$NEED_DKSH" = "1" ]; then
    if [ ! -d out/deko3d_shaders/glsl_opt ]; then
      python3 tools/deko3d_shaders.py --spirv out/deko3d_shaders/spirv --out out/deko3d_shaders --jobs "$JOBS" --no-uam
      python3 tools/deko3d_glsl_opt.py --in out/deko3d_shaders/glsl --out out/deko3d_shaders/glsl_opt --jobs "$JOBS"
    fi
    VARIANT_ARGS=(--generic --glsl out/deko3d_shaders/glsl_opt --out "app/out/renut_switch/$DKSH_NAME" --jobs "$JOBS")
    if [ -n "$PIPELINE_LIST" ]; then
      echo "  Using pipeline list: $PIPELINE_LIST"
      VARIANT_ARGS+=(--list "$PIPELINE_LIST")
    fi
    if [ -f out/switch_live.log ]; then
      VARIANT_ARGS+=(--runtime-log out/switch_live.log)
    fi
    if [ -f "app/out/renut_switch/$DKSH_NAME" ] && [ "$FORCE_SHADERS" != "1" ]; then
      VARIANT_ARGS+=(--merge "app/out/renut_switch/$DKSH_NAME")
    fi
    UAM_BANJO_FLAGS="$UAM_FLAGS" python3 tools/deko3d_variant_cache.py "${VARIANT_ARGS[@]}"
  fi

  NEED_HOST_SHADERS=0
  if [ "$FORCE_SHADERS" = "1" ] || [ ! -f app/out/renut_switch/host_shaders/target_readback_cs.deko3d.h ]; then
    NEED_HOST_SHADERS=1
  elif find app/src/renut_engine/gpu/shaders/host -maxdepth 1 -name '*.hlsl' -newer app/out/renut_switch/host_shaders/target_readback_cs.deko3d.h -print -quit 2>/dev/null | grep -q .; then
    NEED_HOST_SHADERS=1
  fi
  if [ "$NEED_HOST_SHADERS" = "1" ]; then
    mkdir -p app/out/renut_switch/host_shaders
    cp app/out/pc/renut_gpu/host_shaders/*.spirv.h app/out/renut_switch/host_shaders/
    LD_LIBRARY_PATH="$ROOT/app/thirdparty/reblue-XenosRecomp/thirdparty/dxc-bin/lib/x64" \
    python3 - <<'PY'
import re, subprocess, sys
gpu_cmake = open("app/src/renut_engine/gpu/gpu.cmake", encoding="utf-8").read()
for stem, profile in re.findall(r"renut_host_shader\(\$\{TARGET\}\s+(\S+)\s+(\S+)\)", gpu_cmake):
    subprocess.check_call([
        sys.executable, "tools/deko3d_host_shader.py",
        "--dxc", "app/thirdparty/reblue-XenosRecomp/thirdparty/dxc-bin/bin/x64/dxc-linux",
        "--spirv-cross", "out/deko3d_tools/spirv-cross-build/spirv-cross",
        "--uam", "out/deko3d_tools/uam-build/uam",
        "--profile", profile,
        "--stem", stem,
        "--src", f"app/src/renut_engine/gpu/shaders/host/{stem}.hlsl",
        "--out", f"app/out/renut_switch/host_shaders/{stem}.deko3d.h",
    ])
PY
  fi
fi

# 5. Stage 2 Switch NRO
echo "[5/5] Building Switch NRO..."
set +u
. /etc/profile.d/devkit-env.sh || true
set -u

git -c safe.directory='*' checkout -- app/generated/rexglue.cmake 2>/dev/null || true
[ -f app/generated/sources.cmake ] && touch app/generated/codegen.build.stamp
chmod +x out/deko3d_tools/spirv-cross-build/spirv-cross \
         out/deko3d_tools/uam-build/uam \
         "$DXC_BIN"

export CCACHE_DIR="$ROOT/.ccache-switch"
export CCACHE_SLOPPINESS="${CCACHE_SLOPPINESS:-pch_defines,time_macros}"
cmake -B app/out/switch -S app -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE="$ROOT/tools/switch/cmake/switch-devkitA64.cmake" \
  -DCMAKE_BUILD_TYPE=Release \
  -DBANJO_SWITCH_LTO=OFF \
  -DBANJO_SWITCH_RENDERER_LTO=ON \
  -DBANJO_SWITCH_LTO_JOBS="$JOBS" \
  -DBANJO_GLSLANG_VALIDATOR="$(command -v glslangValidator)" \
  -DBANJO_PREBUILT_HOST_SHADERS_DIR="$ROOT/app/out/renut_switch/host_shaders" \
  -DPython3_EXECUTABLE=/usr/bin/python3 \
  -DPYTHON_EXECUTABLE=/usr/bin/python3 \
  -DCMAKE_C_COMPILER_LAUNCHER=ccache \
  -DCMAKE_CXX_COMPILER_LAUNCHER=ccache \
  -DREXSDK_DIR="$ROOT/sdk"
cmake --build app/out/switch -j"$JOBS"
ccache -s || true

mkdir -p out/switch_sd/switch/fc3-nx out/switch_elf
NRO="$(find app/out/switch -name 'renut.nro' | head -n 1)"
[ -n "$NRO" ] || { echo "ERROR: renut.nro was not produced"; exit 1; }
cp "$NRO" out/switch_sd/switch/fc3-nx/fc3.nro
if [ ! -f out/switch_sd/switch/fc3-nx/fc3.toml ]; then
  cp app/fc3_switch.toml out/switch_sd/switch/fc3-nx/fc3.toml
fi
DKSH_NAME="deko3d_shaders.bin"
[ "$UAM_FLAGS" != "1471" ] && DKSH_NAME="deko3d_shaders_f${UAM_FLAGS}.bin"
if [ -f "app/out/renut_switch/$DKSH_NAME" ]; then
  cp "app/out/renut_switch/$DKSH_NAME" "out/switch_sd/switch/fc3-nx/$DKSH_NAME"
fi
ELF="$(find app/out/switch -maxdepth 2 -type f \( -name 'renut' -o -name 'renut.elf' \) | head -n 1)"
[ -n "$ELF" ] && cp "$ELF" out/switch_elf/fc3.elf

echo "=== DONE ==="
ls -lh out/switch_sd/switch/fc3-nx/fc3.nro out/switch_sd/switch/fc3-nx/"$DKSH_NAME" 2>/dev/null || true
