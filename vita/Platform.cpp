#include "Platform.hpp"
#include "CoreRuntime.hpp"
#include "Controller.hpp"
#include "GameWindow.hpp"
#include <psp2/ctrl.h>
#include <psp2/io/fcntl.h>
#include <psp2/io/stat.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/threadmgr/thread.h>
#include <psp2/power.h>
#include <algorithm>
#include <atomic>
#include <cerrno>
#include <condition_variable>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <deque>
#include <mutex>
#include <string>
#include <thread>

#ifndef TH06_VITA_VERSION
#define TH06_VITA_VERSION "dev"
#endif

void th06_vita_startup();

extern "C" {
unsigned int _newlib_heap_size_user = 128u * 1024u * 1024u;
FILE* __real_fopen(const char*, const char*);
}
namespace {
constexpr char dataDirectory[] = "ux0:data/th06";
constexpr char logPath[] = "ux0:data/th06/vita-runtime.log";
constexpr char previousLogPath[] = "ux0:data/th06/vita-runtime.prev.log";
unsigned renderedFrames;

// Runtime log for bug reports: ux0:data/th06/vita-runtime.log, replaced each
// launch (the previous one is kept as vita-runtime.prev.log).  After startup
// the game thread only queues lines; a writer thread appends them, so file I/O
// never lands in a game frame.
std::atomic<bool> logEnabled{false};
uint64_t logStartUs;
std::mutex logMutex;
std::condition_variable logWake;
std::deque<std::string> logQueue;
std::thread logWriter;
bool logStopping;
bool logStarted;

void appendLines(const std::deque<std::string>& lines) {
    FILE* file=__real_fopen(logPath,"ab");
    if(!file){logEnabled=false;return;}
    for(const std::string& line:lines)std::fputs(line.c_str(),file);
    std::fclose(file);
}
void logWriterLoop() {
    touhou::vitacore::bind("log-io",2);
    std::unique_lock<std::mutex> lock(logMutex);
    for(;;) {
        logWake.wait(lock,[]{return logStopping || !logQueue.empty();});
        if(logQueue.empty() && logStopping)return;
        std::deque<std::string> batch;
        batch.swap(logQueue);
        lock.unlock();
        if(logEnabled)appendLines(batch);
        lock.lock();
    }
}

bool resolve(const char* path, char* result, size_t size) {
    if(!path || !*path) { errno=EINVAL; return false; }
    const bool absolute=std::strchr(path, ':')!=nullptr || path[0]=='/';
    const int count=absolute?std::snprintf(result,size,"%s",path)
                            :std::snprintf(result,size,"%s/%s",dataDirectory,path);
    if(count<0 || static_cast<size_t>(count)>=size) { errno=ENAMETOOLONG; return false; }
    for(char* p=result;*p;++p)if(*p=='\\')*p='/';
    return true;
}
}
// Relative game paths resolve to ux0:data/th06; the bundled Noto Sans JP is
// the fallback when no font file is in the data directory.
extern "C" FILE* __wrap_fopen(const char* path,const char* mode) {
    char resolved[1024];
    if(!resolve(path,resolved,sizeof(resolved)))return nullptr;
    FILE* file=__real_fopen(resolved,mode);
    if(!file && mode && mode[0]=='r' && !std::strcmp(path,"NotoSansJP-Regular.ttf"))
        file=__real_fopen("app0:/NotoSansJP-Regular.ttf",mode);
    return file;
}
extern "C" void th06_breadcrumb(const char* message) {
    th06_vita_log("%s",message?message:"");
}
void th06_vita_log(const char* format, ...) {
    if(!logEnabled)return;
    char message[1024];
    const uint64_t ms=(sceKernelGetProcessTimeWide()-logStartUs)/1000;
    int prefix=std::snprintf(message,sizeof(message),"[%7llu.%03llu] ",(unsigned long long)(ms/1000),(unsigned long long)(ms%1000));
    va_list args;
    va_start(args,format);
    const int count=std::vsnprintf(message+prefix,sizeof(message)-prefix-1,format,args);
    va_end(args);
    size_t length=count<0?size_t(prefix):std::min(std::strlen(message),sizeof(message)-2);
    message[length]='\n';message[length+1]='\0';
    std::lock_guard<std::mutex> lock(logMutex);
    if(logStarted && !logStopping) {
        logQueue.emplace_back(message);
        logWake.notify_one();
    } else {
        appendLines(std::deque<std::string>{message});
    }
}
void th06_vita_mkdir(const char* path) {
    char resolved[1024];
    if(resolve(path,resolved,sizeof(resolved)))sceIoMkdir(resolved,0777);
}
bool th06_vita_init() {
    sceIoMkdir("ux0:data",0777);
    sceIoMkdir(dataDirectory,0777);
    th06_vita_mkdir("replay");
    sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG);
    logStartUs=sceKernelGetProcessTimeWide();
    sceIoRemove(previousLogPath);
    sceIoRename(logPath,previousLogPath);
    if(FILE* file=__real_fopen(logPath,"wb")){std::fclose(file);logEnabled=true;}
    th06_vita_log("TH06 Vita %s (native ARMv7-A / GXM), data=%s",TH06_VITA_VERSION,dataDirectory);
    // Same clocks as the measured runs; simulation still advances in the original order.
    const int arm=scePowerSetArmClockFrequency(333),bus=scePowerSetBusClockFrequency(166),
              gpu=scePowerSetGpuClockFrequency(222),xbar=scePowerSetGpuXbarClockFrequency(166);
    th06_vita_log("CLOCKS set rc arm=%d bus=%d gpu=%d xbar=%d now arm=%d bus=%d gpu=%d xbar=%d",arm,bus,gpu,xbar,
        scePowerGetArmClockFrequency(),scePowerGetBusClockFrequency(),scePowerGetGpuClockFrequency(),scePowerGetGpuXbarClockFrequency());
    touhou::vitacore::initialize(th06_vita_log);
    touhou::vitacore::bind("game-simulation",0);
    th06_vita_startup();
    // Rendering starts on another core before GameWindow's first frame; start the writer first.
    if(logEnabled){
        {std::lock_guard<std::mutex> lock(logMutex);logStarted=true;logStopping=false;}
        logWriter=std::thread(logWriterLoop);
    }
    return true;
}
unsigned short th06_vita_buttons() {
    // Same layout as the PSP port: Cross shot/OK, Circle bomb, Square/L/R focus,
    // Triangle skip, Start pause; d-pad or left stick past half travel moves.
    SceCtrlData pad{};
    if(sceCtrlPeekBufferPositive(0,&pad,1)<=0)return 0;
    unsigned short buttons=0;
    if((pad.buttons&SCE_CTRL_UP)||pad.ly<64)buttons|=TH_BUTTON_UP;
    if((pad.buttons&SCE_CTRL_DOWN)||pad.ly>192)buttons|=TH_BUTTON_DOWN;
    if((pad.buttons&SCE_CTRL_LEFT)||pad.lx<64)buttons|=TH_BUTTON_LEFT;
    if((pad.buttons&SCE_CTRL_RIGHT)||pad.lx>192)buttons|=TH_BUTTON_RIGHT;
    if(pad.buttons&SCE_CTRL_CROSS)buttons|=TH_BUTTON_SHOOT|TH_BUTTON_ENTER;
    if(pad.buttons&SCE_CTRL_CIRCLE)buttons|=TH_BUTTON_BOMB;
    if(pad.buttons&(SCE_CTRL_SQUARE|SCE_CTRL_LTRIGGER|SCE_CTRL_RTRIGGER))buttons|=TH_BUTTON_FOCUS;
    if(pad.buttons&SCE_CTRL_TRIANGLE)buttons|=TH_BUTTON_SKIP;
    if(pad.buttons&SCE_CTRL_START)buttons|=TH_BUTTON_MENU;
    return buttons;
}
bool th06_vita_running() {
    sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DEFAULT);
    if(g_GfxBackend && g_GfxBackend->HasError()) {
        th06_vita_log("stop requested by graphics error, rendered=%u",renderedFrames);
        return false;
    }
    return true;
}
void th06_vita_presented() {
    ++renderedFrames;
}
void th06_vita_shutdown(int result) {
    if(logWriter.joinable()) {
        {std::lock_guard<std::mutex> lock(logMutex);logStopping=true;}
        logWake.notify_one();
        logWriter.join();
        {std::lock_guard<std::mutex> lock(logMutex);logStarted=false;}
    }
    th06_vita_log("MAIN EXIT result=%d rendered=%u",result,renderedFrames);
    logEnabled=false;
}
