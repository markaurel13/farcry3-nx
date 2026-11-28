#include "cpu/fc3_dunia_tweaks.h"

#include <atomic>
#include <cstdint>
#include <cstring>
#include <string>

#include <fmt/format.h>

#include <rex/cvar.h>
#include <rex/logging.h>

REXCVAR_DEFINE_BOOL(fc3_dunia_log_props, false, "FC3/Dunia",
                    "Log Dunia CRenderConfig property values when initialized or changed");

// Master Quality (CRenderQualityConfig @ cfg + 436)
REXCVAR_DEFINE_INT32(fc3_dunia_postfx_quality, -1, "FC3/Dunia", "Override PostFxQuality (-1 = default)");
REXCVAR_DEFINE_INT32(fc3_dunia_water_quality, -1, "FC3/Dunia", "Override WaterQuality (-1 = default)");
REXCVAR_DEFINE_INT32(fc3_dunia_vegetation_quality, -1, "FC3/Dunia", "Override VegetationQuality (-1 = default)");
REXCVAR_DEFINE_INT32(fc3_dunia_terrain_quality, -1, "FC3/Dunia", "Override TerrainQuality (-1 = default)");
REXCVAR_DEFINE_INT32(fc3_dunia_geometry_quality, -1, "FC3/Dunia", "Override GeometryQuality (-1 = default)");
REXCVAR_DEFINE_INT32(fc3_dunia_ambient_quality, -1, "FC3/Dunia", "Override AmbientQuality (-1 = default)");
REXCVAR_DEFINE_INT32(fc3_dunia_deferred_ambient_quality, -1, "FC3/Dunia",
                     "Override DeferredAmbientQuality (-1 = default)");
REXCVAR_DEFINE_INT32(fc3_dunia_shadow_quality, -1, "FC3/Dunia", "Override ShadowQuality (-1 = default)");

// PostFX (CRenderPostFxConfig @ cfg + 832)
REXCVAR_DEFINE_INT32(fc3_dunia_postfx_level, -1, "FC3/Dunia", "Override PostFXLevel (-1 = default)");
REXCVAR_DEFINE_INT32(fc3_dunia_dof, -1, "FC3/Dunia",
                     "Override GameDepthOfField & CinematicDepthOfField (0/1, -1 = default)");
REXCVAR_DEFINE_INT32(fc3_dunia_motion_blur, -1, "FC3/Dunia", "Override MotionBlur (0/1, -1 = default)");
REXCVAR_DEFINE_INT32(fc3_dunia_cloud_shadows, -1, "FC3/Dunia", "Override CloudShadows (0/1, -1 = default)");
REXCVAR_DEFINE_INT32(fc3_dunia_fxaa_level, -1, "FC3/Dunia", "Override FXAALevel (-1 = default)");
REXCVAR_DEFINE_INT32(fc3_dunia_ssao_level, -1, "FC3/Dunia", "Override SSAOLevel (-1 = default)");
REXCVAR_DEFINE_DOUBLE(fc3_dunia_ssao_max_dist, -1.0, "FC3/Dunia", "Override SSAOMaxDistance (<0 = default)");

// Geometry / LOD (CRenderGeometryConfig @ cfg + 1280)
REXCVAR_DEFINE_DOUBLE(fc3_dunia_trees_lod_scale, -1.0, "FC3/Dunia", "Override RealTreesLodScale (<0 = default)");
REXCVAR_DEFINE_DOUBLE(fc3_dunia_clusters_lod_scale, -1.0, "FC3/Dunia", "Override ClustersLodScale (<0 = default)");
REXCVAR_DEFINE_DOUBLE(fc3_dunia_lod_scale, -1.0, "FC3/Dunia", "Override LodScale (<0 = default)");
REXCVAR_DEFINE_DOUBLE(fc3_dunia_kill_lod_scale, -1.0, "FC3/Dunia", "Override KillLodScale (<0 = default)");
REXCVAR_DEFINE_DOUBLE(fc3_dunia_detail_dist_scale, -1.0, "FC3/Dunia",
                      "Override DetailDistanceScaleModifier (<0 = default)");
REXCVAR_DEFINE_DOUBLE(fc3_dunia_tree_leaf_shadow_dist, -1.0, "FC3/Dunia",
                      "Override RealTreeLeafShadowDistance (<0 = default)");
REXCVAR_DEFINE_INT32(fc3_dunia_low_quality_fake_sss, -1, "FC3/Dunia",
                     "Override EnableLowQualityCharacterFakeSSS (0/1, -1 = default)");

