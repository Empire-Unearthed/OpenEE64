// Run in its own process. No window, game assets or network session.
#include "native.inc"
#include <atomic>
#include <cassert>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <thread>

#ifdef NDEBUG
#error GX tests require assertions
#endif

static WGPUTexture texture(GXCore& c, unsigned width, WGPUTextureUsage flags)
{
    WGPUTextureDescriptor d = {};
    d.dimension = WGPUTextureDimension_2D;
    d.format = WGPUTextureFormat_RGBA8Unorm;
    d.size = {width, 1, 1};
    d.usage = flags;
    d.mipLevelCount = d.sampleCount = 1;
    return wgpuDeviceCreateTexture(c.mDevice, &d);
}

static WGPURenderPipeline pipeline(GXCore& c, WGPUShaderModule shader, bool parts, bool shadow = false, bool water = false, bool mirror = false)
{
    WGPURenderPipelineDescriptor d = {};
    d.layout = water ? c.mWaterPipelineLayout : parts ? c.mPartPipelineLayout : c.mPipelineLayout;
    d.vertex.module = shader;
    d.vertex.entryPoint = View(water ? "vertex_water" : parts ? "vertex_part" : "vertex_main");
    d.primitive.topology = WGPUPrimitiveTopology_TriangleList;
    d.multisample.count = 1;
    d.multisample.mask = 0xffffffff;
    WGPUFragmentState fs = {};
    fs.module = shader;
    fs.entryPoint = View(water ? "fragment_water" : mirror ? "fragment_reflection" : "fragment_main");
    d.fragment = &fs;
    WGPUColorTargetState target = {};
    WGPUDepthStencilState z = {};
    WGPUVertexAttribute attrs[4] = {};
    WGPUVertexBufferLayout vertices = {};
    if (!shadow) {
        target.format = WGPUTextureFormat_RGBA8Unorm;
        target.writeMask = WGPUColorWriteMask_All;
        fs.targetCount = 1;
        fs.targets = &target;
    } else {
        z.format = WGPUTextureFormat_Depth32Float;
        z.depthWriteEnabled = WGPUOptionalBool_True;
        z.depthCompare = WGPUCompareFunction_Less;
        z.stencilFront.compare = z.stencilBack.compare = WGPUCompareFunction_Always;
        z.stencilFront.failOp = z.stencilBack.failOp = WGPUStencilOperation_Keep;
        z.stencilFront.depthFailOp = z.stencilBack.depthFailOp = WGPUStencilOperation_Keep;
        z.stencilFront.passOp = z.stencilBack.passOp = WGPUStencilOperation_Keep;
        d.depthStencil = &z;
        if (!parts) {
            attrs[0].format = WGPUVertexFormat_Float32x3;
            attrs[1].format = WGPUVertexFormat_Float32x2;
            attrs[1].shaderLocation = 1;
            attrs[1].offset = 28;
            vertices.attributes = attrs;
            vertices.attributeCount = 2;
            vertices.arrayStride = 36;
            vertices.stepMode = WGPUVertexStepMode_Vertex;
            d.vertex.bufferCount = 1;
            d.vertex.buffers = &vertices;
        }
    }
    if (water || (mirror && !parts)) {
        attrs[0].format = attrs[1].format = WGPUVertexFormat_Float32x3;
        attrs[2].format = WGPUVertexFormat_Unorm8x4;
        attrs[3].format = WGPUVertexFormat_Float32x2;
        attrs[1].offset = 12;
        attrs[2].offset = 24;
        attrs[3].offset = 28;
        for (unsigned i = 0; i < 4; ++i) attrs[i].shaderLocation = i;
        vertices.attributes = attrs;
        vertices.attributeCount = 4;
        vertices.arrayStride = 36;
        vertices.stepMode = WGPUVertexStepMode_Vertex;
        d.vertex.bufferCount = 1;
        d.vertex.buffers = &vertices;
    }
    auto result = wgpuDeviceCreateRenderPipeline(c.mDevice, &d);
    assert(result && !reported);
    return result;
}

static WGPURenderPassEncoder beginPass(WGPUCommandEncoder encoder, WGPUTextureView output)
{
    WGPURenderPassColorAttachment a = {};
    a.view = output;
    a.loadOp = WGPULoadOp_Clear;
    a.storeOp = WGPUStoreOp_Store;
    a.depthSlice = WGPU_DEPTH_SLICE_UNDEFINED;
    WGPURenderPassDescriptor pass = {};
    pass.colorAttachmentCount = 1;
    pass.colorAttachments = &a;
    return wgpuCommandEncoderBeginRenderPass(encoder, &pass);
}

