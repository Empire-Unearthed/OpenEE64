// GX internals shared by GX.cpp (core, surfaces, display device) and GXDevice.cpp (the 3D device). See include/gx/GX.h.
#ifndef GX_GXINTERNAL_H
#define GX_GXINTERNAL_H

#ifndef NOMINMAX
#define NOMINMAX   // std::min/std::max
#endif
#include <atomic>
#include <chrono>
#include <map>
#include <mutex>
#include <thread>
#include <vector>

#include "gx/GX.h"
#include "platform/PlatWindow.h"
#include "platform/PlatFont.h"
#include "platform/PlatString.h"   // PLAT_PRINTF_FORMAT
#include "webgpu/webgpu.h"
#include "webgpu/wgpu.h"
#include "GXBindGuard.h"

// every public GX entry point holds this (recursive: GX calls itself). Its own: the renderer's thread takes it a few
// times for each model part it draws, almost always with no other thread waiting, and the standard recursive mutex's
// lock and unlock cost more than the GX calls they guard. An atomic flag held by its owner thread, as deep as it is
// taken; a thread that waits spins briefly, then yields, then sleeps
class GXRecursiveLock {
public:
    void lock()
    {
        std::thread::id theMe = std::this_thread::get_id();
        if (this->mOwner.load(std::memory_order_relaxed) == theMe) {
            this->mDepth++;
            return;
        }
        for (unsigned long theTries = 0; this->mHeld.exchange(true, std::memory_order_acquire); theTries++) {
            if (theTries > 1000)
                std::this_thread::sleep_for(std::chrono::microseconds(100));
            else if (theTries > 64)
                std::this_thread::yield();
        }
        this->mOwner.store(theMe, std::memory_order_relaxed);
        this->mDepth = 1;
    }
    void unlock()
    {
        if (--this->mDepth != 0)
            return;
        this->mOwner.store(std::thread::id(), std::memory_order_relaxed);
        this->mHeld.store(false, std::memory_order_release);
    }

private:
    std::atomic<bool> mHeld{false};
    std::atomic<std::thread::id> mOwner{std::thread::id()};
    unsigned long mDepth = 0;
};
extern GXRecursiveLock gGXLock;
#define GX_GUARD std::lock_guard<GXRecursiveLock> theGuard(gGXLock)

void GXLog(const char* inFormat, ...) PLAT_PRINTF_FORMAT(1, 2);
// makes the draws' pipelines ahead of their first draw, on a thread of its own (GXDevice.cpp)
void GXWarmPipelines();

// A pixel format as channel masks (DirectDraw's description of a surface's memory)
struct GXFormat {
    unsigned long mBits;            // bits per pixel (16, 32; 0 for the Z buffer)
    unsigned long mMask[4];         // R, G, B, A
    unsigned long mShift[4];
    unsigned long mWidth[4];        // bits per channel
    bool mIsZ;
    void Set(const GXPIXELFORMAT& inFormat);
    bool IsBGRA32() const { return mBits == 32 && mMask[0] == 0x00ff0000 && mMask[1] == 0x0000ff00 && mMask[2] == 0xff; }
    // one pixel <-> B, G, R, A bytes (the GPU textures are BGRA8Unorm); no alpha mask -> 255
    void ToBGRA(unsigned long inPixel, unsigned char* outBGRA) const;
    unsigned long FromBGRA(const unsigned char* inBGRA) const;
};

struct GXGroups {
    WGPUBindGroup mTexture = NULL, mSampler = NULL;
};

// The GPU side of the process (one adapter, one device)
struct GXCore {
    WGPUInstance mInstance = NULL;
    WGPUAdapter mAdapter = NULL;
    WGPUDevice mDevice = NULL;
    WGPUQueue mQueue = NULL;
    WGPUAdapterInfo mInfo = {};
    bool mFailed = false;

