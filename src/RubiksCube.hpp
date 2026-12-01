#ifndef RubiksCube_hpp
#define RubiksCube_hpp

#include "Mesh.hpp"
#include "Shader.hpp"

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include <array>
#include <memory>
#include <vector>

namespace gps {

    // Face indices matching standard Rubik's Cube orientation:
    // +X = Right (Red), -X = Left (Orange), +Y = Up (White),
    // -Y = Down (Yellow), +Z = Front (Green), -Z = Back (Blue)
    enum CubeFace {
        FACE_RIGHT = 0,
        FACE_LEFT = 1,
        FACE_UP = 2,
        FACE_DOWN = 3,
        FACE_FRONT = 4,
        FACE_BACK = 5
    };

    struct Cubelet {
        glm::ivec3 gridPos;       // Logical grid coordinate in {-1, 0, 1}^3
        glm::quat orientation;    // Local orientation (used later in Phase 4 for slice animations)
        std::array<bool, 6> hasSticker;
    };

    class RubiksCube {
    public:
        RubiksCube();

        // Draw all 27 cubelets and their exterior colored stickers
        void Draw(gps::Shader& shader,
                  const glm::mat4& rootModel,
                  const glm::mat4& view,
                  GLint modelLoc,
                  GLint normalMatrixLoc,
                  GLint baseColorLoc,
                  GLint useTextureLoc,
                  GLint specStrengthLoc,
                  GLint shininessLoc,
                  bool depthPass = false) const;

        // Half-extent of the full 3x3x3 cube in local coordinates (used for table placement & collisions)
        float getLocalHalfExtent() const;

    private:
        void buildChamferedCubeMesh(float halfSize, float bevel);
        void buildStickerMesh(float halfWidth, float thickness, float bevel);

        std::unique_ptr<gps::Mesh> bodyMesh;
        std::unique_ptr<gps::Mesh> stickerMesh;
        std::vector<Cubelet> cubelets;

        static constexpr float cubeletSpacing = 1.0f;
        static constexpr float cubeletHalfSize = 0.482f;
        static constexpr float cubeletBevel = 0.055f;
    };
}

#endif /* RubiksCube_hpp */
