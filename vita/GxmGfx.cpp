#include "graphics/GfxInterface.hpp"
#include "Supervisor.hpp"
#include "GxmRenderer.hpp"
#include "RenderConversions.hpp"
#include "Platform.hpp"
#include "CoreRuntime.hpp"
#include "FrameWorker.hpp"
#include <atomic>
#include <psp2/io/stat.h>
#include <psp2/kernel/processmgr.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <vector>

namespace {
using touhou::vita::Device;
using touhou::vita::DrawState;
using touhou::vita::Vertex;
constexpr unsigned gameWidth=640,gameHeight=480;
struct Texture {
    vita2d_texture* handle=nullptr;
    unsigned width=0,height=0;
};
class GxmGfx final:public GfxInterface {
    Device device;
    vita2d_texture* framebuffer=nullptr;
    std::vector<Texture> textures{1};
    std::vector<Vertex> vertices;
    std::vector<u8> conversion,readback;
    ZunMatrix model,view,projection,textureMatrix;
    const u8* pointers[3]{};
    size_t strides[3]{};
    int viewport[4]{0,0,640,480}; // GfxInterface uses OpenGL bottom-left origin.
    float minDepth=0,maxDepth=1,clearDepth=1;
    float clearColor[4]{0,0,0,1};
    float fogNear=0,fogFar=1e9f;
    u32 fogColor=0,textureFactor=0xffffffff,boundTexture=0;
    ColorOp colorOp=COLOR_OP_MODULATE;
    BlendMode blendMode=BLEND_INV_SRC_ALPHA;
    DepthFunc depthFunc=DEPTH_FUNC_LEQUAL;
    bool failed=false,texEnabled=false,diffuseEnabled=false;
    bool blendEnabled=true,depthEnabled=false,depthWrite=true;
    // Set once the stage (3D background and spell-card backdrop) is complete, until the frame
    // ends: player, enemies, bullets and effects follow. Their textured draws write no depth.
    // The original alpha-tests (alpha < 4 never reaches the depth buffer); without an alpha
    // test here a sprite's transparent texels wrote depth over its whole quad, and the
    // effects drawn after it at a slightly greater depth were cut out as dark rectangles
    // (the boss: PC reference without alpha test shows the same, stage 3 up to 765 px). With
    // no sprite depth writes the PC reference differs from the original by at most 376 px a
    // frame (effects that the boss's opaque texels would hide are drawn), and the 3D
    // backgrounds keep their depth (all textured depth writes off breaks stage 4's shelves).
    bool spritePhase=false;
    bool noVertexBuffer=false,noFog=false,aspectFit=false;
    bool firstPresentAttempted=false;
    unsigned presentedFrames=0;
    // A presented frame that took over 25 ms (or waited 8 ms for the GPU) is logged with what
    // the frame did: GPU waits and their time, draws, uploads.
    Device::Statistics lastFrameStatistics{};
    unsigned long long lastPresentUs=0;
    void noteSlowFrame(unsigned long long presentStartUs) {
        const unsigned long long now=sceKernelGetProcessTimeWide();
        const auto statistics=device.statistics();
        if(lastPresentUs) {
            const unsigned long long frameUs=now-lastPresentUs;
            const unsigned long long waitUs=statistics.waitUs-lastFrameStatistics.waitUs;
            if(frameUs>25000 || waitUs>8000)
                th06_vita_log("GXM slow frame=%u ms=%.1f draw_cpu_ms=%.1f (convert=%.1f fog_prep=%.1f device_draw=%.1f copy=%.1f vertices=%llu) present_ms=%.1f wait_ms=%.1f waits=%llu timeouts=%llu draws=%llu upload_kb=%llu replaced=%llu",
                    presentedFrames,frameUs/1000.0,drawUsThisFrame/1000.0,frameConvertUs/1000.0,frameFogPrepUs/1000.0,
                    (statistics.drawUs-lastFrameStatistics.drawUs)/1000.0,(statistics.copyUs-lastFrameStatistics.copyUs)/1000.0,
                    frameVertices,(now-presentStartUs)/1000.0,waitUs/1000.0,
                    static_cast<unsigned long long>(statistics.gpuWaits-lastFrameStatistics.gpuWaits),
                    static_cast<unsigned long long>(statistics.fenceTimeouts-lastFrameStatistics.fenceTimeouts),
                    static_cast<unsigned long long>(statistics.draws-lastFrameStatistics.draws),
                    static_cast<unsigned long long>((statistics.uploadBytes-lastFrameStatistics.uploadBytes)/1024),
                    static_cast<unsigned long long>(statistics.replacedUploads-lastFrameStatistics.replacedUploads));
        }
        lastFrameStatistics=statistics;lastPresentUs=now;
        drawUsWindow+=drawUsThisFrame;drawUsWorst=std::max(drawUsWorst,drawUsThisFrame);drawUsThisFrame=0;
        frameConvertUs=frameFogPrepUs=frameVertices=0;
    }
public:
    static GxmGfx* active;
private:

    bool check(bool ok) {
        if(!ok && !failed) {
            failed=true;
            std::fprintf(stderr,"[TH06 Vita GXM] %s\n",device.error());
            th06_vita_log("GXM ERROR: %s",device.error());
        }
        return ok;
    }
    bool gameTarget() {
        if(failed || !check(device.target(framebuffer)))return false;
        device.viewport(viewport[0],gameHeight-(viewport[1]+viewport[3]),
                        viewport[2],viewport[3],minDepth,maxDepth);
        return true;
    }
public:
    bool initialize() {
        model.Identity();view.Identity();projection.Identity();textureMatrix.Identity();
        noVertexBuffer=(g_Supervisor.cfg.opts&(1<<GCOS_DONT_USE_VERTEX_BUF))!=0;
        noFog=(g_Supervisor.cfg.opts&(1<<GCOS_DONT_USE_FOG))!=0;
        aspectFit=g_Supervisor.cfg.windowed!=0;
        th06_vita_log("GXM init begin; mode=%s no_vb=%u no_fog=%u",aspectFit?"fit":"stretch",unsigned(noVertexBuffer),unsigned(noFog));
        if(!check(device.initialize()))return false;
        th06_vita_log("GXM device initialized");
        framebuffer=device.createTexture(gameWidth,gameHeight,true);
        if(!check(framebuffer!=nullptr) || !gameTarget())return false;
        const bool ready=check(device.clear(true,true,clearColor,1));
        th06_vita_log("GXM framebuffer ready=%u",unsigned(ready));
        return ready;
    }
    ~GxmGfx() override {
        if(active==this)active=nullptr;
        th06_vita_log("GFX dtor begin; GPU finish");
        device.finish();
        th06_vita_log("GFX finish end; remaining textures begin");
        unsigned released=0;
        for(auto& texture:textures)if(texture.handle){th06_vita_log("GFX texture %u destroy begin",released);device.destroyTexture(texture.handle);++released;}
        th06_vita_log("GFX textures end count=%u; framebuffer destroy begin",released);
        if(framebuffer)device.destroyTexture(framebuffer);
        th06_vita_log("GFX framebuffer destroy end; core Device dtor next");
    }
    void SetFogRange(float nearPlane,float farPlane) override {fogNear=nearPlane;fogFar=farPlane;}
    void SetFogColor(ZunColor color) override {fogColor=color;}
    void ToggleVertexAttribute(u8 attribute,bool enable) override {
        if(attribute&VERTEX_ATTR_TEX_COORD)texEnabled=enable;
        if(attribute&VERTEX_ATTR_DIFFUSE)diffuseEnabled=enable;
    }
    void SetAttributePointer(VertexAttributeArrays attribute,size_t stride,void* pointer) override {
        if(unsigned(attribute)<3){pointers[attribute]=static_cast<const u8*>(pointer);strides[attribute]=stride;}
    }
    void SetColorOp(TextureOpComponent component,ColorOp op) override {
        // TH06's original ff.frag ignores independent alpha operations: ADD
        // changes RGB only, while alpha remains modulated; REPLACE selects arg1.
        if(component==COMPONENT_RGB)colorOp=op;
    }
    void SetTextureFactor(ZunColor factor) override {textureFactor=factor;}
    void SetTransformMatrix(TransformMatrix type,const ZunMatrix& matrix) override {
        switch(type) {
        case MATRIX_MODEL:model=matrix;break;
        case MATRIX_VIEW:view=matrix;break;
        case MATRIX_PROJECTION:projection=matrix;break;
        case MATRIX_TEXTURE:textureMatrix=matrix;break;
        }
    }
    void SetTextureFilter() override {} // Bilinear is chosen per draw (Draw: state.linear).
    void GetViewport(u32* out) override {for(unsigned i=0;i<4;++i)out[i]=viewport[i];}
    void GetDepthRange(float* out) override {out[0]=minDepth;out[1]=maxDepth;}
    void SetViewport(int x,int y,int width,int height) override {
        viewport[0]=x;viewport[1]=y;viewport[2]=width;viewport[3]=height;
    }
    void SetDepthRange(float nearPlane,float farPlane) override {minDepth=nearPlane;maxDepth=farPlane;}
    void Enable(Capabilities capability) override {
        if(capability==CAPS_BLEND)blendEnabled=true;
        if(capability==CAPS_DEPTH_TEST)depthEnabled=true;
    }
    bool HasError() override {
        if(!failed && device.error() && *device.error())check(false);
        return failed;
    }
    void SetBlendMode(BlendMode mode) override {blendMode=mode;}
    void CaptureStageBackground() override {spritePhase=true;}
    void SetDepthMask(bool enable) override {depthWrite=enable;}
    void SetDepthFunc(DepthFunc function) override {depthFunc=function;}
    void SetClearDepth(float depth) override {clearDepth=depth;}
    void SetClearColor(float r,float g,float b,float a) override {
        clearColor[0]=r;clearColor[1]=g;clearColor[2]=b;clearColor[3]=a;
    }
    void Clear(u32 bits) override {
        if(gameTarget())check(device.clear(bits&CLEAR_COLOR_BUFFER,bits&CLEAR_DEPTH_BUFFER,
                                          clearColor,clearDepth));
    }
    GfxTextureHandle CreateTexture() override {
        for(u32 index=1;index<textures.size();++index)
            if(!textures[index].width){textures[index].width=1;return {index};}
        textures.emplace_back();textures.back().width=1;
        return {u32(textures.size()-1)};
    }
    void BindTexture(GfxTextureHandle handle) override {boundTexture=handle.id;}
    void DeleteTexture(GfxTextureHandle handle) override {
        if(!handle.id || handle.id>=textures.size())return;
        auto& texture=textures[handle.id];
        if(texture.handle)device.destroyTexture(texture.handle);
        texture={};if(boundTexture==handle.id)boundTexture=0;
    }
    void SetTextureImage(u32 width,u32 height,PixelFormat format,PixelDataType type,const void* data) override {
        if(failed || !boundTexture || boundTexture>=textures.size() || !width || !height)return;
        auto& texture=textures[boundTexture];
        const bool fresh=!texture.handle || texture.width!=width || texture.height!=height;
        if(fresh) {
            if(texture.handle)device.destroyTexture(texture.handle);
            texture.handle=device.createTexture(width,height);
            if(!check(texture.handle!=nullptr))return;
            texture.width=width;texture.height=height;
        }
        if(!data && fresh)return;   // a new texture already reads as zero (Device::createTexture)
        conversion.resize(size_t(width)*height*4);
        if(data) {
            if(!th06vita::pixelsRgba(width,height,data,conversion.data(),format,type)) {
                failed=true;std::fprintf(stderr,"[TH06 Vita] pixel conversion: %s\n",SDL_GetError());
                th06_vita_log("pixel conversion ERROR: %s",SDL_GetError());return;
            }
        } else std::fill(conversion.begin(),conversion.end(),0);
        check(device.upload(texture.handle,conversion.data(),width*4));
    }
    void SetTextureSubImage(int x,int y,int width,int height,const void* data) override {
        if(failed || !data || !boundTexture || boundTexture>=textures.size() || width<=0 || height<=0)return;
        auto& texture=textures[boundTexture];
        if(!texture.handle || x<0 || y<0 || u32(x+width)>texture.width || u32(y+height)>texture.height)return;
        conversion.resize(size_t(width)*height*4);
        if(!th06vita::pixelsRgba(width,height,data,conversion.data(),PIXEL_RGB,PIXEL_UNSIGNED_BYTE)) {
            failed=true;std::fprintf(stderr,"[TH06 Vita] subimage conversion: %s\n",SDL_GetError());
            th06_vita_log("subimage conversion ERROR: %s",SDL_GetError());return;
        }
        check(device.upload(texture.handle,conversion.data(),width*4,x,y,width,height));
    }
    void ReadPixels(int x,int y,int width,int height,const void* output) override {
        if(!output || width<=0 || height<=0)return;
        auto* destination=static_cast<u8*>(const_cast<void*>(output));
        std::memset(destination,0,size_t(width)*height*4);
        if(failed)return;
        readback.resize(gameWidth*gameHeight*4);
        if(!check(device.read(framebuffer,readback.data(),gameWidth*4)))return;
        for(int row=0;row<height;++row)for(int column=0;column<width;++column) {
            const int sx=x+column,sy=int(gameHeight)-1-(y+row);
            if(sx>=0 && sy>=0 && sx<int(gameWidth) && sy<int(gameHeight))
                std::memcpy(destination+(size_t(row)*width+column)*4,
                            readback.data()+(size_t(sy)*gameWidth+sx)*4,4);
        }
    }
    // CPU time spent in Draw (converting and issuing the game's draws) per presented frame.
    unsigned long long drawUsThisFrame=0,drawUsWindow=0,drawUsWorst=0;
    unsigned long long costTargetUs=0,costConvertUs=0,costFogPrepUs=0,costVertices=0,costFogDraws=0;
    unsigned long long frameConvertUs=0,frameFogPrepUs=0,frameVertices=0;   // this frame (slow frame lines)
    void Draw(PrimitiveType primitive,int start,int count) override {
        const unsigned long long drawStartUs=sceKernelGetProcessTimeWide();
        drawInner(primitive,start,count);
        drawUsThisFrame+=sceKernelGetProcessTimeWide()-drawStartUs;
    }
    void drawInner(PrimitiveType primitive,int start,int count) {
        const unsigned long long targetStartUs=sceKernelGetProcessTimeWide();
        if(failed || start<0 || count<3 || !pointers[VERTEX_ARRAY_POSITION] || !gameTarget())return;
        const unsigned long long convertStartUs=sceKernelGetProcessTimeWide();
        costTargetUs+=convertStartUs-targetStartUs;costVertices+=unsigned(count);frameVertices+=unsigned(count);
        const ZunMatrix modelview=view*model;
        // clip = projection * (modelview * v) as one product per vertex; viewZ is modelview's z row.
        const ZunMatrix mvp=projection*modelview;
        ZunMatrix identity;identity.Identity();
        const bool textureIdentity=std::memcmp(textureMatrix.m,identity.m,sizeof(identity.m))==0;
        const float fogExtent=fogFar-fogNear;
        // Per vertex only multiplies: a VFP divide costs ~15-30 cycles and this loop ran five
        // (four color channels, the fog factor) per vertex; dense bullet scenes send 14000
        // vertices a frame. byteFloat[i] is exactly i/255.f; the fog factor differs from the
        // division by at most an ulp before it is clamped.
        static const auto byteFloat=[] {std::array<float,256> table{};for(unsigned i=0;i<256;++i)table[i]=i/255.f;return table;}();
        const float fogScale=fogExtent!=0?1.f/fogExtent:0.f;
        bool fogged=false;
        float fog[4];th06vita::colorFloats(fogColor,fog);
        vertices.resize(count);
        const bool useDiffuse=diffuseEnabled && pointers[VERTEX_ARRAY_DIFFUSE];
        const bool useTexture=texEnabled && pointers[VERTEX_ARRAY_TEX_COORD];
        const size_t positionStride=strides[0]?strides[0]:12,colorStride=strides[2]?strides[2]:4,uvStride=strides[1]?strides[1]:8;
        const float (&M)[4][4]=mvp.m;const float (&V)[4][4]=modelview.m;
        for(int i=0;i<count;++i) {
            auto& out=vertices[i];
            float xyz[3];std::memcpy(xyz,pointers[0]+size_t(start+i)*positionStride,sizeof(xyz));
            const float x=xyz[0],y=xyz[1],z=xyz[2];
            const float cx=M[0][0]*x+M[1][0]*y+M[2][0]*z+M[3][0];
            const float cy=M[0][1]*x+M[1][1]*y+M[2][1]*z+M[3][1];
            const float cz=M[0][2]*x+M[1][2]*y+M[2][2]*z+M[3][2];
            const float cw=M[0][3]*x+M[1][3]*y+M[2][3]*z+M[3][3];
            // OpenGL [-W,+W] -> GXM [0,+W]; X/Y/W stay homogeneous for GPU clipping (projectClip).
            out.position[0]=cx;out.position[1]=cy;out.position[2]=(cz+cw)*.5f;out.position[3]=cw;
            const float viewZ=V[0][2]*x+V[1][2]*y+V[2][2]*z+V[3][2];
            if(useDiffuse) {
                const auto* rgba=pointers[2]+size_t(start+i)*colorStride;
                for(unsigned c=0;c<4;++c)out.diffuse[c]=byteFloat[rgba[c]];
            } else out.diffuse[0]=out.diffuse[1]=out.diffuse[2]=out.diffuse[3]=1;
            if(useTexture) {
                float uv[2];std::memcpy(uv,pointers[1]+size_t(start+i)*uvStride,sizeof(uv));
                if(textureIdentity){out.uv[0]=uv[0];out.uv[1]=uv[1];}
                else {
                    const auto transformed=textureMatrix*ZunVec4(uv[0],uv[1],1,1);
                    out.uv[0]=transformed.x;out.uv[1]=transformed.y;
                }
            } else out.uv[0]=out.uv[1]=0;
            out.specular[0]=out.specular[1]=out.specular[2]=out.specular[3]=0;
            out.fog[0]=fog[0];out.fog[1]=fog[1];out.fog[2]=fog[2];
            // D3D vertex fog factor, clamped per vertex (as before, in a second pass).
            const float f=noFog?1.f:fogExtent!=0?(fogFar-viewZ)*fogScale:0.f;
            out.fog[3]=std::min(1.f,std::max(0.f,f));
            fogged|=out.fog[3]<1.f;
        }
        {const unsigned long long spent=sceKernelGetProcessTimeWide()-convertStartUs;costConvertUs+=spent;frameConvertUs+=spent;}
        DrawState state;
        state.primitive=primitive==PRIM_TRIANGLE_STRIP?SCE_GXM_PRIMITIVE_TRIANGLE_STRIP:SCE_GXM_PRIMITIVE_TRIANGLES;
        state.depthFunc=depthEnabled && depthFunc==DEPTH_FUNC_LEQUAL?SCE_GXM_DEPTH_FUNC_LESS_EQUAL:SCE_GXM_DEPTH_FUNC_ALWAYS;
        state.depthWrite=depthEnabled && depthWrite && !(spritePhase && useTexture);
        state.blend=blendEnabled;
        state.colorDst=state.alphaDst=blendMode==BLEND_ONE?SCE_GXM_BLEND_FACTOR_ONE:SCE_GXM_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
        state.operations[0]=colorOp==COLOR_OP_ADD?6:colorOp==COLOR_OP_REPLACE?1:3;
        state.operations[1]=colorOp==COLOR_OP_REPLACE?1:3;
        state.operations[2]=state.arguments[0]=useTexture?1:0;
        state.operations[3]=state.arguments[1]=noVertexBuffer?0:2;
        th06vita::colorFloats(textureFactor,state.factor);
        state.alphaTest[0]=4;state.alphaTest[1]=6;
        // Bilinear like the original (D3D MAG/MINFILTER LINEAR, GL_LINEAR in the port it
        // comes from; AnmManager insets sprite UVs by half a texel for exactly this).
        state.repeatU=state.repeatV=true;state.linear=true;
#ifdef TH06_VITA_DIAG_NO_TEXTURED_DEPTH_WRITE
        if(useTexture)state.depthWrite=false;   // A/B only: is depth from transparent texels hiding the background?
#endif
        // Fragment programs: only the three a real Vita has run correctly
        // (GxmRenderer DrawState::Program; the combine program drew noise and
        // stopped the GPU, and so did a 5-instruction texel*a+b program).
        // Fog is D3D vertex fog as the original: the factor f = clamp per vertex,
        // interpolated, color = lerp(fog color, combined color, f); alpha unfogged.
        // Untextured: the combine and the fog are computed here per vertex.
        // Alpha test (alpha < 4 rejected) is not drawn yet.
        if(useTexture) {
            float b[4];
            if(noVertexBuffer)std::copy(vertices[0].diffuse,vertices[0].diffuse+4,b);else std::copy(state.factor,state.factor+4,b);
            state.program=DrawState::Program::TextureTint;
            std::fill(state.tint,state.tint+4,1.f);
            if(colorOp==COLOR_OP_MODULATE)std::copy(b,b+4,state.tint);
            else if(colorOp==COLOR_OP_ADD)state.tint[3]=b[3];
            auto* texture=boundTexture<textures.size()?textures[boundTexture].handle:nullptr;
            if(!fogged && colorOp!=COLOR_OP_ADD) {check(device.draw(vertices.data(),count,texture,state));return;}
            {
                const unsigned long long fogStartUs=sceKernelGetProcessTimeWide();
                const auto before=device.statistics().drawUs;
                drawTexelTimesFogPlusTerm(count,texture,state,fogged,fog);
                {const unsigned long long spent=(sceKernelGetProcessTimeWide()-fogStartUs)-(device.statistics().drawUs-before);
                 costFogPrepUs+=spent;frameFogPrepUs+=spent;}
                ++costFogDraws;
            }
            return;
        } else {
            state.program=DrawState::Program::Diffuse;
            for(auto& v:vertices) {
                float b[4];if(noVertexBuffer)std::copy(v.diffuse,v.diffuse+4,b);else std::copy(state.factor,state.factor+4,b);
                float c[4];
                for(unsigned k=0;k<3;++k)c[k]=colorOp==COLOR_OP_REPLACE?v.diffuse[k]:colorOp==COLOR_OP_ADD?v.diffuse[k]+b[k]:v.diffuse[k]*b[k];
                c[3]=colorOp==COLOR_OP_REPLACE?v.diffuse[3]:v.diffuse[3]*b[3];
                for(unsigned k=0;k<4;++k)c[k]=std::min(1.f,std::max(0.f,c[k]));
                const float f=v.fog[3];
                for(unsigned k=0;k<3;++k)c[k]=fog[k]+(c[k]-fog[k])*f;
                std::copy(c,c+4,v.diffuse);
            }
        }
        check(device.draw(vertices.data(),count,nullptr,state));
    }
    // Textured fog and ADD: color = texel * tint * f + B, B per vertex (fog color *
    // (1 - f), plus the factor * f for ADD), alpha a = texel.a * tint.a. The proven
    // programs only multiply a texel by a uniform, so the per-vertex parts go
    // through the target's alpha channel (TH06 never blends with destination
    // alpha) with the same geometry, depth-tested alike and writing depth last:
    //   1. alpha := f                        (diffuse program, alpha only)
    //   2. alpha := a * f                    (texel * tint, alpha *= dst alpha)
    //   3. rgb := texel*tint * (a*f) + D*X   (X = 1 - a, or 1 for BLEND_ONE)
    //   4. alpha := a                        (texel * tint, alpha only)
    //   5. rgb += B * a                      (diffuse program, add * dst alpha)
    // = (texel*tint*f + B) * a + D*X, the original blended result. Without
    // blending: alpha := f, rgb := texel*tint*f, rgb += B, alpha := a.
    // The alpha channel holds one value per pixel, so the passes run per group of
    // consecutive triangles that do not overlap on screen: the stage backgrounds
    // come as one batch (stage 3: 115 quads, clouds over ground), and running a
    // pass for the whole batch before the next made overlapped pixels black.
    // ADD clamps texel + factor before blending in the original; here only the
    // final value is clamped, which differs where a < 1 and the sum exceeds 1.
    struct ScreenTriangle {
        float x[3],y[3],minX,maxX,minY,maxY;
        bool unbounded;
    };
    std::vector<Vertex> fogTriangles,fogTerm,fogFactor;
    std::vector<unsigned char> fogVertexFogged,fogVertexTerm;
    std::vector<float> fogTermColor;
    const Vertex* fogSources[3]{};   // geometry, alpha = f, rgb = B: staged (GPU memory) or CPU copies
    bool fogStaged=false;
    std::vector<int> fogTouched;     // grid cells holding the current group's triangles
    std::vector<ScreenTriangle> fogGroup;
    static constexpr int kGrid=16;
    std::vector<int> fogGrid[kGrid*kGrid];
    std::vector<unsigned> fogTested;   // per group triangle: the stamp of the last test against it
    unsigned fogStamp=1;
    static ScreenTriangle screenTriangle(const Vertex* v) {
        ScreenTriangle t{};
        t.minX=t.minY=1e30f;t.maxX=t.maxY=-1e30f;
        for(unsigned i=0;i<3;++i) {
            const float w=v[i].position[3];
            if(!(w>1e-6f)){t.unbounded=true;return t;}   // crosses the eye plane: unbounded on screen
            t.x[i]=v[i].position[0]/w;t.y[i]=v[i].position[1]/w;
            t.minX=std::min(t.minX,t.x[i]);t.maxX=std::max(t.maxX,t.x[i]);
            t.minY=std::min(t.minY,t.y[i]);t.maxY=std::max(t.maxY,t.y[i]);
        }
        return t;
    }
    // Separating axis test on the six edge normals; touching (a shared edge or
    // vertex) is not an overlap. Normalized device units, about 1/30 pixel slack.
    static bool overlaps(const ScreenTriangle& a,const ScreenTriangle& b) {
        if(a.unbounded || b.unbounded)return true;
        constexpr float slack=1e-4f;
        if(a.maxX<=b.minX+slack || b.maxX<=a.minX+slack || a.maxY<=b.minY+slack || b.maxY<=a.minY+slack)return false;
        const ScreenTriangle* both[2]={&a,&b};
        for(const ScreenTriangle* t:both)for(unsigned e=0;e<3;++e) {
            // Unnormalized edge normal: separated when a gap (or overlap below slack*|n|) shows on it.
            const float nx=-(t->y[(e+1)%3]-t->y[e]),ny=t->x[(e+1)%3]-t->x[e];
            const float length2=nx*nx+ny*ny;
            if(length2<1e-18f)continue;
            float minA=1e30f,maxA=-1e30f,minB=1e30f,maxB=-1e30f;
            for(unsigned i=0;i<3;++i) {
                const float pa=a.x[i]*nx+a.y[i]*ny,pb=b.x[i]*nx+b.y[i]*ny;
                minA=std::min(minA,pa);maxA=std::max(maxA,pa);minB=std::min(minB,pb);maxB=std::max(maxB,pb);
            }
            const float limit2=slack*slack*length2;
            const float ab=maxA-minB,ba=maxB-minA;
            if(ab<=0 || ab*ab<=limit2 || ba<=0 || ba*ba<=limit2)return false;
        }
        return true;
    }
    void drawTexelTimesFogPlusTerm(int count,vita2d_texture* texture,const DrawState& base,bool,const float fog[4]) {
        // The draw as a triangle list (TH06 sends single quads as strips, batches as lists).
        const Vertex* triangleVertices=vertices.data();
        int vertexCount=(count/3)*3;
        if(base.primitive==SCE_GXM_PRIMITIVE_TRIANGLE_STRIP) {
            fogTriangles.clear();
            for(int i=0;i+2<count;++i) {
                fogTriangles.push_back(vertices[i]);fogTriangles.push_back(vertices[i+1]);fogTriangles.push_back(vertices[i+2]);
            }
            triangleVertices=fogTriangles.data();vertexCount=int(fogTriangles.size());
        }
        const int triangles=vertexCount/3;
        if(!triangles)return;
        fogVertexFogged.resize(vertexCount);fogVertexTerm.resize(vertexCount);
        fogTermColor.resize(size_t(vertexCount)*3);
        bool anyFogged=false,anyTerm=false;
        for(int i=0;i<vertexCount;++i) {
            const auto& v=triangleVertices[i];
            const float f=v.fog[3];
            const float* b=noVertexBuffer?v.diffuse:base.factor;
            bool term=false;
            for(unsigned k=0;k<3;++k) {
                float add=fog[k]*(1.f-f);
                if(colorOp==COLOR_OP_ADD)add+=b[k]*f;
                add=std::min(1.f,std::max(0.f,add));
                fogTermColor[size_t(i)*3+k]=add;
                if(add>0.5f/255.f)term=true;
            }
            fogVertexTerm[i]=term;fogVertexFogged[i]=f<1.f;
            anyTerm|=term;anyFogged|=f<1.f;
        }
        // The pass inputs: the geometry, alpha = f (diffuse program), rgb = B (diffuse program),
        // each copied to GPU vertex memory once and shared by every group's passes.
        if(anyFogged) {
            fogFactor.assign(triangleVertices,triangleVertices+vertexCount);
            for(auto& v:fogFactor){v.diffuse[0]=v.diffuse[1]=v.diffuse[2]=0;v.diffuse[3]=v.fog[3];}
        }
        if(anyTerm) {
            fogTerm.assign(triangleVertices,triangleVertices+vertexCount);
            for(int i=0;i<vertexCount;++i) {
                for(unsigned k=0;k<3;++k)fogTerm[i].diffuse[k]=fogTermColor[size_t(i)*3+k];
                fogTerm[i].diffuse[3]=1;
            }
        }
        fogSources[0]=device.stage(triangleVertices,vertexCount);
        fogSources[1]=anyFogged?device.stage(fogFactor.data(),vertexCount):nullptr;
        fogSources[2]=anyTerm?device.stage(fogTerm.data(),vertexCount):nullptr;
        fogStaged=fogSources[0] && (!anyFogged || fogSources[1]) && (!anyTerm || fogSources[2]);
        if(!fogStaged) {   // this frame's vertex memory is full: draw() copies per pass
            fogSources[0]=triangleVertices;fogSources[1]=anyFogged?fogFactor.data():nullptr;fogSources[2]=anyTerm?fogTerm.data():nullptr;
        }
        const auto plain=[&](int t) {   // unfogged and no added term: texel*tint with the game's blend
            for(int k=0;k<3;++k)if(fogVertexFogged[t*3+k] || fogVertexTerm[t*3+k])return false;
            return true;
        };
        const auto screen=[&](int t){return screenTriangle(&triangleVertices[t*3]);};
        DrawState groupState=base;groupState.primitive=SCE_GXM_PRIMITIVE_TRIANGLES;
        // Runs of plain triangles (near the camera, f = 1 everywhere) are one ordinary draw; the
        // rest go through the passes per group of consecutive triangles that do not overlap.
        // The group's triangles are binned in a 16x16 grid over the screen (by bounding box), so a
        // new triangle is only tested against those sharing a cell: comparing it with the whole
        // group was quadratic and took stage 1 (layered trees, hundreds of triangles) under 60.
        const auto cellRange=[](float lo,float hi,int& first,int& last) {
            first=std::max(0,std::min(kGrid-1,int((lo+1.f)*.5f*kGrid)));
            last=std::max(0,std::min(kGrid-1,int((hi+1.f)*.5f*kGrid)));
        };
        const auto resetGroup=[&]{
            fogGroup.clear();
            for(int cell:fogTouched)fogGrid[cell].clear();
            fogTouched.clear();
        };
        int t=0;
        while(t<triangles) {
            if(plain(t)) {
                const int runStart=t;
                while(t<triangles && plain(t))++t;
                DrawState pass=groupState;pass.program=DrawState::Program::TextureTint;
                if(!issue(fogSources[0],runStart*3,(t-runStart)*3,texture,pass))return;
                continue;
            }
            resetGroup();++fogStamp;
            int groupStart=t;bool groupFogged=false,groupTerm=false;
            for(;t<triangles && !plain(t);++t) {
                const ScreenTriangle current=screen(t);
                bool clash=current.unbounded && !fogGroup.empty();
                int x0=0,x1=kGrid-1,y0=0,y1=kGrid-1;
                if(!current.unbounded) {
                    cellRange(current.minX,current.maxX,x0,x1);cellRange(current.minY,current.maxY,y0,y1);
                    for(int y=y0;y<=y1 && !clash;++y)for(int x=x0;x<=x1 && !clash;++x)
                        for(int other:fogGrid[y*kGrid+x]) {
                            if(fogTested[other]==fogStamp)continue;
                            fogTested[other]=fogStamp;
                            if(overlaps(current,fogGroup[other])){clash=true;break;}
                        }
                    ++fogStamp;
                }
                if(!clash && !fogGroup.empty() && fogGroup.back().unbounded)clash=true;
                if(clash) {
                    if(!fogPasses(groupStart,t-groupStart,texture,groupState,groupFogged,groupTerm))return;
                    resetGroup();
                    groupStart=t;groupFogged=groupTerm=false;
                }
                const int index=int(fogGroup.size());
                fogGroup.push_back(current);
                if(fogTested.size()<fogGroup.size())fogTested.resize(fogGroup.size(),0);
                fogTested[index]=0;
                if(!current.unbounded)for(int y=y0;y<=y1;++y)for(int x=x0;x<=x1;++x) {
                    auto& cell=fogGrid[y*kGrid+x];
                    if(cell.empty())fogTouched.push_back(y*kGrid+x);
                    cell.push_back(index);
                }
                for(int k=0;k<3;++k){groupFogged|=fogVertexFogged[t*3+k]!=0;groupTerm|=fogVertexTerm[t*3+k]!=0;}
            }
            if(!fogPasses(groupStart,t-groupStart,texture,groupState,groupFogged,groupTerm))return;
        }
    }
    // A pass over vertices [first, first+count) of one of the staged sources.
    bool issue(const Vertex* source,int first,int count,vita2d_texture* bound,const DrawState& pass) {
        return check(fogStaged?device.drawStaged(source+first,count,bound,pass):device.draw(source+first,count,bound,pass));
    }
    bool fogPasses(int firstTriangle,int triangleCount,vita2d_texture* texture,const DrawState& base,bool fogged,bool term) {
        const int first=firstTriangle*3,count=triangleCount*3;
        const auto gameDst=blendMode==BLEND_ONE?SCE_GXM_BLEND_FACTOR_ONE:SCE_GXM_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
        const bool blended=base.blend;
        DrawState pass=base;
        pass.depthWrite=false;
        pass.colorBlend=pass.alphaBlend=SCE_GXM_BLEND_FUNC_ADD;
        const auto run=[&](const Vertex* source,vita2d_texture* bound,bool last) {
            if(last)pass.depthWrite=base.depthWrite;
            return issue(source,first,count,bound,pass);
        };
        const auto alphaOnlyRun=[&](DrawState::Program program,const Vertex* source,vita2d_texture* bound) {
            pass.program=program;pass.blend=false;pass.colorMask=SCE_GXM_COLOR_MASK_A;
            pass.colorSrc=pass.alphaSrc=SCE_GXM_BLEND_FACTOR_ONE;pass.colorDst=pass.alphaDst=SCE_GXM_BLEND_FACTOR_ZERO;
            return run(source,bound,false);
        };
        const Vertex* geometry=fogSources[0];
        if(fogged) {
            if(!alphaOnlyRun(DrawState::Program::Diffuse,fogSources[1],nullptr))return false;
            if(blended) {
                pass.program=DrawState::Program::TextureTint;pass.blend=true;pass.colorMask=SCE_GXM_COLOR_MASK_A;
                pass.colorSrc=SCE_GXM_BLEND_FACTOR_ONE;pass.colorDst=SCE_GXM_BLEND_FACTOR_ZERO;
                pass.alphaSrc=SCE_GXM_BLEND_FACTOR_DST_ALPHA;pass.alphaDst=SCE_GXM_BLEND_FACTOR_ZERO;
                if(!run(geometry,texture,false))return false;
            }
        }
        pass.program=DrawState::Program::TextureTint;pass.blend=true;
        pass.colorMask=SCE_GXM_COLOR_MASK_R|SCE_GXM_COLOR_MASK_G|SCE_GXM_COLOR_MASK_B;
        pass.colorSrc=fogged?SCE_GXM_BLEND_FACTOR_DST_ALPHA:blended?SCE_GXM_BLEND_FACTOR_SRC_ALPHA:SCE_GXM_BLEND_FACTOR_ONE;
        pass.colorDst=blended?gameDst:SCE_GXM_BLEND_FACTOR_ZERO;
        pass.alphaSrc=SCE_GXM_BLEND_FACTOR_ONE;pass.alphaDst=SCE_GXM_BLEND_FACTOR_ZERO;
        if(!run(geometry,texture,!term && blended))return false;
        if(term) {
            if(blended && !alphaOnlyRun(DrawState::Program::TextureTint,geometry,texture))return false;
            pass.program=DrawState::Program::Diffuse;pass.blend=true;
            pass.colorMask=SCE_GXM_COLOR_MASK_R|SCE_GXM_COLOR_MASK_G|SCE_GXM_COLOR_MASK_B;
            pass.colorSrc=blended?SCE_GXM_BLEND_FACTOR_DST_ALPHA:SCE_GXM_BLEND_FACTOR_ONE;pass.colorDst=SCE_GXM_BLEND_FACTOR_ONE;
            pass.alphaSrc=SCE_GXM_BLEND_FACTOR_ONE;pass.alphaDst=SCE_GXM_BLEND_FACTOR_ZERO;
            if(!run(fogSources[2],nullptr,blended))return false;
        }
        if(!blended) {
            pass.program=DrawState::Program::TextureTint;pass.blend=false;pass.colorMask=SCE_GXM_COLOR_MASK_A;
            pass.colorSrc=pass.alphaSrc=SCE_GXM_BLEND_FACTOR_ONE;pass.colorDst=pass.alphaDst=SCE_GXM_BLEND_FACTOR_ZERO;
            if(!run(geometry,texture,true))return false;
        }
        return true;
    }
    void SetOutputDisplayMode(u8 mode) override {
        aspectFit=mode!=0;
        th06_vita_log("display mode=%s",aspectFit?"fit":"stretch");
    }
    void SwapBuffers() override {
        spritePhase=false;
        const bool traceFirstPresent=!firstPresentAttempted;
        firstPresentAttempted=true;
        if(traceFirstPresent)th06_vita_log("FIRST_PRESENT v1 before display target switch failed=%u",unsigned(failed));
        if(failed || !check(device.target(nullptr)))return;
        const unsigned width=device.targetWidth(),height=device.targetHeight();
        if(traceFirstPresent)th06_vita_log("FIRST_PRESENT after display target selected width=%u height=%u",width,height);
        const float black[4]{0,0,0,1};
        if(traceFirstPresent)th06_vita_log("FIRST_PRESENT before display clear");
        if(!check(device.clear(true,true,black,1)))return;
        if(traceFirstPresent)th06_vita_log("FIRST_PRESENT after display clear");
        float w=width,h=height;
        if(aspectFit){const float scale=std::min(w/gameWidth,h/gameHeight);w=gameWidth*scale;h=gameHeight*scale;}
        device.viewport((width-w)*.5f,(height-h)*.5f,w,h);
        Vertex quad[4]{};
        for(unsigned i=0;i<4;++i) {
            quad[i].position[0]=(i&1)?1.f:-1.f;
            quad[i].position[1]=(i&2)?-1.f:1.f;
            quad[i].position[2]=0;quad[i].position[3]=1;
            quad[i].uv[0]=(i&1)?1.f:0.f;quad[i].uv[1]=(i&2)?1.f:0.f;
            std::fill(quad[i].diffuse,quad[i].diffuse+4,1);quad[i].fog[3]=1;
        }
        DrawState state;state.primitive=SCE_GXM_PRIMITIVE_TRIANGLE_STRIP;
        state.blend=false;state.operations[0]=state.operations[1]=1;
        state.program=DrawState::Program::TextureTint;   // texel * white
        if(traceFirstPresent)th06_vita_log("FIRST_PRESENT before framebuffer draw");
        if(!check(device.draw(quad,4,framebuffer,state)))return;
        if(traceFirstPresent)th06_vita_log("FIRST_PRESENT after framebuffer draw");
        if(traceFirstPresent)th06_vita_log("FIRST_PRESENT before device.present");
        const unsigned long long presentStartUs=sceKernelGetProcessTimeWide();
        if(!check(device.present()))return;
        noteSlowFrame(presentStartUs);
        if(traceFirstPresent)th06_vita_log("FIRST_PRESENT after device.present");
        gameTarget(); // Every game draw reasserts state; presentation cannot pollute its caches.
        if(traceFirstPresent)th06_vita_log("FIRST_PRESENT after game target restore failed=%u",unsigned(failed));
        if(++presentedFrames%600==0) {
            const auto statistics=device.statistics();
            static Device::Statistics windowStart{};
            th06_vita_log("GXM costs frame=%u device_draw_ms_per_frame=%.2f program_ms=%.2f copy_ms=%.2f target_ms=%.2f convert_ms=%.2f fog_prep_ms=%.2f vertices_per_frame=%.0f fog_draws_per_frame=%.1f",presentedFrames,
                (statistics.drawUs-windowStart.drawUs)/600000.0,(statistics.programUs-windowStart.programUs)/600000.0,
                (statistics.copyUs-windowStart.copyUs)/600000.0,costTargetUs/600000.0,costConvertUs/600000.0,costFogPrepUs/600000.0,
                costVertices/600.0,costFogDraws/600.0);
            costTargetUs=costConvertUs=costFogPrepUs=costVertices=costFogDraws=0;
            windowStart=statistics;
            th06_vita_log("GXM frame=%u draw_cpu_avg_ms=%.2f draw_cpu_worst_ms=%.2f draws=%llu scenes=%llu target_switches=%llu readbacks=%llu upload_bytes=%llu gpu_waits=%llu wait_ms=%.1f longest_wait_ms=%.1f fence_timeouts=%llu replaced_uploads=%llu",
                presentedFrames,drawUsWindow/600000.0,drawUsWorst/1000.0,static_cast<unsigned long long>(statistics.draws),
                static_cast<unsigned long long>(statistics.scenes),static_cast<unsigned long long>(statistics.targetSwitches),
                static_cast<unsigned long long>(statistics.readbacks),static_cast<unsigned long long>(statistics.uploadBytes),
                static_cast<unsigned long long>(statistics.gpuWaits),statistics.waitUs/1000.0,statistics.longestWaitUs/1000.0,
                static_cast<unsigned long long>(statistics.fenceTimeouts),static_cast<unsigned long long>(statistics.replacedUploads));
            drawUsWindow=0;drawUsWorst=0;
            std::printf("[TH06 Vita GXM] frame=%u draws=%llu scenes=%llu target_switches=%llu readbacks=%llu upload_bytes=%llu gpu_waits=%llu\n",
                presentedFrames,static_cast<unsigned long long>(statistics.draws),
                static_cast<unsigned long long>(statistics.scenes),static_cast<unsigned long long>(statistics.targetSwitches),
                static_cast<unsigned long long>(statistics.readbacks),static_cast<unsigned long long>(statistics.uploadBytes),
                static_cast<unsigned long long>(statistics.gpuWaits));
        }
    }
};
}
GxmGfx* GxmGfx::active=nullptr;
#include "AsyncGxm.inc"
GfxInterface* Th06CreateGxmBackend() {
    auto backend=std::make_unique<AsyncGxm>();
    if(!backend->initialize())return nullptr;
    AsyncGxm::active=backend.get();
    return backend.release();
}
