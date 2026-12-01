#include "Camera.hpp"

#include <algorithm>
#include <cmath>

namespace gps {

    Camera::Camera(glm::vec3 cameraPosition, glm::vec3 cameraTarget, glm::vec3 cameraUp)
        : cameraPosition(cameraPosition),
          worldUp(glm::normalize(cameraUp)) {
        // Vecteur de visee initial (de la camera vers le point cible)
        glm::vec3 direction = glm::normalize(cameraTarget - cameraPosition);

        // On extrait les angles initiaux (pitch = haut/bas, yaw = gauche/droite) pour eviter un saut au 1er mouvement souris
        this->pitch = glm::degrees(std::asin(glm::clamp(direction.y, -1.0f, 1.0f)));
        this->yaw = glm::degrees(std::atan2(direction.z, direction.x));
        updateCameraVectors();
    }

    void Camera::updateCameraVectors() {
        // Conversion coordonnees spheriques (angles yaw/pitch) -> vecteur direction 3D (x, y, z) de longueur 1
        glm::vec3 front;
        front.x = std::cos(glm::radians(yaw)) * std::cos(glm::radians(pitch));
        front.y = std::sin(glm::radians(pitch));
        front.z = std::sin(glm::radians(yaw)) * std::cos(glm::radians(pitch));
        cameraFrontDirection = glm::normalize(front);

        // Le produit vectoriel (cross) donne un axe perpendiculaire a deux autres axes :
        // droite = avant x haut_du_monde ; haut_camera = droite x avant
        cameraRightDirection = glm::normalize(glm::cross(cameraFrontDirection, worldUp));
        cameraUpDirection = glm::normalize(glm::cross(cameraRightDirection, cameraFrontDirection));
    }

    glm::mat4 Camera::getViewMatrix() const {
        // Fabrique la matrice View qui place la camera a l'origine et oriente la scene dans son axe de visee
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
        // On bloque l'inclinaison verticale entre -89 et +89 degres pour empecher la camera de se retourner a la verticale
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
