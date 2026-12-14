#version 410 core

layout(location = 0) in vec3 vPosition;

uniform mat4 model;
uniform mat4 shadowMatrix;

out vec3 worldPosition;

void main()
{
    vec4 world = model * vec4(vPosition, 1.0);
    worldPosition = world.xyz;
    gl_Position = shadowMatrix * world;
}