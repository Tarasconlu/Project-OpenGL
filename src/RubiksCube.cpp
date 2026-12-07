#include "RubiksCube.hpp"
#include "SceneEnvironment.hpp"

#include <glm/gtc/matrix_inverse.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include <cmath>

namespace gps {

    namespace {
        struct FaceFrame {
            glm::vec3 normal;
            glm::vec3 right;
            glm::vec3 up;
        };

        const std::array<FaceFrame, 6> kFaceFrames = {{
            {glm::vec3( 1.0f,  0.0f,  0.0f), glm::vec3( 0.0f, 0.0f, -1.0f), glm::vec3(0.0f, 1.0f,  0.0f)},
            {glm::vec3(-1.0f,  0.0f,  0.0f), glm::vec3( 0.0f, 0.0f,  1.0f), glm::vec3(0.0f, 1.0f,  0.0f)},
            {glm::vec3( 0.0f,  1.0f,  0.0f), glm::vec3( 1.0f, 0.0f,  0.0f), glm::vec3(0.0f, 0.0f, -1.0f)},
            {glm::vec3( 0.0f, -1.0f,  0.0f), glm::vec3( 1.0f, 0.0f,  0.0f), glm::vec3(0.0f, 0.0f,  1.0f)},
            {glm::vec3( 0.0f,  0.0f,  1.0f), glm::vec3( 1.0f, 0.0f,  0.0f), glm::vec3(0.0f, 1.0f,  0.0f)},
            {glm::vec3( 0.0f,  0.0f, -1.0f), glm::vec3(-1.0f, 0.0f,  0.0f), glm::vec3(0.0f, 1.0f,  0.0f)}
        }};

        const std::array<glm::vec3, 6> kFaceColors = {{
            glm::vec3(0.78f, 0.05f, 0.05f), // +X Red
            glm::vec3(0.92f, 0.28f, 0.02f), // -X Orange
            glm::vec3(0.92f, 0.92f, 0.90f), // +Y White
            glm::vec3(0.90f, 0.76f, 0.03f), // -Y Yellow
            glm::vec3(0.03f, 0.56f, 0.14f), // +Z Green
            glm::vec3(0.04f, 0.16f, 0.75f)  // -Z Blue
        }};

        glm::mat4 stickerFaceTransform(int faceIndex, float surfaceOffset) {
            glm::mat4 m(1.0f);
            switch (faceIndex) {
                case FACE_RIGHT:
                    m = glm::rotate(m, glm::radians(90.0f), glm::vec3(0.0f, 1.0f, 0.0f));
                    break;
                case FACE_LEFT:
                    m = glm::rotate(m, glm::radians(-90.0f), glm::vec3(0.0f, 1.0f, 0.0f));
                    break;
                case FACE_UP:
                    m = glm::rotate(m, glm::radians(-90.0f), glm::vec3(1.0f, 0.0f, 0.0f));
                    break;
                case FACE_DOWN:
                    m = glm::rotate(m, glm::radians(90.0f), glm::vec3(1.0f, 0.0f, 0.0f));
                    break;
                case FACE_FRONT:
                    break;
                case FACE_BACK:
                    m = glm::rotate(m, glm::radians(180.0f), glm::vec3(0.0f, 1.0f, 0.0f));
                    break;
            }
            return glm::translate(m, glm::vec3(0.0f, 0.0f, surfaceOffset));
        }

        void appendQuad(std::vector<Vertex>& vertices,
                        std::vector<GLuint>& indices,
                        const glm::vec3& p0,
                        const glm::vec3& p1,
                        const glm::vec3& p2,
                        const glm::vec3& p3,
                        const glm::vec3& n0,
                        const glm::vec3& n1,
                        const glm::vec3& n2,
                        const glm::vec3& n3,
                        const glm::vec2& uv0,
                        const glm::vec2& uv1,
                        const glm::vec2& uv2,
                        const glm::vec2& uv3) {
            GLuint base = static_cast<GLuint>(vertices.size());
            vertices.push_back({p0, glm::normalize(n0), uv0});
            vertices.push_back({p1, glm::normalize(n1), uv1});
            vertices.push_back({p2, glm::normalize(n2), uv2});
            vertices.push_back({p3, glm::normalize(n3), uv3});

            indices.push_back(base + 0);
            indices.push_back(base + 1);
            indices.push_back(base + 2);
            indices.push_back(base + 0);
            indices.push_back(base + 2);
            indices.push_back(base + 3);
        }
    } // namespace

