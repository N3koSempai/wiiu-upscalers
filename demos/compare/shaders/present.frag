#version 450
/* Composición final: izquierda = a, derecha = b, línea divisoria; zoom opcional sobre el centro de cada mitad. */
layout(set = 2, binding = 0) uniform sampler2D a;
layout(set = 2, binding = 1) uniform sampler2D b;
layout(set = 3, binding = 0) uniform U { vec4 p; };   /* x = corte (0..1), y = zoom */
layout(location = 0) out vec4 o;
void main()
{
    ivec2 s = textureSize(a, 0);
    vec2 f = gl_FragCoord.xy;
    bool left = f.x < p.x * float(s.x);
    vec2 t = f;
    if (p.y > 1.0) t = (f - vec2(s) * 0.5) / p.y + vec2(s) * 0.5;   /* texelFetch: sin filtrar */
    ivec2 i = clamp(ivec2(t), ivec2(0), s - 1);
    vec3 c = left ? texelFetch(a, i, 0).rgb : texelFetch(b, i, 0).rgb;
    if (abs(f.x - p.x * float(s.x)) < 1.0) c = vec3(1.0, 1.0, 0.0);
    o = vec4(c, 1.0);
}