    // the command stream: one open encoder, at most one open render pass (on mPassTarget [+ mPassDepth])
    WGPUCommandEncoder mEncoder = NULL;
    WGPURenderPassEncoder mPass = NULL;
    GXSurfaceData* mPassTarget = NULL;
    GXSurfaceData* mPassDepth = NULL;
    WGPURenderPipeline mPassPipeline = NULL;
    // what the open pass has bound: a draw sets only what differs (wgpu does the work of each binding again, the
    // textures' bookkeeping above all, even when it binds what is bound)
    WGPUBindGroup mPassGroup[3] = {};
    uint32_t mPassGroupOffset = 0;              // group 0's dynamic offset
    float mPassViewport[6] = {};
    uint32_t mPassScissor[4] = {};
    WGPUBuffer mPassIndexBuffer = NULL;
    uint64_t mPassIndexOffset = 0, mPassIndexBytes = 0;
    WGPUBuffer mPassVertexBuffer = NULL;        // slot 0, bound whole (SetVertexBuffer)
    unsigned long long mSerial = 1;     // the open encoder's number (resources record the serial that used them)
    unsigned long mPassesBegun = 0;     // render passes begun, all of GX's (the draw statistics: GXDevice.cpp)
    unsigned long long mFramesShown = 0;   // the frames shown (GXSurfaceData::Present)

    // rings written with wgpuQueueWriteBuffer: offsets restart after each submit. What the draws put in them is
    // kept in memory and written in one piece before the commands that read it are submitted (Submit): a write of
    // its own for each draw has wgpu make a staging buffer each time, which Direct3D 12 above all is slow at
    WGPUBuffer mVertexRing = NULL, mIndexRing = NULL, mUniformRing = NULL;
    unsigned long mVertexOffset = 0, mIndexOffset = 0, mUniformOffset = 0;
    std::vector<unsigned char> mVertexData, mIndexData, mUniformData;
    // (the uniforms: the sun shadows' casters take one a cascade each, eight at GXSUNSHADOWS_HIGH)
    static const unsigned long kVertexRingSize = 16u << 20, kIndexRingSize = 4u << 20, kUniformRingSize = 32u << 20;

    // shared objects
    WGPUBindGroupLayout mLayout = NULL;          // uniform (dynamic) + texture + fog
    WGPUPipelineLayout mPipelineLayout = NULL;
    WGPUShaderModule mShader[2] = {NULL, NULL};  // fixed function: smooth, flat
    WGPUShaderModule mBlitShader = NULL;
    std::map<unsigned long, WGPURenderPipeline> mPipelines;
    std::map<unsigned long, WGPURenderPipeline> mBlitPipelines;
    WGPUBindGroupLayout mSamplerLayout = NULL;
    WGPUSampler mSamplers[256] = {};
    WGPUBindGroup mSamplerGroups[256] = {};  // one per eight-bit GXSamplerKey
    GXBindGuard mBindGuard;
    bool mBadFinish = false;
    struct GroundCopy { unsigned long offset, pitch, width, rows, firstRow; };
    std::vector<GroundCopy> mGroundCopies;
    WGPUTexture mWhite = NULL;                   // 1x1 white: the texture of untextured draws
    WGPUTextureView mWhiteView = NULL;
    // the ground's fog of war, a byte a tile (GXDevice::SetGroundVisibility), GXGROUND_VISIBILITY_SIZE each way: every
    // draw's binding 3, read by the ground's vertices
    WGPUTexture mGroundVisibility = NULL;
    WGPUTextureView mGroundVisibilityView = NULL;
    WGPUBindGroup mWhiteGroup = NULL;

