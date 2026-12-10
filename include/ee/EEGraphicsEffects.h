// The rasterizer's effects (lle/GERasterizer.h kGECap*) as config.ini switches them. Its [Graphics] section:
//   Anti Aliasing       the 3D view antialiased: 1 FXAA, 2 MSAA 4x (kGEAntiAlias*)
//   Ambient Occlusion   the ground darkened around what stands on it: 1
//   Pixel Lighting      lit models lit per pixel: 1
//   Fire Light          fires, blasts and beams light what is around them: 1
//   Texture Filtering   textures smoothed as each asks, the original's picture: 1; 0 every texture point sampled
//   Water Reflections   the water mirrors the ground and the models over it: 1
// each 0 when off. A missing value is written at the effect's best (2, 1, 1, 1, 1, 1): the default, but for the
// antialiasing on macOS, FXAA (1: EEGraphicsEffects.cpp says why). The sun shadows are the
// section's "Shadow Quality" 2
// (EEROGroundShadows::RenderScene). A rasterizer that does not draw an effect is not asked for it.
#ifndef EE_EEGRAPHICSEFFECTS_H
#define EE_EEGRAPHICSEFFECTS_H

// switches the effects of the rasterizer's screen as [Graphics] has them
void EEApplyGraphicsEffects(unsigned long inScreen);
// whether the rasterizer draws the water's reflection (Water Reflections, as last switched): the models out of the
// view whose mirror images fall into it are drawn into it (EERenderObject::FillShadowCasters)
bool EEReflectsWater();

#endif
