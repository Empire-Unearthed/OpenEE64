// GETextureLayers: a texture with layers laid on it (new unit, not in the original game; docs/MODEL_FORMATS.md 7).
//
// A layer is a file per texture, "layers\<layer>\<the texture's file stem>.png" on the data path (a mod's
// Data\Layers\<layer>\), the texture's frame 0; "<stem>@1.png", "<stem>@2.png" ... the further frames' (each its own:
// a frame without a file has no layer). Its alpha, or its grey where it has no alpha, is how much of each texel the
// layer covers. A layer is laid in one of these ways:
//   recolor   the covered texels' colour moved so that their mean (weighted by the cover, over all the frames) is the
//             colour given: each texel multiplied by colour / mean, channel by channel, so its shading and its
//             creases stay as drawn (a skin's colour)
//   multiply  each covered texel multiplied by the colour given, or by the layer file's own colour
//   paint     each covered texel painted with the colour given, or with the layer file's own colour (a picture)
//   scale     each covered texel multiplied by the colour given / 128, channel by channel: #808080 leaves it as
//             drawn, a little above lightens it a little (a nudge from the texel's own colour, not a colour set)
//   tone      the covered texels' mean made the colour given by lightness alone: each texel the colour's hue, lighter
//             or darker by its lightness off the covered texels' mean (at most twice their spread), that difference
//             kept half way between as drawn and in proportion to the new lightness, at most twice as drawn (hair:
//             dark hair made fair keeps its strands without the drawing's noise turning into colours or streaks)
// The alpha of the texture is kept. A layered texture has a name of its own, the base texture's name and its layers
// (GELayeredTextureName), which the texture manager loads and keeps as any other: the layers are laid as it loads,
// once, on the bytes of the base texture (a .sst or .tga, or its .png).
#ifndef GE_TEXTURELAYERS_H
#define GE_TEXTURELAYERS_H

#include <string>
#include <vector>

class FSPath;
class FSFileSpec;
class UString;

enum GETextureLayerMode {
    kTextureLayerRecolor = 'r',
    kTextureLayerMultiply = 'm',
    kTextureLayerPaint = 'p',
    kTextureLayerScale = 's',
    kTextureLayerTone = 't'
};

// A layer as a texture's name carries it: the layer's name (its folder), how it is laid, its colour (0xRRGGBB) when
// it has one
struct GETextureLayerSpec {
    std::string mLayer;
    char mMode;
    bool mHasColor;
    unsigned long mColor;
};

// The name of the texture inBase with the layers laid on it in their order: "<base>|<layer>~<mode>~<rrggbb>|...".
// A layer's name is letters, digits, '_' and '-'.
std::string GELayeredTextureName(const std::string& inBase, const std::vector<GETextureLayerSpec>& inLayers);

// Whether the layer has a file for the texture inTexture ("textures\x", without its extension) on the path
bool GEHasTextureLayer(FSPath* inPath, const std::string& inLayer, const std::string& inTexture);

// GETextureManager's lookup (GEFindTextureFile) of a layered texture's name (one with a '|') -> the base texture with
// its layers laid, as a new FSMemoryFile named "<stem>.sst"; kErrorOK. The base texture's file missing: its error.
// A layer the texture has no file of, or a base texture whose frames are not Targas this reads (24- or 32-bit, plain
// or run-length coded): the base texture as it is.
long GEFindLayeredTextureFile(FSPath* inPath, const UString& inName, FSFileSpec*& outFile);

namespace GEOpenFormats {

// A layer with its files' bytes (PNG; an empty one: that frame has no layer)
struct TextureLayer {
    char mMode;
    bool mHasColor;
    unsigned char mColor[3];
    std::vector<std::vector<unsigned char> > mFrames;
};

// The bytes of a .sst (inIsTarga: of a .tga, one frame) with the layers laid -> the .sst's bytes (each frame a plain
// Targa of the base frame's depth, bottom-up). False with a message when the base cannot be read.
bool LayTextureLayers(const std::vector<unsigned char>& inBase, bool inIsTarga, const std::vector<TextureLayer>& inLayers,
                      std::vector<unsigned char>& outSst, std::string& outError);

// The number of frames of the .sst (inIsTarga: 1) -> 0 when it is not one
unsigned long TextureFrameCount(const std::vector<unsigned char>& inBase, bool inIsTarga);

}  // namespace GEOpenFormats

#endif
