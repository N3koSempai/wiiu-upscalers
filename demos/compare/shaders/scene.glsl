/* Escena animada común, en coordenadas lógicas 1280x720. t = número de fotograma.
 * Devuelve el color, la profundidad y la posición que tenía ese mismo punto en el fotograma anterior. */
vec2 rot(vec2 v, float a) { float c = cos(a), s = sin(a); return vec2(c * v.x - s * v.y, s * v.x + c * v.y); }
vec3 shade(vec2 q, float t, out float depth, out vec2 prev)
{
    vec3 c = vec3(0.12, 0.14, 0.18);
    depth = 0.99;
    prev = q;
    if (q.x < 427.0 && q.y < 360.0) {                            /* abanico que gira */
        vec2 o = vec2(214.0, 180.0), d = q - o;
        if (length(d) < 160.0) {
            vec2 l = rot(d, -t * 0.006);
            c = vec3(step(0.0, sin(atan(l.y, l.x) * 48.0)));
            depth = 0.5;
            prev = o + rot(d, -0.006);
        }
    } else if (q.x < 854.0 && q.y < 360.0) {                     /* anillos fijos */
        vec2 d = q - vec2(640.0, 180.0);
        float r = length(d);
        if (r < 170.0) c = vec3(0.5 + 0.5 * sin(r * r * 0.006));
    } else if (q.y < 360.0) {                                    /* diagonales que se desplazan */
        float s = mod(q.x + q.y * 0.35 - t * 1.5, 36.0);
        c = s < 12.0 ? vec3(0.9, 0.2, 0.1) : (s < 24.0 ? vec3(0.1, 0.8, 0.3) : vec3(0.15, 0.3, 0.95));
        depth = 0.7;
        prev = q - vec2(1.5, 0.0);
    } else if (q.x >= 640.0) {                                   /* rejilla y damero fijos */
        vec2 g = floor((q - vec2(640.0, 360.0)) / 6.0);
        if (q.x < 960.0) c = vec3(mod(g.x + g.y, 2.0));
        else c = (mod(q.x, 14.0) < 2.0 || mod(q.y, 14.0) < 2.0) ? vec3(0.9) : c;
    }
    /* anillo que va y viene, por delante de todo, con dos líneas finas fijas */
    vec2 o = vec2(320.0 + 180.0 * sin(t * 0.015), 540.0), d = q - o;
    if (length(d) < 130.0 && length(d) > 90.0) {
        c = vec3(0.95, 0.85, 0.3);
        depth = 0.3;
        prev = q - vec2(180.0 * (sin(t * 0.015) - sin((t - 1.0) * 0.015)), 0.0);
    } else if (q.x < 640.0 && q.y >= 360.0) {
        vec2 e = q - vec2(320.0, 540.0);
        if (abs(e.y - e.x * 0.18) < 3.0 || abs(e.y + e.x * 0.52) < 1.5) c = vec3(1.0);
    }
    return c;
}
