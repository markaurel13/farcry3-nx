// Restores one bit-plane (g_Push.param0 = 1 << bit) of the 8-bit stencil from an EDRAM depth-words colour target.
// Matches depth_restore_ps.hlsl's 80-pixel EDRAM tile-half swap so the 8-bit stencil in word[7:0] (c.r) lands
// on the exact pixels of the restored depth/stencil target.
#include "utility.hlsli"

void main(float4 position : SV_Position)
{
    int2 texel = int2(position.xy) + int2(g_Push.translate);
    const int half_col = max(1, int(round(40.0 * g_Push.scale.x)));
    const int full_col = half_col * 2;
    const int col_idx = int(floor((float(texel.x) + 0.5) / float(full_col)));
    const int rem = texel.x - col_idx * full_col;
    texel.x += rem < half_col ? half_col : -half_col;
    const float4 c = g_Textures[NonUniformResourceIndex(g_Push.textureIndex)].Load(int3(texel, 0));
    uint stencil = uint(round(saturate(c.r) * 255.0));
    if (g_Push.param1 != 0.0) {
        if (stencil == 8u) stencil = 2u;
        else if (stencil == 0x84u) stencil = 1u;
    }
    if ((stencil & uint(g_Push.param0)) == 0u)
        discard;
}
