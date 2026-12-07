#version 410 core

// Interpolated values arriving from the Vertex Shader for this exact pixel
in vec3 fNormal;
in vec4 fPosEye;
in vec2 fTexCoords;
in vec4 fPosLightSpace;

out vec4 fColor; // Final RGBA pixel color displayed on screen

// 1. Overhead zenithal spotlight (main dramatic cone light + casts shadows)
uniform vec3 spotLightPosEye;
uniform vec3 spotLightDirEye;
uniform vec3 spotLightColor;
uniform float spotCutOff;       // cos(inner cone angle)
uniform float spotOuterCutOff;  // cos(outer cone angle)

// 2. Local point light (subtle glow near the bulb inside the shade)
uniform vec3 pointLightPosEye;
uniform vec3 pointLightColor;

// 3. Global directional light (very faint night/moon fill, toggleable with G)
uniform vec3 dirLightDirEye;
uniform vec3 dirLightColor;
uniform int dirLightEnabled;

// 4. Optional player flashlight (toggleable with F for inspecting in the dark)
uniform int flashlightEnabled;
uniform float flashCutOff;
uniform float flashOuterCutOff;

// Atmospheric black fog to smoothly fade distant geometry into total darkness
uniform int fogEnabled;
uniform float fogDensity;

// Shadow map texture generated during Pass 1 from the hanging lamp's viewpoint
uniform sampler2D shadowMap;

// Material, textures, and rendering mode controls
uniform sampler2D diffuseTexture;
uniform sampler2D specularTexture;
uniform int useDiffuseTex;
uniform int useSpecularTex;
uniform vec3 baseColor;
uniform float specularStrength;
uniform float shininess;
uniform int flatShading;
uniform int isEmissive;

// Compute soft shadow factor (0.0 = fully lit, 1.0 = completely in shadow) using 3x3 PCF filtering
float computeShadowPCF(vec3 normalEye, vec3 lightDirN)
{
    // Perspective divide transforms clip space into Normalized Device Coordinates [-1, 1]
    vec3 projCoords = fPosLightSpace.xyz / fPosLightSpace.w;
    // Remap from [-1, 1] to texture coordinates [0, 1]
    projCoords = projCoords * 0.5f + 0.5f;

    // Pixels outside the lamp's shadow frustum receive no artificial shadow
    if (projCoords.z > 1.0f || projCoords.x < 0.0f || projCoords.x > 1.0f || projCoords.y < 0.0f || projCoords.y > 1.0f) {
        return 0.0f;
    }

    float currentDepth = projCoords.z;

    // Small slope-based bias prevents "shadow acne" (striped self-shadowing from depth precision limits)
    float bias = max(0.0020f * (1.0f - max(dot(normalEye, lightDirN), 0.0f)), 0.0003f);

    // Percentage-Closer Filtering (PCF): average a 3x3 neighborhood of texels for softer shadow edges
    float shadow = 0.0f;
    vec2 texelSize = 1.0f / vec2(textureSize(shadowMap, 0));
    for (int x = -1; x <= 1; ++x) {
        for (int y = -1; y <= 1; ++y) {
            float closestDepth = texture(shadowMap, projCoords.xy + vec2(x, y) * texelSize).r;
            shadow += (currentDepth - bias > closestDepth) ? 1.0f : 0.0f;
        }
    }
    return shadow / 9.0f;
}

vec3 computePhongSpot(vec3 lightPosEye,
                      vec3 lightDirEye,
                      vec3 lightColor,
                      float innerCos,
                      float outerCos,
                      float linAtten,
                      float quadAtten,
                      vec3 normalEye,
                      vec3 viewDirN,
                      vec3 albedo,
                      float specMask,
                      float shadowFactor)
{
    vec3 toLight = lightPosEye - fPosEye.xyz;
    float dist = length(toLight);
    vec3 lightDirN = normalize(toLight);

    // Cone angle check: 1 inside inner cone, smooth 0..1 falloff toward outer cone, 0 outside
    float theta = dot(lightDirN, normalize(-lightDirEye));
    float epsilon = max(innerCos - outerCos, 0.0001f);
    float spotIntensity = clamp((theta - outerCos) / epsilon, 0.0f, 1.0f);
    if (spotIntensity <= 0.0f) {
        return vec3(0.0f);
    }

    float attenuation = 1.0f / (1.0f + linAtten * dist + quadAtten * dist * dist);

    float diff = max(dot(normalEye, lightDirN), 0.0f);
    vec3 reflectDir = reflect(-lightDirN, normalEye);
    float spec = pow(max(dot(viewDirN, reflectDir), 0.0f), max(shininess, 1.0f));

    vec3 diffuse = diff * lightColor * albedo;
    vec3 specular = (specularStrength * specMask) * spec * lightColor;

    return (1.0f - shadowFactor) * (diffuse + specular) * spotIntensity * attenuation;
}

