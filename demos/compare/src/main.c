/* SPDX-License-Identifier: Apache-2.0
 * Copyright (c) 2026 n3kosempai */
/* Banco común de comparación: cada app = este archivo + una técnica de core/.
 * Escena animada -> técnica -> pantalla, comparada con bilineal y con el render nativo (4 muestras).
 * A: vista · B: preset · X: zoom · Y: texto · +: pausar la animación · cruceta: mover el corte.
 * Los tiempos se miden al arrancar y al cambiar de preset, y se escriben en sd:/wiiu/compare_<tecnica>.txt */
#include <math.h>
#include "suite.h"
#include <coreinit/debug.h>
#include "fx.h"

#include "font.h"
#include "col_gsh.h"
#include "scene_gsh.h"
#include "scene_t0_gsh.h"
#include "scene_t1_gsh.h"
#include "scene_t2_gsh.h"
#include "bilinear_gsh.h"
#include "present_gsh.h"

#define BENCH_PASSES 16
#define BENCH_REPS 5
#define UNORM SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM

static Uint32 OUT_W = 1280, OUT_H = 720;
static const float kFactor[] = {1.3f, 1.5f, 1.7f, 2.0f};
static const char *kFactorName[] = {"ULTRA QUALITY 1.3X", "QUALITY 1.5X", "BALANCED 1.7X", "PERFORMANCE 2X"};

static SDL_GPUGraphicsPipeline *p_scene, *p_scene_t[3], *p_bil, *g_present;
static SDL_GPUTexture *g_native, *g_bil;
static FxFrame F;
static int g_res_i = 1;
static double g_ms[8], g_ms_bil;
static Uint32 g_anim;              /* fotograma de la animación (se congela en pausa) */

static void SDLCALL log_out(void *ud, int cat, SDL_LogPriority pr, const char *msg)
{
    (void)ud; (void)cat; (void)pr;
    OSReport("%s\n", msg);
}

SDL_GPUGraphicsPipeline *fx_pipeline(const unsigned char *code, size_t len, Uint32 nsamp, const SDL_GPUTextureFormat *fmt, Uint32 ntarget)
{
    SDL_GPUShader *vs = mk_shader(code, len, SDL_GPU_SHADERSTAGE_VERTEX, 0, 0);
    SDL_GPUShader *fs = mk_shader(code, len, SDL_GPU_SHADERSTAGE_FRAGMENT, nsamp, 1);
    SDL_GPUColorTargetDescription cd[3];
    SDL_zero(cd);
    for (Uint32 i = 0; i < ntarget; i++) cd[i].format = fmt[i];
    SDL_GPUGraphicsPipelineCreateInfo pi;
    SDL_zero(pi);
    pi.vertex_shader = vs;
    pi.fragment_shader = fs;
    pi.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
    pi.multisample_state.sample_count = SDL_GPU_SAMPLECOUNT_1;
    pi.target_info.color_target_descriptions = cd;
    pi.target_info.num_color_targets = ntarget;
    SDL_GPUGraphicsPipeline *p = SDL_CreateGPUGraphicsPipeline(S.dev, &pi);
    if (!p) SDL_Log("ERROR pipeline: %s", SDL_GetError());
    return p;
}

SDL_GPUTexture *fx_target(Uint32 w, Uint32 h, SDL_GPUTextureFormat fmt)
{
    SDL_GPUTexture *t = mk_rt(w, h, fmt, 0);
    if (!t) SDL_Log("ERROR textura %ux%u: %s", (unsigned)w, (unsigned)h, SDL_GetError());
    return t;
}

void fx_draw(SDL_GPUCommandBuffer *cb, SDL_GPUGraphicsPipeline *p, SDL_GPUTexture *const *dst, Uint32 ndst,
             SDL_GPUTexture *const *src, Uint32 nsrc, SDL_GPUSampler *smp, const void *u, Uint32 usize)
{
    SDL_GPUColorTargetInfo ct[3];
    SDL_zero(ct);
    for (Uint32 i = 0; i < ndst; i++) {
        ct[i].texture = dst[i];
        ct[i].load_op = SDL_GPU_LOADOP_DONT_CARE;
        ct[i].store_op = SDL_GPU_STOREOP_STORE;
    }
    SDL_GPURenderPass *rp = SDL_BeginGPURenderPass(cb, ct, ndst, NULL);
    SDL_BindGPUGraphicsPipeline(rp, p);
    SDL_GPUTextureSamplerBinding b[3];
    for (Uint32 i = 0; i < nsrc; i++) b[i] = (SDL_GPUTextureSamplerBinding){src[i], smp};
    if (nsrc) SDL_BindGPUFragmentSamplers(rp, 0, b, nsrc);
    SDL_PushGPUFragmentUniformData(cb, 0, u, usize);
    SDL_DrawGPUPrimitives(rp, 3, 1, 0, 0);
    SDL_EndGPURenderPass(rp);
}