    // the models' parts (GXDevice::DrawPart): their vertices (36 bytes each, read by the vertex shader) and indices
    // kept on the GPU in pools filled from the start, by the address they come from; what is added to a pool waits
    // in memory and is written with the rings (Submit). Each part's draw is an instance (GXPartInstance) in a ring
    WGPUBuffer mPartVertices = NULL, mPartIndices = NULL, mPartRing = NULL;
    unsigned long mPartVertexOffset = 0, mPartIndexOffset = 0;     // the pools' next free bytes
    unsigned long mPartVertexWritten = 0, mPartIndexWritten = 0;   // written to the GPU up to
    std::vector<unsigned char> mPartVertexData, mPartIndexData;    // from there to the next free byte
    unsigned long mPartRingOffset = 0;
    std::vector<unsigned char> mPartRingData;
    static const unsigned long kPartVertexSize = 64u << 20, kPartIndexSize = 16u << 20, kPartRingSize = 8u << 20;
    WGPUBindGroupLayout mPartLayout = NULL;      // the parts' pipelines' group 2: the vertices and the instances
    WGPUPipelineLayout mPartPipelineLayout = NULL;
    WGPUBindGroup mPartGroup = NULL;
    // the water's pipelines' group 1 when it shows its reflection (GXDevice.cpp): the picture and its sampler
    WGPUBindGroupLayout mWaterLayout = NULL;
    WGPUPipelineLayout mWaterPipelineLayout = NULL;

    bool Start();
    void EndPass();
    void ForgetPassState();                      // nothing bound (a pass begins or ends)
    // the open pass's bindings, each set when it differs from what is bound
    void SetGroup(uint32_t inIndex, WGPUBindGroup inGroup, uint32_t inOffset, bool inHasOffset);
    void SetViewport(float inX, float inY, float inWidth, float inHeight, float inMinZ, float inMaxZ);
    void SetScissor(uint32_t inX, uint32_t inY, uint32_t inWidth, uint32_t inHeight);
    void SetIndexBuffer(WGPUBuffer inBuffer, uint64_t inOffset, uint64_t inBytes);
    // slot 0's vertex buffer, all of it: a draw names its first vertex (each set of bindings is a command the pass
    // replays as it ends, so the draws that share a buffer bind it once)
    void SetVertexBuffer(WGPUBuffer inBuffer);
    // release a group or buffer the open pass may have bound, forgetting it there first: a new one can be given the
    // freed one's address, and the pass would take it for what is bound and draw with the old one
    void ReleaseGroup(WGPUBindGroup inGroup);
    void ReleaseBuffer(WGPUBuffer inBuffer);
    // opens (or keeps) a render pass on inTarget with inDepth (may be NULL)
    void BeginPass(GXSurfaceData* inTarget, GXSurfaceData* inDepth);
    // opens a render pass on textures of GX's own, not a surface's (the water's reflection: GXDevice.cpp), cleared
    // (colour 0, Z 1) or loaded; a BeginPass after it opens its surface's pass again
    void BeginOwnPass(WGPUTextureView inColor, WGPUTextureView inDepth, bool inClear);
    void Submit();
    void Wait();
    WGPUSampler Sampler(unsigned long inKey);   // see GXSamplerKey
    WGPUBindGroup CreateGroupChecked(const WGPUBindGroupDescriptor& inDescriptor);
    WGPUCommandBuffer FinishChecked(WGPUCommandEncoder inEncoder);
    bool ResolveGroups(GXSurfaceData* inTexture, unsigned long inSamplerKey, GXGroups& outGroups);
    // copies data into a ring (aligned), submitting first when it is full; returns the offset
    unsigned long Ring(WGPUBuffer inRing, unsigned long& ioOffset, unsigned long inSize, const void* inData,
                       unsigned long inBytes, unsigned long inAlign);
};
GXCore& GXGetCore();

// A part's draw (GXDevice::DrawPart) as the vertex shader reads it (the WGSL struct Part): its world transform, its
// material's colours, and its frames' first vertices in the pool with the fraction of the second blended in
struct GXPartInstance {
    float mWorld[16];
    float mDiffuse[4], mAmbient[4];
    uint32_t mFirst, mNext;
    float mFraction;
    uint32_t mUnused;
};
// draws the parts waiting to go to the GPU (GXDevice::DrawPart): before anything else is drawn or ends a pass
void GXFlushParts();

