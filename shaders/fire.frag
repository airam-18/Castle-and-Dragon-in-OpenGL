#version 410 core

in float particleAge;
out vec4 fColor;

void main()
{
    vec2 p = gl_PointCoord * 2.0 - 1.0;
    float distanceFromCenter = length(p);

    if (distanceFromCenter >= 1.0)
        discard;

    float glow = 1.0 - smoothstep(0.15, 1.0, distanceFromCenter);
    float fade = 1.0 - particleAge;

    vec3 color = mix(
        vec3(1.0, 0.12, 0.01),
        vec3(1.0, 0.85, 0.12),
        fade
    );

    fColor = vec4(color, glow * fade * 0.8);
}