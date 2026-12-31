// No device or window. Exercise the extracted GX implementation with a finite descriptor heap and scripted errors.
#ifdef NDEBUG
#error This test requires active assertions
#endif
#include "GXInternal.h"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <deque>
#include <memory>
#include <unordered_map>
#include <string>

struct WGPUTextureViewImpl {};
struct WGPUSamplerImpl { bool valid, released; };
struct WGPUBindGroupImpl {
    WGPUTextureView texture;
    WGPUSampler sampler;
    bool valid, released;
};
struct WGPUCommandBufferImpl { bool valid, released; };

namespace {
enum class Fault { None, Null, Validation, OOM, Unavailable, Deferred };
enum class Op { Texture, Sampler, SamplerGroup, Finish };

struct Mock {
    Fault fault = Fault::None, pending = Fault::None;
    Op target = Op::Texture;
    std::vector<WGPUErrorFilter> scopes;
    std::vector<WGPUPopErrorScopeCallbackInfo> deferred;
    std::deque<WGPUBindGroupImpl> groups;
    std::deque<WGPUSamplerImpl> samplers;
    std::deque<WGPUCommandBufferImpl> commands;
    unsigned attempts = 0, slots = 0, rejectsReleased = 0, buffersReleased = 0;
    unsigned binds[3] = {}, offset = 0, submitted = 0, encodersReleased = 0;
    unsigned replayed = 0, reports = 0;
    WGPUBindGroupLayout failLayout = nullptr;
    unsigned copies = 0, draws = 0, releasedLabels = 0;
    WGPUTextureViewImpl white, fog;
    GXCore* core = nullptr;

    Fault attempt(Op op)
    {
        assert(scopes.size() == 2 && scopes[0] != scopes[1]);
        if (op != Op::Finish) ++attempts;
        pending = target == op ? fault : Fault::None;
        return pending;
    }

    void completeDeferred()
    {
        for (auto cb : deferred)
            cb.callback(WGPUPopErrorScopeStatus_Success, WGPUErrorType_NoError, {}, cb.userdata1, cb.userdata2);
        deferred.clear();
    }
} gpu;

template<class T> T token(unsigned id) { return reinterpret_cast<T>(uintptr_t(id)); }

void init(GXCore& core)
{
    assert(gpu.scopes.empty() && gpu.deferred.empty());
    gpu = Mock{};
    gpu.core = &core;
    core.mDevice = token<WGPUDevice>(1);
    core.mQueue = token<WGPUQueue>(2);
    core.mUniformRing = token<WGPUBuffer>(3);
    core.mGroundVisibility = token<WGPUTexture>(4);
    core.mGroundVisibilityView = &gpu.fog;
    core.mWhiteView = &gpu.white;
    core.mWaterLayout = token<WGPUBindGroupLayout>(18);
    core.mLayout = token<WGPUBindGroupLayout>(5);
    core.mSamplerLayout = token<WGPUBindGroupLayout>(6);
}
}

void GXLog(const char*, ...) {}
void ESReportMessage(const char*, ...) { ++gpu.reports; }
void GXCore::EndPass() { mPass = nullptr; ForgetPassState(); }

