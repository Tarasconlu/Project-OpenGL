#ifndef Camera_hpp
#define Camera_hpp

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

namespace gps {

    enum MOVE_DIRECTION {
        MOVE_FORWARD,
        MOVE_BACKWARD,
        MOVE_RIGHT,
        MOVE_LEFT,
        MOVE_UP,
        MOVE_DOWN
    };

    class Camera {
    public:
        // Camera constructor: initializes basis vectors and Euler angles from initial target
        Camera(glm::vec3 cameraPosition, glm::vec3 cameraTarget, glm::vec3 cameraUp);

        // Return the view matrix using glm::lookAt()
        glm::mat4 getViewMatrix() const;

        // Move the camera along its local basis axes
        void move(MOVE_DIRECTION direction, float speed);

        // Apply incremental rotation (in degrees): pitch around local right, yaw around world up
        void rotate(float pitchOffset, float yawOffset);

        // Accessors used for interaction, collisions, and inspection mode
        glm::vec3 getPosition() const;
        void setPosition(const glm::vec3& position);
        glm::vec3 getFrontDirection() const;
        glm::vec3 getRightDirection() const;
        glm::vec3 getUpDirection() const;

    private:
        void updateCameraVectors();

        glm::vec3 cameraPosition;
        glm::vec3 worldUp;
        glm::vec3 cameraFrontDirection;
        glm::vec3 cameraRightDirection;
        glm::vec3 cameraUpDirection;

        float yaw;
        float pitch;
    };
}

#endif /* Camera_hpp */
