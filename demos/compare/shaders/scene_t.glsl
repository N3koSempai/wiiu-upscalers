/* Entrada de las técnicas temporales: 1 muestra con jitter, más profundidad y vectores (codificados como espera SGSR2).
 * Un shader por salida (KIND: 0 color, 1 profundidad, 2 vectores): sin MRT, que Cemu no reproduce bien,
 * y sin rama por uniform, que daba colores erróneos en Cemu. */
layout(set = 3, binding = 0) uniform U { vec4 size; vec4 anim; };   /* anim.x = fotograma, anim.yz = jitter en píxeles */
layout(location = 0) out vec4 o;
#include "scene.glsl"
void main()
{
    vec2 q = (gl_FragCoord.xy - anim.yz) / size.xy * vec2(1280.0, 720.0);
    float d; vec2 prev;
    vec3 c = shade(q, anim.x, d, prev);
    vec2 motion = 2.0 * (q - prev) / vec2(1280.0, 720.0);
#if KIND == 0
    o = vec4(c, 1.0);
#elif KIND == 1
    o = vec4(d);
#else
    o = vec4(motion * (0.499 * 0.5) + 32767.0 / 65535.0, 0.0, 1.0);
#endif
}
