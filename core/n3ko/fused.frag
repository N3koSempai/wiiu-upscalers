#version 450
// SPDX-License-Identifier: Apache-2.0 AND BSD-3-Clause AND MIT
// Copyright (c) 2026 n3kosempai. Depthclip: (c) 2024 Qualcomm (BSD-3). Dilation after Arm ASR / AMD FSR 2 (MIT).
/* n3ko Scaler 1.0: Reconstruct (dilatación de Arm ASR, MIT) + depthclip (SGSR2 convert, Qualcomm, BSD-3) en una pasada
 * a resolución de entrada. Salida compatible con el upscale de SGSR2: movimiento (xy) y depthclip (z).
 * Las 16 profundidades se leen una sola vez; las 9 de la dilatación son parte de ellas. */
layout(set = 2, binding = 0) uniform sampler2D r_depth;
layout(set = 2, binding = 1) uniform sampler2D r_velocity;
layout(set = 3, binding = 0) uniform U { vec4 sz; };   /* xy = entrada, z = cameraFovAngleHor */
layout(location = 0) out vec4 o;

void main()
{
    ivec2 p = ivec2(gl_FragCoord.xy), m = ivec2(sz.xy) - 1;
#define D(i, j) texelFetch(r_depth, clamp(p + ivec2(i, j), ivec2(0), m), 0).x
    float a0 = D(-1, -1), a1 = D(0, -1), a2 = D(1, -1), a3 = D(2, -1);
    float b0 = D(-1, 0), b1 = D(0, 0), b2 = D(1, 0), b3 = D(2, 0);
    float c0 = D(-1, 1), c1 = D(0, 1), c2 = D(1, 1), c3 = D(2, 1);
    float e0 = D(-1, 2), e1 = D(0, 2), e2 = D(1, 2), e3 = D(2, 2);

    /* Reconstruct: el movimiento del vecino 3x3 más cercano a la cámara */
    float z = b1;
    ivec2 n = ivec2(0);
#define NEAR(v, x, y) if (v < z) { z = v; n = ivec2(x, y); }
    NEAR(a0, -1, -1) NEAR(a1, 0, -1) NEAR(a2, 1, -1)
    NEAR(b0, -1, 0) NEAR(b2, 1, 0)
    NEAR(c0, -1, 1) NEAR(c1, 0, 1) NEAR(c2, 1, 1)
    vec2 ev = texelFetch(r_velocity, clamp(p + n, ivec2(0), m), 0).xy;
    vec2 motion = (ev - 32767.0 / 65535.0) / (0.499 * 0.5);

    /* depthclip de SGSR2: los mismos téxeles que sus 4 gather */
    float maxC = min(min(a1, a2), min(e1, e2));
    float depthclip = 0.0;
    if (maxC < 1.0 - 1.0e-05) {
        float q0 = min(min(a0, a1), min(b0, b1)), q1 = min(min(a2, a3), min(b2, b3));
        float q2 = min(min(c0, c1), min(e0, e1)), q3 = min(min(c2, c3), min(e2, e3));
        float sep = 1.37e-05 * sz.z * length(sz.xy) * (1.0 - maxC);
        const float EPS = 1.19e-07;
        float w = clamp(sep / (abs(maxC - q0) + EPS), 0.0, 1.0) + clamp(sep / (abs(maxC - q1) + EPS), 0.0, 1.0)
                + clamp(sep / (abs(maxC - q2) + EPS), 0.0, 1.0) + clamp(sep / (abs(maxC - q3) + EPS), 0.0, 1.0);
        depthclip = clamp(1.0 - w * 0.25, 0.0, 1.0);
    }
    o = vec4(motion, depthclip, 0.0);
}
