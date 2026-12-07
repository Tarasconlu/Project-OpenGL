#version 410 core

in vec3 vDustColor;
in float vDustAlpha;

out vec4 fColor;

void main()
{
    // Map point sprite UV [0,1]^2 to centered disk coordinates [-1,1]^2
    vec2 centered = gl_PointCoord * 2.0f - 1.0f;
    float r2 = dot(centered, centered);
    if (r2 > 1.0f) {
        discard;
    }

    // Smooth circular core that remains clearly visible even on 2-3px pinpoint specks
    float edge = 1.0f - smoothstep(0.15f, 1.0f, r2);
    float core = exp(-r2 * 2.2f);
    float alpha = vDustAlpha * edge * core;
    if (alpha < 0.0005f) {
        discard;
    }

    fColor = vec4(vDustColor, alpha);
}
