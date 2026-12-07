#version 410 core

// Per-particle vertex attributes updated each frame on the CPU
layout(location = 0) in vec3 vPosition;
layout(location = 1) in float vSize;
layout(location = 2) in float vAlpha;

out vec3 vDustColor;
out float vDustAlpha;

uniform mat4 view;
uniform mat4 projection;
uniform mat4 lightSpaceTrMatrix;
uniform float viewportHeight;

// Overhead zenithal spotlight parameters (must match main shader)
uniform vec3 spotLightPosEye;
uniform vec3 spotLightDirEye;
uniform vec3 spotLightColor;
uniform float spotCutOff;
uniform float spotOuterCutOff;

// Optional player flashlight and dim global fill
uniform int flashlightEnabled;
uniform float flashCutOff;
uniform float flashOuterCutOff;
uniform int dirLightEnabled;

// Black distance fog
uniform int fogEnabled;
uniform float fogDensity;

// Shadow map from the overhead spotlight (dims dust motes inside cast shadows)
uniform sampler2D shadowMap;

void main()
{
    vec4 posEye = view * vec4(vPosition, 1.0f);
    gl_Position = projection * posEye;

    // Cull particles behind the camera or virtually touching the lens
    if (posEye.z >= -0.05f) {
        gl_PointSize = 0.0f;
        vDustColor = vec3(0.0f);
        vDustAlpha = 0.0f;
        return;
    }

    // Perspective size scaling kept fine so motes read as dust specks rather than snow
    gl_PointSize = clamp((vSize * viewportHeight) / max(-posEye.z, 0.25f), 2.4f, 6.5f);

    // 1. Overhead spotlight cone check + distance attenuation
    vec3 toSpot = spotLightPosEye - posEye.xyz;
    float distSpot = length(toSpot);
    vec3 spotRay = toSpot / max(distSpot, 0.0001f);
    float theta = dot(spotRay, normalize(-spotLightDirEye));
    float spotCone = clamp((theta - spotOuterCutOff) / max(spotCutOff - spotOuterCutOff, 0.0001f), 0.0f, 1.0f);
    float spotAtten = 1.0f / (1.0f + 0.10f * distSpot + 0.035f * distSpot * distSpot);

    // Sample the overhead shadow map so dust entering a cast shadow goes dark
    float spotVisibility = 1.0f;
    vec4 posLightSpace = lightSpaceTrMatrix * vec4(vPosition, 1.0f);
    vec3 projCoords = (posLightSpace.xyz / posLightSpace.w) * 0.5f + 0.5f;
    if (projCoords.z <= 1.0f &&
        projCoords.x >= 0.0f && projCoords.x <= 1.0f &&
        projCoords.y >= 0.0f && projCoords.y <= 1.0f) {
        float closestDepth = texture(shadowMap, projCoords.xy).r;
        if (projCoords.z - 0.004f > closestDepth) {
            spotVisibility = 0.0f;
        }
    }

    vec3 dustLight = spotLightColor * spotCone * spotAtten * spotVisibility;

    // 2. Player flashlight beam (lights up dust floating directly in front of the camera)
    if (flashlightEnabled == 1) {
        vec3 toCam = -posEye.xyz;
        float distCam = length(toCam);
        float thetaFlash = dot(toCam / max(distCam, 0.0001f), vec3(0.0f, 0.0f, 1.0f));
        float flashCone = clamp((thetaFlash - flashOuterCutOff) / max(flashCutOff - flashOuterCutOff, 0.0001f), 0.0f, 1.0f);
        float flashAtten = 1.0f / (1.0f + 0.22f * distCam + 0.10f * distCam * distCam);
        dustLight += vec3(0.85f, 0.90f, 1.0f) * flashCone * flashAtten * 0.90f;
    }

    // 3. Faint ambient moonlight fill when G is toggled on
    if (dirLightEnabled == 1) {
        dustLight += vec3(0.035f, 0.04f, 0.055f);
    }

    // Fade distant particles smoothly into the surrounding black fog
    float fogFactor = 1.0f;
    if (fogEnabled == 1) {
        float distFromCamera = length(posEye.xyz);
        fogFactor = clamp(exp(-pow(distFromCamera * fogDensity, 2.0f)), 0.0f, 1.0f);
    }

    float lightEnergy = max(max(dustLight.r, dustLight.g), dustLight.b);
    vDustColor = dustLight;
    vDustAlpha = vAlpha * fogFactor * clamp(lightEnergy * 1.55f, 0.0f, 1.0f);
}
