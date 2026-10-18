#pragma once
#include "graphics/GfxInterface.hpp"
#include <SDL2/SDL_surface.h>
#include <cstring>

namespace th06vita {
inline void colorFloats(u32 argb,float* rgba) {
    rgba[0]=((argb>>16)&255)/255.f;
    rgba[1]=((argb>>8)&255)/255.f;
    rgba[2]=(argb&255)/255.f;
    rgba[3]=(argb>>24)/255.f;
}
inline unsigned pixelBytes(PixelFormat format,PixelDataType type) {
    return type==PIXEL_UNSIGNED_BYTE?(format==PIXEL_RGB?3:4):2;
}
inline bool pixelsRgba(unsigned width,unsigned height,const void* input,void* output,
                       PixelFormat format,PixelDataType type) {
    // Use the same SDL pixel conversion contract as the engine surface path.
    // Some SDL 565 blitters use different low-bit expansion than a naive
    // bit-replication formula; do not silently substitute our own quantizer.
    Uint32 sourceFormat;
    if(type==PIXEL_UNSIGNED_BYTE)sourceFormat=format==PIXEL_RGB?SDL_PIXELFORMAT_RGB24:SDL_PIXELFORMAT_RGBA32;
    else if(type==PIXEL_UNSIGNED_SHORT_5_6_5)sourceFormat=SDL_PIXELFORMAT_RGB565;
    else if(type==PIXEL_UNSIGNED_SHORT_5_5_5_1)sourceFormat=SDL_PIXELFORMAT_RGBA5551;
    else sourceFormat=SDL_PIXELFORMAT_RGBA4444;
    return SDL_ConvertPixels(width,height,sourceFormat,input,width*pixelBytes(format,type),
                             SDL_PIXELFORMAT_RGBA32,output,width*4)==0;
}
inline ZunVec4 projectClip(const ZunMatrix& modelview,const ZunMatrix& projection,
                          const float* xyz,float& viewZ) {
    const auto view=modelview*ZunVec4(xyz[0],xyz[1],xyz[2],1.f);
    viewZ=view.z;
    auto clip=projection*view;
    // OpenGL [-W,+W] -> GXM [0,+W]; leave XY/W homogeneous for GPU clipping.
    clip.z=(clip.z+clip.w)*.5f;
    return clip;
}
inline float fogFactor(float nearPlane,float farPlane,float viewZ) {
    const float extent=farPlane-nearPlane;
    // Do not clamp at vertices: ff.frag clamps the interpolated value.
    return extent!=0?(farPlane-viewZ)/extent:0.f;
}
}
