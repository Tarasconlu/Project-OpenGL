#include "SceneEnvironment.hpp"
#include "stb_image.h"

#include <glm/gtc/matrix_inverse.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include <cmath>
#include <iostream>

namespace gps {

    GLuint loadTexture2D(const std::string& path, bool isSRGB, bool clampToEdge) {
        // PNG images store row 0 at the top, whereas OpenGL places (0,0) at the bottom-left: flip vertically
        stbi_set_flip_vertically_on_load(true);
        int width = 0, height = 0, channels = 0;
        unsigned char* data = stbi_load(path.c_str(), &width, &height, &channels, 4);
        if (!data) {
            std::cerr << "ERROR: could not load texture: " << path << "\n";
            return 0;
        }

        GLuint texId = 0;
        glGenTextures(1, &texId);
        glBindTexture(GL_TEXTURE_2D, texId);

        // Diffuse maps use sRGB (decoded to linear automatically by GPU), while specular maps store raw linear data
        GLenum internalFormat = isSRGB ? GL_SRGB_ALPHA : GL_RGBA;
        glTexImage2D(GL_TEXTURE_2D, 0, internalFormat, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, data);

        // Automatically generate smaller texture levels (mipmaps) to prevent shimmering when viewed from afar
        glGenerateMipmap(GL_TEXTURE_2D);

        GLint wrapMode = clampToEdge ? GL_CLAMP_TO_EDGE : GL_REPEAT;
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, wrapMode);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, wrapMode);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

        glBindTexture(GL_TEXTURE_2D, 0);
        stbi_image_free(data); // Free CPU RAM now that the texture lives on the GPU
        return texId;
    }

    namespace {
        void appendBox(std::vector<Vertex>& vertices,
                       std::vector<GLuint>& indices,
                       const glm::vec3& minP,
                       const glm::vec3& maxP,
                       float uvScaleU,
                       float uvScaleV,
                       bool stretchUVToUnit = false) {
            struct FaceDef {
                glm::vec3 n;
                glm::vec3 p0, p1, p2, p3;
                float uLen, vLen;
            };

            float dx = maxP.x - minP.x;
            float dy = maxP.y - minP.y;
            float dz = maxP.z - minP.z;

            const FaceDef faces[6] = {
                // +Y Top
                {{0, 1, 0},
                 {minP.x, maxP.y, maxP.z}, {maxP.x, maxP.y, maxP.z},
                 {maxP.x, maxP.y, minP.z}, {minP.x, maxP.y, minP.z}, dx, dz},
                // -Y Bottom
                {{0, -1, 0},
                 {minP.x, minP.y, minP.z}, {maxP.x, minP.y, minP.z},
                 {maxP.x, minP.y, maxP.z}, {minP.x, minP.y, maxP.z}, dx, dz},
                // +Z Front
                {{0, 0, 1},
                 {minP.x, minP.y, maxP.z}, {maxP.x, minP.y, maxP.z},
                 {maxP.x, maxP.y, maxP.z}, {minP.x, maxP.y, maxP.z}, dx, dy},
                // -Z Back
                {{0, 0, -1},
                 {maxP.x, minP.y, minP.z}, {minP.x, minP.y, minP.z},
                 {minP.x, maxP.y, minP.z}, {maxP.x, maxP.y, minP.z}, dx, dy},
                // +X Right
                {{1, 0, 0},
                 {maxP.x, minP.y, maxP.z}, {maxP.x, minP.y, minP.z},
                 {maxP.x, maxP.y, minP.z}, {maxP.x, maxP.y, maxP.z}, dz, dy},
                // -X Left
                {{-1, 0, 0},
                 {minP.x, minP.y, minP.z}, {minP.x, minP.y, maxP.z},
                 {minP.x, maxP.y, maxP.z}, {minP.x, maxP.y, minP.z}, dz, dy}
            };

            for (const auto& f : faces) {
                float uMax = stretchUVToUnit ? 1.0f : f.uLen * uvScaleU;
                float vMax = stretchUVToUnit ? 1.0f : f.vLen * uvScaleV;

                GLuint base = static_cast<GLuint>(vertices.size());
                vertices.push_back({f.p0, f.n, {0.0f, 0.0f}});
                vertices.push_back({f.p1, f.n, {uMax, 0.0f}});
                vertices.push_back({f.p2, f.n, {uMax, vMax}});
                vertices.push_back({f.p3, f.n, {0.0f, vMax}});

                indices.push_back(base + 0);
                indices.push_back(base + 1);
                indices.push_back(base + 2);
                indices.push_back(base + 0);
                indices.push_back(base + 2);
                indices.push_back(base + 3);
            }
        }

        void appendConicalFrustum(std::vector<Vertex>& vertices,
                                  std::vector<GLuint>& indices,
                                  float yBottom,
                                  float rBottom,
                                  float yTop,
                                  float rTop,
                                  int segments,
                                  bool inwardNormals) {
            float dy = yTop - yBottom;
            float dr = rBottom - rTop;

            for (int i = 0; i < segments; ++i) {
                float a0 = (2.0f * static_cast<float>(M_PI) * i) / segments;
                float a1 = (2.0f * static_cast<float>(M_PI) * (i + 1)) / segments;

                float c0 = std::cos(a0), s0 = std::sin(a0);
                float c1 = std::cos(a1), s1 = std::sin(a1);

                glm::vec3 b0(rBottom * c0, yBottom, rBottom * s0);
                glm::vec3 b1(rBottom * c1, yBottom, rBottom * s1);
                glm::vec3 t1(rTop * c1, yTop, rTop * s1);
                glm::vec3 t0(rTop * c0, yTop, rTop * s0);

                glm::vec3 n0 = glm::normalize(glm::vec3(c0 * dy, dr, s0 * dy));
                glm::vec3 n1 = glm::normalize(glm::vec3(c1 * dy, dr, s1 * dy));
                if (inwardNormals) {
                    n0 = -n0;
                    n1 = -n1;
                }

                float u0 = static_cast<float>(i) / segments;
                float u1 = static_cast<float>(i + 1) / segments;

                GLuint base = static_cast<GLuint>(vertices.size());
                vertices.push_back({b0, n0, {u0, 0.0f}});
                vertices.push_back({b1, n1, {u1, 0.0f}});
                vertices.push_back({t1, n1, {u1, 1.0f}});
                vertices.push_back({t0, n0, {u0, 1.0f}});

                if (!inwardNormals) {
                    // Counter-clockwise when viewed from outside (notice sin/cos uses +Z = sin, so b1->b0 is outward)
                    indices.push_back(base + 0);
                    indices.push_back(base + 2);
                    indices.push_back(base + 1);
                    indices.push_back(base + 0);
                    indices.push_back(base + 3);
                    indices.push_back(base + 2);
                } else {
                    indices.push_back(base + 0);
                    indices.push_back(base + 1);
                    indices.push_back(base + 2);
                    indices.push_back(base + 0);
                    indices.push_back(base + 2);
                    indices.push_back(base + 3);
                }
            }
        }
    } // namespace

    SceneEnvironment::SceneEnvironment(const glm::vec3& lampPosition)
        : lampPos(lampPosition) {
        buildTableMeshes();
        buildDeskMatMesh();
        buildFloorMesh();
        buildLampMeshes();
    }

    SceneEnvironment::~SceneEnvironment() {
        for (GLuint texId : ownedTextures) {
            if (texId != 0) {
                glDeleteTextures(1, &texId);
            }
        }
    }

    float SceneEnvironment::getSurfaceTopY() const {
        return matThickness;
    }

    std::vector<AABB> SceneEnvironment::getCollisionBoxes() const {
        std::vector<AABB> boxes;
        boxes.reserve(6);

        // Table top + desk mat top thickness
        boxes.push_back({glm::vec3(-1.70f, -0.10f, -1.10f), glm::vec3(1.70f, matThickness, 1.10f)});

        // Four wooden table legs reaching down to the floor (y = -1.20)
        const float legHalfW = 0.055f;
        const float legX = 1.48f;
        const float legZ = 0.88f;
        for (float sx : {-1.0f, 1.0f}) {
            for (float sz : {-1.0f, 1.0f}) {
                boxes.push_back({
                    glm::vec3(sx * legX - legHalfW, -1.20f, sz * legZ - legHalfW),
                    glm::vec3(sx * legX + legHalfW, -0.10f, sz * legZ + legHalfW)
                });
            }
        }

        // Overhead lamp shade and suspension cord
        boxes.push_back({
            lampPos + glm::vec3(-0.34f, -0.06f, -0.34f),
            lampPos + glm::vec3( 0.34f,  1.20f,  0.34f)
        });

        return boxes;
    }

    void SceneEnvironment::buildTableMeshes() {
        GLuint woodDiff = loadTexture2D("textures/wood_diffuse.png", true, false);
        GLuint woodSpec = loadTexture2D("textures/wood_specular.png", false, false);
        ownedTextures.push_back(woodDiff);
        ownedTextures.push_back(woodSpec);

        std::vector<Texture> woodTextures = {
            {woodDiff, "diffuseTexture", "textures/wood_diffuse.png"},
            {woodSpec, "specularTexture", "textures/wood_specular.png"}
        };

        // Table top: 3.4m wide x 0.10m thick x 2.2m deep, top surface at y = 0.0
        std::vector<Vertex> topVerts;
        std::vector<GLuint> topIdx;
        appendBox(topVerts, topIdx, glm::vec3(-1.7f, -0.10f, -1.1f), glm::vec3(1.7f, 0.0f, 1.1f), 0.75f, 0.75f);
        tableTopMesh = std::make_unique<gps::Mesh>(topVerts, topIdx, woodTextures);

        // Four wooden legs reaching down to the dark floor at y = -1.20
        std::vector<Vertex> legVerts;
        std::vector<GLuint> legIdx;
        const float legW = 0.11f;
        const float legX = 1.48f;
        const float legZ = 0.88f;
        for (float sx : {-1.0f, 1.0f}) {
            for (float sz : {-1.0f, 1.0f}) {
                glm::vec3 minP(sx * legX - legW * 0.5f, -1.20f, sz * legZ - legW * 0.5f);
                glm::vec3 maxP(sx * legX + legW * 0.5f, -0.10f, sz * legZ + legW * 0.5f);
                appendBox(legVerts, legIdx, minP, maxP, 0.75f, 0.75f);
            }
        }
        tableLegsMesh = std::make_unique<gps::Mesh>(legVerts, legIdx, woodTextures);
    }

    void SceneEnvironment::buildDeskMatMesh() {
        GLuint matDiff = loadTexture2D("textures/mat_diffuse.png", true, true);
        GLuint matSpec = loadTexture2D("textures/mat_specular.png", false, true);
        ownedTextures.push_back(matDiff);
        ownedTextures.push_back(matSpec);

        std::vector<Texture> matTextures = {
            {matDiff, "diffuseTexture", "textures/mat_diffuse.png"},
            {matSpec, "specularTexture", "textures/mat_specular.png"}
        };

        std::vector<Vertex> verts;
        std::vector<GLuint> idx;
        appendBox(verts, idx,
                  glm::vec3(-0.56f, 0.0f, -0.44f),
                  glm::vec3( 0.56f, matThickness, 0.44f),
                  1.0f, 1.0f, true);
        deskMatMesh = std::make_unique<gps::Mesh>(verts, idx, matTextures);
    }

    void SceneEnvironment::buildFloorMesh() {
        std::vector<Vertex> verts;
        std::vector<GLuint> idx;
        glm::vec3 n(0.0f, 1.0f, 0.0f);
        verts.push_back({{-10.0f, -1.20f,  10.0f}, n, {0.0f, 0.0f}});
        verts.push_back({{ 10.0f, -1.20f,  10.0f}, n, {4.0f, 0.0f}});
        verts.push_back({{ 10.0f, -1.20f, -10.0f}, n, {4.0f, 4.0f}});
        verts.push_back({{-10.0f, -1.20f, -10.0f}, n, {0.0f, 4.0f}});
        idx = {0, 1, 2, 0, 2, 3};
        floorMesh = std::make_unique<gps::Mesh>(verts, idx, std::vector<Texture>{});
    }

    void SceneEnvironment::buildLampMeshes() {
        GLuint metalDiff = loadTexture2D("textures/metal_diffuse.png", true, false);
        GLuint metalSpec = loadTexture2D("textures/metal_specular.png", false, false);
        ownedTextures.push_back(metalDiff);
        ownedTextures.push_back(metalSpec);

        std::vector<Texture> metalTextures = {
            {metalDiff, "diffuseTexture", "textures/metal_diffuse.png"},
            {metalSpec, "specularTexture", "textures/metal_specular.png"}
        };

        std::vector<Vertex> shadeVerts;
        std::vector<GLuint> shadeIdx;
        // Conical outer + inner shade around local origin (bulb sits at y = 0)
        appendConicalFrustum(shadeVerts, shadeIdx, -0.05f, 0.34f, 0.22f, 0.08f, 36, false);
        appendConicalFrustum(shadeVerts, shadeIdx, -0.05f, 0.33f, 0.22f, 0.075f, 36, true);
        // Suspension cord up to ceiling
        appendConicalFrustum(shadeVerts, shadeIdx, 0.22f, 0.015f, 2.5f, 0.015f, 12, false);
        lampShadeMesh = std::make_unique<gps::Mesh>(shadeVerts, shadeIdx, metalTextures);

        // Glowing bulb sphere approximated with an icosahedral-style UV sphere
        std::vector<Vertex> bulbVerts;
        std::vector<GLuint> bulbIdx;
        const int stacks = 10, slices = 18;
        const float r = 0.065f;
        for (int i = 0; i <= stacks; ++i) {
            float phi = static_cast<float>(M_PI) * i / stacks;
            for (int j = 0; j <= slices; ++j) {
                float theta = 2.0f * static_cast<float>(M_PI) * j / slices;
                glm::vec3 normal(std::sin(phi) * std::cos(theta), std::cos(phi), std::sin(phi) * std::sin(theta));
                bulbVerts.push_back({normal * r, normal, {static_cast<float>(j) / slices, static_cast<float>(i) / stacks}});
            }
        }
        for (int i = 0; i < stacks; ++i) {
            for (int j = 0; j < slices; ++j) {
                GLuint a = static_cast<GLuint>(i * (slices + 1) + j);
                GLuint b = static_cast<GLuint>((i + 1) * (slices + 1) + j);
                bulbIdx.push_back(a);
                bulbIdx.push_back(a + 1);
                bulbIdx.push_back(b);
                bulbIdx.push_back(b);
                bulbIdx.push_back(a + 1);
                bulbIdx.push_back(b + 1);
            }
        }
        lampBulbMesh = std::make_unique<gps::Mesh>(bulbVerts, bulbIdx, std::vector<Texture>{});
    }

    void SceneEnvironment::Draw(gps::Shader& shader,
                                const glm::mat4& view,
                                GLint modelLoc,
                                GLint normalMatrixLoc,
                                GLint baseColorLoc,
                                GLint useDiffuseTexLoc,
                                GLint useSpecularTexLoc,
                                GLint specStrengthLoc,
                                GLint shininessLoc,
                                GLint isEmissiveLoc,
                                bool depthPass) const {
        shader.useShaderProgram();

        auto setTransform = [&](const glm::mat4& model) {
            glUniformMatrix4fv(modelLoc, 1, GL_FALSE, glm::value_ptr(model));
            if (!depthPass) {
                glm::mat3 normalMat = glm::mat3(glm::inverseTranspose(view * model));
                glUniformMatrix3fv(normalMatrixLoc, 1, GL_FALSE, glm::value_ptr(normalMat));
            }
        };

        glm::mat4 identity(1.0f);
        setTransform(identity);

        // 1. Wooden table top & legs
        if (!depthPass) {
            glUniform1i(isEmissiveLoc, 0);
            glUniform1i(useDiffuseTexLoc, 1);
            glUniform1i(useSpecularTexLoc, 1);
            glUniform3f(baseColorLoc, 1.0f, 1.0f, 1.0f);
            glUniform1f(specStrengthLoc, 0.45f);
            glUniform1f(shininessLoc, 32.0f);
        }
        tableTopMesh->Draw(shader);
        tableLegsMesh->Draw(shader);

        // 2. Desk mat
        if (!depthPass) {
            glUniform1i(useDiffuseTexLoc, 1);
            glUniform1i(useSpecularTexLoc, 1);
            glUniform3f(baseColorLoc, 1.0f, 1.0f, 1.0f);
            glUniform1f(specStrengthLoc, 0.15f);
            glUniform1f(shininessLoc, 12.0f);
        }
        deskMatMesh->Draw(shader);

        // 3. Surrounding dark floor
        if (!depthPass) {
            glUniform1i(useDiffuseTexLoc, 0);
            glUniform1i(useSpecularTexLoc, 0);
            glUniform3f(baseColorLoc, 0.04f, 0.04f, 0.045f);
            glUniform1f(specStrengthLoc, 0.05f);
            glUniform1f(shininessLoc, 8.0f);
        }
        floorMesh->Draw(shader);

        // 4. Overhead zenithal lamp shade & glowing bulb (excluded during shadow depth pass)
        if (!depthPass) {
            glm::mat4 lampModel = glm::translate(glm::mat4(1.0f), lampPos);
            setTransform(lampModel);

            glUniform1i(useDiffuseTexLoc, 1);
            glUniform1i(useSpecularTexLoc, 1);
            glUniform3f(baseColorLoc, 1.0f, 1.0f, 1.0f);
            glUniform1f(specStrengthLoc, 0.70f);
            glUniform1f(shininessLoc, 48.0f);
            lampShadeMesh->Draw(shader);

            glUniform1i(isEmissiveLoc, 1);
            glUniform1i(useDiffuseTexLoc, 0);
            glUniform1i(useSpecularTexLoc, 0);
            glUniform3f(baseColorLoc, 1.0f, 0.94f, 0.78f);
            lampBulbMesh->Draw(shader);
            glUniform1i(isEmissiveLoc, 0);
        }
    }
}