extern "C" {
WGPUBool wgpuDevicePoll(WGPUDevice, WGPUBool, const WGPUSubmissionIndex*) { return 1; }
void wgpuDevicePushErrorScope(WGPUDevice, WGPUErrorFilter filter)
{
    assert(filter == WGPUErrorFilter_OutOfMemory || filter == WGPUErrorFilter_Validation);
    gpu.scopes.push_back(filter);
}

WGPUFuture wgpuDevicePopErrorScope(WGPUDevice, WGPUPopErrorScopeCallbackInfo cb)
{
    assert(!gpu.scopes.empty());
    auto filter = gpu.scopes.back();
    gpu.scopes.pop_back();
    auto type = WGPUErrorType_NoError;
    auto status = WGPUPopErrorScopeStatus_Success;
    if (gpu.pending == Fault::Validation && filter == WGPUErrorFilter_Validation)
        type = WGPUErrorType_Validation;
    if (gpu.pending == Fault::OOM && filter == WGPUErrorFilter_OutOfMemory)
        type = WGPUErrorType_OutOfMemory;
    if (gpu.pending == Fault::Unavailable && filter == WGPUErrorFilter_OutOfMemory)
        status = WGPUPopErrorScopeStatus_InstanceDropped;
    if (gpu.pending == Fault::Deferred && filter == WGPUErrorFilter_Validation) {
        // Complete the preceding pop during a different allocation. A stale success cannot release this one.
        gpu.completeDeferred();
        gpu.deferred.push_back(cb);
    } else
        cb.callback(status, type, {"test", 4}, cb.userdata1, cb.userdata2);
    return {};
}

WGPUSampler wgpuDeviceCreateSampler(WGPUDevice, const WGPUSamplerDescriptor*)
{
    auto f = gpu.attempt(Op::Sampler);
    if (f == Fault::Null) return nullptr;
    gpu.samplers.push_back({f == Fault::None, false});
    return &gpu.samplers.back();
}

WGPUBindGroup wgpuDeviceCreateBindGroup(WGPUDevice, const WGPUBindGroupDescriptor* d)
{
    WGPUSampler sampler = nullptr;
    WGPUTextureView texture = nullptr;
    const auto* e = d->entries;
    if (d->layout == gpu.core->mWaterLayout) {
        assert(d->entryCount == 3 && e[0].binding == 0 && e[0].sampler && e[0].sampler->valid);
        assert(e[1].binding == 2 && e[1].textureView);
        assert(e[2].binding == 3 && e[2].sampler && e[2].sampler->valid);
        const auto clamp = GXSamplerKey(GXTADDRESS_CLAMP, GXTFN_LINEAR, GXTFG_LINEAR, GXTFP_NONE);
        assert(e[2].sampler == gpu.core->mSamplers[clamp]);
        gpu.attempt(Op::Texture);
        if (d->layout == gpu.failLayout) gpu.pending = Fault::OOM;
        if (gpu.pending == Fault::None) gpu.slots += 2;
        gpu.groups.push_back({e[1].textureView, e[0].sampler, gpu.pending == Fault::None, false});
        return &gpu.groups.back();
    }
    if (uintptr_t(d->layout) >= 10) {
        assert(d->entryCount && d->entries);
        gpu.attempt(Op::Texture);
        if (d->layout == gpu.failLayout) gpu.pending = Fault::OOM;
        gpu.groups.push_back({nullptr, nullptr, gpu.pending == Fault::None, false});
        return &gpu.groups.back();
    }
    if (d->entryCount == 1) {
        assert(d->layout == gpu.core->mSamplerLayout && e[0].binding == 0);
        sampler = e[0].sampler;
        assert(sampler && sampler->valid && !sampler->released);
    } else {
        assert(d->layout == gpu.core->mLayout && d->entryCount == 3);
        assert(e[0].binding == 0 && e[0].buffer == gpu.core->mUniformRing && e[0].size == 2048);
        assert(e[1].binding == 1 && e[1].textureView);
        assert(e[2].binding == 3 && e[2].textureView == &gpu.fog);
        assert(!e[0].sampler && !e[1].sampler && !e[2].sampler);
        texture = e[1].textureView;
    }
    auto f = gpu.attempt(sampler ? Op::SamplerGroup : Op::Texture);
    if (f == Fault::Null) return nullptr;
    if (sampler && f == Fault::None) {
        if (gpu.slots == 2048) f = gpu.pending = Fault::OOM;
        else ++gpu.slots;
    }
    gpu.groups.push_back({texture, sampler, f == Fault::None, false});
    return &gpu.groups.back();
}

void wgpuSamplerRelease(WGPUSampler p)
{
    assert(p && !p->released);
    p->released = true;
    if (!p->valid) ++gpu.rejectsReleased;
}
void wgpuBindGroupRelease(WGPUBindGroup p)
{
    assert(p && !p->released);
    p->released = true;
    if (!p->valid) ++gpu.rejectsReleased;
    else if (p->sampler) gpu.slots -= p->texture ? 2 : 1;
}
void wgpuRenderPassEncoderSetBindGroup(WGPURenderPassEncoder, uint32_t slot, WGPUBindGroup p,
                                      size_t count, const uint32_t* offset)
{
    assert(slot < 3 && p && p->valid && !p->released);
    assert(count == (slot == 0 ? 1u : 0u));
    ++gpu.binds[slot];
    if (count) gpu.offset = *offset;
}
WGPUCommandBuffer wgpuCommandEncoderFinish(WGPUCommandEncoder, const WGPUCommandBufferDescriptor*)
{
    auto f = gpu.attempt(Op::Finish);
    if (f == Fault::Null) return nullptr;
    gpu.commands.push_back({f == Fault::None, false});
    return &gpu.commands.back();
}
void wgpuQueueSubmit(WGPUQueue, size_t count, const WGPUCommandBuffer* p)
{
    assert(count == 1 && *p && (*p)->valid && !(*p)->released);
    ++gpu.submitted;
}
void wgpuCommandBufferRelease(WGPUCommandBuffer p)
{
    assert(p && !p->released);
    p->released = true;
    ++gpu.buffersReleased;
}
void wgpuCommandEncoderRelease(WGPUCommandEncoder) { ++gpu.encodersReleased; }
void wgpuQueueWriteBuffer(WGPUQueue, WGPUBuffer, uint64_t, const void*, size_t) {}
void wgpuQueueWriteTexture(WGPUQueue, const WGPUTexelCopyTextureInfo* dst, const void* data, size_t bytes,
                           const WGPUTexelCopyBufferLayout* layout, const WGPUExtent3D* size)
{
    assert(dst->texture == gpu.core->mGroundVisibility && dst->origin.y == 7 + gpu.replayed);
    assert(layout->bytesPerRow == 256 && size->width == 19 && size->height == 2);
    assert(bytes >= layout->offset + 256 + 19);
    const auto* p = static_cast<const unsigned char*>(data) + layout->offset;
    assert(p[0] == 31 + gpu.replayed && p[256 + 18] == 41 + gpu.replayed);
    ++gpu.replayed;
}
}