static float halton(int i, int base)
{
    float f = 1.0f, r = 0.0f;
    for (; i > 0; i /= base) {
        f /= base;
        r += f * (float)(i % base);
    }
    return r;
}

static void draw_input(SDL_GPUCommandBuffer *cb)
{
    float u[8] = {(float)F.in_w, (float)F.in_h, 0, 0, (float)g_anim, 0, 0, 0};
    if (fx.temporal) {
        F.jitter[0] = halton((int)(F.frame % 32) + 1, 2) - 0.5f;
        F.jitter[1] = halton((int)(F.frame % 32) + 1, 3) - 0.5f;
        u[5] = F.jitter[0];
        u[6] = F.jitter[1];
        SDL_GPUTexture *dst[3] = {F.color, F.depth, F.velocity};
        for (int i = 0; i < 3; i++) {
            fx_draw(cb, p_scene_t[i], &dst[i], 1, NULL, 0, NULL, u, sizeof(u));
        }
    } else {
        fx_draw(cb, p_scene, &F.color, 1, NULL, 0, NULL, u, sizeof(u));
    }
}

static void draw_refs(SDL_GPUCommandBuffer *cb, bool native)
{
    const float u[8] = {(float)OUT_W, (float)OUT_H, 0, 0, (float)g_anim, 0, 0, 0};
    /* la entrada temporal se dibuja desplazada por el jitter: el bilineal lo compensa para no vibrar */
    const float b[8] = {(float)OUT_W, (float)OUT_H, 0, 0, fx.temporal ? F.jitter[0] / F.in_w : 0.0f, fx.temporal ? F.jitter[1] / F.in_h : 0.0f, 0, 0};
    fx_draw(cb, p_bil, &g_bil, 1, &F.color, 1, F.linear, b, sizeof(b));
    if (native) fx_draw(cb, p_scene, &g_native, 1, NULL, 0, NULL, u, sizeof(u));
}

/* Envía y espera a la GPU; devuelve milisegundos de reloj de pared. */
static double submit_wait(SDL_GPUCommandBuffer *cb, Uint64 t0)
{
    SDL_GPUFence *f = SDL_SubmitGPUCommandBufferAndAcquireFence(cb);
    if (f) {
        SDL_WaitForGPUFences(S.dev, true, &f, 1);
        SDL_ReleaseGPUFence(S.dev, f);
    }
    return (double)(SDL_GetPerformanceCounter() - t0) * 1000.0 / (double)SDL_GetPerformanceFrequency();
}

static double time_passes(int which, int n)   /* which < 0: bilineal */
{
    double best = 1e9;
    for (int r = 0; r < BENCH_REPS; r++) {
        SDL_WaitForGPUIdle(S.dev);
        Uint64 t0 = SDL_GetPerformanceCounter();
        SDL_GPUCommandBuffer *cb = SDL_AcquireGPUCommandBuffer(S.dev);
        for (int i = 0; i < n; i++) {
            if (which < 0) draw_refs(cb, false);
            else fx.pass(cb, &F, which);
        }
        double ms = submit_wait(cb, t0);
        if (ms < best) {
            best = ms;
        }
    }
    return best;
}

