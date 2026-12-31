"""Exercise production GX bindings in isolation, optionally on a windowless Metal device."""
import argparse
import os
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
GX = ROOT / 'src/Low-Level Engine/Graphics Engine/DX7 Display Plug-ins/GX'


def between(text, start, end):
    a = text.index(start)
    return text[a:text.index(end, a)]


def method(text, start):
    return between(text, start, '\n}') + '\n}\n'


def generate(out):
    core, device, effects = [(GX / f).read_text() for f in ('GX.cpp', 'GXDevice.cpp', 'GXEffects.cpp')]
    common = between(core, '// Pinned wgpu-native', 'unsigned long GXCore::Ring(')
    for name in ['ForgetPassState', 'SetGroup', 'ReleaseGroup']:
        common += method(core, 'void GXCore::' + name + '(')

    synthetic = common + method(core, 'static bool BlitGroups(')
    for start in ('static unsigned long StageSampler(', 'static WGPUBindGroup WaterGroup(unsigned long inKey)',
                  'static void ReleaseWaterGroups()', 'static void ReleasePicture()', 'static bool ReflectionPicture()',
                  'static bool BindTexture('):
        synthetic += method(device, start)
    synthetic += method(core, 'bool GXSurfaceData::ForCPUWrite()')
    synthetic += between(core, 'using GXMapResult =', 'void GXSurfaceData::Download()')
    synthetic += between(core, 'struct GXKeptText {', 'static void ReleaseText(')
    synthetic += method(core, 'static bool AdmitText(')
    for start in ['static WGPUBindGroupEntry TextureBinding(', 'static WGPUBindGroup CreateGroup(',
                  'static WGPUBindGroup DarkenGroup(', 'static bool SceneGroups()', 'static void Smooth(']:
        synthetic += method(effects, start)
    (out / 'synthetic.inc').write_text(synthetic)
    native = r"""
#include "GXInternal.h"
#include <cstdio>
#include <cassert>
#include <cstring>
#include <string>
static int reported = 0;
static void OnError(WGPUDevice const*, WGPUErrorType type, WGPUStringView msg, void*, void*) {
    ++reported;
    fprintf(stderr, "Uncaught %d %.*s\n", int(type), msg.data ? int(msg.length) : 0, msg.data ? msg.data : "");
}
static void PlatSleep(int n) { std::this_thread::sleep_for(std::chrono::milliseconds(n)); }
void GXLog(const char*, ...) {}
void ESReportMessage(const char*, ...) {}
void GXFlushParts() {}
"""
    native += between(core, 'static void OnAdapter(', 'extern const char* const kGXFixedFunctionShader')
    native += between(core, 'static const char* const kBlitShader =', 'static WGPUBuffer CreateBuffer(')
    native += method(core, 'static WGPUBuffer CreateBuffer(')
    native += method(core, 'static void RequestDevice(')
    native += method(core, 'void GXCore::EndPass(')
    native += between(device, 'extern const char* const kGXFixedFunctionShader =', ')WGSL";') + ')WGSL";\n'
    native += between(effects, 'static const char* const kCasterShader =', ')WGSL";') + ')WGSL";\n'
    native += common
    native += r"""
static void PrepareCore(GXCore& c) {
    WGPUInstanceExtras extras = {};
    extras.chain.sType = (WGPUSType)WGPUSType_InstanceExtras;
    extras.backends = WGPUInstanceBackend_Metal;
    WGPUInstanceDescriptor desc = {};
    desc.nextInChain = &extras.chain;
    c.mInstance = wgpuCreateInstance(&desc);
    assert(c.mInstance);
    WGPURequestAdapterOptions opts = {};
    opts.featureLevel = WGPUFeatureLevel_Core;
    WGPURequestAdapterCallbackInfo cb = {};
    int done = 0;
    cb.mode = WGPUCallbackMode_AllowProcessEvents;
    cb.callback = OnAdapter;
    cb.userdata1 = &c;
    cb.userdata2 = &done;
    wgpuInstanceRequestAdapter(c.mInstance, &opts, cb);
    for (int i = 0; !done && i < 2000; ++i) {
        wgpuInstanceProcessEvents(c.mInstance);
        PlatSleep(1);
    }
    assert(c.mAdapter);
    RequestDevice(&c);
    assert(c.mDevice);
    c.mQueue = wgpuDeviceGetQueue(c.mDevice);
"""
    setup = between(core, '    this->mVertexRing = CreateBuffer(', '    this->mFailed = false;')
    for size in ['VertexRing', 'IndexRing', 'UniformRing', 'PartVertex', 'PartIndex', 'PartRing']:
        setup = setup.replace('k' + size + 'Size', '65536u')
    native += setup.replace('this->', 'c.').replace('= CreateGroupChecked(', '= c.CreateGroupChecked(').replace(
        'return false;', 'std::abort();')
    (out / 'native.inc').write_text(native + '\n}\n')


