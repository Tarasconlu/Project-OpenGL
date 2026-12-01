#version 410 core

layout(location = 0) in vec3 vPosition;
layout(location = 1) in vec3 vNormal;
layout(location = 2) in vec2 vTexCoords;

out vec2 fTexCoords;

void main()
{
    fTexCoords = vTexCoords;
    // Screen quad coordinates are already in normalized screen space (-1..+1)
    gl_Position = vec4(vPosition, 1.0f);
}