// sampler key: address (2 bits) | min (2) | mag (2) | mip (2)
unsigned long GXSamplerKey(unsigned long inAddress, unsigned long inMin, unsigned long inMag, unsigned long inMip);

// the blits (GX.cpp): a quad from a source texture (or a fill colour) into the open pass
enum GXBlitMode { kGXBlitCopy, kGXBlitKeyed, kGXBlitFill, kGXBlitPremultiplied, kGXBlitDepth,
                  kGXBlitKeyedSmooth };   // keyed, the stretched source smoothed without the key's colour
void GXBlit(GXSurfaceData* inTarget, const RECT& inDestination, GXSurfaceData* inSource, const RECT* inSourceRect,
            GXBlitMode inMode, const float inColor[4], float inDepth, bool inLinear);

struct GXSurfaceData {
    GXSurface* mOwner = NULL;
    unsigned long mReferences = 1;
    unsigned long mCaps = 0, mCaps2 = 0;
    unsigned long mWidth = 0, mHeight = 0;
    GXPIXELFORMAT mPixelFormat = {};
    GXFormat mFormat = {};
    PlatWindow* mWindow = NULL;          // primary: the window it shows in
    PlatNativeWindow mNative = {};       // its native handles (taken on the window's thread: macOS' Metal layer)
    bool mIsPrimary = false, mIsZ = false, mIsTexture = false, mIsRenderTarget = false;

    // CPU copy
    unsigned char* mMemory = NULL;
    long mPitch = 0;
    bool mLocked = false;
    bool mCPUValid = true, mGPUValid = false;

    // GPU copy (mip levels: the chain's top owns the texture, each level uploads into its own mip)
    WGPUTexture mTexture = NULL;
    WGPUTextureView mView = NULL;        // whole texture (sampling)
    WGPUTextureView mTargetView = NULL;  // mip 0 (render target)
    unsigned long mMipLevels = 1;
    GXSurfaceData* mMipTop = NULL;       // NULL for the top
    unsigned long mMipLevel = 0;
    bool mLevelsDirty = false;           // top: some level's CPU copy is newer
    unsigned long long mUsedSerial = 0;  // the last encoder that read or wrote the texture
    WGPUBindGroup mGroup = NULL;
    bool mGlowKnown = false;             // top: mGlow is its texels' (until they change)
    float mGlow[3] = {};                 // the mean colour of its texels (GXEffects.cpp: the light of a fire)
    // top: the water's reflection holds it until this frame is shown (GXCore::mFramesShown + 1; GXDevice.cpp)
    unsigned long long mMirrorFrame = 0;

    // attachments
    std::vector<GXSurface*> mAttached;   // flip chain / mip chain (owned references) and AddAttachedSurface
    GXSurfaceData* mDepth = NULL;        // the attached Z buffer
    bool mHasKey = false;
    unsigned long mKey = 0;              // source colour key, in the pixel format

    // the window's swap chain (primary surfaces)
    WGPUSurface mSwapChain = NULL;
    unsigned long mSwapWidth = 0, mSwapHeight = 0;
    WGPUTextureFormat mSwapFormat = WGPUTextureFormat_Undefined;
    WGPUPresentMode mSwapMode = WGPUPresentMode_Fifo;
    // what the window shows (primary surfaces): the last whole frame blitted to it (a held reference), where its
    // blits place it (the client origin they pass, screen coordinates), and the copy that partial blits draw onto
    GXSurface* mLastFrame = NULL;
    GXSurface* mWindowImage = NULL;
    bool mWindowImageCurrent = false;    // mWindowImage holds the last frame plus the partial blits since
    uint32_t mLastFrameTime = 0;         // when the last frame was shown (PlatTimeMilliseconds)
    long mOriginX = 0, mOriginY = 0;

