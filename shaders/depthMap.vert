#version 410 core

// Vertex shader used during Pass 1 (rendering the scene from the light's point of view)
layout(location = 0) in vec3 vPosition;

uniform mat4 model;              // Places the object in the 3D world
uniform mat4 lightSpaceTrMatrix; // Combines Light Projection * Light View

void main()
{
    // Project each vertex from the hanging lamp's perspective; OpenGL automatically writes its depth (Z) into the depth map
    gl_Position = lightSpaceTrMatrix * model * vec4(vPosition, 1.0f);
}
