#version 410 core

// Interpolated values arriving from the Vertex Shader for this exact screen pixel
in vec3 fNormal;
in vec4 fPosEye;
in vec2 fTexCoords;

out vec4 fColor; // Final RGBA pixel color displayed on screen

// Zenithal spotlight parameters (already transformed into eye space on CPU)
uniform vec3 spotLightPosEye;   // Bulb position
uniform vec3 spotLightDirEye;   // Direction the lamp points to (straight down)
uniform vec3 spotLightColor;    // Warm white bulb color
uniform float spotCutOff;       // Cosine of inner cone angle (full brightness)
uniform float spotOuterCutOff;  // Cosine of outer cone angle (soft fade into darkness)

// Material, textures, and rendering mode controls
uniform sampler2D diffuseTexture;  // Color map (wood grain, stitched mat, vinyl sticker grain)
uniform sampler2D specularTexture; // Grayscale shine map (bright = glossy, dark = matte)
uniform int useDiffuseTex;         // 1 = multiply baseColor by diffuseTexture, 0 = flat baseColor
uniform int useSpecularTex;        // 1 = modulate shininess highlight using specularTexture
uniform vec3 baseColor;            // Base tint (e.g., individual Rubik's Cube sticker color)
uniform float specularStrength;    // Maximum strength of the glossy reflection
uniform float shininess;           // Tightness of the reflection (high = small sharp highlight, low = wide soft glow)
uniform int flatShading;           // 1 = flat polygonal facets, 0 = smooth interpolated surface
uniform int isEmissive;            // 1 = self-lit object (lamp bulb), skips lighting calculation

void main()
{
    // Self-illuminated objects (the bulb) output their glow color directly
    if (isEmissive == 1) {
        fColor = vec4(baseColor, 1.0f);
        return;
    }

    // Choose surface normal:
    // - Flat mode (3): dFdx/dFdy measures how position changes across neighbor pixels to recover the flat triangle normal
    // - Smooth mode (4): uses the smoothly interpolated vertex normal
    vec3 normalEye;
    if (flatShading == 1) {
        normalEye = normalize(cross(dFdx(fPosEye.xyz), dFdy(fPosEye.xyz)));
    } else {
        normalEye = normalize(fNormal);
    }

    // Surface color: combine base tint with diffuse texture if enabled
    vec3 texDiffuse = (useDiffuseTex == 1) ? texture(diffuseTexture, fTexCoords).rgb : vec3(1.0f);
    vec3 albedo = baseColor * texDiffuse;

    // Read specular intensity mask from the red channel of the specular map
    float specMask = (useSpecularTex == 1) ? texture(specularTexture, fTexCoords).r : 1.0f;

    // 1. AMBIENT: very dim background light (0.035) so surroundings outside the spotlight remain in deep shadow
    float ambientStrength = 0.035f;
    vec3 ambient = ambientStrength * spotLightColor * albedo;

    // Vector pointing from this pixel toward the light bulb
    vec3 toLight = spotLightPosEye - fPosEye.xyz;
    float distanceToLight = length(toLight);
    vec3 lightDirN = normalize(toLight);

    // Spotlight cone falloff:
    // Dot product equals 1 straight down the cone axis and drops toward 0 at the edges.
    float theta = dot(lightDirN, normalize(-spotLightDirEye));
    float epsilon = max(spotCutOff - spotOuterCutOff, 0.0001f);
    float spotIntensity = clamp((theta - spotOuterCutOff) / epsilon, 0.0f, 1.0f);

    // Distance attenuation: surfaces farther from the bulb receive less energy
    float attenuation = 1.0f / (1.0f + 0.09f * distanceToLight + 0.025f * distanceToLight * distanceToLight);

    // 2. DIFFUSE (Lambert): matte shading based on how directly the surface faces the light
    float diff = max(dot(normalEye, lightDirN), 0.0f);
    vec3 diffuse = diff * spotLightColor * albedo;

    // 3. SPECULAR (Phong): bright reflection bounced toward the camera (situated at 0,0,0 in eye space)
    vec3 viewDirN = normalize(-fPosEye.xyz);
    vec3 reflectDir = reflect(-lightDirN, normalEye);
    float spec = pow(max(dot(viewDirN, reflectDir), 0.0f), max(shininess, 1.0f));
    vec3 specular = (specularStrength * specMask) * spec * spotLightColor;

    // Final color clamped to 1.0 to avoid channel clipping
    vec3 color = ambient + (diffuse + specular) * spotIntensity * attenuation;
    fColor = vec4(min(color, 1.0f), 1.0f);
}