    RubiksCube::RubiksCube()
        : rng(std::random_device{}()) {
        // Load shared sticker grain (diffuse) and shine mask (specular) textures once on the GPU
        stickerDiffuseTex = loadTexture2D("textures/sticker_diffuse.png", true, true);
        stickerSpecularTex = loadTexture2D("textures/sticker_specular.png", false, true);

        // Only one chamfered body mesh and one beveled sticker mesh are uploaded to GPU memory;
        // Draw() reuses them 27 times (and up to 54 times) with different Model matrices.
        buildChamferedCubeMesh(cubeletHalfSize, cubeletBevel);
        buildStickerMesh(0.385f, 0.016f, 0.024f);

        // Logical 3x3x3 grid: coordinates x, y, z range from -1 to +1
        cubelets.reserve(27);
        for (int x = -1; x <= 1; ++x) {
            for (int y = -1; y <= 1; ++y) {
                for (int z = -1; z <= 1; ++z) {
                    Cubelet c;
                    c.gridPos = glm::ivec3(x, y, z);
                    c.orientation = glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
                    // Stickers exist only on faces exposed on the outside of the 3x3x3 cube
                    c.hasSticker = {
                        x ==  1,
                        x == -1,
                        y ==  1,
                        y == -1,
                        z ==  1,
                        z == -1
                    };
                    cubelets.push_back(c);
                }
            }
        }
    }

    RubiksCube::~RubiksCube() {
        if (stickerDiffuseTex != 0) glDeleteTextures(1, &stickerDiffuseTex);
        if (stickerSpecularTex != 0) glDeleteTextures(1, &stickerSpecularTex);
    }

    float RubiksCube::getLocalHalfExtent() const {
        return cubeletSpacing + cubeletHalfSize;
    }

    bool RubiksCube::isAnimating() const {
        return animating || !moveQueue.empty();
    }

    bool RubiksCube::isCubeletInFace(const Cubelet& c, CubeFace face) const {
        switch (face) {
            case FACE_RIGHT: return c.gridPos.x == 1;
            case FACE_LEFT:  return c.gridPos.x == -1;
            case FACE_UP:    return c.gridPos.y == 1;
            case FACE_DOWN:  return c.gridPos.y == -1;
            case FACE_FRONT: return c.gridPos.z == 1;
            case FACE_BACK:  return c.gridPos.z == -1;
        }
        return false;
    }

    glm::vec3 RubiksCube::getFaceAxis(CubeFace face) const {
        return kFaceFrames[static_cast<size_t>(face)].normal;
    }

    void RubiksCube::queueMove(CubeFace face, bool clockwise) {
        moveQueue.push_back({face, clockwise, 0.22f, true});
    }

    void RubiksCube::scramble(int moveCount) {
        std::uniform_int_distribution<int> faceDist(0, 5);
        std::uniform_int_distribution<int> dirDist(0, 1);

        int prevFace = -1;
        for (int i = 0; i < moveCount; ++i) {
            int f = faceDist(rng);
            // Avoid picking the exact same face twice in a row so moves do not trivially cancel
            while (f == prevFace) {
                f = faceDist(rng);
            }
            prevFace = f;
            bool cw = (dirDist(rng) == 0);
            moveQueue.push_back({static_cast<CubeFace>(f), cw, 0.10f, true});
        }
    }

    void RubiksCube::solve() {
        // Wait until any active sequence finishes so history stays consistent
        if (animating || !moveQueue.empty() || moveHistory.empty()) {
            return;
        }
        // Replay the inverse of every recorded move in reverse order
        for (auto it = moveHistory.rbegin(); it != moveHistory.rend(); ++it) {
            moveQueue.push_back({it->face, !it->clockwise, 0.10f, false});
        }
        moveHistory.clear();
    }

