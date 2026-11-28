// fc3-nx: drain the retired CommandBufferWrapper ring (0x83F70B20) back into
// the free pool (0x83F71B30) before popping in sub_83328558.
//
// Why: Far Cry 3 only calls sub_8332BE78 (which drains 0x83F70B20 via
// sub_83323A28 -> sub_8332A740) inside sub_8332BFE8 (the D3DCommandBuffer
// alloc_cb), which runs *after* sub_83328558 has already popped a wrapper.
// When RunReadyCallbacks fires sub_833246C8 after all 256 wrappers have been
// popped, 0x83F71B30 is empty while 0x83F70B20 holds all 256 retired wrappers;
// the next sub_83328558 pops nothing and passes 0 to sub_8366BB40 -> sub_8366BA70,
// hitting InvalidFunctionTrap at 0x00000000.

#include <rex/hook.h>
#include <rex/ppc.h>

#include "cpu/fc3_dunia_tweaks.h"
#include "renut_engine/gpu/guest/callbacks.h"

#include <cstdint>
#include <mutex>

REX_EXTERN(__imp__sub_8333F448);
REX_EXTERN(sub_8333A808);
REX_EXTERN(sub_83341690);

namespace {

std::recursive_mutex& RetireMutex() {
  static std::recursive_mutex m;
  return m;
}

uint32_t ReadGuestU32BE(const uint8_t* base, uint32_t va) {
  const uint8_t* p = base + va;
  return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) |
         (uint32_t(p[2]) << 8) | uint32_t(p[3]);
}

void DrainRetireRing(const PPCContext& caller_ctx, uint8_t* base) {
  constexpr uint32_t kRetireRingVa = 0x83F81630u;
  // Quick lock-free check: head (+0) == tail (+4) means retire ring is empty.
  if (ReadGuestU32BE(base, kRetireRingVa) ==
      ReadGuestU32BE(base, kRetireRingVa + 4)) {
    return;
  }

  const uint32_t slot_va = caller_ctx.r1.u32 - 16u;
  for (int i = 0; i < 512; ++i) {
    PPCContext s = caller_ctx;
    s.r1.u32 = caller_ctx.r1.u32 - 64u;
    s.r3.u64 = kRetireRingVa;
    s.r4.u64 = slot_va;
    sub_8333A808(s, base);
    if ((s.r3.u32 & 0xFFu) == 0) {
      break;
    }
    const uint32_t wrapper = ReadGuestU32BE(base, slot_va);
    if (wrapper == 0) {
      continue;
    }
    s = caller_ctx;
    s.r1.u32 = caller_ctx.r1.u32 - 64u;
    s.r3.u64 = wrapper;
    sub_83341690(s, base);
  }
}

}  // namespace

REX_HOOK_RAW(sub_8333F448) {
  std::lock_guard<std::recursive_mutex> lock(RetireMutex());
  fc3::dunia_tweaks::Tick(base);
  constexpr uint32_t kFreePoolVa = 0x83F82640u;
  DrainRetireRing(ctx, base);

  // If the free pool is still empty, flush any completed GPU callbacks and
  // drain again before popping.
  if (ReadGuestU32BE(base, kFreePoolVa) ==
      ReadGuestU32BE(base, kFreePoolVa + 4)) {
    renut::gpu::RunReadyCallbacks();
    DrainRetireRing(ctx, base);
  }

  __imp__sub_8333F448(ctx, base);
}
