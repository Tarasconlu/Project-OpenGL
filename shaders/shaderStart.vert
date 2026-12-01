#version 410 core

// Donnees recues pour chaque sommet (coin de triangle) envoye par le CPU (via VAO/VBO)
layout(location = 0) in vec3 vPosition;  // Position locale du sommet dans l'objet
layout(location = 1) in vec3 vNormal;    // Direction perpendiculaire a la surface (pour l'eclairage)
layout(location = 2) in vec2 vTexCoords; // Coordonnees (u, v) pour coller la texture

// Donnees envoyees au Fragment Shader (interpoles automatiquement sur chaque pixel du triangle)
out vec3 fNormal;
out vec4 fPosEye;
out vec2 fTexCoords;

// Matrices de transformation (envoyees depuis main.cpp)
uniform mat4 model;       // Place l'objet dans le monde 3D (position, rotation, taille)
uniform mat4 view;        // Place le monde devant la camera (les yeux deviennent l'origine 0,0,0)
uniform mat4 projection;  // Applique la perspective (ce qui est loin parait plus petit)
uniform mat3 normalMatrix;// Version adaptee de (view * model) pour transformer les normales sans les deformer

void main()
{
    // On convertit le sommet en "espace camera" (eye space) : pratique car la camera est toujours en (0,0,0)
    fPosEye = view * model * vec4(vPosition, 1.0f);

    // On oriente la normale dans ce meme espace camera pour comparer sa direction avec celle de la lumiere
    fNormal = normalize(normalMatrix * vNormal);

    fTexCoords = vTexCoords;

    // Position finale du sommet a l'ecran (toujours dans l'ordre Projection * View * Model * Position)
    gl_Position = projection * fPosEye;
}
