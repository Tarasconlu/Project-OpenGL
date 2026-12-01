#include "RubiksCube.hpp"

#include <glm/gtc/matrix_inverse.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

namespace gps {

    namespace {
        struct FaceFrame {
            glm::vec3 normal;
            glm::vec3 right;
            glm::vec3 up;
        };

        const std::array<FaceFrame, 6> kFaceFrames = {{
            {glm::vec3( 1.0f,  0.0f,  0.0f), glm::vec3( 0.0f, 0.0f, -1.0f), glm::vec3(0.0f, 1.0f,  0.0f)}, // +X Right
            {glm::vec3(-1.0f,  0.0f,  0.0f), glm::vec3( 0.0f, 0.0f,  1.0f), glm::vec3(0.0f, 1.0f,  0.0f)}, // -X Left
            {glm::vec3( 0.0f,  1.0f,  0.0f), glm::vec3( 1.0f, 0.0f,  0.0f), glm::vec3(0.0f, 0.0f, -1.0f)}, // +Y Up
            {glm::vec3( 0.0f, -1.0f,  0.0f), glm::vec3( 1.0f, 0.0f,  0.0f), glm::vec3(0.0f, 0.0f,  1.0f)}, // -Y Down
            {glm::vec3( 0.0f,  0.0f,  1.0f), glm::vec3( 1.0f, 0.0f,  0.0f), glm::vec3(0.0f, 1.0f,  0.0f)}, // +Z Front
            {glm::vec3( 0.0f,  0.0f, -1.0f), glm::vec3(-1.0f, 0.0f,  0.0f), glm::vec3(0.0f, 1.0f,  0.0f)}  // -Z Back
        }};

        // Standard Western Rubik's Cube sticker palette (sRGB-balanced linear-friendly values)
        const std::array<glm::vec3, 6> kFaceColors = {{
            glm::vec3(0.78f, 0.05f, 0.05f), // +X Red
            glm::vec3(0.92f, 0.28f, 0.02f), // -X Orange
            glm::vec3(0.92f, 0.92f, 0.90f), // +Y White
            glm::vec3(0.90f, 0.76f, 0.03f), // -Y Yellow
            glm::vec3(0.03f, 0.56f, 0.14f), // +Z Green
            glm::vec3(0.04f, 0.16f, 0.75f)  // -Z Blue
        }};

        // Local rotation aligning +Z sticker onto each cube face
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

    RubiksCube::RubiksCube() {
        buildChamferedCubeMesh(cubeletHalfSize, cubeletBevel);
        buildStickerMesh(0.385f, 0.016f, 0.024f);

        cubelets.reserve(27);
        for (int x = -1; x <= 1; ++x) {
            for (int y = -1; y <= 1; ++y) {
                for (int z = -1; z <= 1; ++z) {
                    Cubelet c;
                    c.gridPos = glm::ivec3(x, y, z);
                    c.orientation = glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
                    c.hasSticker = {
                        x ==  1, // +X Right
                        x == -1, // -X Left
                        y ==  1, // +Y Up
                        y == -1, // -Y Down
                        z ==  1, // +Z Front
                        z == -1  // -Z Back
                    };
                    cubelets.push_back(c);
                }
            }
        }
    }

    float RubiksCube::getLocalHalfExtent() const {
        return cubeletSpacing + cubeletHalfSize;
    }

