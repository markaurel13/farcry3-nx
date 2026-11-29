#!/usr/bin/env python3
"""FC3-NX HLSL overrides applied after renut_early_alpha.py in BANJO_HLSL_OVERRIDE.

Replaces the 25-tap (5x5) PCF shadow filter in ps_0700fedd7f79bace.hlsl with a
5-tap PCF (center + 4 diagonal corners) to cut texture fetches by 5x and drop
Maxwell GPR pressure / instruction count.
"""
import os
import re
import sys

PCF_25_RE = re.compile(
    r"([ \t]*)r0\.zw\s*=\s*getWeights2D\(s7_Texture2DDescriptorIndex,\s*s7_SamplerDescriptorIndex,\s*r17\.xy,\s*float2\(0\.5,\s*0\.5\)\)\.xy;"
    r".*?"
    r"r2\.x\s*=\s*ps;\s*\n",
    re.DOTALL,
)


def patch_0700fedd7f79bace(text: str) -> tuple[str, bool]:
    m = PCF_25_RE.search(text)
    if not m:
        return text, False
    indent = m.group(1)
    replacement = (
        f"{indent}// fc3-nx: 5-tap PCF shadow filter (replaces 25-tap 5x5 PCF)\n"
        f"{indent}float4 fc3_pcf4 = float4(\n"
        f"{indent}    tfetch2D(s7_Texture2DDescriptorIndex, s7_SamplerDescriptorIndex, r17.xy, float2(-1, -1)).x,\n"
        f"{indent}    tfetch2D(s7_Texture2DDescriptorIndex, s7_SamplerDescriptorIndex, r17.xy, float2(1, -1)).x,\n"
        f"{indent}    tfetch2D(s7_Texture2DDescriptorIndex, s7_SamplerDescriptorIndex, r17.xy, float2(-1, 1)).x,\n"
        f"{indent}    tfetch2D(s7_Texture2DDescriptorIndex, s7_SamplerDescriptorIndex, r17.xy, float2(1, 1)).x);\n"
        f"{indent}float fc3_pcfC = tfetch2D(s7_Texture2DDescriptorIndex, s7_SamplerDescriptorIndex, r17.xy, float2(0, 0)).x;\n"
        f"{indent}float fc3_sum5 = dot(float4(fc3_pcf4 >= r17.zzzz), float4(1.0, 1.0, 1.0, 1.0)) + ((fc3_pcfC >= r17.z) ? 1.0 : 0.0);\n"
        f"{indent}r2.x = fc3_sum5 * 0.2;\n"
    )
    return text[: m.start()] + replacement + text[m.end() :], True


def main() -> int:
    if len(sys.argv) != 2:
        print("Usage: fc3_shader_overrides.py <hlsl_override_dir>", file=sys.stderr)
        return 2
    hlsl_dir = sys.argv[1]
    if not os.path.isdir(hlsl_dir):
        return 0
    for name in os.listdir(hlsl_dir):
        if name.lower() == "ps_0700fedd7f79bace.hlsl":
            path = os.path.join(hlsl_dir, name)
            with open(path, "r", encoding="utf-8") as f:
                src = f.read()
            patched, ok = patch_0700fedd7f79bace(src)
            if ok:
                with open(path, "w", encoding="utf-8", newline="\n") as f:
                    f.write(patched)
                print(f"fc3_shader_overrides: simplified 25-tap PCF -> 5-tap PCF in {name}")
            else:
                print(f"fc3_shader_overrides: WARNING pattern not found in {name}", file=sys.stderr)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
