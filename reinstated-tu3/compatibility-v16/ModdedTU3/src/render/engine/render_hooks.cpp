#include "render_hooks.h"
#include "scene_probe.h"

#include <rex/hook.h>

REX_EXTERN(__imp__sub_826215E0);  // Composition
REX_EXTERN(__imp__sub_826DF960);  // Swap (hooked by timing/cutscene_frame_cap_hook.cpp)
REX_EXTERN(__imp__sub_826E4108);  // CreateVS
REX_EXTERN(__imp__sub_826E9EE8);  // Draw
REX_EXTERN(__imp__sub_826EA128);  // DrawIndexed
REX_EXTERN(__imp__sub_826F21D0);  // Resolve

namespace scene = pdz::engine::scene;

// Composition: scene end without a configured resolve (fallback), post end after.
REX_HOOK_RAW(sub_826215E0) {
  const bool streaming = scene::Streaming();
  if (streaming) scene::Composition(false);
  __imp__sub_826215E0(ctx, base);
  if (streaming) scene::Composition(true);
}

// CreateVS(source): the returned object identifies the world view shader.
REX_HOOK_RAW(sub_826E4108) {
  const uint32_t source = ctx.r3.u32;
  __imp__sub_826E4108(ctx, base);
  if (scene::Enabled()) scene::OnCreateVS(source, ctx.r3.u32);
}

// Draw / DrawIndexed(device, ...): the camera marker follows the first world view draw.
REX_HOOK_RAW(sub_826E9EE8) {
  const uint32_t device = ctx.r3.u32;
  __imp__sub_826E9EE8(ctx, base);
  if (scene::Streaming()) scene::AfterDraw(device);
}
// Indexed-draw scene marker is integrated with model_render_guard.cpp.

// Resolve(device, flags): scene end before the configured caller's resolve.
REX_HOOK_RAW(sub_826F21D0) {
  if (scene::Streaming()) scene::BeforeResolve(ctx.r3.u32, uint32_t(ctx.lr), ctx.r4.u32);
  __imp__sub_826F21D0(ctx, base);
}

void pdz::engine::OnSwap(PPCContext& ctx, uint8_t* base) {
  const uint32_t device = ctx.r3.u32;
  const bool streaming = scene::Streaming();
  if (streaming) scene::BeforeSwap(device);
  __imp__sub_826DF960(ctx, base);
  if (scene::Enabled()) scene::OnSwap();
}
