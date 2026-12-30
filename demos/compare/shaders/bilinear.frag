#version 450
layout(set = 2, binding = 0) uniform sampler2D tex;
layout(set = 3, binding = 0) uniform U { vec4 size; vec4 jit; };   /* jit.xy = jitter de la entrada, en uv */
layout(location = 0) out vec4 o;
void main() { o = vec4(textureLod(tex, gl_FragCoord.xy / size.xy + jit.xy, 0.0).rgb, 1.0); }
