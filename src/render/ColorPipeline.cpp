#include "render/ColorPipeline.h"

namespace gv {

void ColorPipeline::beginColorPass() {
  glEnable(GL_DEPTH_TEST);
  glDepthFunc(GL_LEQUAL);

  // Lighting and blending run on linear colour (imagery is sRGB and is
  // linearised on sample). Enable sRGB encoding on the framebuffer so the GPU
  // applies the linear -> sRGB transfer function when writing to the 8-bit
  // display buffer -- otherwise linear values are shown raw and the map looks
  // dark and muddy. This is also what keeps alpha blending correct: the
  // hardware decodes the destination to linear, blends, then re-encodes, so
  // two semi-transparent overlays composite in linear space instead of coming
  // out too dark.
  glEnable(GL_FRAMEBUFFER_SRGB);
}

Vec3f ColorPipeline::encodeForDisplay(const Vec3f& linearColor) const {
  // With GL_FRAMEBUFFER_SRGB enabled the GPU applies the linear -> sRGB encode
  // on write, so the lit linear colour is handed back unchanged. Do NOT also
  // apply the sRGB curve here, or colours written through this path would be
  // double-encoded (washed out / too bright).
  return linearColor;
}

} // namespace gv
