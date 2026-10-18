#pragma once
// TH08 diagnostic only. No scheduling, rendering or simulation changes.
#include <cstdint>
namespace touhou::breakdown {
enum Lane : unsigned { Game, Render, Vertex, Display, NoLane };
enum Kind : unsigned { Update, Enqueue, Audio, RenderSlot, VertexSlot, VertexGate,
    GpuFence, DisplayQueue, SceneBegin, PaceSleep, WorkAvailable, Convert, Vblank, KindCount };
#if defined(TH08_FRAME_BREAKDOWN) && TH08_FRAME_BREAKDOWN
struct Stamp { std::uint64_t wall=0,run=0; bool valid=false; };
Stamp stamp();
void initialize();
void lane(Lane);
void boundary(Lane,unsigned frame);
unsigned frameNumber();
void exportAfterWindow(unsigned tick);
struct Scope {
    Kind kind; Stamp start; bool enabled;
    explicit Scope(Kind);
    ~Scope();
    Scope(const Scope&)=delete;
    Scope& operator=(const Scope&)=delete;
};
#else
inline void initialize(){}
inline void lane(Lane){}
inline void boundary(Lane,unsigned){}
inline void exportAfterWindow(unsigned){}
struct Scope { explicit Scope(Kind){} };
#endif
}