    void RubiksCube::commitCurrentMove() {
        // Snap the 9 cubelets of the active slice cleanly onto their new 90-degree grid slots
        float targetAngle = currentMove.clockwise ? glm::radians(-90.0f) : glm::radians(90.0f);
        glm::vec3 axis = getFaceAxis(currentMove.face);
        glm::quat snapQuat = glm::angleAxis(targetAngle, axis);

        for (auto& c : cubelets) {
            if (!isCubeletInFace(c, currentMove.face)) {
                continue;
            }
            glm::vec3 rotatedPos = snapQuat * glm::vec3(c.gridPos);
            c.gridPos = glm::ivec3(
                static_cast<int>(std::lround(rotatedPos.x)),
                static_cast<int>(std::lround(rotatedPos.y)),
                static_cast<int>(std::lround(rotatedPos.z))
            );
            c.orientation = glm::normalize(snapQuat * c.orientation);
        }

        if (currentMove.recordHistory) {
            moveHistory.push_back(currentMove);
        }
    }

    void RubiksCube::update(float deltaTime) {
        if (!animating) {
            if (moveQueue.empty()) {
                return;
            }
            currentMove = moveQueue.front();
            moveQueue.pop_front();
            animating = true;
            animProgress = 0.0f;
        }

        animProgress += deltaTime / currentMove.duration;
        while (animating && animProgress >= 1.0f) {
            float overshootTime = (animProgress - 1.0f) * currentMove.duration;
            commitCurrentMove();

            if (!moveQueue.empty()) {
                currentMove = moveQueue.front();
                moveQueue.pop_front();
                animProgress = overshootTime / currentMove.duration;
            } else {
                animating = false;
                animProgress = 0.0f;
            }
        }
    }

    void RubiksCube::buildChamferedCubeMesh(float halfSize, float bevel) {
        std::vector<Vertex> vertices;
        std::vector<GLuint> indices;

        float s = halfSize - bevel;
        float h = halfSize;

        for (const auto& f : kFaceFrames) {
            glm::vec3 p0 = f.normal * h - f.right * s - f.up * s;
            glm::vec3 p1 = f.normal * h + f.right * s - f.up * s;
            glm::vec3 p2 = f.normal * h + f.right * s + f.up * s;
            glm::vec3 p3 = f.normal * h - f.right * s + f.up * s;

            appendQuad(vertices, indices,
                       p0, p1, p2, p3,
                       f.normal, f.normal, f.normal, f.normal,
                       glm::vec2(0.0f, 0.0f), glm::vec2(1.0f, 0.0f),
                       glm::vec2(1.0f, 1.0f), glm::vec2(0.0f, 1.0f));
        }

        for (int i = 0; i < 6; ++i) {
            for (int j = i + 1; j < 6; ++j) {
                const glm::vec3& nA = kFaceFrames[i].normal;
                const glm::vec3& nB = kFaceFrames[j].normal;
                if (glm::dot(nA, nB) != 0.0f) {
                    continue;
                }

                glm::vec3 tangent = glm::cross(nA, nB);
                glm::vec3 a0 = nA * h + nB * s - tangent * s;
                glm::vec3 a1 = nA * h + nB * s + tangent * s;
                glm::vec3 b0 = nB * h + nA * s - tangent * s;
                glm::vec3 b1 = nB * h + nA * s + tangent * s;

                glm::vec3 edgeNormal = glm::normalize(nA + nB);
                appendQuad(vertices, indices,
                           b0, b1, a1, a0,
                           edgeNormal, edgeNormal, edgeNormal, edgeNormal,
                           glm::vec2(0.0f, 0.0f), glm::vec2(1.0f, 0.0f),
                           glm::vec2(1.0f, 1.0f), glm::vec2(0.0f, 1.0f));
            }
        }

        for (int sx : {-1, 1}) {
            for (int sy : {-1, 1}) {
                for (int sz : {-1, 1}) {
                    glm::vec3 vx(sx * h, sy * s, sz * s);
                    glm::vec3 vy(sx * s, sy * h, sz * s);
                    glm::vec3 vz(sx * s, sy * s, sz * h);
                    glm::vec3 nCorner = glm::normalize(glm::vec3(static_cast<float>(sx),
                                                                 static_cast<float>(sy),
                                                                 static_cast<float>(sz)));

                    GLuint base = static_cast<GLuint>(vertices.size());
                    vertices.push_back({vx, nCorner, glm::vec2(0.0f, 0.0f)});
                    vertices.push_back({vy, nCorner, glm::vec2(1.0f, 0.0f)});
                    vertices.push_back({vz, nCorner, glm::vec2(0.5f, 1.0f)});

                    if (sx * sy * sz > 0) {
                        indices.push_back(base + 0);
                        indices.push_back(base + 1);
                        indices.push_back(base + 2);
                    } else {
                        indices.push_back(base + 0);
                        indices.push_back(base + 2);
                        indices.push_back(base + 1);
                    }
                }
            }
        }

        bodyMesh = std::make_unique<gps::Mesh>(vertices, indices, std::vector<Texture>{});
    }