// Shadow (CRenderShadowConfig @ cfg + 1604)
REXCVAR_DEFINE_INT32(fc3_dunia_shadow_csm_size, -1, "FC3/Dunia", "Override CascadedShadowMapSize (-1 = default)");
REXCVAR_DEFINE_INT32(fc3_dunia_shadow_soft, -1, "FC3/Dunia", "Override SoftShadows (0/1, -1 = default)");
REXCVAR_DEFINE_INT32(fc3_dunia_shadow_16bit, -1, "FC3/Dunia", "Override Use16BitFormat (0/1, -1 = default)");
REXCVAR_DEFINE_INT32(fc3_dunia_shadow_spots, -1, "FC3/Dunia", "Override SpotsCastShadows (0/1, -1 = default)");
REXCVAR_DEFINE_INT32(fc3_dunia_shadow_pcss, -1, "FC3/Dunia", "Override EnablePCSS (0/1, -1 = default)");
REXCVAR_DEFINE_INT32(fc3_dunia_shadow_static, -1, "FC3/Dunia", "Override EnableStaticShadow (0/1, -1 = default)");

namespace fc3::dunia_tweaks {
namespace {

constexpr uint32_t kRenderConfigPtrVa = 0x83F8136Cu;
constexpr uint32_t kOffQuality = 436u;
constexpr uint32_t kOffPostFx = 832u;
constexpr uint32_t kOffGeometry = 1280u;
constexpr uint32_t kOffShadow = 1604u;

uint32_t ReadU32BE(const uint8_t* base, uint32_t va) {
  uint32_t raw;
  std::memcpy(&raw, base + va, sizeof(raw));
  return __builtin_bswap32(raw);
}

float ReadF32BE(const uint8_t* base, uint32_t va) {
  uint32_t bits = ReadU32BE(base, va);
  float val;
  std::memcpy(&val, &bits, sizeof(val));
  return val;
}

void WriteU32BE(uint8_t* base, uint32_t va, uint32_t val) {
  uint32_t swapped = __builtin_bswap32(val);
  std::memcpy(base + va, &swapped, sizeof(swapped));
}

void WriteF32BE(uint8_t* base, uint32_t va, float val) {
  uint32_t bits;
  std::memcpy(&bits, &val, sizeof(bits));
  WriteU32BE(base, va, bits);
}

void ApplyInt32(uint8_t* base, uint32_t va, int32_t override_val) {
  if (override_val >= 0) {
    WriteU32BE(base, va, static_cast<uint32_t>(override_val));
  }
}

void ApplyBoolByte(uint8_t* base, uint32_t va, int32_t override_val) {
  if (override_val >= 0) {
    base[va] = override_val ? 1u : 0u;
  }
}

void ApplyFloat(uint8_t* base, uint32_t va, double override_val) {
  if (override_val >= 0.0) {
    WriteF32BE(base, va, static_cast<float>(override_val));
  }
}

std::string FormatSnapshot(const uint8_t* base, uint32_t cfg) {
  const uint32_t q = cfg + kOffQuality;
  const uint32_t p = cfg + kOffPostFx;
  const uint32_t g = cfg + kOffGeometry;
  const uint32_t s = cfg + kOffShadow;

  return fmt::format(
      "cfg=0x{:08X} | "
      "Q[pfx={} tex={} water={} depth={} veg={} terr={} geom={} amb={} damb={} shad={} hdr=0x{:08X} fp32=0x{:08X} rhdr=0x{:08X} pp=0x{:08X}] | "
      "PFX[lvl={} gdof=0x{:08X} cdof=0x{:08X} hfdof=0x{:08X} mb=0x{:08X} cloud=0x{:08X} dds=0x{:08X} pbuf=0x{:08X} fxaa={} ssao={} ssaod={:.2f}] | "
      "LOD[trees={:.3f} clus={:.3f} clusmul=0x{:08X} lod={:.3f} kill={:.3f} det={:.3f} tshad={:.3f} leafd={:.2f} cshad={:.3f} fsss=0x{:08X}] | "
      "SHAD[csm={} soft=0x{:08X} b16=0x{:08X} spots=0x{:08X} pcss=0x{:08X} static=0x{:08X}]",
      cfg,
      ReadU32BE(base, q + 40), ReadU32BE(base, q + 44), ReadU32BE(base, q + 52), ReadU32BE(base, q + 56),
      ReadU32BE(base, q + 60), ReadU32BE(base, q + 64), ReadU32BE(base, q + 68), ReadU32BE(base, q + 72),
      ReadU32BE(base, q + 76), ReadU32BE(base, q + 80), ReadU32BE(base, q + 96), ReadU32BE(base, q + 100),
      ReadU32BE(base, q + 104), ReadU32BE(base, q + 112),
      ReadU32BE(base, p + 16), ReadU32BE(base, p + 24), ReadU32BE(base, p + 28), ReadU32BE(base, p + 32),
      ReadU32BE(base, p + 36), ReadU32BE(base, p + 40), ReadU32BE(base, p + 44), ReadU32BE(base, p + 48),
      ReadU32BE(base, p + 52), ReadU32BE(base, p + 56), ReadF32BE(base, p + 60),
      ReadF32BE(base, g + 44), ReadF32BE(base, g + 64), ReadU32BE(base, g + 68), ReadF32BE(base, g + 72),
      ReadF32BE(base, g + 76), ReadF32BE(base, g + 84), ReadF32BE(base, g + 116), ReadF32BE(base, g + 120),
      ReadF32BE(base, g + 128), ReadU32BE(base, g + 164),
      ReadU32BE(base, s + 56), ReadU32BE(base, s + 64), ReadU32BE(base, s + 68), ReadU32BE(base, s + 136),
      ReadU32BE(base, s + 140), ReadU32BE(base, s + 144));
}

void ApplyOverrides(uint8_t* base, uint32_t cfg) {
  const uint32_t q = cfg + kOffQuality;
  ApplyInt32(base, q + 40, REXCVAR_GET(fc3_dunia_postfx_quality));
  ApplyInt32(base, q + 52, REXCVAR_GET(fc3_dunia_water_quality));
  ApplyInt32(base, q + 60, REXCVAR_GET(fc3_dunia_vegetation_quality));
  ApplyInt32(base, q + 64, REXCVAR_GET(fc3_dunia_terrain_quality));
  ApplyInt32(base, q + 68, REXCVAR_GET(fc3_dunia_geometry_quality));
  ApplyInt32(base, q + 72, REXCVAR_GET(fc3_dunia_ambient_quality));
  ApplyInt32(base, q + 76, REXCVAR_GET(fc3_dunia_deferred_ambient_quality));
  ApplyInt32(base, q + 80, REXCVAR_GET(fc3_dunia_shadow_quality));

  const uint32_t p = cfg + kOffPostFx;
  ApplyInt32(base, p + 16, REXCVAR_GET(fc3_dunia_postfx_level));
  ApplyInt32(base, p + 24, REXCVAR_GET(fc3_dunia_dof));
  ApplyInt32(base, p + 28, REXCVAR_GET(fc3_dunia_dof));
  ApplyInt32(base, p + 36, REXCVAR_GET(fc3_dunia_motion_blur));
  ApplyInt32(base, p + 40, REXCVAR_GET(fc3_dunia_cloud_shadows));
  ApplyInt32(base, p + 52, REXCVAR_GET(fc3_dunia_fxaa_level));
  ApplyInt32(base, p + 56, REXCVAR_GET(fc3_dunia_ssao_level));
  ApplyFloat(base, p + 60, REXCVAR_GET(fc3_dunia_ssao_max_dist));

  const uint32_t g = cfg + kOffGeometry;
  ApplyFloat(base, g + 44, REXCVAR_GET(fc3_dunia_trees_lod_scale));
  ApplyFloat(base, g + 64, REXCVAR_GET(fc3_dunia_clusters_lod_scale));
  ApplyFloat(base, g + 72, REXCVAR_GET(fc3_dunia_lod_scale));
  ApplyFloat(base, g + 76, REXCVAR_GET(fc3_dunia_kill_lod_scale));
  ApplyFloat(base, g + 84, REXCVAR_GET(fc3_dunia_detail_dist_scale));
  ApplyFloat(base, g + 120, REXCVAR_GET(fc3_dunia_tree_leaf_shadow_dist));
  ApplyBoolByte(base, g + 164, REXCVAR_GET(fc3_dunia_low_quality_fake_sss));

  const uint32_t s = cfg + kOffShadow;
  ApplyInt32(base, s + 56, REXCVAR_GET(fc3_dunia_shadow_csm_size));
  ApplyInt32(base, s + 64, REXCVAR_GET(fc3_dunia_shadow_soft));
  ApplyInt32(base, s + 68, REXCVAR_GET(fc3_dunia_shadow_16bit));
  ApplyInt32(base, s + 136, REXCVAR_GET(fc3_dunia_shadow_spots));
  ApplyInt32(base, s + 140, REXCVAR_GET(fc3_dunia_shadow_pcss));
  ApplyInt32(base, s + 144, REXCVAR_GET(fc3_dunia_shadow_static));
}

}  // namespace

void Tick(uint8_t* base) {
  static std::atomic<uint32_t> s_calls{0};
  if ((s_calls.fetch_add(1, std::memory_order_relaxed) & 31u) != 0u) {
    return;
  }
  const uint32_t cfg = ReadU32BE(base, kRenderConfigPtrVa);
  if (cfg == 0u) {
    return;
  }

  if (REXCVAR_GET(fc3_dunia_log_props)) {
    static std::string s_last_logged;
    std::string snap = FormatSnapshot(base, cfg);
    if (snap != s_last_logged) {
      s_last_logged = snap;
      REXLOG_INFO("[dunia_cfg] {}", snap);
    }
  }

  ApplyOverrides(base, cfg);
}

}  // namespace fc3::dunia_tweaks
