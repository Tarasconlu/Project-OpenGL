#version 410 core

// Input vertex attributes sent from CPU buffers (VAO/VBO) for each corner of a triangle
layout(location = 0) in vec3 vPosition;  // Local 3D position inside the object
layout(location = 1) in vec3 vNormal;    // Direction perpendicular to the surface (used for lighting)
layout(location = 2) in vec2 vTexCoords; // (u, v) image coordinates saying where to pin the texture

// Output values passed to the Fragment Shader (automatically interpolated across each pixel of the triangle)
out vec3 fNormal;
out vec4 fPosEye;
out vec2 fTexCoords;
out vec4 fPosLightSpace; // Vertex position seen from the hanging zenithal lamp (for shadow testing)

// Transformation matrices uploaded every frame from main.cpp
uniform mat4 model;              // Places the object in the 3D world (position, rotation, scale)
uniform mat4 view;               // Moves the world in front of the camera (eye position becomes 0,0,0)
uniform mat4 projection;         // Applies perspective (farther objects appear smaller)
uniform mat3 normalMatrix;       // Inverse-transpose of (view * model) so normals stay perpendicular even after scaling
uniform mat4 lightSpaceTrMatrix; // Combines Light Projection * Light View

void main()
{
    vec4 worldPos = model * vec4(vPosition, 1.0f);

    // Convert vertex position to eye/camera space: convenient because the viewer sits at (0,0,0)
    fPosEye = view * worldPos;

    // Transform the surface normal into eye space so we can compare its angle against light rays
    fNormal = normalize(normalMatrix * vNormal);

    fTexCoords = vTexCoords;

    // Project the same world point from the overhead lamp's perspective to check shadow depth later
    fPosLightSpace = lightSpaceTrMatrix * worldPos;

    // Final clip-space position on screen
    gl_Position = projection * fPosEye;
}
