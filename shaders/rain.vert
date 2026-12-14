#version 410 core

uniform mat4 view;
uniform mat4 projection;
uniform vec3 cameraPosition;
uniform float time;
uniform vec3 wind;

float randomValue(float value)
{
    return fract(sin(value * 127.1) * 43758.5453);
}

void main()
{
    float id = float(gl_VertexID / 2);
    float endpoint = float(gl_VertexID % 2);

    float x = randomValue(id + 1.0) * 60.0 - 30.0;
    float z = randomValue(id + 17.0) * 60.0 - 30.0;
    float initialY = randomValue(id + 41.0) * 40.0;

    // Raindrops fall and reappear above the camera.
    float fallHeight = mod(initialY - time * 18.0, 40.0);
    float y = fallHeight - 15.0;

    float fallTime = (40.0 - fallHeight) / 18.0;
    vec3 position = cameraPosition + vec3(x, y, z) + wind * fallTime;

    // Each raindrop is represented by a line.
    position += endpoint * (vec3(0.08, -0.8, 0.0) + wind * (0.8 / 18.0));

    gl_Position = projection * view * vec4(position, 1.0);
}