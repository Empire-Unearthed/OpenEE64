// GETextureLayers: a texture with layers laid on it (new unit, not in the original game; lle/GETextureLayers.h,
// docs/MODEL_FORMATS.md 7). The laying (GEOpenFormats::LayTextureLayers) is portable: the standard library and
// stb_image only. The rest is the seam GEOpenFormatsFile.cpp's GEFindTextureFile hands a layered texture's name to.
// UNIT-FLAGS: -EHsc
#include <windows.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>

#include "lle/LowLevelEngineCore.h"
#include "lle/UString.h"
#include "lle/UWideString.h"
#include "lle/FSFileSpec.h"
#include "lle/FSMemoryFile.h"
#include "lle/FSArchive.h"
#include "lle/FSPath.h"
#include "lle/GETextureLayers.h"
#include "platform/PlatString.h"

#include "stb_image/stb_image.h"

#include "GEOpenFormats.h"

namespace {

// A frame as RGBA texels, top row first, and the depth its Targa had (24 or 32)
struct Frame {
    unsigned long mWidth;
    unsigned long mHeight;
    unsigned long mDepth;
    std::vector<double> mTexels;   // r, g, b, a per texel
};

unsigned long LittleU32(const unsigned char* p)
{
    return (unsigned long)p[0] | ((unsigned long)p[1] << 8) | ((unsigned long)p[2] << 16) | ((unsigned long)p[3] << 24);
}

// A Targa at ioAt of inData -> its texels, ioAt past it; false when it is not one this reads (true colour, 24- or
// 32-bit, plain or run-length coded)
bool ReadTarga(const std::vector<unsigned char>& inData, size_t& ioAt, Frame& outFrame)
{
    if (inData.size() < ioAt + 18)
        return false;
    const unsigned char* h = &inData[ioAt];
    const unsigned long theIdLength = h[0], theMapType = h[1], theType = h[2];
    const unsigned long theMapLength = h[5] | (h[6] << 8), theMapDepth = h[7];
    const unsigned long w = h[12] | (h[13] << 8), hh = h[14] | (h[15] << 8), theDepth = h[16];
    const bool theIsTopDown = (h[17] & 0x20) != 0;
    if ((theType != 2 && theType != 10) || (theDepth != 24 && theDepth != 32) || w == 0 || hh == 0)
        return false;
    size_t p = ioAt + 18 + theIdLength + (theMapType ? theMapLength * ((theMapDepth + 7) / 8) : 0);
    const unsigned long theBytes = theDepth / 8, theCount = w * hh;
    std::vector<unsigned char> thePixels;
    thePixels.reserve((size_t)theCount * theBytes);
    if (theType == 2) {
        if (inData.size() < p + (size_t)theCount * theBytes)
            return false;
        thePixels.assign(inData.begin() + p, inData.begin() + p + (size_t)theCount * theBytes);
        p += (size_t)theCount * theBytes;
    } else {
        while (thePixels.size() < (size_t)theCount * theBytes) {
            if (p >= inData.size())
                return false;
            const unsigned char theHead = inData[p++];
            const unsigned long n = (theHead & 0x7f) + 1;
            if (theHead & 0x80) {
                if (inData.size() < p + theBytes)
                    return false;
                for (unsigned long k = 0; k < n; k++)
                    thePixels.insert(thePixels.end(), inData.begin() + p, inData.begin() + p + theBytes);
                p += theBytes;
            } else {
                if (inData.size() < p + (size_t)n * theBytes)
                    return false;
                thePixels.insert(thePixels.end(), inData.begin() + p, inData.begin() + p + (size_t)n * theBytes);
                p += (size_t)n * theBytes;
            }
        }
        thePixels.resize((size_t)theCount * theBytes);
    }
    outFrame.mWidth = w;
    outFrame.mHeight = hh;
    outFrame.mDepth = theDepth;
    outFrame.mTexels.resize((size_t)theCount * 4);
    for (unsigned long y = 0; y < hh; y++) {
        const unsigned long theRow = theIsTopDown ? y : hh - 1 - y;   // the file's row of the picture's row y
        for (unsigned long x = 0; x < w; x++) {
            const unsigned char* s = &thePixels[((size_t)theRow * w + x) * theBytes];
            double* t = &outFrame.mTexels[((size_t)y * w + x) * 4];
            t[0] = s[2];
            t[1] = s[1];
            t[2] = s[0];
            t[3] = theBytes == 4 ? s[3] : 255.0;
        }
    }
    ioAt = p;
    return true;
}

// The .sst (or .tga) -> its frames and its surface size; false when it is not one this reads
bool ReadTexture(const std::vector<unsigned char>& inData, bool inIsTarga, std::vector<Frame>& outFrames,
                 unsigned long& outWidth, unsigned long& outHeight)
{
    outFrames.clear();
    size_t p = 0;
    unsigned long theCount = 1;
    if (!inIsTarga) {
        if (inData.size() < 14)
            return false;
        theCount = LittleU32(&inData[2]);
        outWidth = LittleU32(&inData[6]);
        outHeight = LittleU32(&inData[10]);
        p = 14;
        if (theCount == 0 || theCount > 4096)
            return false;
    }
    for (unsigned long f = 0; f < theCount; f++) {
        if (!inIsTarga) {
            if (p >= inData.size() || inData[p] != 0)   // a frame of another kind than a Targa (a BMP, a JPEG)
                return false;
            p++;
        }
        Frame theFrame;
        if (!ReadTarga(inData, p, theFrame))
            return false;
        outFrames.push_back(theFrame);
    }
    if (inIsTarga) {
        outWidth = outFrames[0].mWidth;
        outHeight = outFrames[0].mHeight;
    }
    return true;
}

void PutLittleU32(std::vector<unsigned char>& out, unsigned long v)
{
    for (int i = 0; i < 4; i++)
        out.push_back((unsigned char)(v >> (8 * i)));
}

unsigned char Byte(double inValue)
{
    const double v = floor(inValue + 0.5);
    return (unsigned char)(v < 0.0 ? 0.0 : v > 255.0 ? 255.0 : v);
}

// A layer file's frame decoded and fitted to inFrame's size (nearest texel): its cover (0..1) and its colour per
// texel; false when it does not decode
bool ReadLayerFrame(const std::vector<unsigned char>& inPng, const Frame& inFrame, std::vector<double>& outCover,
                    std::vector<double>& outColor)
{
    int w = 0, h = 0, n = 0;
    if (inPng.empty() || !stbi_info_from_memory(&inPng[0], (int)inPng.size(), &w, &h, &n))
        return false;
    unsigned char* px = stbi_load_from_memory(&inPng[0], (int)inPng.size(), &w, &h, &n, 4);
    if (px == NULL)
        return false;
    const bool theHasAlpha = n == 2 || n == 4;
    outCover.resize((size_t)inFrame.mWidth * inFrame.mHeight);
    outColor.resize((size_t)inFrame.mWidth * inFrame.mHeight * 3);
    for (unsigned long y = 0; y < inFrame.mHeight; y++) {
        const unsigned long ly = (unsigned long)((unsigned long long)y * h / inFrame.mHeight);
        for (unsigned long x = 0; x < inFrame.mWidth; x++) {
            const unsigned long lx = (unsigned long)((unsigned long long)x * w / inFrame.mWidth);
            const unsigned char* s = px + ((size_t)ly * w + lx) * 4;
            const size_t i = (size_t)y * inFrame.mWidth + x;
            outCover[i] = (theHasAlpha ? s[3] : (0.299 * s[0] + 0.587 * s[1] + 0.114 * s[2])) / 255.0;
            outColor[i * 3 + 0] = s[0];
            outColor[i * 3 + 1] = s[1];
            outColor[i * 3 + 2] = s[2];
        }
    }
    stbi_image_free(px);
    return true;
}

// "textures\x.tga" -> "x"
std::string FileStem(const std::string& inName)
{
    size_t theSlash = inName.find_last_of("\\/");
    std::string theStem = theSlash == std::string::npos ? inName : inName.substr(theSlash + 1);
    size_t theDot = theStem.rfind('.');
    if (theDot != std::string::npos && theStem.size() - theDot == 4)
        theStem.resize(theDot);
    return theStem;
}

std::string LayerFileName(const std::string& inLayer, const std::string& inTexture, unsigned long inFrame)
{
    char theSuffix[24];
    if (inFrame == 0)
        strcpy(theSuffix, ".png");
    else
        sprintf(theSuffix, "@%lu.png", inFrame);
    return "layers\\" + inLayer + "\\" + FileStem(inTexture) + theSuffix;
}

}  // namespace

