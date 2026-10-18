// TH06 Vita: AnmManager::CopySurface(Rect)ToBackBuffer (title, menus, result
// screen, music room, ending). The inherited path makes a texture from the
// whole surface, converts and uploads it, draws it and destroys it every frame
// (1.2-3.3 MB a frame: the title ran at 19-44 fps on a Vita that runs the game
// itself at 60). As in the PSP port (th06_psp psp/platform_hooks.cpp, its GE
// surface cache): one texture per surface slot, made again only when the
// surface's pixels change; the drawing is the same quad. Also as there, the
// quad's UVs follow the requested source rectangle (the inherited path always
// used the whole surface, which breaks the ending's scrolling 640x780 image).
// CopySurfaceToBackBuffer calls CopySurfaceRectToBackBuffer inside the same
// translation unit, where --wrap cannot reach, so both entry points are wrapped.
// A surface only changes by LoadSurface/ReleaseSurface (all their callers are in
// other translation units), wrapped here to count a generation per slot: the
// texture is remade when the generation moves, with no per-frame compare.
#include "AnmManager.hpp"
#include "GameWindow.hpp"
#include "graphics/GfxInterface.hpp"
#include <SDL2/SDL_surface.h>
#include <cstring>
#include <vector>

namespace {
struct CachedSurface {
    SDL_Surface *surface = nullptr;
    GfxTextureHandle handle{0};
    int width = 0, height = 0;
    unsigned generation = 0;
};
CachedSurface cache[32];
unsigned generation[32];   // bumped by every LoadSurface/ReleaseSurface of the slot
std::vector<u8> scratch;

unsigned bitCeil(unsigned value) { unsigned result = 1; while (result < value) result <<= 1; return result; }

// The surface's rows, tightly packed (AnmManager::ExtractSurfacePixels's layout).
void tightRows(SDL_Surface *source, std::vector<u8> &out) {
    const int rowBytes = source->w * 3;
    out.resize(size_t(rowBytes) * source->h);
    SDL_LockSurface(source);
    const auto *row = static_cast<const u8 *>(source->pixels);
    for (int y = 0; y < source->h; ++y) std::memcpy(out.data() + size_t(y) * rowBytes, row + size_t(y) * source->pitch, rowBytes);
    SDL_UnlockSurface(source);
}
}

