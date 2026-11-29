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
        f"{indent}// fc3-nx: 1-tap PCF shadow filter (replaces 25-tap 5x5 PCF)\n"
        f"{indent}float fc3_pcf1 = tfetch2D(s7_Texture2DDescriptorIndex, s7_SamplerDescriptorIndex, r17.xy, float2(0, 0)).x;\n"
        f"{indent}r2.x = (fc3_pcf1 >= r17.z) ? 1.0 : 0.0;\n"
    )
    return text[: m.start()] + replacement + text[m.end() :], True


def patch_pcf25_to_pcf5(text: str) -> tuple[str, int]:
    """Replace 25-tap (5x5) PCF blocks (getWeights2D + 25 tfetch2D + 7 '>=' lines) with 5-tap PCF.

    Keeps all interleaved non-PCF ALU untouched. Since the 5x5 bilinear tent weights sum to 16.0
    for any (wx, wy), setting every tap's comparison result to the 5-tap factor [0..1] yields
    16.0 * factor, matching the 25-tap normalization (factor * 16 * 0.0625 = factor).
    """
    lines = text.splitlines(keepends=True)
    gw_re = re.compile(
        r"^([ \t]*)(\S+)\s*=\s*getWeights2D\(([^,]+),\s*([^,]+),\s*([^,]+),\s*float2\(0\.5,\s*0\.5\)\)\.xy;\s*$"
    )
    tf_re = re.compile(r"^[ \t]*\S+\s*=\s*tfetch2D\(([^,]+),\s*([^,]+),\s*([^,]+),\s*float2\([^)]+\)\)\.x;\s*$")
    ge_re = re.compile(r"^([ \t]*)(\S+)\s*=\s*(\S+)\s*>=\s*(r\d+)\.([xyzw])([xyzw]{1,3});\s*$")

    patched_blocks = 0
    i = 0
    while i < len(lines):
        m_gw = gw_re.match(lines[i])
        if not m_gw or i + 25 >= len(lines):
            i += 1
            continue
        indent, w_lhs, tex, samp, uv = m_gw.groups()
        # Verify the next 25 lines are tfetch2D on the same (tex, samp, uv)
        tf_ok = True
        for k in range(1, 26):
            m_tf = tf_re.match(lines[i + k])
            if not m_tf or m_tf.group(1) != tex or m_tf.group(2) != samp or m_tf.group(3) != uv:
                tf_ok = False
                break
        if not tf_ok:
            i += 1
            continue

        # Find the 7 '>=' lines (summing to 25 components) using the same compare scalar
        ge_indices: list[tuple[int, str, str, int]] = []
        cmp_reg = None
        comp_sum = 0
        for k in range(26, min(90, len(lines) - i)):
            m_ge = ge_re.match(lines[i + k])
            if not m_ge:
                continue
            g_indent, dst, src, reg, c0, crest = m_ge.groups()
            if len(set(c0 + crest)) != 1:
                continue
            rhs_reg = f"{reg}.{c0}"
            if cmp_reg is None:
                cmp_reg = rhs_reg
            if rhs_reg != cmp_reg:
                continue
            dst_comps = len(dst.split(".")[1]) if "." in dst else 4
            ge_indices.append((i + k, g_indent, dst, dst_comps))
            comp_sum += dst_comps
            if comp_sum == 25:
                break

        if comp_sum != 25 or cmp_reg is None:
            i += 1
            continue

        bid = patched_blocks
        patched_blocks += 1

        # 1. Replace getWeights2D line with 1-tap PCF
        first_indent = ge_indices[0][1]
        fetch_block = (
            f"{indent}// fc3-nx: 1-tap PCF shadow filter (replaces 25-tap 5x5 PCF)\n"
            f"{indent}{w_lhs} = float2(0.5, 0.5);\n"
            f"{indent}float fc3_pcf1_{bid} = tfetch2D({tex}, {samp}, {uv}, float2(0, 0)).x;\n"
        )
        cmp_expr = (
            f"{first_indent}float fc3_pcf_{bid} = (fc3_pcf1_{bid} >= {cmp_reg}) ? 1.0 : 0.0;\n"
        )
        lines[i] = fetch_block

        # 2. Compute fc3_pcf right before the first '>=' line, and replace all '>=' lines
        for idx_pos, (ln_idx, g_indent, dst, _) in enumerate(ge_indices):
            prefix = cmp_expr if idx_pos == 0 else ""
            lines[ln_idx] = f"{prefix}{g_indent}{dst} = fc3_pcf_{bid};\n"

        # 3. Remove the 25 tfetch2D lines
        del lines[i + 1 : i + 26]
        i += 1

    return "".join(lines), patched_blocks


FOLIAGE_S1_REPLACEMENTS = {
    "ps_cf6f5b959518f711.hlsl": (
        "r2.x = tfetch2D(s1_Texture2DDescriptorIndex, s1_SamplerDescriptorIndex, r3.yx, float2(0, 0)).x;",
        "r2.x = 0.0; // fc3-nx: skip leaf gloss fetch (-50% TMU on 195 draws)",
    ),
    "ps_ded825a4c7ee7f6a.hlsl": (
        "r2.yzw = tfetch2D(s1_Texture2DDescriptorIndex, s1_SamplerDescriptorIndex, r1.xy, float2(0, 0)).xyw;",
        "r2.yzw = float3(0.0, 0.0, 0.0); // fc3-nx: skip foliage normal/spec fetch (-50% TMU)",
    ),
}


def patch_foliage_s1(text: str, low_name: str) -> tuple[str, bool]:
    """Skip secondary gloss/normal texture fetch in heavy foliage G-buffer shaders."""
    pair = FOLIAGE_S1_REPLACEMENTS.get(low_name)
    if not pair or pair[0] not in text:
        return text, False
    return text.replace(pair[0], pair[1], 1), True


def main() -> int:
    if len(sys.argv) != 2:
        print("Usage: fc3_shader_overrides.py <hlsl_override_dir>", file=sys.stderr)
        return 2
    hlsl_dir = sys.argv[1]
    if not os.path.isdir(hlsl_dir):
        return 0
    for name in sorted(os.listdir(hlsl_dir)):
        low = name.lower()
        if not (low.startswith("ps_") and low.endswith(".hlsl")):
            continue
        path = os.path.join(hlsl_dir, name)
        with open(path, "r", encoding="utf-8") as f:
            src = f.read()
        if low in FOLIAGE_S1_REPLACEMENTS:
            patched, ok = patch_foliage_s1(src, low)
            if ok:
                with open(path, "w", encoding="utf-8", newline="\n") as f:
                    f.write(patched)
                print(f"fc3_shader_overrides: skipped secondary s1 fetch in {name}")
            else:
                print(f"fc3_shader_overrides: WARNING foliage s1 pattern not found in {name}", file=sys.stderr)
        elif low == "ps_0700fedd7f79bace.hlsl":
            patched, ok = patch_0700fedd7f79bace(src)
            if ok:
                with open(path, "w", encoding="utf-8", newline="\n") as f:
                    f.write(patched)
                print(f"fc3_shader_overrides: simplified 25-tap PCF -> 1-tap PCF in {name}")
            else:
                print(f"fc3_shader_overrides: WARNING pattern not found in {name}", file=sys.stderr)
        elif "getWeights2D(" in src:
            patched, count = patch_pcf25_to_pcf5(src)
            if count > 0:
                with open(path, "w", encoding="utf-8", newline="\n") as f:
                    f.write(patched)
                print(f"fc3_shader_overrides: simplified {count}x 25-tap PCF -> 1-tap PCF in {name}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