// Check the actual pinned native callback timing. Never submit the bad buffer,
// even if the production Finish guard regresses.
static void expectValidation(GXCore& c)
{
    static std::atomic<int> result;
    result.store(0);
    WGPUPopErrorScopeCallbackInfo info = {};
    info.mode = WGPUCallbackMode_AllowSpontaneous;
    info.callback = [](WGPUPopErrorScopeStatus status, WGPUErrorType type, WGPUStringView, void*, void*) {
        result.store(status == WGPUPopErrorScopeStatus_Success ? int(type) : -1);
    };
    wgpuDevicePopErrorScope(c.mDevice, info);
    assert(result.load() == WGPUErrorType_Validation);
}

static void rejectInvalid(GXCore& c, WGPURenderPipeline blit, WGPUTextureView output, const GXGroups& good)
{
    WGPUBindGroupDescriptor missing = {};
    missing.layout = c.mLayout;
    assert(!c.CreateGroupChecked(missing));
    wgpuDevicePushErrorScope(c.mDevice, WGPUErrorFilter_Validation);
    auto bad = wgpuDeviceCreateBindGroup(c.mDevice, &missing);
    expectValidation(c);
    assert(bad);  // non-null error object, exactly the case a null check misses
    auto enc = wgpuDeviceCreateCommandEncoder(c.mDevice, nullptr);
    auto pass = beginPass(enc, output);
    wgpuDevicePushErrorScope(c.mDevice, WGPUErrorFilter_Validation);
    wgpuRenderPassEncoderSetPipeline(pass, blit);
    uint32_t offset = 0;
    wgpuRenderPassEncoderSetBindGroup(pass, 0, bad, 1, &offset);
    wgpuRenderPassEncoderSetBindGroup(pass, 1, good.mSampler, 0, nullptr);
    wgpuRenderPassEncoderDraw(pass, 6, 1, 0, 0);
    wgpuRenderPassEncoderEnd(pass);
    wgpuRenderPassEncoderRelease(pass);
    expectValidation(c);
    assert(!c.FinishChecked(enc));
    wgpuCommandEncoderRelease(enc);
    wgpuBindGroupRelease(bad);
    assert(!reported);
    puts("Rejected malformed group and invalid encoder before submission.");
}