    bool AllocateMemory();
    bool CreateTexture();
    void Upload();                       // CPU -> GPU when the GPU copy is stale (whole surface)
    void UploadLevel(GXSurfaceData* inLevel);
    void Download();                     // GPU -> CPU when the CPU copy is stale
    void ForGPURead();                   // the texture is about to be sampled
    void ForGPUWrite();                  // the texture is about to be drawn into: CPU copy goes stale
    void ForCPURead();
    bool ForCPUWrite();                  // false if the CPU copy could not be acquired
    GXSurfaceData* Top() { return this->mMipTop ? this->mMipTop : this; }
    unsigned long ReadPixel(unsigned long x, unsigned long y) const;
    void WritePixel(unsigned long x, unsigned long y, unsigned long inPixel);
    void Present(GXSurfaceData* inSource, bool inWait);
    static GXSurface* NewSurface();      // a surface GX makes for itself (the constructor is private to the API)
};

struct GXDeviceData;   // GXDevice.cpp

WGPUShaderModule GXCreateShader(const char* inSource);   // GX.cpp
// the swap chain's format of those a surface offers (GX.cpp): a plain BGRA8 or RGBA8, never sRGB while another is there
WGPUTextureFormat GXChooseSwapFormat(const WGPUTextureFormat* inFormats, size_t inCount);

// ---- effects (GXEffects.cpp; include/gx/GX.h GXEFFECT)
struct GXEffects {
    unsigned long mAntiAlias = GXAA_NONE;
    bool mAmbientOcclusion = false, mPixelLighting = false, mFireLight = false;
    unsigned long mSunShadows = 0;     // 0 off, else a GXSUNSHADOWS
    bool mLightSource = true;          // (GXEFFECT_LIGHTSOURCE)
    bool mTextureFilter = true;        // (GXEFFECT_TEXTUREFILTER)
    bool mReceiver = false;            // (GXEFFECT_RECEIVER)
    bool mCaster = false;              // (GXEFFECT_CASTER: not drawn)
    bool mCasterShadows = false;       // (and it casts the sun shadows: 1, not 2)
    bool mDecal = false;               // (GXEFFECT_DECAL)
    bool mWaterReflections = false;    // (GXEFFECT_WATERREFLECTIONS)
};
const GXEffects& GXGetEffects();

// a texture of one mip level and its view (GXEffects.cpp); NULL when it cannot be made
WGPUTexture GXCreateTexture(unsigned long inWidth, unsigned long inHeight, WGPUTextureFormat inFormat,
                            unsigned long inSamples, WGPUTextureUsage inUsage, WGPUTextureView& outView);
// the shadows, the occlusion and the water's reflection are the 3D view's: a viewport less than this part of its
// target is something else drawn in perspective (a portrait, a preview)
static const unsigned long kGXSmallestViewPart = 5;

// The water's reflection (GXDevice.cpp, GXEFFECT_WATERREFLECTIONS): the world is drawn (GXSHADE_WORLD), and the
// reflection is drawn of it; and the frame is shown (GXSurfaceData::Present), which ends its record
void GXDrawReflection();
void GXReflectionFrameShown();

// The scene: the 3D view of a frame, drawn with what the effects need besides the picture. It opens at the first
// perspective draw into a target with a Z buffer while an effect but the pixel lighting is on, and stays
// open while such draws go on into that target, and for the draws between them that test its Z without writing it
// (the game's lines over the ground). Its draws also write each pixel's view-space depth and normal; with
// multisampling they go into multisampled copies of the target and its Z buffer. Anything else that touches the
// target (a 2D draw, a blit, a lock, a present) ends the scene first: the copies go back into the target, the sun
// shadows and the ambient occlusion darken it, its fires light it, then FXAA smooths it.

