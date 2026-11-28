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

// Environment (CRenderEnvironmentConfig @ cfg + 580)
REXCVAR_DEFINE_INT32(fc3_dunia_hq_particles, -1, "FC3/Dunia", "Override HighQualityParticles (0/1, -1 = default)");

// Texture (CRenderTextureConfig @ cfg + 976)
REXCVAR_DEFINE_INT32(fc3_dunia_pom, -1, "FC3/Dunia", "Override UseParallaxOcclusionMapping (0/1, -1 = default)");

// Water (CRenderWaterConfig @ cfg + 1072)
REXCVAR_DEFINE_INT32(fc3_dunia_water_refl_quality, -1, "FC3/Dunia", "Override WaterReflectionQuality (-1 = default)");
REXCVAR_DEFINE_INT32(fc3_dunia_water_no_splines, -1, "FC3/Dunia", "Override DisableSplinesInReflection (0/1, -1 = default)");
REXCVAR_DEFINE_INT32(fc3_dunia_water_refraction, -1, "FC3/Dunia", "Override WaterRefraction (0/1, -1 = default)");

// Vegetation (CRenderVegetationConfig @ cfg + 1168)
REXCVAR_DEFINE_INT32(fc3_dunia_tree_csm_exclude, -1, "FC3/Dunia", "Override RealTreeCsmExcludeMask (-1 = default)");
REXCVAR_DEFINE_INT32(fc3_dunia_cluster_csm_exclude, -1, "FC3/Dunia", "Override ClusterCsmExcludeMask (-1 = default)");
REXCVAR_DEFINE_INT32(fc3_dunia_pixel_leaf_normals, -1, "FC3/Dunia", "Override UsePixelLeafNormals (0/1, -1 = default)");

// Terrain (CRenderTerrainConfig @ cfg + 1224)
REXCVAR_DEFINE_DOUBLE(fc3_dunia_terrain_lod_scale, -1.0, "FC3/Dunia", "Override TerrainLodScale (<0 = default)");

namespace fc3::dunia_tweaks {
namespace {

constexpr uint32_t kRenderConfigPtrVa = 0x83F8136Cu;
constexpr uint32_t kOffQuality = 436u;
constexpr uint32_t kOffEnvironment = 580u;
constexpr uint32_t kOffPostFx = 832u;
constexpr uint32_t kOffTexture = 976u;
constexpr uint32_t kOffWater = 1072u;
constexpr uint32_t kOffVegetation = 1168u;
constexpr uint32_t kOffTerrain = 1224u;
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
  const uint32_t e = cfg + kOffEnvironment;
  const uint32_t p = cfg + kOffPostFx;
  const uint32_t tx = cfg + kOffTexture;
  const uint32_t w = cfg + kOffWater;
  const uint32_t v = cfg + kOffVegetation;
  const uint32_t tr = cfg + kOffTerrain;
  const uint32_t g = cfg + kOffGeometry;
  const uint32_t s = cfg + kOffShadow;

  return fmt::format(
      "cfg=0x{:08X} | "
      "ENV[hqp={}] TEX[flt={} pom={}] WAT[rq={} nospl={} refr={} shore={} real={}] "
      "VEG[tcsm=0x{:X} ccsm=0x{:X} pln={} hd={}] TER[lod={:.3f} det={:.1f} blend={:.1f}] | "
      "Q[pfx=0x{:08X} shad=0x{:08X}] | "
      "PFX[lvl={} gdof={} cdof={} mb={} fxaa={} ssao={} ssaod={:.2f}] | "
      "LOD[trees={:.3f} clus={:.3f} lod={:.3f} kill={:.3f} det={:.3f} leafd={:.2f} fsss={}] | "
      "SHAD[csm={} soft={} b16={} spots={} pcss={} static={}]",
      cfg,
      ReadU32BE(base, e + 36),
      ReadU32BE(base, tx + 16), ReadU32BE(base, tx + 20),
      ReadU32BE(base, w + 24), ReadU32BE(base, w + 28), ReadU32BE(base, w + 44),
      ReadU32BE(base, w + 48), ReadU32BE(base, w + 56),
      ReadU32BE(base, v + 16), ReadU32BE(base, v + 20), ReadU32BE(base, v + 24), ReadU32BE(base, v + 28),
      ReadF32BE(base, tr + 16), ReadF32BE(base, tr + 20), ReadF32BE(base, tr + 24),
      ReadU32BE(base, q + 40), ReadU32BE(base, q + 80),
      ReadU32BE(base, p + 16), ReadU32BE(base, p + 24), ReadU32BE(base, p + 28), ReadU32BE(base, p + 36),
      ReadU32BE(base, p + 52), ReadU32BE(base, p + 56), ReadF32BE(base, p + 60),
      ReadF32BE(base, g + 44), ReadF32BE(base, g + 64), ReadF32BE(base, g + 72), ReadF32BE(base, g + 76),
      ReadF32BE(base, g + 84), ReadF32BE(base, g + 120), ReadU32BE(base, g + 164),
      ReadU32BE(base, s + 56), ReadU32BE(base, s + 64), ReadU32BE(base, s + 68),
      ReadU32BE(base, s + 136), ReadU32BE(base, s + 140), ReadU32BE(base, s + 144));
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

  ApplyInt32(base, cfg + kOffEnvironment + 36, REXCVAR_GET(fc3_dunia_hq_particles));
  ApplyInt32(base, cfg + kOffTexture + 20, REXCVAR_GET(fc3_dunia_pom));

  const uint32_t w = cfg + kOffWater;
  ApplyInt32(base, w + 24, REXCVAR_GET(fc3_dunia_water_refl_quality));
  ApplyInt32(base, w + 28, REXCVAR_GET(fc3_dunia_water_no_splines));
  ApplyInt32(base, w + 44, REXCVAR_GET(fc3_dunia_water_refraction));

  const uint32_t v = cfg + kOffVegetation;
  ApplyInt32(base, v + 16, REXCVAR_GET(fc3_dunia_tree_csm_exclude));
  ApplyInt32(base, v + 20, REXCVAR_GET(fc3_dunia_cluster_csm_exclude));
  ApplyInt32(base, v + 24, REXCVAR_GET(fc3_dunia_pixel_leaf_normals));

  ApplyFloat(base, cfg + kOffTerrain + 16, REXCVAR_GET(fc3_dunia_terrain_lod_scale));
}

}  // namespace

void Tick(uint8_t* base) {
  const uint32_t cfg = ReadU32BE(base, kRenderConfigPtrVa);
  if (cfg == 0u) {
    return;
  }

  if (REXCVAR_GET(fc3_dunia_log_props)) {
    static uint32_t s_last_cfg = 0;
    static uint32_t s_last_pfx = 0;
    static uint32_t s_last_csm = 0;
    const uint32_t cur_pfx = ReadU32BE(base, cfg + kOffQuality + 40);
    const uint32_t cur_csm = ReadU32BE(base, cfg + kOffShadow + 56);
    if (cfg != s_last_cfg || cur_pfx != s_last_pfx || cur_csm != s_last_csm) {
      REXLOG_INFO("[dunia_cfg:before] {}", FormatSnapshot(base, cfg));
      ApplyOverrides(base, cfg);
      REXLOG_INFO("[dunia_cfg:after]  {}", FormatSnapshot(base, cfg));
      s_last_cfg = cfg;
      s_last_pfx = ReadU32BE(base, cfg + kOffQuality + 40);
      s_last_csm = ReadU32BE(base, cfg + kOffShadow + 56);
      return;
    }
  }

  ApplyOverrides(base, cfg);
}

}  // namespace fc3::dunia_tweaks