namespace GEOpenFormats {

unsigned long TextureFrameCount(const std::vector<unsigned char>& inBase, bool inIsTarga)
{
    if (inIsTarga)
        return inBase.size() >= 18 ? 1 : 0;
    return inBase.size() >= 14 ? LittleU32(&inBase[2]) : 0;
}

bool LayTextureLayers(const std::vector<unsigned char>& inBase, bool inIsTarga, const std::vector<TextureLayer>& inLayers,
                      std::vector<unsigned char>& outSst, std::string& outError)
{
    std::vector<Frame> theFrames;
    unsigned long theWidth = 0, theHeight = 0;
    if (!ReadTexture(inBase, inIsTarga, theFrames, theWidth, theHeight)) {
        outError = "the texture's frames are not Targas of 24 or 32 bits";
        return false;
    }
    for (size_t l = 0; l < inLayers.size(); l++) {
        const TextureLayer& theLayer = inLayers[l];
        std::vector<std::vector<double> > theCovers(theFrames.size()), theColors(theFrames.size());
        for (size_t f = 0; f < theFrames.size(); f++) {
            if (f < theLayer.mFrames.size() && !theLayer.mFrames[f].empty() &&
                !ReadLayerFrame(theLayer.mFrames[f], theFrames[f], theCovers[f], theColors[f])) {
                outError = "a layer's PNG cannot be decoded";
                return false;
            }
        }
        double theFactor[3] = {1.0, 1.0, 1.0};
        // tone: the covered texels' mean lightness and its spread, the colour's lightness, and how much of each texel's
        // difference from the mean is kept (half of what keeping it in proportion would give back)
        double theMeanLight = 0.0, theSpread = 0.0, theToneLight = 0.0, theKeep = 1.0;
        if (theLayer.mMode == kTextureLayerTone) {
            double theSum = 0.0, theSquares = 0.0, theWeight = 0.0;
            for (size_t f = 0; f < theFrames.size(); f++) {
                for (size_t i = 0; i < theCovers[f].size(); i++) {
                    const double m = theCovers[f][i];
                    const double* t = &theFrames[f].mTexels[i * 4];
                    const double theLight = 0.299 * t[0] + 0.587 * t[1] + 0.114 * t[2];
                    theSum += m * theLight;
                    theSquares += m * theLight * theLight;
                    theWeight += m;
                }
            }
            if (!(theWeight > 0.0) || !theLayer.mHasColor)
                continue;
            theMeanLight = theSum / theWeight;
            const double theVariance = theSquares / theWeight - theMeanLight * theMeanLight;
            theSpread = theVariance > 0.0 ? sqrt(theVariance) : 0.0;
            theToneLight = 0.299 * theLayer.mColor[0] + 0.587 * theLayer.mColor[1] + 0.114 * theLayer.mColor[2];
            if (theToneLight < 1.0)
                theToneLight = 1.0;
            theKeep = (1.0 + theToneLight / (theMeanLight > 1.0 ? theMeanLight : 1.0)) / 2.0;
            if (theKeep > 2.0)
                theKeep = 2.0;
        }
        if (theLayer.mMode == kTextureLayerRecolor) {
            // the covered texels' mean colour, weighted by the cover, over every frame
            double theSum[3] = {0.0, 0.0, 0.0}, theWeight = 0.0;
            for (size_t f = 0; f < theFrames.size(); f++) {
                for (size_t i = 0; i < theCovers[f].size(); i++) {
                    const double m = theCovers[f][i];
                    for (int c = 0; c < 3; c++)
                        theSum[c] += m * theFrames[f].mTexels[i * 4 + c];
                    theWeight += m;
                }
            }
            if (!(theWeight > 0.0) || !theLayer.mHasColor)
                continue;
            for (int c = 0; c < 3; c++)
                theFactor[c] = theLayer.mColor[c] / (theSum[c] / theWeight > 1.0 ? theSum[c] / theWeight : 1.0);
        }
        for (size_t f = 0; f < theFrames.size(); f++) {
            std::vector<double>& t = theFrames[f].mTexels;
            for (size_t i = 0; i < theCovers[f].size(); i++) {
                const double m = theCovers[f][i];
                if (!(m > 0.0))
                    continue;
                // tone: the texel's lightness off the mean (at most twice the spread: a texel drawn far darker or
                // lighter than the rest does not stand out as a hole)
                double theToneScale = 1.0;
                if (theLayer.mMode == kTextureLayerTone) {
                    double theOff = 0.299 * t[i * 4] + 0.587 * t[i * 4 + 1] + 0.114 * t[i * 4 + 2] - theMeanLight;
                    if (theOff > 2.0 * theSpread)
                        theOff = 2.0 * theSpread;
                    if (theOff < -2.0 * theSpread)
                        theOff = -2.0 * theSpread;
                    theToneScale = (theToneLight + theOff * theKeep) / theToneLight;
                }
                for (int c = 0; c < 3; c++) {
                    const double theBase = t[i * 4 + c];
                    const double theColor = theLayer.mHasColor ? theLayer.mColor[c] : theColors[f][i * 3 + c];
                    double theLaid;
                    if (theLayer.mMode == kTextureLayerRecolor)
                        theLaid = theBase * theFactor[c];
                    else if (theLayer.mMode == kTextureLayerMultiply)
                        theLaid = theBase * theColor / 255.0;
                    else if (theLayer.mMode == kTextureLayerScale)
                        theLaid = theBase * theColor / 128.0;
                    else if (theLayer.mMode == kTextureLayerTone)
                        theLaid = theColor * theToneScale;
                    else
                        theLaid = theColor;
                    if (theLaid > 255.0)
                        theLaid = 255.0;
                    if (theLaid < 0.0)
                        theLaid = 0.0;
                    t[i * 4 + c] = theBase + (theLaid - theBase) * m;
                }
            }
        }
    }
    // the .sst: not compressed, one mip level, the frames, the surface size; each frame type 0 and a plain Targa of
    // its depth, bottom-up (sst.py _tga_bytes)
    outSst.clear();
    outSst.push_back(0);
    outSst.push_back(1);
    PutLittleU32(outSst, (unsigned long)theFrames.size());
    PutLittleU32(outSst, theWidth);
    PutLittleU32(outSst, theHeight);
    for (size_t f = 0; f < theFrames.size(); f++) {
        const Frame& theFrame = theFrames[f];
        const unsigned long w = theFrame.mWidth, h = theFrame.mHeight, theBytes = theFrame.mDepth / 8;
        outSst.push_back(0);
        unsigned char theHeader[18] = {0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, (unsigned char)w, (unsigned char)(w >> 8),
                                       (unsigned char)h, (unsigned char)(h >> 8), (unsigned char)theFrame.mDepth,
                                       (unsigned char)(theBytes == 4 ? 8 : 0)};
        outSst.insert(outSst.end(), theHeader, theHeader + 18);
        for (long y = (long)h - 1; y >= 0; y--) {
            for (unsigned long x = 0; x < w; x++) {
                const double* t = &theFrame.mTexels[((size_t)y * w + x) * 4];
                outSst.push_back(Byte(t[2]));
                outSst.push_back(Byte(t[1]));
                outSst.push_back(Byte(t[0]));
                if (theBytes == 4)
                    outSst.push_back(Byte(t[3]));
            }
        }
    }
    return true;
}

}  // namespace GEOpenFormats