    void RubiksCube::buildStickerMesh(float halfWidth, float thickness, float bevel) {
        std::vector<Vertex> vertices;
        std::vector<GLuint> indices;

        float inner = halfWidth - bevel;
        glm::vec3 nFront(0.0f, 0.0f, 1.0f);

        appendQuad(vertices, indices,
                   glm::vec3(-inner, -inner, thickness),
                   glm::vec3( inner, -inner, thickness),
                   glm::vec3( inner,  inner, thickness),
                   glm::vec3(-inner,  inner, thickness),
                   nFront, nFront, nFront, nFront,
                   glm::vec2(0.08f, 0.08f), glm::vec2(0.92f, 0.08f),
                   glm::vec2(0.92f, 0.92f), glm::vec2(0.08f, 0.92f));

        struct EdgeDir { glm::vec2 a; glm::vec2 b; glm::vec3 n; glm::vec2 uva; glm::vec2 uvb; glm::vec2 uvc; glm::vec2 uvd; };
        const std::array<EdgeDir, 4> edges = {{
            {{-1.0f, -1.0f}, { 1.0f, -1.0f}, glm::normalize(glm::vec3( 0.0f, -1.0f, 0.8f)), {0.0f, 0.0f}, {1.0f, 0.0f}, {0.92f, 0.08f}, {0.08f, 0.08f}},
            {{ 1.0f, -1.0f}, { 1.0f,  1.0f}, glm::normalize(glm::vec3( 1.0f,  0.0f, 0.8f)), {1.0f, 0.0f}, {1.0f, 1.0f}, {0.92f, 0.92f}, {0.92f, 0.08f}},
            {{ 1.0f,  1.0f}, {-1.0f,  1.0f}, glm::normalize(glm::vec3( 0.0f,  1.0f, 0.8f)), {1.0f, 1.0f}, {0.0f, 1.0f}, {0.08f, 0.92f}, {0.92f, 0.92f}},
            {{-1.0f,  1.0f}, {-1.0f, -1.0f}, glm::normalize(glm::vec3(-1.0f,  0.0f, 0.8f)), {0.0f, 1.0f}, {0.0f, 0.0f}, {0.08f, 0.08f}, {0.08f, 0.92f}}
        }};

        for (const auto& e : edges) {
            glm::vec3 p0(e.a.x * halfWidth, e.a.y * halfWidth, 0.0f);
            glm::vec3 p1(e.b.x * halfWidth, e.b.y * halfWidth, 0.0f);
            glm::vec3 p2(e.b.x * inner,     e.b.y * inner,     thickness);
            glm::vec3 p3(e.a.x * inner,     e.a.y * inner,     thickness);

            appendQuad(vertices, indices,
                       p0, p1, p2, p3,
                       e.n, e.n, e.n, e.n,
                       e.uva, e.uvb, e.uvc, e.uvd);
        }

        std::vector<Texture> stickerTextures;
        if (stickerDiffuseTex != 0) {
            stickerTextures.push_back({stickerDiffuseTex, "diffuseTexture", "textures/sticker_diffuse.png"});
        }
        if (stickerSpecularTex != 0) {
            stickerTextures.push_back({stickerSpecularTex, "specularTexture", "textures/sticker_specular.png"});
        }
        stickerMesh = std::make_unique<gps::Mesh>(vertices, indices, stickerTextures);
    }