vec3 computePointLight(vec3 lightPosEye,
                       vec3 lightColor,
                       vec3 normalEye,
                       vec3 viewDirN,
                       vec3 albedo,
                       float specMask)
{
    vec3 toLight = lightPosEye - fPosEye.xyz;
    float dist = length(toLight);
    vec3 lightDirN = normalize(toLight);

    float attenuation = 1.0f / (1.0f + 0.7f * dist + 1.8f * dist * dist);

    float diff = max(dot(normalEye, lightDirN), 0.0f);
    vec3 reflectDir = reflect(-lightDirN, normalEye);
    float spec = pow(max(dot(viewDirN, reflectDir), 0.0f), max(shininess, 1.0f));

    vec3 diffuse = diff * lightColor * albedo;
    vec3 specular = (specularStrength * specMask) * spec * lightColor;

    return (diffuse + specular) * attenuation;
}

vec3 computeDirLight(vec3 lightDirEye,
                     vec3 lightColor,
                     vec3 normalEye,
                     vec3 viewDirN,
                     vec3 albedo,
                     float specMask)
{
    vec3 lightDirN = normalize(lightDirEye);
    float diff = max(dot(normalEye, lightDirN), 0.0f);
    vec3 reflectDir = reflect(-lightDirN, normalEye);
    float spec = pow(max(dot(viewDirN, reflectDir), 0.0f), max(shininess, 1.0f));

    vec3 diffuse = diff * lightColor * albedo;
    vec3 specular = (specularStrength * specMask) * spec * lightColor;
    return diffuse + specular;
}

void main()
{
    // Self-illuminated objects (lamp bulb) output their color directly
    if (isEmissive == 1) {
        fColor = vec4(baseColor, 1.0f);
        return;
    }

    // Flat mode (3) recovers the face normal via screen-space derivatives; Smooth mode (4) uses interpolated normals
    vec3 normalEye;
    if (flatShading == 1) {
        normalEye = normalize(cross(dFdx(fPosEye.xyz), dFdy(fPosEye.xyz)));
    } else {
        normalEye = normalize(fNormal);
    }

    vec3 texDiffuse = (useDiffuseTex == 1) ? texture(diffuseTexture, fTexCoords).rgb : vec3(1.0f);
    vec3 albedo = baseColor * texDiffuse;
    float specMask = (useSpecularTex == 1) ? texture(specularTexture, fTexCoords).r : 1.0f;

    vec3 viewDirN = normalize(-fPosEye.xyz);

    // Tiny ambient floor keeps unlit areas virtually pitch black even after sRGB gamma encoding
    vec3 totalLight = 0.002f * albedo;

    // 1. Main zenithal spotlight with PCF cast shadows
    vec3 toSpot = normalize(spotLightPosEye - fPosEye.xyz);
    float shadow = computeShadowPCF(normalEye, toSpot);
    totalLight += computePhongSpot(
        spotLightPosEye,
        spotLightDirEye,
        spotLightColor,
        spotCutOff,
        spotOuterCutOff,
        0.09f,
        0.03f,
        normalEye,
        viewDirN,
        albedo,
        specMask,
        shadow
    );

    // 2. Local point light inside the lamp fixture
    totalLight += computePointLight(
        pointLightPosEye,
        pointLightColor,
        normalEye,
        viewDirN,
        albedo,
        specMask
    );

    // 3. Optional dim global directional light (toggled with G)
    if (dirLightEnabled == 1) {
        totalLight += computeDirLight(
            dirLightDirEye,
            dirLightColor,
            normalEye,
            viewDirN,
            albedo,
            specMask
        );
    }

    // 4. Optional player flashlight pointing straight from the camera eye (toggled with F)
    if (flashlightEnabled == 1) {
        totalLight += computePhongSpot(
            vec3(0.0f, 0.0f, 0.0f),
            vec3(0.0f, 0.0f, -1.0f),
            vec3(0.85f, 0.90f, 1.0f),
            flashCutOff,
            flashOuterCutOff,
            0.14f,
            0.07f,
            normalEye,
            viewDirN,
            albedo,
            specMask,
            0.0f
        );
    }

    // Subtle horror color grading: slightly desaturate vivid colors and dim exposure without losing base hues
    float luma = dot(totalLight, vec3(0.2126f, 0.7152f, 0.0722f));
    totalLight = mix(totalLight, vec3(luma), 0.25f);
    totalLight *= vec3(0.84f, 0.86f, 0.89f); // Subtle cool slate dampening

    // Exponential squared fog fading to pure black (0,0,0) in the distance
    if (fogEnabled == 1) {
        float distFromCamera = length(fPosEye.xyz);
        float fogFactor = exp(-pow(distFromCamera * fogDensity, 2.0f));
        totalLight = mix(vec3(0.0f), totalLight, clamp(fogFactor, 0.0f, 1.0f));
    }

    fColor = vec4(min(totalLight, 1.0f), 1.0f);
}
