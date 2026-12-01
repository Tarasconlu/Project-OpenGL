#version 410 core

// Donnees recues du Vertex Shader, interpolees pour ce pixel precis
in vec3 fNormal;
in vec4 fPosEye;
in vec2 fTexCoords;

out vec4 fColor; // Couleur finale du pixel affichee a l'ecran (Rouge, Vert, Bleu, Alpha)

// Parametres du projecteur zenithal (deja convertis en espace camera cote CPU)
uniform vec3 spotLightPosEye;   // Position de l'ampoule
uniform vec3 spotLightDirEye;   // Direction ou pointe la lampe (vers le bas)
uniform vec3 spotLightColor;    // Couleur blanche chaude de l'ampoule
uniform float spotCutOff;       // Cosinus de l'angle interne (plein eclairement)
uniform float spotOuterCutOff;  // Cosinus de l'angle externe (bord adouci vers l'ombre)

// Proprietes du materiau et options d'affichage
uniform sampler2D diffuseTexture;  // Image couleur (bois, feutre, grain du sticker...)
uniform sampler2D specularTexture; // Image noir/blanc indiquant ou ca brille (blanc = brillant, noir = mat)
uniform int useDiffuseTex;         // 1 = utiliser diffuseTexture, 0 = couleur unie
uniform int useSpecularTex;        // 1 = moduler la brillance via specularTexture
uniform vec3 baseColor;            // Teinte de base (ex: couleur d'un sticker du Rubik's Cube)
uniform float specularStrength;    // Intensite maximale du reflet brillant
uniform float shininess;           // Taille du reflet (petit et net si eleve, large et doux si bas)
uniform int flatShading;           // 1 = facettes plates (mode Polygonal), 0 = surface lissee (Smooth)
uniform int isEmissive;            // 1 = objet lumineux lui-meme (l'ampoule), pas d'ombrage calcule

void main()
{
    // Si c'est l'ampoule, on affiche directement sa lumiere sans calculer d'ombre dessus
    if (isEmissive == 1) {
        fColor = vec4(baseColor, 1.0f);
        return;
    }

    // Choix de la normale du pixel :
    // - Mode Flat (3) : dFdx/dFdy mesure comment la position varie entre pixels voisins pour retrouver la vraie pente plate du triangle
    // - Mode Smooth (4) : on utilise la normale lissee interpolee entre les 3 coins du triangle
    vec3 normalEye;
    if (flatShading == 1) {
        normalEye = normalize(cross(dFdx(fPosEye.xyz), dFdy(fPosEye.xyz)));
    } else {
        normalEye = normalize(fNormal);
    }

    // Couleur de surface : couleur de base multipliee par la texture si presente
    vec3 texDiffuse = (useDiffuseTex == 1) ? texture(diffuseTexture, fTexCoords).rgb : vec3(1.0f);
    vec3 albedo = baseColor * texDiffuse;

    // Masque de brillance lu dans le canal rouge (R) de la specularTexture
    float specMask = (useSpecularTex == 1) ? texture(specularTexture, fTexCoords).r : 1.0f;

    // 1. AMBIANT : faible lumiere de fond (0.035) pour que tout ce qui est hors du faisceau reste dans l'ombre
    float ambientStrength = 0.035f;
    vec3 ambient = ambientStrength * spotLightColor * albedo;

    // Vecteur allant de notre pixel jusqu'a l'ampoule
    vec3 toLight = spotLightPosEye - fPosEye.xyz;
    float distanceToLight = length(toLight);
    vec3 lightDirN = normalize(toLight);

    // Calcul du cone du projecteur :
    // Le produit scalaire (dot) vaut 1 quand on est pile au centre du faisceau, et diminue sur les bords.
    float theta = dot(lightDirN, normalize(-spotLightDirEye));
    float epsilon = max(spotCutOff - spotOuterCutOff, 0.0001f);
    float spotIntensity = clamp((theta - spotOuterCutOff) / epsilon, 0.0f, 1.0f);

    // Attenuation physique : plus la surface est loin de l'ampoule, moins elle recoit de lumiere
    float attenuation = 1.0f / (1.0f + 0.09f * distanceToLight + 0.025f * distanceToLight * distanceToLight);

    // 2. DIFFUS (Lambert) : eclairement mat selon l'angle entre la surface et les rayons lumineux
    float diff = max(dot(normalEye, lightDirN), 0.0f);
    vec3 diffuse = diff * spotLightColor * albedo;

    // 3. SPECULAIRE (Phong) : reflet brillant renvoye vers l'oeil (place en 0,0,0 en espace camera)
    vec3 viewDirN = normalize(-fPosEye.xyz);
    vec3 reflectDir = reflect(-lightDirN, normalEye);
    float spec = pow(max(dot(viewDirN, reflectDir), 0.0f), max(shininess, 1.0f));
    vec3 specular = (specularStrength * specMask) * spec * spotLightColor;

    // Combinaison finale bornee a 1.0 pour eviter de saturer les couleurs
    vec3 color = ambient + (diffuse + specular) * spotIntensity * attenuation;
    fColor = vec4(min(color, 1.0f), 1.0f);
}
