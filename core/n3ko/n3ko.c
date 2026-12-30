/* SPDX-License-Identifier: Apache-2.0
 * Copyright (c) 2026 n3kosempai */
/* n3ko Scaler 1.0 (diseño de n3ko): dilatación + depthclip en una pasada (fused.frag) y el upscale temporal de SGSR2
 * (Qualcomm, BSD-3). Cruceta arriba: cambia la pasada de entrada por el convert original de SGSR2, para comparar. */
#include <math.h>
#include "fx.h"
#include "sgsr2_convert_gsh.h"
#include "sgsr2_upscale_gsh.h"
#include "n3ko_fused_gsh.h"

#define HIST_FMT SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT
#define MDA_FMT SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT

typedef struct   /* std140, igual que el bloque Params de los shaders */
{
    float clipToPrevClip[4][4];
    float renderSize[2], outputSize[2], renderSizeRcp[2], outputSizeRcp[2], jitterOffset[2], scaleRatio[2];
    float cameraFovAngleHor, minLerpContribution, reset;
    Uint32 bSameCamera;
} Params;

static SDL_GPUGraphicsPipeline *p_conv, *p_fused, *p_up;
static bool g_original;   /* false: n3ko; true: convert de SGSR2 */
static SDL_GPUTexture *t_mda, *t_hist[2];

static void create(const FxFrame *f)
{
    (void)f;
    const SDL_GPUTextureFormat a = MDA_FMT, b = HIST_FMT;
    p_conv = fx_pipeline(sgsr2_convert_gsh, sizeof(sgsr2_convert_gsh), 2, &a, 1);
    p_fused = fx_pipeline(n3ko_fused_gsh, sizeof(n3ko_fused_gsh), 2, &a, 1);
    p_up = fx_pipeline(sgsr2_upscale_gsh, sizeof(sgsr2_upscale_gsh), 3, &b, 1);
}
static void resize(const FxFrame *f)
{
    t_hist[0] = fx_target(f->out_w, f->out_h, HIST_FMT);
    t_hist[1] = fx_target(f->out_w, f->out_h, HIST_FMT);
    t_mda = fx_target(f->in_w, f->in_h, MDA_FMT);
    /* historia a cero: un NaN en memoria sin inicializar se propagaría para siempre */
    SDL_GPUCommandBuffer *cb = SDL_AcquireGPUCommandBuffer(f->dev);
    for (int i = 0; i < 2; i++) {
        SDL_GPUColorTargetInfo ct;
        SDL_zero(ct);
        ct.texture = t_hist[i];
        ct.load_op = SDL_GPU_LOADOP_CLEAR;
        ct.store_op = SDL_GPU_STOREOP_STORE;
        SDL_EndGPURenderPass(SDL_BeginGPURenderPass(cb, &ct, 1, NULL));
    }
    SDL_SubmitGPUCommandBuffer(cb);
}
static void release(const FxFrame *f)
{
    SDL_ReleaseGPUTexture(f->dev, t_hist[0]);
    SDL_ReleaseGPUTexture(f->dev, t_hist[1]);
    SDL_ReleaseGPUTexture(f->dev, t_mda);
}
static void fill(const FxFrame *f, Params *p)
{
    SDL_zerop(p);
    for (int i = 0; i < 4; i++) p->clipToPrevClip[i][i] = 1.0f;   /* cámara fija */
    p->renderSize[0] = (float)f->in_w;   p->renderSize[1] = (float)f->in_h;
    p->outputSize[0] = (float)f->out_w;  p->outputSize[1] = (float)f->out_h;
    p->renderSizeRcp[0] = 1.0f / f->in_w;  p->renderSizeRcp[1] = 1.0f / f->in_h;
    p->outputSizeRcp[0] = 1.0f / f->out_w; p->outputSizeRcp[1] = 1.0f / f->out_h;
    p->jitterOffset[0] = f->jitter[0];   p->jitterOffset[1] = f->jitter[1];
    const float area = ((float)f->out_w * f->out_h) / ((float)f->in_w * f->in_h);
    p->scaleRatio[0] = (float)f->out_w / f->in_w;
    p->scaleRatio[1] = SDL_min(20.0f, powf(area, 3.0f));
    p->cameraFovAngleHor = tanf(0.5235988f) * f->in_w / f->in_h;   /* tan(60°/2) * aspecto */
    p->minLerpContribution = f->frame > 5 ? 0.3f : 0.0f;
    p->reset = f->frame == 0 ? 1.0f : 0.0f;
    p->bSameCamera = 1;
}
static void pass(SDL_GPUCommandBuffer *cb, const FxFrame *f, int i)
{
    Params p;
    fill(f, &p);
    if (i == 0) {
        SDL_GPUTexture *src[2] = {f->depth, f->velocity};
        if (g_original) {
            fx_draw(cb, p_conv, &t_mda, 1, src, 2, f->linear, &p, sizeof(p));
        } else {
            const float u[4] = {(float)f->in_w, (float)f->in_h, p.cameraFovAngleHor, 0.0f};
            fx_draw(cb, p_fused, &t_mda, 1, src, 2, f->linear, u, sizeof(u));
        }
    } else {
        SDL_GPUTexture *src[3] = {t_hist[(f->frame + 1) & 1], t_mda, f->color};
        fx_draw(cb, p_up, &t_hist[f->frame & 1], 1, src, 3, f->linear, &p, sizeof(p));
    }
}
static SDL_GPUTexture *output(const FxFrame *f) { return t_hist[f->frame & 1]; }

static bool button(SDL_GamepadButton b)
{
    if (b != SDL_GAMEPAD_BUTTON_DPAD_UP) return false;
    g_original = !g_original;
    return true;
}
static const char *status(void)
{
    return g_original ? "CRUCETA ARRIBA: ENTRADA = CONVERT DE GSR 2" : "CRUCETA ARRIBA: ENTRADA = N3KO (DILATACION + DEPTHCLIP)";
}

const Fx fx = {"N3KO SCALER 1.0", "n3ko", true, 2, {"ENTRADA", "UPSCALE"}, create, resize, release, pass, output, button, status};
