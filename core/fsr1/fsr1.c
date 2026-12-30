/* FSR 1.0 (AMD, MIT): EASU + RCAS. */
#include <math.h>
#include <stdlib.h>
#include "fx.h"
#define A_CPU 1
#include "ffx_a.h"
#include "ffx_fsr1.h"
#include "fsr1_easu_gsh.h"
#include "fsr1_rcas_gsh.h"

#define SHARPNESS 0.25f
static SDL_GPUGraphicsPipeline *p_easu, *p_rcas;
static SDL_GPUTexture *t_easu, *t_out;
static Uint32 con[4][4], rcon[4];
static const SDL_GPUTextureFormat FMT = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;

static void create(const FxFrame *f)
{
    (void)f;
    p_easu = fx_pipeline(fsr1_easu_gsh, sizeof(fsr1_easu_gsh), 1, &FMT, 1);
    p_rcas = fx_pipeline(fsr1_rcas_gsh, sizeof(fsr1_rcas_gsh), 1, &FMT, 1);
}
static void resize(const FxFrame *f)
{
    t_easu = fx_target(f->out_w, f->out_h, FMT);
    t_out = fx_target(f->out_w, f->out_h, FMT);
    FsrEasuCon(con[0], con[1], con[2], con[3], (AF1)f->in_w, (AF1)f->in_h, (AF1)f->in_w, (AF1)f->in_h, (AF1)f->out_w, (AF1)f->out_h);
    FsrRcasCon(rcon, SHARPNESS);
}
static void release(const FxFrame *f)
{
    SDL_ReleaseGPUTexture(f->dev, t_easu);
    SDL_ReleaseGPUTexture(f->dev, t_out);
}
static void pass(SDL_GPUCommandBuffer *cb, const FxFrame *f, int i)
{
    if (i == 0) {
        fx_draw(cb, p_easu, &t_easu, 1, &f->color, 1, f->linear, con, sizeof(con));
    } else {
        fx_draw(cb, p_rcas, &t_out, 1, &t_easu, 1, f->linear, rcon, sizeof(rcon));
    }
}
static SDL_GPUTexture *output(const FxFrame *f) { (void)f; return t_out; }

const Fx fx = {"FSR 1.0", "fsr1", false, 2, {"EASU", "RCAS"}, create, resize, release, pass, output};