std::string GELayeredTextureName(const std::string& inBase, const std::vector<GETextureLayerSpec>& inLayers)
{
    std::string theName = inBase;
    for (size_t i = 0; i < inLayers.size(); i++) {
        char theColor[16] = "";
        if (inLayers[i].mHasColor)
            sprintf(theColor, "%06lx", inLayers[i].mColor & 0xffffffUL);
        theName += "|" + inLayers[i].mLayer + "~" + std::string(1, inLayers[i].mMode) + "~" + theColor;
    }
    return theName;
}

bool GEHasTextureLayer(FSPath* inPath, const std::string& inLayer, const std::string& inTexture)
{
    FSFileSpec* theFile = NULL;
    if (inPath == NULL || inPath->FindFile(UString(LayerFileName(inLayer, inTexture, 0).c_str()), theFile) != kErrorOK ||
        theFile == NULL)
        return false;
    delete theFile;
    return true;
}

// Reads a file of the path whole; false when it is not there
static bool GEReadLayerFile(FSPath* inPath, const std::string& inName, std::vector<unsigned char>& outData)
{
    FSFileSpec* theFile = NULL;
    if (inPath->FindFile(UString(inName.c_str()), theFile) != kErrorOK || theFile == NULL)
        return false;
    bool theOK = theFile->Open(kFileAccessRead) == kErrorOK;
    if (theOK) {
        unsigned long theLength = 0, theRead = 0;
        theOK = theFile->GetLength(theLength) == kErrorOK;
        if (theOK) {
            outData.resize(theLength);
            theOK = theLength == 0 || (theFile->Read(&outData[0], theLength, theRead) == kErrorOK && theRead == theLength);
        }
        theFile->Close();
    }
    delete theFile;
    return theOK;
}

