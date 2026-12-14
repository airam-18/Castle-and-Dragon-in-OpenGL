#version 410 core

in vec3 worldPosition;

uniform vec3 pointLightPos;
uniform float farPlane;

void main()
{
    float distanceToLight = length(worldPosition - pointLightPos);
    gl_FragDepth = distanceToLight / farPlane;
}