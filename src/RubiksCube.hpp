#ifndef RubiksCube_hpp
#define RubiksCube_hpp

#include "Mesh.hpp"
#include "Shader.hpp"

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include <array>
#include <deque>
#include <memory>
#include <random>
#include <vector>

namespace gps {

    enum CubeFace {
        FACE_RIGHT = 0,
        FACE_LEFT = 1,
        FACE_UP = 2,
        FACE_DOWN = 3,
        FACE_FRONT = 4,
        FACE_BACK = 5
    };

    struct SliceMove {
        CubeFace face;
        bool clockwise;
        float duration = 0.22f;
        bool recordHistory = true;
    };

    struct Cubelet {
        glm::ivec3 gridPos;       // Logical grid coordinate in {-1, 0, 1}^3
        glm::quat orientation;    // Accumulated 90-degree local orientation after committed turns
        std::array<bool, 6> hasSticker;
    };

    class RubiksCube {
    public:
        RubiksCube();
        ~RubiksCube();

        void update(float deltaTime);
        void queueMove(CubeFace face, bool clockwise = true);
        void scramble(int moveCount = 20);
        void solve();
        bool isAnimating() const;

        void Draw(gps::Shader& shader,
                  const glm::mat4& rootModel,
                  const glm::mat4& view,
                  GLint modelLoc,
                  GLint normalMatrixLoc,
                  GLint baseColorLoc,
                  GLint useDiffuseTexLoc,
                  GLint useSpecularTexLoc,
                  GLint specStrengthLoc,
                  GLint shininessLoc,
                  bool depthPass = false) const;

        float getLocalHalfExtent() const;

    private:
        void buildChamferedCubeMesh(float halfSize, float bevel);
        void buildStickerMesh(float halfWidth, float thickness, float bevel);
        bool isCubeletInFace(const Cubelet& c, CubeFace face) const;
        glm::vec3 getFaceAxis(CubeFace face) const;
        void commitCurrentMove();

        std::unique_ptr<gps::Mesh> bodyMesh;
        std::unique_ptr<gps::Mesh> stickerMesh;
        std::vector<Cubelet> cubelets;
        GLuint stickerDiffuseTex = 0;
        GLuint stickerSpecularTex = 0;

        std::deque<SliceMove> moveQueue;
        std::vector<SliceMove> moveHistory;
        bool animating = false;
        SliceMove currentMove{FACE_UP, true, 0.22f, true};
        float animProgress = 0.0f;
        std::mt19937 rng;

        static constexpr float cubeletSpacing = 1.0f;
        static constexpr float cubeletHalfSize = 0.482f;
        static constexpr float cubeletBevel = 0.055f;
    };
}

#endif /* RubiksCube_hpp */