GXCore& GXGetCore() { return *gpu.core; }
static GXEffects effects;
const GXEffects& GXGetEffects() { return effects; }
struct GXDeviceData { unsigned long mStageState[1][256] = {}; };
static void ReleaseText(GXSurfaceData* label) { if (label) ++gpu.releasedLabels; }

// Only the fixed-size scene fields used by the production methods. Independent
// layouts let us inject a failure in one effect without changing any other.
struct GXDarkenUniform {};
struct GXLightenUniform {};
struct GXScene {
    unsigned long mWidth = 800, mHeight = 600, mSamples = 4;
    GXSurfaceData *mOwner = nullptr, *mOwnerZ = nullptr;
    WGPUTextureView mZView = &gpu.fog, mDepthView = &gpu.fog, mNormalView = &gpu.white;
    WGPUTextureView mShadowMapView = &gpu.white, mNoOcclusionView = &gpu.white, mOcclusionView = &gpu.fog;
    WGPUTexture mCopy = token<WGPUTexture>(99);
    WGPUTextureView mCopyView = &gpu.white;
    WGPUSampler mShadowCompare = token<WGPUSampler>(1), mBlend = token<WGPUSampler>(2);
    WGPUBindGroup mCopyInGroup = nullptr, mCopyOutGroup = nullptr, mSmoothGroup = nullptr;
    WGPUBindGroup mDarkenGroup = nullptr, mOcclusionGroup = nullptr, mLightenGroup = nullptr;
    WGPUBindGroupLayout mCopyInLayout = token<WGPUBindGroupLayout>(10), mCopyOutLayout = token<WGPUBindGroupLayout>(11);
    WGPUBindGroupLayout mDarkenLayout[2] = {nullptr, token<WGPUBindGroupLayout>(12)};
    WGPUBindGroupLayout mLightenLayout[2] = {nullptr, token<WGPUBindGroupLayout>(13)};
    WGPUBindGroupLayout mSmoothLayout = token<WGPUBindGroupLayout>(14);
    WGPURenderPipeline mSmoothPipeline = token<WGPURenderPipeline>(15);
};
static GXScene sScene;
static WGPUCommandEncoder Encoder() { return token<WGPUCommandEncoder>(16); }
extern "C" void wgpuCommandEncoderCopyTextureToTexture(WGPUCommandEncoder, const WGPUTexelCopyTextureInfo*,
                                                      const WGPUTexelCopyTextureInfo*, const WGPUExtent3D*) {
    ++gpu.copies;
}
static WGPURenderPassColorAttachment ColorAttachment(WGPUTextureView, WGPULoadOp) { return {}; }
static WGPURenderPassEncoder BeginPass(const WGPURenderPassColorAttachment*, size_t,
                                       const WGPURenderPassDepthStencilAttachment*) {
    return token<WGPURenderPassEncoder>(17);
}
static void DrawWholeTarget(WGPURenderPassEncoder, WGPURenderPipeline, WGPUBindGroup group) {
    assert(group && group->valid && !group->released);
    ++gpu.draws;
}
static void EndPass(WGPURenderPassEncoder) {}