static void verifyPixels(GXCore& c, WGPUTexture output)
{
    WGPUBufferDescriptor buffer = {};
    buffer.size = 256;
    buffer.usage = WGPUBufferUsage_MapRead | WGPUBufferUsage_CopyDst;
    auto read = wgpuDeviceCreateBuffer(c.mDevice, &buffer);
    auto enc = wgpuDeviceCreateCommandEncoder(c.mDevice, nullptr);
    WGPUTexelCopyTextureInfo from = {};
    from.texture = output;
    from.aspect = WGPUTextureAspect_All;
    WGPUTexelCopyBufferInfo to = {};
    to.buffer = read;
    to.layout.bytesPerRow = 256;
    to.layout.rowsPerImage = 1;
    WGPUExtent3D size = {4, 1, 1};
    wgpuCommandEncoderCopyTextureToBuffer(enc, &from, &to, &size);
    auto commands = c.FinishChecked(enc);
    assert(commands && !reported);
    wgpuQueueSubmit(c.mQueue, 1, &commands);
    wgpuCommandBufferRelease(commands);
    wgpuCommandEncoderRelease(enc);
    static std::atomic<int> done;
    WGPUBufferMapCallbackInfo cb = {};
    cb.mode = WGPUCallbackMode_AllowProcessEvents;
    cb.callback = [](WGPUMapAsyncStatus status, WGPUStringView, void*, void*) {
        done.store(status == WGPUMapAsyncStatus_Success ? 1 : -1);
    };
    wgpuBufferMapAsync(read, WGPUMapMode_Read, 0, 256, cb);
    auto end = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    while (!done.load() && std::chrono::steady_clock::now() < end) {
        wgpuDevicePoll(c.mDevice, 0, nullptr);
        wgpuInstanceProcessEvents(c.mInstance);
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    assert(done.load() == 1 && !reported);
    auto p = static_cast<const unsigned char*>(wgpuBufferGetConstMappedRange(read, 0, 256));
    assert(p);
    // Red, 75% red + 25% blue, blue from a different uniform offset, green from a part.
    const int expected[16] = {255,0,0,255, 191,0,64,255, 0,0,255,255, 0,255,0,255};
    for (int i = 0; i < 16; ++i) {
        if (std::abs(int(p[i]) - expected[i]) > 1)
            std::fprintf(stderr, "channel %d got %d expected %d\n", i, int(p[i]), expected[i]);
        assert(std::abs(int(p[i]) - expected[i]) <= 1);
    }
    wgpuBufferUnmap(read);
    wgpuBufferRelease(read);
}

static void draw(GXCore& c, WGPURenderPipeline blit, WGPURenderPipeline parts,
                 WGPUTextureView output, const GXGroups& point, const GXGroups& linear)
{
    // Reuse group 0 with two samplers, then change the uniform offset and render
    // an instance using the fixed-function shader's additional storage group.
    const float blitA[] = {-1, -1, 1, 1, .375f, .5f, .375f, .5f};
    const float blitB[] = {-1, -1, 1, 1, .625f, .5f, .625f, .5f};
    float transform[32] = {};
    GXPartInstance part = {};
    for (int i = 0; i < 16; i += 5)
        transform[i] = transform[16 + i] = part.mWorld[i] = 1;
    struct Vertex { float position[3], normal[3]; uint32_t color; float uv[2]; };
    static_assert(sizeof(Vertex) == 36, "GX part vertex layout");
    const Vertex triangle[3] = {
        {{-1,-1,.5f}, {0,0,1}, 0xff00ff00, {}},
        {{ 3,-1,.5f}, {0,0,1}, 0xff00ff00, {}},
        {{-1, 3,.5f}, {0,0,1}, 0xff00ff00, {}},
    };
    wgpuQueueWriteBuffer(c.mQueue, c.mUniformRing, 0, blitA, sizeof(blitA));
    wgpuQueueWriteBuffer(c.mQueue, c.mUniformRing, 256, blitB, sizeof(blitB));
    wgpuQueueWriteBuffer(c.mQueue, c.mUniformRing, 512, transform, sizeof(transform));
    wgpuQueueWriteBuffer(c.mQueue, c.mPartVertices, 0, triangle, sizeof(triangle));
    wgpuQueueWriteBuffer(c.mQueue, c.mPartRing, 0, &part, sizeof(part));
    c.mEncoder = wgpuDeviceCreateCommandEncoder(c.mDevice, nullptr);
    c.mPass = beginPass(c.mEncoder, output);
    wgpuRenderPassEncoderSetPipeline(c.mPass, blit);
    for (unsigned i = 0; i < 3; ++i) {
        auto& g = i == 1 ? linear : point;
        wgpuRenderPassEncoderSetScissorRect(c.mPass, i, 0, 1, 1);
        c.SetGroup(0, g.mTexture, i == 2 ? 256 : 0, true);
        c.SetGroup(1, g.mSampler, 0, false);
        wgpuRenderPassEncoderDraw(c.mPass, 6, 1, 0, 0);
    }
    wgpuRenderPassEncoderSetPipeline(c.mPass, parts);
    wgpuRenderPassEncoderSetScissorRect(c.mPass, 3, 0, 1, 1);
    c.SetGroup(0, point.mTexture, 512, true);
    c.SetGroup(1, point.mSampler, 0, false);
    c.SetGroup(2, c.mPartGroup, 0, false);
    wgpuRenderPassEncoderDraw(c.mPass, 3, 1, 0, 0);
    assert(!reported);
    auto serial = c.mSerial;
    c.Submit();
    assert(!reported && !c.mPass && !c.mEncoder && c.mSerial == serial + 1);
    for (auto g : c.mPassGroup)
        assert(!g);
}

// Compare the single-key stress case with the original GX path. Distinct
// views deliberately share one image so texture storage is held constant.
static void manyViews(GXCore& c, unsigned key)
{
    WGPUGlobalReport before = {}, after = {};
    wgpuGenerateReport(c.mInstance, &before);
    std::vector<GXSurfaceData> views(2203);
    WGPUBindGroup shared = nullptr;
    for (auto& surface : views) {
        surface.mView = wgpuTextureCreateView(c.mWhite, nullptr);
        GXGroups g;
        assert(surface.mView && c.ResolveGroups(&surface, key, g));
        assert(g.mTexture && g.mTexture == surface.mGroup && g.mSampler);
        if (!shared) shared = g.mSampler;
        assert(shared == g.mSampler);
    }
    wgpuGenerateReport(c.mInstance, &after);
    assert(after.hub.bindGroups.numKeptFromUser == before.hub.bindGroups.numKeptFromUser + views.size() + 1);
    assert(after.hub.samplers.numKeptFromUser == before.hub.samplers.numKeptFromUser + 1);
    for (auto& surface : views) {
        c.ReleaseGroup(surface.mGroup);
        wgpuTextureViewRelease(surface.mView);
    }
    wgpuGenerateReport(c.mInstance, &after);
    assert(!reported && after.hub.bindGroups.numKeptFromUser == before.hub.bindGroups.numKeptFromUser + 1);
    puts("Metal: 2203 views shared one sampler group, all per-view groups released.");
}

int main(int argc, char** argv)
{
    assert(argc == 1 || (argc == 2 && !std::strcmp(argv[1], "--invalid")));
    GXCore& c = GXGetCore();
    PrepareCore(c);
    assert(c.mDevice && c.mQueue && c.mPartGroup && !reported);
    GXSurfaceData source;
    source.mWidth = 2;
    source.mHeight = 1;
    source.mTexture = texture(c, 2, WGPUTextureUsage_TextureBinding | WGPUTextureUsage_CopyDst);
    source.mView = wgpuTextureCreateView(source.mTexture, nullptr);
    const unsigned char texels[] = {255, 0, 0, 255, 0, 0, 255, 255};
    WGPUTexelCopyTextureInfo dest = {};
    dest.texture = source.mTexture;
    dest.aspect = WGPUTextureAspect_All;
    WGPUTexelCopyBufferLayout data = {};
    data.bytesPerRow = 8;
    data.rowsPerImage = 1;
    WGPUExtent3D size = {2, 1, 1};
    wgpuQueueWriteTexture(c.mQueue, &dest, texels, sizeof(texels), &data, &size);
    auto output = texture(c, 4, WGPUTextureUsage_RenderAttachment | WGPUTextureUsage_CopySrc);
    auto view = wgpuTextureCreateView(output, nullptr);
    const auto nearest = GXSamplerKey(GXTADDRESS_CLAMP, GXTFN_POINT, GXTFG_POINT, GXTFP_NONE);
    const auto smooth = GXSamplerKey(GXTADDRESS_CLAMP, GXTFN_LINEAR, GXTFG_LINEAR, GXTFP_NONE);
    if (argc == 1) manyViews(c, nearest);
    GXGroups point, linear;
    assert(c.ResolveGroups(&source, nearest, point));
    assert(c.ResolveGroups(&source, smooth, linear));
    assert(point.mTexture == linear.mTexture && point.mSampler != linear.mSampler);
    auto blit = pipeline(c, c.mBlitShader, false);
    auto parts = pipeline(c, c.mShader[0], true);
    wgpuRenderPipelineRelease(pipeline(c, c.mShader[0], false, false, true));
    for (bool instanced : {false, true})
        wgpuRenderPipelineRelease(pipeline(c, c.mShader[0], instanced, false, false, true));
    auto caster = GXCreateShader(kCasterShader);
    for (bool instanced : {false, true})
        wgpuRenderPipelineRelease(pipeline(c, caster, instanced, true));
    wgpuShaderModuleRelease(caster);
    if (argc == 2) {
        rejectInvalid(c, blit, view, point);
        GXGroups cached;
        assert(c.ResolveGroups(&source, nearest, cached));
        assert(cached.mTexture == point.mTexture && cached.mSampler == point.mSampler);
        assert(!c.ResolveGroups(nullptr, nearest, cached));
        assert(!cached.mTexture && !cached.mSampler);
    }
    draw(c, blit, parts, view, point, linear);
    verifyPixels(c, output);
    if (argc == 2) {
        // Submissions inside the same frame cannot reopen the retry gate.
        GXGroups white;
        assert(!c.ResolveGroups(nullptr, nearest, white));
        c.mBindGuard.NextFrame();
        assert(c.ResolveGroups(nullptr, nearest, white));
        assert(white.mSampler == point.mSampler && white.mTexture && white.mTexture != point.mTexture);
        puts("Cached draws survived, new texture recovered on the next frame.");
    }
    wgpuRenderPipelineRelease(parts);
    wgpuRenderPipelineRelease(blit);
    wgpuTextureViewRelease(view);
    wgpuTextureRelease(output);
    c.ReleaseGroup(source.mGroup);
    wgpuTextureViewRelease(source.mView);
    wgpuTextureRelease(source.mTexture);
    assert(!reported);
    puts("Offscreen blit, sampler switch, offset, water, reflection, parts and caster layouts passed. Four pixels verified.");
}