    void RubiksCube::Draw(gps::Shader& shader,
                          const glm::mat4& rootModel,
                          const glm::mat4& view,
                          GLint modelLoc,
                          GLint normalMatrixLoc,
                          GLint baseColorLoc,
                          GLint useDiffuseTexLoc,
                          GLint useSpecularTexLoc,
                          GLint specStrengthLoc,
                          GLint shininessLoc,
                          bool depthPass) const {
        shader.useShaderProgram();

        glm::mat4 activeSliceMat(1.0f);
        if (animating) {
            float t = glm::clamp(animProgress, 0.0f, 1.0f);
            // Smoothstep easing: accelerates smoothly from rest and decelerates gently into the 90-degree snap
            float eased = t * t * (3.0f - 2.0f * t);
            float targetAngle = currentMove.clockwise ? glm::radians(-90.0f) : glm::radians(90.0f);
            glm::quat sliceQuat = glm::angleAxis(targetAngle * eased, getFaceAxis(currentMove.face));
            activeSliceMat = glm::mat4_cast(sliceQuat);
        }

        for (const auto& c : cubelets) {
            // If this cubelet belongs to the turning slice, rotate its local orbit around the cube center first
            glm::mat4 sliceRoot = (animating && isCubeletInFace(c, currentMove.face))
                                      ? (rootModel * activeSliceMat)
                                      : rootModel;

            // Child matrix = (root * sliceAnim) -> shifted to (x,y,z) grid slot -> committed local orientation
            glm::vec3 localOffset = glm::vec3(c.gridPos) * cubeletSpacing;
            glm::mat4 cubeletModel = glm::translate(sliceRoot, localOffset) * glm::mat4_cast(c.orientation);

            glUniformMatrix4fv(modelLoc, 1, GL_FALSE, glm::value_ptr(cubeletModel));
            // During the shadow depth pass only geometry matters, so we skip material and normal uniforms
            if (!depthPass) {
                // inverseTranspose keeps normals perpendicular even when objects are scaled
                glm::mat3 normalMat = glm::mat3(glm::inverseTranspose(view * cubeletModel));
                glUniformMatrix3fv(normalMatrixLoc, 1, GL_FALSE, glm::value_ptr(normalMat));
                glUniform1i(useDiffuseTexLoc, 0);
                glUniform1i(useSpecularTexLoc, 0);
                glUniform3f(baseColorLoc, 0.045f, 0.045f, 0.05f); // Satin black ABS plastic
                glUniform1f(specStrengthLoc, 0.28f);
                glUniform1f(shininessLoc, 24.0f);
            }
            bodyMesh->Draw(shader);

            for (int f = 0; f < 6; ++f) {
                if (!c.hasSticker[f]) {
                    continue;
                }
                glm::mat4 stickerModel = cubeletModel * stickerFaceTransform(f, cubeletHalfSize - 0.001f);
                glUniformMatrix4fv(modelLoc, 1, GL_FALSE, glm::value_ptr(stickerModel));
                if (!depthPass) {
                    glm::mat3 stickerNormalMat = glm::mat3(glm::inverseTranspose(view * stickerModel));
                    glUniformMatrix3fv(normalMatrixLoc, 1, GL_FALSE, glm::value_ptr(stickerNormalMat));
                    glUniform1i(useDiffuseTexLoc, stickerDiffuseTex != 0 ? 1 : 0);
                    glUniform1i(useSpecularTexLoc, stickerSpecularTex != 0 ? 1 : 0);
                    glUniform3fv(baseColorLoc, 1, glm::value_ptr(kFaceColors[f]));
                    glUniform1f(specStrengthLoc, 0.72f);
                    glUniform1f(shininessLoc, 64.0f);
                }
                stickerMesh->Draw(shader);
            }
        }
    }
}