def check_routes(core, device, effects):
    # Keep the call-site guards in front of their side effects. The compiled
    # fixtures additionally exercise resolution, state, failure and retry.
    def ordered(body, *events):
        pos = -1
        for event in events:
            pos = body.index(event, pos + 1)

    start = method(core, 'bool GXCore::Start()')
    ordered(start, 'if (this->mFailed)', 'if (this->mDevice)', 'this->mFailed = true',
            'thePipelineLayout.bindGroupLayoutCount = 2', 'layouts[2] = this->mPartLayout',
            'thePipelineLayout.bindGroupLayoutCount = 3', 'CreateGroupChecked(thePartGroupDescriptor)',
            'if (!this->mPartGroup)', 'return false;', 'this->mFailed = false;')
    present = method(core, 'void GXSurfaceData::Present(')
    ordered(present, 'mBindGuard.NextFrame()', 'PlatWindowGetPictureArea', '!inSource->Top()->mView',
            '!BlitGroups(inSource, theLinear, picture)', 'return;', 'wgpuSurfaceGetCurrentTexture',
            'PointerOverlaySurface()', '!BlitGroups(thePointer, false, pointer)', 'thePointer = NULL;',
            'BlitUniform(', 'wgpuCommandEncoderBeginRenderPass', 'picture, theOffset',
            'if (thePointer)', 'pointer, thePointerOffset', 'wgpuSurfacePresent')
    assert 'NextFrame()' not in method(core, 'void GXCore::Submit(')
    ordered(method(core, 'void GXBlit('), '!BlitGroups(', 'return;', 'ForGPUWrite()', 'DrawBlit(')
    ordered(start, 'theWaterEntries[2] = samplerEntry', 'theWaterEntries[0].binding = 2',
            'theWaterEntries[1].binding = 3', 'theWaterLayout.entryCount = 3',
            'thePipelineLayout.bindGroupLayoutCount = 2', 'mWaterPipelineLayout')
    ordered(device, '@group(1) @binding(0) var smp', '@group(2) @binding(0) var<storage, read> partVertices',
            '@group(2) @binding(1) var<storage, read> parts', '@group(1) @binding(2) var reflection:',
            '@group(1) @binding(3) var reflectionSampler:')
    ordered(device, 'theDraw.mSamplerKey = StageSampler(', 'GXDrawReflection();',
            'r.mPictured == ReflectionFrame() && r.mPictureView')
    ordered(method(device, 'void GXDrawReflection()'), '!ReflectionPicture()', 'return;',
            '!theCore.ResolveGroups(m.mTexture, m.mSamplerKey, groups)', 'continue;', 'theCore.BeginOwnPass(',
            'r.mPictured = ReflectionFrame()', 'SetGroup(0, groups.mTexture, theUniform, true)',
            'SetGroup(1, groups.mSampler, 0, false)', 'if (m.mParts)', 'SetGroup(2, theCore.mPartGroup',
            'wgpuRenderPassEncoderDrawIndexed(', 'continue;', 'wgpuRenderPassEncoderDrawIndexed(',
            'wgpuRenderPassEncoderDraw(')
    ordered(device, 'if (!BindTexture(d, theTexture, theUniform, theWater))', 'return GX_OK;', 'DrawStats(')
    ordered(device, 'theCore.SetGroup(2, theCore.mPartGroup', 'if (!BindTexture(',
            'i = theEnd;', 'continue;', 'wgpuRenderPassEncoderDrawIndexed(')
    ordered(method(device, 'GXRESULT GXDevice::SetGroundVisibility('), 'theCore.Submit();',
            'wgpuQueueWriteTexture', 'theCore.EndPass();', 'theCore.Ring(', 'mGroundCopies.push_back')
    ordered(method(effects, 'static bool DrawCasters('), 'if (!theCore.ResolveGroups(',
            'continue;', 'SetBindGroup(thePass, 1,', 'SetBindGroup(thePass, 2,',
            'if (!theCore.ResolveGroups(', 'i = theEnd;', 'continue;', 'SetBindGroup(thePass, 1,',
            'wgpuRenderPassEncoderDrawIndexed(', 'EndPass(thePass)')
    ordered(method(effects, 'static void Smooth('), 'if (!s.mCopy)', 'if (!s.mSmoothGroup)',
            'CreateGroup(', 'if (!s.mSmoothGroup)', 'return;', 'wgpuCommandEncoderCopyTextureToTexture')
    ordered(method(effects, 'static void Darken('), 'Release(s.mDarkenGroup)', 'ShadowMaps(',
            'SceneGroups()', 'if (!s.mDarkenGroup)', 'return;', 'sEffects.mAmbientOcclusion && s.mOcclusionGroup')
    ordered(method(core, 'GXRESULT GXSurface::DrawText('), '!AdmitText(', 'theKey.clear()', 'if (!theAny)',
            'if (!theKey.empty()', 'new GXSurfaceData', 'GXBlit(theTarget, theShow, theText, &theSource,', 'ReleaseText(theText)')
    ordered(method(core, 'void GXSurfaceData::Download()'), 'FinishChecked(', 'if (!theCommands)',
            'wgpuBufferRelease(', 'return;', 'wgpuQueueSubmit(', 'new GXMapResult(',
            'if (theDone->load() > 0)', 'if (!theData)', 'return;', 'this->mCPUValid = true')
    ordered(method(core, 'GXRESULT GXSurface::Lock('), 'ForCPURead()', 'if (!theData->mCPUValid)',
            'return GXERR_GENERIC;', 'mLocked = true')
    ordered(method(core, 'GXRESULT GXSurface::SetColorKey('), '!this->mData->ForCPUWrite()',
            'return GXERR_GENERIC;', 'mHasKey = true')
    ordered(method(core, 'extern "C" long GXTestReadFrame('), 'ForCPURead()', '!theData->mCPUValid', 'return 1;')
    assert (core + device + effects).count('wgpuDeviceCreateBindGroup(') == 1
    assert (core + device + effects).count('wgpuCommandEncoderFinish(') == 1


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--wgpu', type=Path, default=ROOT / 'toolchain/wgpu/macos-aarch64')
    parser.add_argument('--native', action='store_true', help='Also run offscreen Metal checks')
    parser.add_argument('--sanitize', action='store_true')
    args = parser.parse_args()
    with tempfile.TemporaryDirectory() as temp:
        out = Path(temp)
        generate(out)
        check_routes(*[(GX / f).read_text() for f in ('GX.cpp', 'GXDevice.cpp', 'GXEffects.cpp')])
        opts = [os.environ.get('CXX', 'c++'), '-std=c++17', '-Wall', '-Wextra', '-Werror']
        for directory in (ROOT / 'include/compat', ROOT / 'include', GX, out, args.wgpu / 'include'):
            opts.extend(['-I', str(directory)])
        synth = out / 'mock'
        san = ['-fsanitize=address,undefined', '-fno-sanitize-recover=all'] if args.sanitize else []
        subprocess.run(opts + san + [ROOT / 'tests/gx_bind_test.cpp', '-o', synth], check=True)
        subprocess.run([synth], check=True, timeout=30)
        if args.native:
            exe = out / 'native'
            subprocess.run(opts + [ROOT / 'tests/gx_bind_native.cpp', args.wgpu / 'lib/libwgpu_native.a',
                                   '-framework', 'Metal', '-framework', 'QuartzCore', '-framework', 'Foundation',
                                   '-o', exe], check=True)
            for extra in ([], ['--invalid']):
                subprocess.run([exe, *extra], check=True, timeout=30)


if __name__ == '__main__':
    main()
