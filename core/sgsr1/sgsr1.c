/* Snapdragon Game Super Resolution 1 (Qualcomm, BSD-3): una pasada espacial. */
#include "fx.h"
#include "sgsr1_sgsr1_gsh.h"

static SDL_GPUGraphicsPipeline *p;
static SDL_GPUTexture *t_out;
static const SDL_GPUTextureFormat FMT = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;

static void create(const FxFrame *f) { (void)f; p = fx_pipeline(sgsr1_sgsr1_gsh, sizeof(sgsr1_sgsr1_gsh), 1, &FMT, 1); }
static void resize(const FxFrame *f) { t_out = fx_target(f->out_w, f->out_h, FMT); }
static void release(const FxFrame *f) { SDL_ReleaseGPUTexture(f->dev, t_out); }
static void pass(SDL_GPUCommandBuffer *cb, const FxFrame *f, int i)
{
    (void)i;
    const float u[8] = {1.0f / f->in_w, 1.0f / f->in_h, (float)f->in_w, (float)f->in_h, (float)f->out_w, (float)f->out_h, 0, 0};
    fx_draw(cb, p, &t_out, 1, &f->color, 1, f->linear, u, sizeof(u));
}
static SDL_GPUTexture *output(const FxFrame *f) { (void)f; return t_out; }

const Fx fx = {"SNAPDRAGON GSR 1", "sgsr1", false, 1, {"ESCALADO"}, create, resize, release, pass, output};
