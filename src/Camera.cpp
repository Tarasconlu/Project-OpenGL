#include "Camera.hpp"

#include <algorithm>
#include <cmath>

namespace gps {

    Camera::Camera(glm::vec3 cameraPosition, glm::vec3 cameraTarget, glm::vec3 cameraUp)
        : cameraPosition(cameraPosition),
          worldUp(glm::normalize(cameraUp)) {
        // Initial look direction vector (from camera eye toward target point)
        glm::vec3 direction = glm::normalize(cameraTarget - cameraPosition);

        // Extract initial pitch (up/down) and yaw (left/right) angles so the first mouse move does not snap
        this->pitch = glm::degrees(std::asin(glm::clamp(direction.y, -1.0f, 1.0f)));
        this->yaw = glm::degrees(std::atan2(direction.z, direction.x));
        updateCameraVectors();
    }

    void Camera::updateCameraVectors() {
        // Convert spherical angles (yaw, pitch) into a unit 3D direction vector (x, y, z)
        glm::vec3 front;
        front.x = std::cos(glm::radians(yaw)) * std::cos(glm::radians(pitch));
        front.y = std::sin(glm::radians(pitch));
        front.z = std::sin(glm::radians(yaw)) * std::cos(glm::radians(pitch));
        cameraFrontDirection = glm::normalize(front);

        // Cross product builds an axis perpendicular to two other axes:
        // right = front x worldUp ; cameraUp = right x front
        cameraRightDirection = glm::normalize(glm::cross(cameraFrontDirection, worldUp));
        cameraUpDirection = glm::normalize(glm::cross(cameraRightDirection, cameraFrontDirection));
    }

    glm::mat4 Camera::getViewMatrix() const {
        // Build the View matrix that places the camera at the origin looking along cameraFrontDirection
        return glm::lookAt(cameraPosition, cameraPosition + cameraFrontDirection, cameraUpDirection);
    }

    void Camera::move(MOVE_DIRECTION direction, float speed) {
        switch (direction) {
            case MOVE_FORWARD:
                cameraPosition += cameraFrontDirection * speed;
                break;
            case MOVE_BACKWARD:
                cameraPosition -= cameraFrontDirection * speed;
                break;
            case MOVE_RIGHT:
                cameraPosition += cameraRightDirection * speed;
                break;
            case MOVE_LEFT:
                cameraPosition -= cameraRightDirection * speed;
                break;
            case MOVE_UP:
                cameraPosition += worldUp * speed;
                break;
            case MOVE_DOWN:
                cameraPosition -= worldUp * speed;
                break;
        }
    }

    void Camera::rotate(float pitchOffset, float yawOffset) {
        yaw += yawOffset;
        // Clamp vertical tilt between -89 and +89 degrees so the camera never flips upside down
        pitch = std::clamp(pitch + pitchOffset, -89.0f, 89.0f);
        updateCameraVectors();
    }

    glm::vec3 Camera::getPosition() const {
        return cameraPosition;
    }

    void Camera::setPosition(const glm::vec3& position) {
        cameraPosition = position;
    }

    glm::vec3 Camera::getFrontDirection() const {
        return cameraFrontDirection;
    }

    glm::vec3 Camera::getRightDirection() const {
        return cameraRightDirection;
    }

    glm::vec3 Camera::getUpDirection() const {
        return cameraUpDirection;
    }
}