// a draw into inTarget comes, in perspective or only testing Z: opens the scene for it, keeps it open, or ends the
// one that is open. Returns whether the draw goes into the scene
bool GXSceneTakes(GXSurfaceData* inTarget, bool inPerspective, bool inTestsZ);
GXSurfaceData* GXSceneTarget();                    // the open scene's target (NULL: none is open)
unsigned long GXSceneSamples();                    // the open scene's samples per pixel: 1, or multisampled 4
// a pass on the open scene's attachments: the picture, the depth, the normal, and the Z buffer
WGPURenderPassEncoder GXSceneBeginPass();
void GXSceneEnd();                                 // ends the open scene (nothing when none is open)
// GXEFFECT_SHADE: darkens and lights the open scene's world now (GXSHADE_WORLD), or darkens what was drawn into it
// since as a receiver (GXSHADE_RECEIVERS); the scene goes on
void GXSceneShade(unsigned long inWhat);
void GXSceneEndFor(GXSurfaceData* inSurface);      // ends it if inSurface is its target or the target's Z buffer
void GXSceneForget(GXSurfaceData* inSurface);      // inSurface goes away: drops what the scene holds for it
// what the scene's draws write besides the picture (the pipelines' second and third targets): the view-space depth,
// 0 where nothing was drawn, and the normal facing the viewer, with what drew it in its alpha
static const WGPUTextureFormat kGXSceneDepthFormat = WGPUTextureFormat_R32Float;
static const WGPUTextureFormat kGXSceneNormalFormat = WGPUTextureFormat_RGBA8Unorm;

// A draw of triangles into the open scene that writes z: what the shadows and the occlusion go by
struct GXSceneDraw {
    const float* mWorldView;           // its matrices: 16 floats each, Direct3D's row vectors
    const float* mView;
    const float* mProjection;
    const GXVIEWPORT* mViewport;
    const unsigned char* mVertices;    // 36 bytes each, the position first
    unsigned long mVertexCount;
    const unsigned short* mIndices;    // NULL: the vertices are a list
    unsigned long mIndexCount;
    bool mLit;                         // lighting on: a unit, a building, a tree (off: the ground, water)
    bool mGround;                      // the terrain kept on the GPU (GXGROUND_TERRAIN, GXGROUND_WATER)
    GXSurface* mCutOut;                // the texture whose alpha cuts the draw out (alpha test), or NULL
    float mCutOutAlpha;                // its texels at or below this alpha are left out (0..1)
};
void GXSceneNote(const GXSceneDraw& inDraw);
// A model's part drawn into the open scene that writes z (GXDevice::DrawPart): its instance (its world transform; the
// view is mView) and its triangles in the parts' index pool
struct GXScenePart {
    const float* mView;                // the view and projection matrices: 16 floats each, Direct3D's row vectors
    const float* mProjection;
    const GXVIEWPORT* mViewport;
    GXPartInstance mInstance;
    unsigned long mIndexOffset;        // bytes into GXCore::mPartIndices
    unsigned long mIndexCount;
    bool mLit;
    GXSurface* mCutOut;
    float mCutOutAlpha;
};
void GXSceneNotePart(const GXScenePart& inPart);
void GXSceneForgetParts();             // the parts' pools were emptied: the parts noted cast no shadow

// A draw of triangles into the open scene that is added to the picture (source and destination factors one): a
// fire, a blast, a beam. It is a light of the scene's (GXEFFECT_FIRELIGHT)
struct GXSceneGlow {
    const float* mWorld;               // its matrices: 16 floats each, Direct3D's row vectors
    const float* mView;
    const unsigned char* mVertices;    // 36 bytes each, the position first
    unsigned long mVertexCount;
    GXSurfaceData* mTexture;           // its texture's top level, or NULL
    float mColor[3];                   // what the draw multiplies its texels by
};
void GXSceneNoteGlow(const GXSceneGlow& inGlow);

#endif
