#!/usr/bin/env python3
"""Genera los shaders de SGSR para Wii U a partir de los originales de Qualcomm (core/*/original), sin tocar el algoritmo.
Cambios: convención de bindings de SDL_gpu, coordenadas desde gl_FragCoord y textureGather sustituido por texelFetch
(el gather por componente falla en la consola)."""
import pathlib, re
root = pathlib.Path(__file__).parent

def sub(s, a, b, n=1):
    assert s.count(a) == n, (a, s.count(a))
    return s.replace(a, b)

def header(s):
    s = re.sub(r"#version \d+ es", "#version 450", s)
    s = re.sub(r"^precision .*\n", "", s, flags=re.M)
    s = re.sub(r"\b(highp|mediump|lowp) ", "", s)   # calificadores de GLES: la GPU trabaja en fp32
    return s.replace("#version 450", "#version 450\n// Adaptado por core/adapt_gsr.py: NO editar a mano.", 1)

GATHER = """/* mismo orden de texels que textureGather: (0,1) (1,1) (1,0) (0,0) */
vec4 gatherCh(%s tex, vec2 uv, int ch)
{
    ivec2 m = textureSize(tex, 0) - 1;
    ivec2 i = ivec2(floor(uv * vec2(m + 1) - 0.5));
    return vec4(texelFetch(tex, clamp(i + ivec2(0, 1), ivec2(0), m), 0)[ch],
                texelFetch(tex, clamp(i + ivec2(1, 1), ivec2(0), m), 0)[ch],
                texelFetch(tex, clamp(i + ivec2(1, 0), ivec2(0), m), 0)[ch],
                texelFetch(tex, clamp(i, ivec2(0), m), 0)[ch]);
}
"""

# SGSR 1
s = header((root / "sgsr1/original/sgsr1_shader_mobile.frag").read_text())
a, b = s.index("#if defined(UseUniformBlock)"), s.index("layout(location=0) out vec4 out_Target0;")
s = s[:a] + """layout(set = 2, binding = 0) uniform sampler2D ps0;
layout(set = 3, binding = 0) uniform UniformBlock { vec4 ViewportInfo[1]; vec4 OutSize; };
#define in_TEXCOORD0 vec4(gl_FragCoord.xy / OutSize.xy, 0.0, 0.0)

""" + GATHER % "sampler2D" + s[b:]
s, n = re.subn(r"textureGather\(ps0,\s*(coord[^;]*?),\s*mode\)", r"gatherCh(ps0, \1, mode)", s)
assert n == 4, n
(root / "sgsr1/sgsr1.frag").write_text(s)

# SGSR 2, pasada convert
s = header((root / "sgsr2/original/sgsr2_convert.fs").read_text())
s = sub(s, "layout(location = 0) in vec2 texCoord;\n", "#define texCoord (gl_FragCoord.xy / params.renderSize)\n")
s = sub(s, "set = 0, binding = 1) uniform sampler2D InputDepth", "set = 2, binding = 0) uniform sampler2D InputDepth")
s = sub(s, "set = 0, binding = 2) uniform sampler2D InputVelocity", "set = 2, binding = 1) uniform sampler2D InputVelocity")
s = sub(s, "std140, set = 0, binding = 0", "std140, set = 3, binding = 0")
s = sub(s, "vec2 decodeVelocityFromTexture", GATHER % "sampler2D" + "\nvec2 decodeVelocityFromTexture")
s, n = re.subn(r"textureGather\(InputDepth,\s*([^;]*?),\s*0\)", r"gatherCh(InputDepth, \1, 0)", s)
assert n == 4, n
(root / "sgsr2/convert.frag").write_text(s)

# SGSR 2, pasada upscale
s = header((root / "sgsr2/original/sgsr2_upscale.fs").read_text())
s = sub(s, "layout(location = 0) in vec2 texCoord;\n", "#define texCoord (gl_FragCoord.xy / params.outputSize)\n")
for i, name in enumerate(["PrevOutput", "MotionDepthClipAlphaBuffer", "InputColor"]):
    s = sub(s, "set = 0, binding = %d) uniform sampler2D %s;" % (i + 1, name), "set = 2, binding = %d) uniform sampler2D %s;" % (i, name))
s = sub(s, "std140, set = 0, binding = 0) uniform readonly Params", "std140, set = 3, binding = 0) uniform Params")
(root / "sgsr2/upscale.frag").write_text(s)
