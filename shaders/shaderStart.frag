#version 410 core

// Interpolated values arriving from the Vertex Shader for this exact pixel
in vec3 fNormal;
in vec4 fPosEye;
in vec2 fTexCoords;

out vec4 fColor; // Final RGBA pixel color displayed on screen

// 1. Overhead zenithal spotlight (main dramatic cone light)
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
                      float specMask)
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

    return (diffuse + specular) * spotIntensity * attenuation;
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

    // Fast quadratic falloff so this bulb glow only illuminates the lamp shade and immediate vicinity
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

    // Eye-space viewer sits at (0, 0, 0), so view direction is -fPosEye
    vec3 viewDirN = normalize(-fPosEye.xyz);

    // Tiny ambient floor (0.002) keeps unlit areas virtually pitch black even after sRGB gamma encoding
    vec3 totalLight = 0.002f * albedo;

    // 1. Main zenithal spotlight above the table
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
        specMask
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
            specMask
        );
    }

    // Exponential squared fog fading to pure black (0,0,0) in the distance
    if (fogEnabled == 1) {
        float distFromCamera = length(fPosEye.xyz);
        float fogFactor = exp(-pow(distFromCamera * fogDensity, 2.0f));
        totalLight = mix(vec3(0.0f), totalLight, clamp(fogFactor, 0.0f, 1.0f));
    }

    fColor = vec4(min(totalLight, 1.0f), 1.0f);
}
