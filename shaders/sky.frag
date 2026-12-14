#version 410 core

in vec2 screenPosition;
out vec4 fColor;

uniform mat4 inverseProjection;
uniform mat4 inverseView;
uniform float time;

float hash(vec2 p)
{
    return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453);
}

float noise(vec2 p)
{
    vec2 cell = floor(p);
    vec2 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);

    float a = hash(cell);
    float b = hash(cell + vec2(1.0, 0.0));
    float c = hash(cell + vec2(0.0, 1.0));
    float d = hash(cell + vec2(1.0, 1.0));

    return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
}

void main()
{
    vec4 eyeRay = inverseProjection * vec4(screenPosition, 1.0, 1.0);
    vec3 direction = normalize(mat3(inverseView) * eyeRay.xyz);

    vec3 horizon = vec3(0.52, 0.58, 0.64);
    vec3 upperSky = vec3(0.23, 0.31, 0.40);

    float height = clamp(direction.y, 0.0, 1.0);
    vec3 sky = mix(horizon, upperSky, height);

    if (direction.y > 0.0) {
        vec2 cloudUV = direction.xz / max(direction.y, 0.12);
        cloudUV = cloudUV * 1.5 + vec2(time * 0.01, 0.0);

        float clouds = noise(cloudUV);
        clouds += 0.5 * noise(cloudUV * 2.0);
        clouds += 0.25 * noise(cloudUV * 4.0);
        clouds /= 1.75;

        float cloudAmount = smoothstep(0.45, 0.72, clouds);
        cloudAmount *= smoothstep(0.0, 0.15, direction.y);

        sky = mix(sky, vec3(0.58, 0.62, 0.66), cloudAmount * 0.7);
    }

    fColor = vec4(sky, 1.0);
}