static void setup_resolution(bool first)
{
    SDL_WaitForGPUIdle(S.dev);
    if (!first) {
        fx.release(&F);
        SDL_ReleaseGPUTexture(S.dev, F.color);
        if (fx.temporal) {
            SDL_ReleaseGPUTexture(S.dev, F.depth);
            SDL_ReleaseGPUTexture(S.dev, F.velocity);
        }
        SDL_ReleaseGPUTexture(S.dev, g_bil);
        SDL_ReleaseGPUTexture(S.dev, g_native);
    }
    F.in_w = (Uint32)(OUT_W / kFactor[g_res_i] + 0.5f);
    F.in_h = (Uint32)(OUT_H / kFactor[g_res_i] + 0.5f);
    F.frame = 0;
    /* orden de creación = prioridad para MEM1: primero lo que usa la técnica, las referencias al final */
    fx.resize(&F);
    F.color = fx_target(F.in_w, F.in_h, UNORM);
    if (fx.temporal) {
        F.depth = fx_target(F.in_w, F.in_h, SDL_GPU_TEXTUREFORMAT_R32_FLOAT);
        F.velocity = fx_target(F.in_w, F.in_h, SDL_GPU_TEXTUREFORMAT_R16G16_UNORM);
    }
    g_bil = fx_target(OUT_W, OUT_H, UNORM);
    g_native = fx_target(OUT_W, OUT_H, UNORM);

    SDL_GPUCommandBuffer *cb = SDL_AcquireGPUCommandBuffer(S.dev);
    draw_input(cb);
    for (int i = 0; i < fx.npass; i++) fx.pass(cb, &F, i);
    submit_wait(cb, SDL_GetPerformanceCounter());

    /* Coste por pasada: (t de 16 pasadas - t de un envío vacío) / 16, mínimo de 5 repeticiones. */
    F.frame = 100;   /* mide el caso estable, sin el reinicio de historia */
    double base = time_passes(-1, 0), total = 0;
    g_ms_bil = (time_passes(-1, BENCH_PASSES) - base) / BENCH_PASSES;
    for (int p = 0; p < fx.npass; p++) {
        g_ms[p] = SDL_max(0.0, (time_passes(p, BENCH_PASSES) - base) / BENCH_PASSES);
        total += g_ms[p];
    }
    F.frame = 0;

    char line[256];
    int n = SDL_snprintf(line, sizeof(line), "%s | %ux%u -> %ux%u | total %.3f ms | bilineal %.3f ms", fx.name,
                         (unsigned)F.in_w, (unsigned)F.in_h, (unsigned)OUT_W, (unsigned)OUT_H, total, g_ms_bil);
    for (int p = 0; p < fx.npass; p++) n += SDL_snprintf(line + n, sizeof(line) - n, " | %s %.3f", fx.pass_name[p], g_ms[p]);
    if (fx.status) n += SDL_snprintf(line + n, sizeof(line) - n, " | %s", fx.status());
    SDL_Log("%s", line);
    char path[96];
    SDL_snprintf(path, sizeof(path), "fs:/vol/external01/wiiu/compare_%s.txt", fx.tag);
    SDL_IOStream *io = SDL_IOFromFile(path, "a");
    if (io) {
        SDL_IOprintf(io, "%s\n", line);
        SDL_CloseIO(io);
    } else {
        SDL_Log("no se pudo escribir %s: %s", path, SDL_GetError());
    }
}

#ifndef START_VIEW
#define START_VIEW 0
#endif
int main(int argc, char **argv)
{
    (void)argc; (void)argv;
    SDL_SetLogOutputFunction(log_out, NULL);
    SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD);
    SDL_Window *win = SDL_CreateWindow("compare", (int)OUT_W, (int)OUT_H, 0);
#ifdef CEMU
    SDL_SetHint("SDL_GPU_GX2_UBO_INVALIDATE", "perpush");
