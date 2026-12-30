#version 450
#extension GL_GOOGLE_include_directive : require
/* Entrada de las técnicas espaciales y referencia nativa: antialiasing de 4 muestras (FSR 1.0 lo exige). */
layout(set = 3, binding = 0) uniform U { vec4 size; vec4 anim; };   /* anim.x = fotograma */
layout(location = 0) out vec4 o;
#include "scene.glsl"
void main()
{
    const vec2 k[4] = vec2[4](vec2(-0.125, -0.375), vec2(0.375, -0.125), vec2(0.125, 0.375), vec2(-0.375, 0.125));
    vec3 c = vec3(0.0);
    float d; vec2 p;
    for (int i = 0; i < 4; i++)
        c += shade((gl_FragCoord.xy + k[i]) / size.xy * vec2(1280.0, 720.0), anim.x, d, p);
    o = vec4(c * 0.25, 1.0);
}