struct GXReflection {
    GXVIEWPORT mView = {};
    unsigned long mWidth = 0, mHeight = 0;
    WGPUTexture mPicture = nullptr, mZ = nullptr;
    WGPUTextureView mPictureView = nullptr, mZView = nullptr;
    WGPUBindGroup mWaterGroups[256] = {};
    bool mFailed = false;
};
static GXReflection sReflection;
static WGPUTextureViewImpl pictures[2];
static unsigned allocations = 0;
WGPUTexture GXCreateTexture(unsigned long, unsigned long, WGPUTextureFormat format,
                            unsigned long, WGPUTextureUsage, WGPUTextureView& view)
{
    assert(&view != &sScene.mCopyView && "Retry should reuse the existing texture");
    if (allocations >= 4) return nullptr;
    view = format == WGPUTextureFormat_Depth32Float ? &gpu.fog : &pictures[allocations / 2];
    return token<WGPUTexture>(40 + allocations++);
}
extern "C" void wgpuTextureViewRelease(WGPUTextureView) {}
extern "C" void wgpuTextureRelease(WGPUTexture) {}

void GXSurfaceData::ForCPURead() {} // Set the read-back result on the surface in the test.
#include "synthetic.inc"

namespace {
void cacheAndDrawRoutes()
{
    GXCore core;
    init(core);
    GXSurfaceData top, mip;
    top.mView = &gpu.fog;
    mip.mMipTop = &top;
    GXDeviceData d;
    d.mStageState[0][GXTSS_ADDRESS] = GXTADDRESS_CLAMP;
    d.mStageState[0][GXTSS_MINFILTER] = GXTFN_LINEAR;
    d.mStageState[0][GXTSS_MAGFILTER] = GXTFG_LINEAR;
    GXGroups linear, nearest;
    assert(BlitGroups(&mip, true, linear));
    assert(BindTexture(&d, &mip, 256));
    assert(top.mUsedSerial == core.mSerial && !mip.mGroup);
    assert(core.mPassGroup[0] == linear.mTexture && core.mPassGroup[1] == linear.mSampler);
    effects.mTextureFilter = false;
    gpu.target = Op::SamplerGroup;
    gpu.fault = Fault::OOM;
    assert(!BindTexture(&d, &mip, 512));
    assert(gpu.offset == 256 && gpu.binds[0] == 1 && gpu.binds[1] == 1);
    assert(!BlitGroups(&top, false, nearest) && !nearest.mTexture && !nearest.mSampler);
    gpu.fault = Fault::None;
    core.mBindGuard.NextFrame();
    assert(BlitGroups(&top, false, nearest) && BindTexture(&d, &mip, 512));
    assert(gpu.offset == 512 && core.mPassGroup[1] == nearest.mSampler);
    assert(nearest.mTexture == linear.mTexture && nearest.mSampler != linear.mSampler);
    effects.mTextureFilter = true;

    for (unsigned i = 0; i < 2048; ++i) {
        assert(AdmitText(core));
        sKeptTexts.emplace(std::to_string(i), GXKeptText{i % 2 ? &top : nullptr, core.mFramesShown});
    }
    assert(!AdmitText(core));
    core.mSerial += 4;
    core.mFramesShown += kKeptTextFrames + 1;
    assert(!AdmitText(core) && sKeptTexts.size() == 2048 && !gpu.releasedLabels);
    core.mBindGuard.NextFrame();
    assert(AdmitText(core) && sKeptTexts.empty() && gpu.releasedLabels == 1024);
}

void readbackFailure()
{
    GXSurfaceData top, level;
    unsigned char pixel[4] = {};
    level.mMipTop = &top;
    level.mMemory = pixel;
    level.mCPUValid = false;
    level.mGPUValid = top.mGlowKnown = true;
    assert(!level.ForCPUWrite() && level.mGPUValid && top.mGlowKnown && !top.mLevelsDirty);
    level.mCPUValid = true;
    assert(level.ForCPUWrite() && !level.mGPUValid && !top.mGlowKnown && top.mLevelsDirty);
    auto result = std::make_shared<std::atomic<int>>(0);
    auto pending = new GXMapResult(result);
    std::weak_ptr<std::atomic<int>> saved = result;
    result.reset();
    assert(!saved.expired());
    OnMap(WGPUMapAsyncStatus_Error, {}, pending, nullptr);
    assert(saved.expired());
}

void waterRetries()
{
    GXCore core;
    init(core);
    auto& r = sReflection;
    r.mView.dwWidth = 800;
    r.mView.dwHeight = 600;
    GXDeviceData d;
    effects.mTextureFilter = true;
    auto draw = [&] {
        bool water = ReflectionPicture();
        if (BindTexture(&d, nullptr, 256, water))
            ++gpu.draws;
    };
    draw();
    auto first = core.mPassGroup[1];
    assert(first && first->texture == &pictures[0] && gpu.draws == 1);
    d.mStageState[0][GXTSS_ADDRESS] = GXTADDRESS_CLAMP;
    const auto key = StageSampler(&d, nullptr);
    gpu.failLayout = core.mWaterLayout;
    draw();
    assert(!r.mWaterGroups[key] && gpu.draws == 1 && gpu.rejectsReleased == 1);
    assert(core.mPassGroup[1] == first && gpu.binds[1] == 1);
    gpu.failLayout = nullptr;
    core.mBindGuard.NextFrame();
    draw();
    auto second = core.mPassGroup[1];
    assert(gpu.draws == 2 && second != first && second == r.mWaterGroups[key]);
    assert(second->sampler == core.mSamplers[key] && second->texture == &pictures[0] && allocations == 2);
    r.mView.dwWidth += 2;
    draw();
    assert(gpu.draws == 3 && first->released && second->released);
    auto replacement = core.mPassGroup[1];
    assert(replacement->texture == &pictures[1] && allocations == 4);
    r.mView.dwHeight += 2;
    draw();
    assert(replacement->released && r.mFailed && !r.mPictureView);
    assert(gpu.draws == 4 && core.mPassGroup[1] == core.mSamplerGroups[key] && gpu.slots == 2);
}

void sceneRetries()
{
    GXCore core;
    init(core);
    GXSurfaceData owner, depth;
    owner.mView = &gpu.white;
    depth.mView = &gpu.fog;
    sScene = GXScene{};
    sScene.mOwner = &owner;
    sScene.mOwnerZ = &depth;
    gpu.failLayout = sScene.mCopyOutLayout;
    assert(!SceneGroups() && sScene.mCopyInGroup && !sScene.mCopyOutGroup);
    auto saved = sScene.mCopyInGroup;
    assert(!SceneGroups() && gpu.attempts == 2 && gpu.rejectsReleased == 1);
    core.mBindGuard.NextFrame();
    gpu.failLayout = sScene.mDarkenLayout[1];
    assert(SceneGroups() && sScene.mCopyInGroup == saved && sScene.mCopyOutGroup);
    assert(!sScene.mDarkenGroup && !sScene.mOcclusionGroup && !sScene.mLightenGroup);
    core.mBindGuard.NextFrame();
    gpu.failLayout = nullptr;
    assert(SceneGroups() && sScene.mDarkenGroup && sScene.mOcclusionGroup && sScene.mLightenGroup);
    auto retained = sScene.mLightenGroup;
    core.ReleaseGroup(sScene.mDarkenGroup);
    sScene.mDarkenGroup = nullptr;
    gpu.failLayout = sScene.mDarkenLayout[1];
    assert(SceneGroups() && !sScene.mDarkenGroup && retained == sScene.mLightenGroup);
    core.mBindGuard.NextFrame();
    gpu.failLayout = nullptr;
    assert(SceneGroups() && sScene.mDarkenGroup && sScene.mDarkenGroup->valid);
    gpu.failLayout = sScene.mSmoothLayout;
    Smooth(&owner);
    Smooth(&owner);
    assert(!gpu.copies && !gpu.draws && !sScene.mSmoothGroup);
    core.mBindGuard.NextFrame();
    gpu.failLayout = nullptr;
    Smooth(&owner);
    assert(gpu.copies == 1 && gpu.draws == 1 && sScene.mSmoothGroup);
    assert(gpu.rejectsReleased == 4 && gpu.scopes.empty());
    sScene = GXScene{};
}

// Same synthetic load as the unpatched comparison. These counts are
// controlled inputs, not a reconstruction of the player's GPU usage.
void singleKey()
{
    GXCore core;
    init(core);
    std::vector<GXSurfaceData> surfaces(2203);
    std::vector<WGPUTextureViewImpl> views(surfaces.size());
    const unsigned key = GXSamplerKey(GXTADDRESS_CLAMP, GXTFN_POINT, GXTFG_POINT, GXTFP_NONE);
    GXGroups pair;
    for (size_t i = 0; i < surfaces.size(); ++i) {
        surfaces[i].mView = &views[i];
        assert(core.ResolveGroups(&surfaces[i], key, pair) && pair.mTexture->valid);
    }
    unsigned attempts = gpu.attempts;
    for (unsigned i = 0; i < 102158; ++i) {
        assert(core.ResolveGroups(&surfaces[2048 + i % 155], key, pair));
        assert(pair.mTexture->valid && pair.mSampler->valid);
    }
    assert(gpu.slots == 1 && gpu.attempts == attempts && gpu.reports == 0);
    std::puts("2203 views, 1 sampler slot, 102158 repeat lookups, 0 invalid handles");
}

void descriptorPressure()
{
    GXCore core;
    init(core);
    std::vector<GXSurfaceData> surfaces(3000);
    std::vector<WGPUTextureViewImpl> views(surfaces.size());
    GXGroups pair;
    for (unsigned k = 0; k < 256; ++k) {
        const auto key = GXSamplerKey(k, k >> 2, k >> 4, k >> 6);
        assert(key == k);
        for (size_t i = 0; i < surfaces.size(); ++i) {
            auto& top = surfaces[i];
            top.mView = &views[i];
            assert(core.ResolveGroups(&top, key, pair));
            assert(pair.mTexture == top.mGroup && pair.mTexture->texture == top.mView);
            assert(pair.mSampler == core.mSamplerGroups[k] && pair.mSampler->sampler == core.mSamplers[k]);
        }
        assert(gpu.slots == k + 1 && gpu.groups.size() == surfaces.size() + gpu.slots);
        assert(gpu.samplers.size() == gpu.slots);
    }
    auto last = pair.mSampler;
    DrawWholeTarget(core.mPass, nullptr, last);
    const auto alias = GXSamplerKey(7, 3, 3, 3);
    assert(alias == 255 && core.ResolveGroups(&surfaces.back(), alias, pair));
    DrawWholeTarget(core.mPass, nullptr, pair.mSampler);
    assert(last == pair.mSampler && gpu.draws == 2 && gpu.slots == 256);
    assert(gpu.groups.size() == surfaces.size() + 256);
    GXSurfaceData mip, empty;
    mip.mMipTop = &surfaces.back();
    assert(core.ResolveGroups(&mip, 255, pair));
    assert(!mip.mGroup && pair.mTexture == mip.mMipTop->mGroup);
    assert(core.ResolveGroups(nullptr, 255, pair) && pair.mTexture == core.mWhiteGroup);
    assert(pair.mTexture->texture == &gpu.white);
    assert(core.ResolveGroups(&empty, 0, pair) && !empty.mGroup && pair.mTexture == core.mWhiteGroup);
    assert(gpu.slots == 256 && gpu.groups.size() == surfaces.size() + 257);
    GXGroups stale = pair;
    const auto attempts = gpu.attempts;
    assert(!core.ResolveGroups(&mip, 256, stale) && !stale.mTexture && !stale.mSampler);
    assert(!core.Sampler(~0ul) && gpu.attempts == attempts);
    WGPUBindGroupImpl parts{nullptr, nullptr, true, false};
    auto bind = [&](unsigned offset) {
        core.SetGroup(0, pair.mTexture, offset, true);
        core.SetGroup(1, pair.mSampler, 0, false);
        core.SetGroup(2, &parts, 0, false);
    };
    bind(256);
    bind(256);
    bind(512);
    assert(gpu.offset == 512 && gpu.binds[0] == 2 && gpu.binds[1] == 1 && gpu.binds[2] == 1);
    core.ForgetPassState();
    for (auto group : core.mPassGroup) assert(!group);
    bind(512);
    assert(gpu.binds[0] == 3 && gpu.binds[1] == 2 && gpu.binds[2] == 2);
    core.ReleaseGroup(&parts);
    assert(!core.mPassGroup[2] && core.mPassGroup[0] && core.mPassGroup[1]);
    core.ReleaseGroup(core.mWhiteGroup);
    for (auto& s : surfaces) core.ReleaseGroup(s.mGroup);
    for (auto group : core.mSamplerGroups) core.ReleaseGroup(group);
    for (auto sampler : core.mSamplers) wgpuSamplerRelease(sampler);
    for (auto group : core.mPassGroup) assert(!group);
    assert(gpu.slots == 0 && gpu.rejectsReleased == 0);
    std::puts("3000 textures x 256 keys, six keys at six descriptors, mip and white ownership, pass state passed");
}

void allocationFailure(Op op, Fault f)
{
    GXCore core;
    init(core);
    GXSurfaceData top;
    WGPUTextureViewImpl view;
    top.mView = &view;
    GXGroups pair;
    assert(core.ResolveGroups(nullptr, 0, pair));
    auto white = pair.mTexture;
    auto saved = pair.mSampler;
    gpu.target = op;
    gpu.fault = f;
    auto* surface = op == Op::Texture ? &top : nullptr;
    const unsigned key = op == Op::Texture ? 0 : 1;
    auto resolve = [&] { return core.ResolveGroups(surface, key, pair); };
    assert(!resolve() && !pair.mTexture && !pair.mSampler);
    assert(!top.mGroup && !core.mSamplerGroups[1]);
    assert(!core.mSamplers[1] || core.mSamplers[1]->valid);
    assert(gpu.scopes.empty());
    assert(gpu.deferred.size() == (f == Fault::Deferred ? 1u : 0u));
    assert(gpu.rejectsReleased == (f == Fault::Null ? 0u : 1u));
    unsigned attempts = gpu.attempts;
    for (unsigned i = 0; i < 128; ++i) {
        core.mEncoder = token<WGPUCommandEncoder>(7);
        core.Submit();
        assert(!resolve() && !pair.mTexture && !pair.mSampler);
        assert(core.ResolveGroups(nullptr, 0, pair));
        assert(pair.mTexture == white && pair.mSampler == saved);
        core.SetGroup(0, pair.mTexture, 256 * i, true);
        core.SetGroup(1, pair.mSampler, 0, false);
        assert(gpu.offset == 256 * i);
    }
    assert(gpu.attempts == attempts && gpu.submitted == 128 && gpu.buffersReleased == 128);
    // A sustained failure must back off even while the scene is still drawing cached resources.
    for (unsigned frame = 0; frame < 128; ++frame) {
        core.mBindGuard.NextFrame();
        assert(!resolve());
        unsigned after = gpu.attempts;
        assert(!resolve() && gpu.attempts == after);
    }
    assert(gpu.attempts > attempts && gpu.attempts - attempts <= 12);
    assert(gpu.reports == 1);
    gpu.completeDeferred();
    gpu.fault = Fault::None;
    bool recovered = false;
    for (unsigned i = 0; i < 64 && !recovered; ++i) {
        core.mBindGuard.NextFrame();
        recovered = resolve();
    }
    assert(recovered && pair.mTexture->valid && pair.mSampler->valid);
    assert(pair.mTexture->texture == (surface ? &view : &gpu.white));
    assert(pair.mSampler->sampler == core.mSamplers[key]);
    assert(gpu.scopes.empty() && gpu.deferred.empty());
    for (auto& s : gpu.samplers) assert(s.valid || s.released);
    for (auto& g : gpu.groups) assert(g.valid || g.released);
}

void badFinish(Fault f)
{
    GXCore core;
    init(core);
    gpu.target = Op::Finish;
    gpu.fault = f;
    core.mEncoder = token<WGPUCommandEncoder>(7);
    core.mVertexOffset = 1536;
    core.mVertexData.resize(core.mVertexOffset);
    for (unsigned i = 0; i < 2; ++i) {
        const unsigned start = (1 + i) * 512;
        core.mVertexData[start] = 31 + i;
        core.mVertexData[start + 256 + 18] = 41 + i;
        core.mGroundCopies.push_back({start, 256, 19, 2, 7 + i});
    }
    core.mIndexData.resize(core.mIndexOffset = 4);
    core.mUniformData.resize(core.mUniformOffset = 256);
    core.mPartRingData.resize(core.mPartRingOffset = 16);
    auto serial = core.mSerial;
    core.Submit();
    gpu.completeDeferred();
    assert(!core.mEncoder && !gpu.submitted && gpu.encodersReleased == 1);
    assert(core.mBadFinish && gpu.reports == 1);
    assert(gpu.buffersReleased == (f == Fault::Null ? 0u : 1u));
    assert(!core.mVertexOffset && !core.mIndexOffset && !core.mUniformOffset && !core.mPartRingOffset);
    assert(core.mSerial == serial + 1 && core.mGroundCopies.empty() && gpu.replayed == 2);
    gpu.fault = Fault::None;
    core.mEncoder = token<WGPUCommandEncoder>(8);
    core.mVertexOffset = 1536;
    core.mGroundCopies.push_back({512, 256, 19, 2, 7});
    core.Submit();
    assert(gpu.submitted == 1 && gpu.encodersReleased == 2 && gpu.buffersReleased == gpu.commands.size());
    assert(gpu.replayed == 2 && core.mGroundCopies.empty() && gpu.scopes.empty());
    assert(!core.mBadFinish && gpu.reports == 1);
}
}

int main()
{
    singleKey();
    descriptorPressure();
    cacheAndDrawRoutes();
    readbackFailure();
    waterRetries();
    sceneRetries();
    std::puts("Shared device and blit bindings, 2048-label limit, scene and smoothing retries passed");
    for (auto fault : {Fault::Null, Fault::Validation, Fault::OOM, Fault::Unavailable, Fault::Deferred}) {
        for (auto op : {Op::Texture, Op::Sampler, Op::SamplerGroup}) allocationFailure(op, fault);
        badFinish(fault);
    }
    std::puts("Sampler, texture, sampler-group and finish faults passed, including delayed callbacks and visibility replay");
}
