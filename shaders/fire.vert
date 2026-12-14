#version 410 core

uniform mat4 dragonModel;
uniform mat4 view;
uniform mat4 projection;
uniform float time;
uniform float viewportHeight;
uniform vec3 wind;

out float particleAge;

void main()
{
    const float particleCount = 40.0;

    float id = float(gl_VertexID);
    float age = fract(time * 0.8 + id / particleCount);
    particleAge = age;

    // Approximate local coordinates of the dragon's mouth.
    vec3 mouth = vec3(1.35, 1.80, 3.70);
    vec3 direction = normalize(vec3(0.75, -0.55, 0.40));

    float spread = age * 0.55;
    vec3 variation = vec3(
        sin(id * 12.31 + time * 3.0),
        cos(id * 8.73 + time * 4.0),
        sin(id * 5.17 + time * 2.0)
    ) * spread;

    vec3 localPosition = mouth + direction * age * 4.5 + variation;
    vec4 worldPosition = dragonModel * vec4(localPosition, 1.0);
    float worldScale = length(dragonModel[0].xyz);
    worldPosition.xyz += wind * (0.35 * age * age * worldScale);
    vec4 eyePosition = view * worldPosition;

    gl_Position = projection * eyePosition;

    float localSize = mix(0.30, 1.20, age);
    float pixelSize = projection[1][1] * viewportHeight * 0.5
                    * localSize * worldScale / max(-eyePosition.z, 0.01);

    gl_PointSize = clamp(pixelSize, 1.0, 64.0);
}