extern "C" void __wrap__ZN10AnmManager27CopySurfaceRectToBackBufferEiiiiiii(AnmManager *manager, int surfaceIdx, int dstX, int dstY,
                                                                          int rectLeft, int rectTop, int rectWidth, int rectHeight)
{
    if (manager == nullptr || surfaceIdx < 0 || surfaceIdx >= 32 || rectWidth <= 0 || rectHeight <= 0)
        return;
    SDL_Surface *source = manager->surfaces[surfaceIdx];
    if (source == nullptr || source->format == nullptr || source->format->BytesPerPixel != 3)
        return;

    ZunViewport originalViewport;
    originalViewport.Get();
    ZunViewport fullscreenViewport;
    fullscreenViewport.x = 0;
    fullscreenViewport.y = 0;
    fullscreenViewport.width = GAME_WINDOW_WIDTH;
    fullscreenViewport.height = GAME_WINDOW_HEIGHT;
    fullscreenViewport.minZ = 0.0f;
    fullscreenViewport.maxZ = 1.0f;
    fullscreenViewport.Set();
    manager->SetProjectionMode(PROJECTION_MODE_ORTHOGRAPHIC);

    auto &entry = cache[surfaceIdx];
    const unsigned textureWidth = bitCeil(unsigned(source->w)), textureHeight = bitCeil(unsigned(source->h));
    const bool same = entry.handle.id != 0 && entry.surface == source && entry.width == source->w &&
                      entry.height == source->h && entry.generation == generation[surfaceIdx];
    if (same) {
        manager->SetCurrentTexture(entry.handle);
    } else {
        if (entry.handle.id != 0) {
            manager->SetCurrentTexture(GfxTextureHandle{0});
            g_GfxBackend->DeleteTexture(entry.handle);
        }
        tightRows(source, scratch);
        manager->CreateTextureObject();   // binds it as the current texture
        g_GfxBackend->SetTextureImage(textureWidth, textureHeight, PIXEL_RGB, PIXEL_UNSIGNED_BYTE, nullptr);
        g_GfxBackend->SetTextureSubImage(0, 0, source->w, source->h, scratch.data());
        entry.handle = manager->currentTextureHandle;
        entry.surface = source;
        entry.width = source->w;
        entry.height = source->h;
        entry.generation = generation[surfaceIdx];
    }

    VertexTex1DiffuseXyz vertices[4];
    vertices[0].position = ZunVec3(float(dstX), float(dstY), 0.0f);
    vertices[1].position = ZunVec3(float(dstX + rectWidth), float(dstY), 0.0f);
    vertices[2].position = ZunVec3(float(dstX), float(dstY + rectHeight), 0.0f);
    vertices[3].position = ZunVec3(float(dstX + rectWidth), float(dstY + rectHeight), 0.0f);
    const float u0 = float(rectLeft) / textureWidth, v0 = float(rectTop) / textureHeight;
    const float u1 = float(rectLeft + rectWidth) / textureWidth, v1 = float(rectTop + rectHeight) / textureHeight;
    vertices[0].textureUV = ZunVec2(u0, v0);
    vertices[1].textureUV = ZunVec2(u1, v0);
    vertices[2].textureUV = ZunVec2(u0, v1);
    vertices[3].textureUV = ZunVec2(u1, v1);

    manager->SetVertexAttributes(VERTEX_ATTR_TEX_COORD);
    manager->SetAttributePointer(VERTEX_ARRAY_POSITION, sizeof(vertices[0]), &vertices[0].position);
    manager->SetAttributePointer(VERTEX_ARRAY_TEX_COORD, sizeof(vertices[0]), &vertices[0].textureUV);
    manager->SetColorOp(COMPONENT_ALPHA, COLOR_OP_REPLACE);
    manager->SetColorOp(COMPONENT_RGB, COLOR_OP_REPLACE);
    manager->SetDepthMask(false);
    manager->SetDepthFunc(DEPTH_FUNC_ALWAYS);
    manager->BackendDrawCall();
    manager->SetColorOp(COMPONENT_ALPHA, COLOR_OP_MODULATE);
    manager->SetColorOp(COMPONENT_RGB, COLOR_OP_MODULATE);
    // The texture stays (cache); the engine's state is left as the inherited path leaves it.
    manager->SetCurrentSprite(nullptr);
    manager->SetCurrentTexture(GfxTextureHandle{0});
    manager->SetCurrentBlendMode(0xff);
    originalViewport.Set();
}

extern "C" void __wrap__ZN10AnmManager23CopySurfaceToBackBufferEiiiii(AnmManager *manager, int surfaceIdx, int srcX, int srcY,
                                                                    int dstX, int dstY)
{
    if (manager == nullptr || surfaceIdx < 0 || surfaceIdx >= 32)
        return;
    SDL_Surface *source = manager->surfaces[surfaceIdx];
    if (source == nullptr)
        return;
    __wrap__ZN10AnmManager27CopySurfaceRectToBackBufferEiiiiiii(manager, surfaceIdx, dstX, dstY, srcX, srcY,
                                                                source->w - srcX, source->h - srcY);
}

extern "C" ZunResult __real__ZN10AnmManager11LoadSurfaceEiPKc(AnmManager *manager, int surfaceIdx, const char *path);
extern "C" ZunResult __wrap__ZN10AnmManager11LoadSurfaceEiPKc(AnmManager *manager, int surfaceIdx, const char *path)
{
    if (surfaceIdx >= 0 && surfaceIdx < 32) ++generation[surfaceIdx];
    return __real__ZN10AnmManager11LoadSurfaceEiPKc(manager, surfaceIdx, path);
}
extern "C" void __real__ZN10AnmManager14ReleaseSurfaceEi(AnmManager *manager, int surfaceIdx);
extern "C" void __wrap__ZN10AnmManager14ReleaseSurfaceEi(AnmManager *manager, int surfaceIdx)
{
    if (surfaceIdx >= 0 && surfaceIdx < 32) ++generation[surfaceIdx];
    __real__ZN10AnmManager14ReleaseSurfaceEi(manager, surfaceIdx);
}
