/* SPDX-License-Identifier: Apache-2.0
 * Copyright (c) 2026 n3kosempai */
/* Interfaz común de las técnicas de reescalado. Cada técnica vive en core/<nombre>/ y solo conoce esta cabecera. */
#ifndef FX_H
#define FX_H
#include <SDL3/SDL.h>

typedef struct
{
    SDL_GPUDevice *dev;
    SDL_GPUSampler *linear;
    Uint32 in_w, in_h, out_w, out_h;
    SDL_GPUTexture *color;              /* entrada a resolución de render */
    SDL_GPUTexture *depth, *velocity;   /* solo para técnicas temporales */
    float jitter[2];                    /* en píxeles de entrada, [-0.5, 0.5) */
    Uint32 frame;                       /* fotogramas desde el último reinicio */
} FxFrame;

typedef struct
{
    const char *name, *tag;
    bool temporal;                      /* necesita jitter, profundidad, vectores e historia */
    int npass;
    const char *pass_name[8];
    void (*create)(const FxFrame *f);   /* tuberías (una vez) */
    void (*resize)(const FxFrame *f);   /* targets propios */
    void (*release)(const FxFrame *f);
    void (*pass)(SDL_GPUCommandBuffer *cb, const FxFrame *f, int i);
    SDL_GPUTexture *(*output)(const FxFrame *f);
    /* opcionales: interruptores propios. button devuelve true si cambió algo (se vuelve a medir) */
    bool (*button)(SDL_GamepadButton b);
    const char *(*status)(void);
} Fx;

extern const Fx fx;                     /* cada app enlaza exactamente una técnica */

/* ayudantes (implementados en el banco) */
SDL_GPUGraphicsPipeline *fx_pipeline(const unsigned char *gsh, size_t len, Uint32 nsamp, const SDL_GPUTextureFormat *fmt, Uint32 ntarget);
SDL_GPUTexture *fx_target(Uint32 w, Uint32 h, SDL_GPUTextureFormat fmt);
void fx_draw(SDL_GPUCommandBuffer *cb, SDL_GPUGraphicsPipeline *p, SDL_GPUTexture *const *dst, Uint32 ndst,
             SDL_GPUTexture *const *src, Uint32 nsrc, SDL_GPUSampler *smp, const void *u, Uint32 usize);
#endif