long GEFindLayeredTextureFile(FSPath* inPath, const UString& inName, FSFileSpec*& outFile)
{
    outFile = NULL;
    std::string theName = (const char*)inName;
    if (theName.size() > 4 && (PlatStrICmp(theName.c_str() + theName.size() - 4, ".tga") == 0 ||
                               PlatStrICmp(theName.c_str() + theName.size() - 4, ".sst") == 0))
        theName.resize(theName.size() - 4);
    size_t theBar = theName.find('|');
    const std::string theBaseName = theName.substr(0, theBar);
    // the base texture's bytes, found as the texture manager finds them (its .png, its .tga, its .sst)
    std::vector<unsigned char> theBase;
    bool theIsTarga = false;
    FSFileSpec* theFile = NULL;
    bool theIsOpen = false;
    long theResult = GEFindTextureFile(inPath, UString((theBaseName + ".tga").c_str()), theFile, theIsOpen);
    if (theResult == kErrorOK && theFile != NULL)
        theIsTarga = !theIsOpen;
    else {
        theResult = GEFindTextureFile(inPath, UString((theBaseName + ".sst").c_str()), theFile, theIsOpen);
        if (theResult != kErrorOK || theFile == NULL)
            return theResult != kErrorOK ? theResult : kErrorFailed;
    }
    bool theRead = theFile->Open(kFileAccessRead) == kErrorOK;
    if (theRead) {
        unsigned long theLength = 0, theCount = 0;
        theRead = theFile->GetLength(theLength) == kErrorOK;
        if (theRead) {
            theBase.resize(theLength);
            theRead = theLength == 0 || (theFile->Read(&theBase[0], theLength, theCount) == kErrorOK && theCount == theLength);
        }
        theFile->Close();
    }
    delete theFile;
    if (!theRead)
        return kErrorFailed;
    // the layers: "<layer>~<mode>~<rrggbb>", each frame's file
    const unsigned long theFrameCount = GEOpenFormats::TextureFrameCount(theBase, theIsTarga);
    std::vector<GEOpenFormats::TextureLayer> theLayers;
    while (theBar != std::string::npos) {
        size_t theNext = theName.find('|', theBar + 1);
        std::string theSpec = theName.substr(theBar + 1, theNext == std::string::npos ? std::string::npos : theNext - theBar - 1);
        theBar = theNext;
        size_t a = theSpec.find('~'), b = a == std::string::npos ? std::string::npos : theSpec.find('~', a + 1);
        if (b == std::string::npos || b != a + 2)
            continue;
        GEOpenFormats::TextureLayer theLayer;
        theLayer.mMode = theSpec[a + 1];
        const std::string theColor = theSpec.substr(b + 1);
        theLayer.mHasColor = theColor.size() == 6;
        unsigned long theValue = theLayer.mHasColor ? strtoul(theColor.c_str(), NULL, 16) : 0;
        theLayer.mColor[0] = (unsigned char)(theValue >> 16);
        theLayer.mColor[1] = (unsigned char)(theValue >> 8);
        theLayer.mColor[2] = (unsigned char)theValue;
        bool theHasFile = false;
        for (unsigned long f = 0; f < theFrameCount && f < 4096; f++) {
            std::vector<unsigned char> theFrame;
            if (GEReadLayerFile(inPath, LayerFileName(theSpec.substr(0, a), theBaseName, f), theFrame))
                theHasFile = true;
            theLayer.mFrames.push_back(theFrame);
        }
        if (theHasFile)
            theLayers.push_back(theLayer);
    }
    std::vector<unsigned char> theTexture;
    std::string theError;
    if (theLayers.empty() || !GEOpenFormats::LayTextureLayers(theBase, theIsTarga, theLayers, theTexture, theError)) {
        if (theIsTarga) {
            // the base as it is, a one-frame .sst
            std::vector<unsigned char> theSst;
            theSst.push_back(0);
            theSst.push_back(1);
            PutLittleU32(theSst, 1);
            PutLittleU32(theSst, theBase.size() >= 18 ? (unsigned long)(theBase[12] | (theBase[13] << 8)) : 0);
            PutLittleU32(theSst, theBase.size() >= 18 ? (unsigned long)(theBase[14] | (theBase[15] << 8)) : 0);
            theSst.push_back(0);
            theSst.insert(theSst.end(), theBase.begin(), theBase.end());
            theTexture.swap(theSst);
        } else
            theTexture = theBase;
    }
    unsigned char* theBuffer = new unsigned char[theTexture.empty() ? 1 : theTexture.size()];
    if (!theTexture.empty())
        memcpy(theBuffer, &theTexture[0], theTexture.size());
    FSMemoryFile* theMemory = new FSMemoryFile(theBuffer, (unsigned long)theTexture.size(), 1000, true);   // owns it
    theMemory->SetFile(UString((FileStem(theBaseName) + ".sst").c_str()));
    outFile = theMemory;
    return kErrorOK;
}
