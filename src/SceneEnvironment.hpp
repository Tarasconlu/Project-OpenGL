#ifndef SceneEnvironment_hpp
#define SceneEnvironment_hpp

#include "Mesh.hpp"
#include "Shader.hpp"

#include <glm/glm.hpp>
#include <memory>
#include <string>
#include <vector>

namespace gps {

    // Axis-aligned bounding box used for camera-vs-scene collision detection
    struct AABB {
        glm::vec3 min;
        glm::vec3 max;
    };

    // Shared texture loader with mipmaps and proper sRGB / linear internal format
    GLuint loadTexture2D(const std::string& path, bool isSRGB, bool clampToEdge = false);

    class SceneEnvironment {
    public:
        SceneEnvironment(const glm::vec3& lampPosition);
        ~SceneEnvironment();

        void Draw(gps::Shader& shader,
                  const glm::mat4& view,
                  GLint modelLoc,
                  GLint normalMatrixLoc,
                  GLint baseColorLoc,
                  GLint useDiffuseTexLoc,
                  GLint useSpecularTexLoc,
                  GLint specStrengthLoc,
                  GLint shininessLoc,
                  GLint isEmissiveLoc,
                  bool depthPass = false) const;

        // Top surface height (table top + desk mat) where the Rubik's Cube rests
        float getSurfaceTopY() const;

        // Static scene obstacle AABBs (table top, four legs, overhead lamp)
        std::vector<AABB> getCollisionBoxes() const;

    private:
        void buildTableMeshes();
        void buildDeskMatMesh();
        void buildFloorMesh();
        void buildLampMeshes();

        glm::vec3 lampPos;

        std::vector<GLuint> ownedTextures;
        std::unique_ptr<gps::Mesh> tableTopMesh;
        std::unique_ptr<gps::Mesh> tableLegsMesh;
        std::unique_ptr<gps::Mesh> deskMatMesh;
        std::unique_ptr<gps::Mesh> floorMesh;
        std::unique_ptr<gps::Mesh> lampShadeMesh;
        std::unique_ptr<gps::Mesh> lampBulbMesh;

        static constexpr float matThickness = 0.012f;
    };
}

#endif /* SceneEnvironment_hpp */
