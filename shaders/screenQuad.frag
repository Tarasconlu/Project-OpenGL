#version 410 core

in vec2 fTexCoords;
out vec4 fColor;

uniform sampler2D depthMap;
uniform float nearPlane;
uniform float farPlane;

// Perspective depth buffers pack most precision near 1.0; linearize it so shadows and objects are clearly visible with M
float linearizeDepth(float depth)
{
    float z = depth * 2.0f - 1.0f; // Back to NDC [-1, 1]
    return (2.0f * nearPlane * farPlane) / (farPlane + nearPlane - z * (farPlane - nearPlane));
}

void main()
{
    float depthValue = texture(depthMap, fTexCoords).r;
    float linearDepth = linearizeDepth(depthValue) / farPlane;
    fColor = vec4(vec3(linearDepth), 1.0f);
}
