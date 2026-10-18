// Included after GxmGfx: only the producer sees engine-owned vertex pointers.
namespace {
class AsyncGxm final:public GfxInterface {
    touhou::vitacore::FrameWorker worker;
    touhou::vitacore::FrameWorker::Tasks commands;
    std::unique_ptr<GxmGfx> backend;
    std::atomic<bool> failed{false};
    std::atomic<unsigned> completedFrames{0};
    const u8* pointers[3]{};size_t strides[3]{};u8 attributes=0;
    u32 viewport[4]{0,0,640,480};float depthRange[2]{0,1};
    uint64_t frames=0,waitUs=0,vertexBytes=0;
    template<class F> void command(F action){commands.emplace_back([this,action=std::move(action)]{
        if(!failed.load(std::memory_order_relaxed)){action(*backend);if(backend->HasError())failed.store(true,std::memory_order_release);}
    });}
    template<class Method,class... Args> void post(Method method,Args... args){command([method,args...](GxmGfx& b){(b.*method)(args...);});}
    void publish(){if(commands.empty())return;const auto t=sceKernelGetProcessTimeWide();worker.submit(std::move(commands));commands.clear();waitUs+=sceKernelGetProcessTimeWide()-t;}
    void barrier(){publish();worker.drain();}
public:
    static AsyncGxm* active;
    bool initialize(){const unsigned controls=touhou::vitacore::mathControls();return worker.start([this,controls]{
        if(!touhou::vitacore::bind("render-prepare-gxm",1))return false;
        touhou::vitacore::inheritMathControls(controls);
        backend.reset(new GxmGfx);const bool ok=backend->initialize();failed=!ok;touhou::vitacore::snapshot("renderer-ready");return ok;
    },[this]{backend.reset();});}
    ~AsyncGxm()override{barrier();worker.stop();if(active==this)active=nullptr;}
    void SetFogRange(float a,float b)override{post(&GxmGfx::SetFogRange,a,b);}
    void SetFogColor(ZunColor a)override{post(&GxmGfx::SetFogColor,a);}
    void ToggleVertexAttribute(u8 a,bool b)override{if(b)attributes|=a;else attributes&=~a;post(&GxmGfx::ToggleVertexAttribute,a,b);}
    void SetAttributePointer(VertexAttributeArrays a,size_t stride,void* p)override{if(unsigned(a)<3){pointers[a]=static_cast<const u8*>(p);strides[a]=stride;}}
    void SetColorOp(TextureOpComponent a,ColorOp b)override{post(&GxmGfx::SetColorOp,a,b);}
    void SetTextureFactor(ZunColor a)override{post(&GxmGfx::SetTextureFactor,a);}
    void SetTransformMatrix(TransformMatrix a,const ZunMatrix& b)override{post(&GxmGfx::SetTransformMatrix,a,b);}
    void SetTextureFilter()override{post(&GxmGfx::SetTextureFilter);}
    void GetViewport(u32* p)override{std::copy(viewport,viewport+4,p);}
    void GetDepthRange(float* p)override{std::copy(depthRange,depthRange+2,p);}
    void SetViewport(int x,int y,int w,int h)override{viewport[0]=x;viewport[1]=y;viewport[2]=w;viewport[3]=h;post(&GxmGfx::SetViewport,x,y,w,h);}
    void SetDepthRange(float a,float b)override{depthRange[0]=a;depthRange[1]=b;post(&GxmGfx::SetDepthRange,a,b);}
    void Enable(Capabilities a)override{post(&GxmGfx::Enable,a);}
    bool HasError()override{return failed.load(std::memory_order_acquire);}
    void SetBlendMode(BlendMode a)override{post(&GxmGfx::SetBlendMode,a);}
    void SetDepthMask(bool a)override{post(&GxmGfx::SetDepthMask,a);}
    void SetDepthFunc(DepthFunc a)override{post(&GxmGfx::SetDepthFunc,a);}
    void SetClearDepth(float a)override{post(&GxmGfx::SetClearDepth,a);}
    void SetClearColor(float a,float b,float c,float d)override{post(&GxmGfx::SetClearColor,a,b,c,d);}
    void Clear(u32 a)override{post(&GxmGfx::Clear,a);}
    GfxTextureHandle CreateTexture()override{GfxTextureHandle result;command([&result](GxmGfx& b){result=b.CreateTexture();});barrier();return result;}
    void BindTexture(GfxTextureHandle a)override{post(&GxmGfx::BindTexture,a);}
    void DeleteTexture(GfxTextureHandle a)override{post(&GxmGfx::DeleteTexture,a);}
    void SetTextureImage(u32 w,u32 h,PixelFormat f,PixelDataType t,const void* p)override{
        const size_t bytes=t==PIXEL_UNSIGNED_BYTE?(f==PIXEL_RGB?3:4):2;
        std::vector<u8> copy;if(p)copy.assign(static_cast<const u8*>(p),static_cast<const u8*>(p)+size_t(w)*h*bytes);
        command([w,h,f,t,copy=std::move(copy)](GxmGfx& b){b.SetTextureImage(w,h,f,t,copy.empty()?nullptr:copy.data());});
    }
    void SetTextureSubImage(int x,int y,int w,int h,const void* p)override{
        if(!p||w<=0||h<=0)return;std::vector<u8> copy(static_cast<const u8*>(p),static_cast<const u8*>(p)+size_t(w)*h*3);
        command([x,y,w,h,copy=std::move(copy)](GxmGfx& b){b.SetTextureSubImage(x,y,w,h,copy.data());});
    }
    void ReadPixels(int x,int y,int w,int h,const void* p)override{post(&GxmGfx::ReadPixels,x,y,w,h,p);barrier();}
    void Draw(PrimitiveType type,int first,int count)override{
        if(first<0||count<3||!pointers[0])return;
        std::array<std::vector<u8>,3> data;const size_t sizes[]={12,8,4};
        for(unsigned a=0;a<3;++a){if(!pointers[a]||(a==1&&!(attributes&VERTEX_ATTR_TEX_COORD))||(a==2&&!(attributes&VERTEX_ATTR_DIFFUSE)))continue;
            data[a].resize(size_t(count)*sizes[a]);const size_t stride=strides[a]?strides[a]:sizes[a];
            for(int i=0;i<count;++i)std::memcpy(data[a].data()+size_t(i)*sizes[a],pointers[a]+size_t(first+i)*stride,sizes[a]);vertexBytes+=data[a].size();
        }
        command([type,count,data=std::move(data)](GxmGfx& b){const size_t sizes[]={12,8,4};
            for(unsigned a=0;a<3;++a)b.SetAttributePointer(VertexAttributeArrays(a),sizes[a],data[a].empty()?nullptr:const_cast<u8*>(data[a].data()));b.Draw(type,0,count);
        });
    }
    void SetOutputDisplayMode(u8 a)override{post(&GxmGfx::SetOutputDisplayMode,a);}
    void CaptureStageBackground()override{post(&GxmGfx::CaptureStageBackground);}
    void SwapBuffers()override{
        command([this](GxmGfx& b){b.SwapBuffers();if(!b.HasError())completedFrames.fetch_add(1,std::memory_order_release);});publish();++frames;
        if(frames==1||frames%600==0){th06_vita_log("PIPELINE submitted_frames=%llu completed_frames=%u completed_packets=%u max_inflight=1 dropped=0 game_core=%d vertex_kb=%llu producer_wait_ms=%.2f",frames,completedFrames.load(std::memory_order_acquire),worker.finished(),sceKernelGetCpuId(),vertexBytes/1024,waitUs/1000.0);waitUs=vertexBytes=0;}
    }
};
AsyncGxm* AsyncGxm::active=nullptr;
}