    void RubiksCube::buildChamferedCubeMesh(float halfSize, float bevel) {
        std::vector<Vertex> vertices;
        std::vector<GLuint> indices;

        float s = halfSize - bevel;
        float h = halfSize;

        // 1. Six flat main faces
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

        // 2. Twelve beveled edge strips between orthogonal faces
        for (int i = 0; i < 6; ++i) {
            for (int j = i + 1; j < 6; ++j) {
                const glm::vec3& nA = kFaceFrames[i].normal;
                const glm::vec3& nB = kFaceFrames[j].normal;
                if (glm::dot(nA, nB) != 0.0f) {
                    continue; // opposite faces do not share an edge
                }

                glm::vec3 tangent = glm::cross(nA, nB);
                glm::vec3 a0 = nA * h + nB * s - tangent * s;
                glm::vec3 a1 = nA * h + nB * s + tangent * s;
                glm::vec3 b0 = nB * h + nA * s - tangent * s;
                glm::vec3 b1 = nB * h + nA * s + tangent * s;

                glm::vec3 edgeNormal = glm::normalize(nA + nB);
                // Winding (b0, b1, a1, a0) produces outward normal along (nA + nB)
                appendQuad(vertices, indices,
                           b0, b1, a1, a0,
                           edgeNormal, edgeNormal, edgeNormal, edgeNormal,
                           glm::vec2(0.0f, 0.0f), glm::vec2(1.0f, 0.0f),
                           glm::vec2(1.0f, 1.0f), glm::vec2(0.0f, 1.0f));
            }
        }

        // 3. Eight triangular beveled corners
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

        // Raised front face of the vinyl sticker
        appendQuad(vertices, indices,
                   glm::vec3(-inner, -inner, thickness),
                   glm::vec3( inner, -inner, thickness),
                   glm::vec3( inner,  inner, thickness),
                   glm::vec3(-inner,  inner, thickness),
                   nFront, nFront, nFront, nFront,
                   glm::vec2(0.0f, 0.0f), glm::vec2(1.0f, 0.0f),
                   glm::vec2(1.0f, 1.0f), glm::vec2(0.0f, 1.0f));

        // Four beveled side skirts descending onto the cubelet surface (z = 0)
        struct EdgeDir { glm::vec2 a; glm::vec2 b; glm::vec3 n; };
        const std::array<EdgeDir, 4> edges = {{
            {glm::vec2(-1.0f, -1.0f), glm::vec2( 1.0f, -1.0f), glm::normalize(glm::vec3( 0.0f, -1.0f, 0.8f))},
            {glm::vec2( 1.0f, -1.0f), glm::vec2( 1.0f,  1.0f), glm::normalize(glm::vec3( 1.0f,  0.0f, 0.8f))},
            {glm::vec2( 1.0f,  1.0f), glm::vec2(-1.0f,  1.0f), glm::normalize(glm::vec3( 0.0f,  1.0f, 0.8f))},
            {glm::vec2(-1.0f,  1.0f), glm::vec2(-1.0f, -1.0f), glm::normalize(glm::vec3(-1.0f,  0.0f, 0.8f))}
        }};

        for (const auto& e : edges) {
            glm::vec3 p0(e.a.x * halfWidth, e.a.y * halfWidth, 0.0f);
            glm::vec3 p1(e.b.x * halfWidth, e.b.y * halfWidth, 0.0f);
            glm::vec3 p2(e.b.x * inner,     e.b.y * inner,     thickness);
            glm::vec3 p3(e.a.x * inner,     e.a.y * inner,     thickness);

            appendQuad(vertices, indices,
                       p0, p1, p2, p3,
                       e.n, e.n, e.n, e.n,
                       glm::vec2(0.0f, 0.0f), glm::vec2(1.0f, 0.0f),
                       glm::vec2(1.0f, 1.0f), glm::vec2(0.0f, 1.0f));
        }

        stickerMesh = std::make_unique<gps::Mesh>(vertices, indices, std::vector<Texture>{});
    }

    void RubiksCube::Draw(gps::Shader& shader,
                          const glm::mat4& rootModel,
                          const glm::mat4& view,
                          GLint modelLoc,
                          GLint normalMatrixLoc,
                          GLint baseColorLoc,
                          GLint useTextureLoc,
                          GLint specStrengthLoc,
                          GLint shininessLoc,
                          bool depthPass) const {
        shader.useShaderProgram();

        for (const auto& c : cubelets) {
            glm::vec3 localOffset = glm::vec3(c.gridPos) * cubeletSpacing;
            glm::mat4 cubeletModel = glm::translate(rootModel, localOffset) * glm::mat4_cast(c.orientation);

            glUniformMatrix4fv(modelLoc, 1, GL_FALSE, glm::value_ptr(cubeletModel));
            if (!depthPass) {
                glm::mat3 normalMat = glm::mat3(glm::inverseTranspose(view * cubeletModel));
                glUniformMatrix3fv(normalMatrixLoc, 1, GL_FALSE, glm::value_ptr(normalMat));
                glUniform1i(useTextureLoc, 0);
                // Dark satin ABS plastic body
                glUniform3f(baseColorLoc, 0.045f, 0.045f, 0.05f);
                glUniform1f(specStrengthLoc, 0.28f);
                glUniform1f(shininessLoc, 24.0f);
            }
            bodyMesh->Draw(shader);

            // Draw exterior stickers for this cubelet
            for (int f = 0; f < 6; ++f) {
                if (!c.hasSticker[f]) {
                    continue;
                }
                glm::mat4 stickerModel = cubeletModel * stickerFaceTransform(f, cubeletHalfSize - 0.001f);
                glUniformMatrix4fv(modelLoc, 1, GL_FALSE, glm::value_ptr(stickerModel));
                if (!depthPass) {
                    glm::mat3 stickerNormalMat = glm::mat3(glm::inverseTranspose(view * stickerModel));
                    glUniformMatrix3fv(normalMatrixLoc, 1, GL_FALSE, glm::value_ptr(stickerNormalMat));
                    glUniform3fv(baseColorLoc, 1, glm::value_ptr(kFaceColors[f]));
                    // Glossy vinyl sticker surface
                    glUniform1f(specStrengthLoc, 0.65f);
                    glUniform1f(shininessLoc, 64.0f);
                }
                stickerMesh->Draw(shader);
            }
        }
    }
}
