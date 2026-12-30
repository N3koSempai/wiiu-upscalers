#version 450
#extension GL_GOOGLE_include_directive : require
layout(set = 2, binding = 0) uniform sampler2D tex;
layout(set = 3, binding = 0) uniform U { uvec4 con0; uvec4 con1; uvec4 con2; uvec4 con3; };
layout(location = 0) out vec4 o;
#define A_GPU 1
#define A_GLSL 1
#include "ffx_a.h"
#define FSR_EASU_F 1
AF4 gatherF(AF2 p, int ch)
{
    ivec2 m = textureSize(tex, 0) - 1;
    ivec2 i = ivec2(floor(p * vec2(m + 1) - 0.5));
    return vec4(texelFetch(tex, clamp(i + ivec2(0, 1), ivec2(0), m), 0)[ch],
                texelFetch(tex, clamp(i + ivec2(1, 1), ivec2(0), m), 0)[ch],
                texelFetch(tex, clamp(i + ivec2(1, 0), ivec2(0), m), 0)[ch],
                texelFetch(tex, clamp(i, ivec2(0), m), 0)[ch]);
}
AF4 FsrEasuRF(AF2 p) { return gatherF(p, 0); }
AF4 FsrEasuGF(AF2 p) { return gatherF(p, 1); }
AF4 FsrEasuBF(AF2 p) { return gatherF(p, 2); }
#include "ffx_fsr1.h"
void main()
{
    AF3 c;
    FsrEasuF(c, AU2(gl_FragCoord.xy), con0, con1, con2, con3);
    o = vec4(c, 1.0);
}