#endif
    S.dev = SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_PRIVATE, false, "gx2");
    if (!win || !S.dev || !SDL_ClaimWindowForGPUDevice(S.dev, win)) {
        SDL_Log("ERROR: %s", SDL_GetError());
        return 2;
    }
    S.swap_fmt = SDL_GetGPUSwapchainTextureFormat(S.dev, win);

    const SDL_GPUTextureFormat f1 = UNORM, f3[3] = {UNORM, SDL_GPU_TEXTUREFORMAT_R32_FLOAT, SDL_GPU_TEXTUREFORMAT_R16G16_UNORM};
    p_scene = fx_pipeline(scene_gsh, sizeof(scene_gsh), 0, &f1, 1);
    p_scene_t[0] = fx_pipeline(scene_t0_gsh, sizeof(scene_t0_gsh), 0, &f3[0], 1);
    p_scene_t[1] = fx_pipeline(scene_t1_gsh, sizeof(scene_t1_gsh), 0, &f3[1], 1);
    p_scene_t[2] = fx_pipeline(scene_t2_gsh, sizeof(scene_t2_gsh), 0, &f3[2], 1);
    p_bil = fx_pipeline(bilinear_gsh, sizeof(bilinear_gsh), 1, &f1, 1);
    g_present = fx_pipeline(present_gsh, sizeof(present_gsh), 2, &S.swap_fmt, 1);

    SDL_GPUSamplerCreateInfo si;
    SDL_zero(si);
    si.min_filter = si.mag_filter = SDL_GPU_FILTER_LINEAR;
    si.address_mode_u = si.address_mode_v = si.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    F.dev = S.dev;
    F.linear = SDL_CreateGPUSampler(S.dev, &si);
    {
        SDL_GPUCommandBuffer *cb = SDL_AcquireGPUCommandBuffer(S.dev);
        SDL_GPUTexture *sc = NULL;
        Uint32 w = 0, h = 0;
        if (SDL_WaitAndAcquireGPUSwapchainTexture(cb, win, &sc, &w, &h) && sc) {
            OUT_W = w;
            OUT_H = h;
        }
        SDL_SubmitGPUCommandBuffer(cb);
        SDL_Log("SWAPCHAIN %ux%u", (unsigned)OUT_W, (unsigned)OUT_H);
    }
    F.out_w = OUT_W;
    F.out_h = OUT_H;
    fx.create(&F);

    /* tubería del texto (la de gpu_suite: posición + color) */
    PipeCfg pc;
    SDL_zero(pc);
    pc.vs = mk_shader(col_gsh, col_gsh_len, SDL_GPU_SHADERSTAGE_VERTEX, 0, 1);
    pc.fs = mk_shader(col_gsh, col_gsh_len, SDL_GPU_SHADERSTAGE_FRAGMENT, 0, 1);
    pc.cfmt[0] = S.swap_fmt;
    SDL_GPUGraphicsPipeline *text_pipe = mk_pipe(&pc);
    g_q = (Vtx *)SDL_malloc((size_t)MAX_QUADS * 6 * sizeof(Vtx));
    float ident[16], white[4] = {1, 1, 1, 1};
    mat_trs(ident, 0, 0, 1, -1);   /* font.h asume el viewport sin invertir */

    setup_resolution(true);

    int view = START_VIEW;
    bool paused = false;
    bool zoom = false, overlay = true, dirty = true, run = true;
    float split = 0.5f;
    /* fotograma completo (escena + técnica + referencias + presentación), medido en vivo cada segundo */
    Uint64 fps_t0 = SDL_GetTicks();
    Uint32 fps_n = 0;
    double frame_ms = 0.0;
    SDL_GPUBuffer *text_vb = NULL;
    Uint32 text_nv = 0;
    while (run) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_EVENT_QUIT) {
                run = false;
            } else if (e.type == SDL_EVENT_GAMEPAD_ADDED) {
                SDL_OpenGamepad(e.gdevice.which);
            } else if (e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN) {
                SDL_Gamepad *gp = SDL_GetGamepadFromID(e.gbutton.which);
                SDL_GamepadButton btn = (SDL_GamepadButton)e.gbutton.button;
                switch (SDL_GetGamepadButtonLabel(gp, btn)) {
                case SDL_GAMEPAD_BUTTON_LABEL_A: view = (view + 1) % 3; break;
                case SDL_GAMEPAD_BUTTON_LABEL_B: g_res_i = (g_res_i + 1) % (int)SDL_arraysize(kFactor); setup_resolution(false); break;
                case SDL_GAMEPAD_BUTTON_LABEL_X: zoom = !zoom; break;
                case SDL_GAMEPAD_BUTTON_LABEL_Y: overlay = !overlay; break;
                default: break;
                }
                if (btn == SDL_GAMEPAD_BUTTON_START) paused = !paused;
                if (btn == SDL_GAMEPAD_BUTTON_DPAD_LEFT) split -= 0.1f;
                if (btn == SDL_GAMEPAD_BUTTON_DPAD_RIGHT) split += 0.1f;
                split = SDL_clamp(split, 0.0f, 1.0f);
                if (fx.button && fx.button(btn)) setup_resolution(false);
                dirty = true;
            }
        }

        fps_n++;
        const Uint64 now = SDL_GetTicks();
        if (now - fps_t0 >= 1000) {
            frame_ms = (double)(now - fps_t0) / fps_n;
            fps_t0 = now;
            fps_n = 0;
            dirty = true;
        }

        if (dirty) {
            char title[96];
            SDL_snprintf(title, sizeof(title), view == 0 ? "BILINEAL  /  %s" : view == 1 ? "%s  /  NATIVO" : "%s", fx.name);
            g_nq = 0;
            if (frame_ms > 0.0) text(20, 92, 2, 1, 0.8f, 0.4f, "FOTOGRAMA COMPLETO: %.1f MS  (%.0f FPS)", frame_ms, 1000.0 / frame_ms);
            if (fx.status) text(20, 70, 2, 0.5f, 0.9f, 1, "%s", fx.status());
            text(20, 16, 3, 1, 1, 0.3f, "%s", title);
            text(20, 48, 2, 1, 1, 1, "ENTRADA %uX%u  SALIDA %uX%u  %s  %s%s", (unsigned)F.in_w, (unsigned)F.in_h, (unsigned)OUT_W,
                 (unsigned)OUT_H, kFactorName[g_res_i], zoom ? "ZOOM 4X " : "", paused ? "PAUSA" : "");
            double total = 0;
            for (int p = 0; p < fx.npass; p++) {
                text(20, (fx.npass > 3 ? 554.0f : 610.0f) + 18.0f * (float)p, 2, 0.6f, 1, 0.6f, "%s: %.2f MS", fx.pass_name[p], g_ms[p]);
                total += g_ms[p];
            }
            text(20, fx.npass > 3 ? 682.0f : 660.0f, 2, 1, 1, 1, "TOTAL: %.2f MS   (BILINEAL: %.2f MS)", total, g_ms_bil);
            text(20, 702, 2, 0.7f, 0.7f, 0.7f, "A: VISTA  B: PRESET  X: ZOOM  Y: TEXTO  +: PAUSA");
            if (text_vb) {
                SDL_ReleaseGPUBuffer(S.dev, text_vb);
            }
            text_nv = (Uint32)g_nq * 6;
            text_vb = mk_buffer(SDL_GPU_BUFFERUSAGE_VERTEX, g_q, text_nv * (Uint32)sizeof(Vtx));
            dirty = false;
        }

        /* un envío para la escena y la técnica; otro para presentar */
        SDL_GPUCommandBuffer *work = SDL_AcquireGPUCommandBuffer(S.dev);
        draw_input(work);
        for (int i = 0; i < fx.npass; i++) fx.pass(work, &F, i);
        if (view != 2) draw_refs(work, view == 1);
        SDL_SubmitGPUCommandBuffer(work);
        SDL_GPUTexture *tech = fx.output(&F);
        SDL_GPUTexture *left = view == 0 ? g_bil : tech;
        SDL_GPUTexture *right = view == 1 ? g_native : tech;

        SDL_GPUCommandBuffer *cb = SDL_AcquireGPUCommandBuffer(S.dev);
        SDL_GPUTexture *sc = NULL;
        SDL_WaitAndAcquireGPUSwapchainTexture(cb, win, &sc, NULL, NULL);
        if (sc) {
            SDL_GPUColorTargetInfo ct;
            SDL_zero(ct);
            ct.texture = sc;
            ct.load_op = SDL_GPU_LOADOP_DONT_CARE;
            ct.store_op = SDL_GPU_STOREOP_STORE;
            SDL_GPURenderPass *rp = SDL_BeginGPURenderPass(cb, &ct, 1, NULL);
            SDL_BindGPUGraphicsPipeline(rp, g_present);
            SDL_GPUTextureSamplerBinding tb[2] = {{left, F.linear}, {right, F.linear}};
            SDL_BindGPUFragmentSamplers(rp, 0, tb, 2);
            const float p[4] = {split, zoom ? 4.0f : 1.0f, 0, 0};
            SDL_PushGPUFragmentUniformData(cb, 0, p, sizeof(p));
            SDL_DrawGPUPrimitives(rp, 3, 1, 0, 0);
            if (overlay && text_nv) {
                SDL_BindGPUGraphicsPipeline(rp, text_pipe);
                SDL_GPUBufferBinding vb = {text_vb, 0};
                SDL_BindGPUVertexBuffers(rp, 0, &vb, 1);
                SDL_PushGPUVertexUniformData(cb, 0, ident, sizeof(ident));
                SDL_PushGPUFragmentUniformData(cb, 0, white, sizeof(white));
                SDL_DrawGPUPrimitives(rp, text_nv, 1, 0, 0);
            }
            SDL_EndGPURenderPass(rp);
        }
        SDL_SubmitGPUCommandBuffer(cb);
        F.frame++;
        if (!paused) g_anim++;
    }
    SDL_WaitForGPUIdle(S.dev);
    SDL_DestroyGPUDevice(S.dev);
    SDL_Quit();
    return 0;
}
