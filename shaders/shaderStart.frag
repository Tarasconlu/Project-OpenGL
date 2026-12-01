#version 410 core

in vec3 fNormal;
in vec4 fPosEye;
in vec2 fTexCoords;

out vec4 fColor;

// View-space zenithal spotlight parameters (transformed on CPU with view matrix)
uniform vec3 spotLightPosEye;
uniform vec3 spotLightDirEye;
uniform vec3 spotLightColor;
uniform float spotCutOff;       // cos(innerAngle)
uniform float spotOuterCutOff;  // cos(outerAngle)

// Material & rendering mode controls
uniform sampler2D diffuseTexture;
uniform int useTexture;
uniform vec3 baseColor;
uniform float specularStrength;
uniform float shininess;
uniform int flatShading;

void main()
{
    // Choose between interpolated vertex normal (Smooth) and geometric face normal (Flat/Polygonal)
    vec3 normalEye;
    if (flatShading == 1) {
        normalEye = normalize(cross(dFdx(fPosEye.xyz), dFdy(fPosEye.xyz)));
    } else {
        normalEye = normalize(fNormal);
    }

    vec3 albedo = (useTexture == 1) ? texture(diffuseTexture, fTexCoords).rgb : baseColor;

    // Very low ambient so everything outside the zenithal spotlight stays in deep shadow
    float ambientStrength = 0.04f;
    vec3 ambient = ambientStrength * spotLightColor * albedo;

    // Direction from fragment to spotlight in eye space
    vec3 toLight = spotLightPosEye - fPosEye.xyz;
    float distanceToLight = length(toLight);
    vec3 lightDirN = normalize(toLight);

    // Spotlight cone intensity with smooth edge falloff
    float theta = dot(lightDirN, normalize(-spotLightDirEye));
    float epsilon = max(spotCutOff - spotOuterCutOff, 0.0001f);
    float spotIntensity = clamp((theta - spotOuterCutOff) / epsilon, 0.0f, 1.0f);

    // Distance attenuation
    float attenuation = 1.0f / (1.0f + 0.045f * distanceToLight + 0.0075f * distanceToLight * distanceToLight);

    // Diffuse (Lambert)
    float diff = max(dot(normalEye, lightDirN), 0.0f);
    vec3 diffuse = diff * spotLightColor * albedo;

    // Specular (Phong)
    vec3 viewDirN = normalize(-fPosEye.xyz); // viewer is at origin in eye space
    vec3 reflectDir = reflect(-lightDirN, normalEye);
    float spec = pow(max(dot(viewDirN, reflectDir), 0.0f), max(shininess, 1.0f));
    vec3 specular = specularStrength * spec * spotLightColor;

    vec3 color = ambient + (diffuse + specular) * spotIntensity * attenuation;
    fColor = vec4(min(color, 1.0f), 1.0f);
}
