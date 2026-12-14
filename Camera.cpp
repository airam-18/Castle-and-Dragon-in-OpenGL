#include "Camera.hpp"

namespace gps {

    // Camera constructor
    Camera::Camera(glm::vec3 cameraPosition, glm::vec3 cameraTarget, glm::vec3 cameraUp) {
        this->cameraPosition = cameraPosition;
        this->cameraTarget = cameraTarget;
        this->cameraUpDirection = cameraUp;

        // Calculate initial front and right directions
        this->cameraFrontDirection = glm::normalize(cameraTarget - cameraPosition);
        this->cameraRightDirection = glm::normalize(glm::cross(this->cameraFrontDirection, this->cameraUpDirection));
    }

    // Return the view matrix, using the glm::lookAt() function
    glm::mat4 Camera::getViewMatrix() {
        return glm::lookAt(cameraPosition, cameraPosition + cameraFrontDirection, cameraUpDirection);
    }

    // Update the camera internal parameters following a camera move event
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
        }
    }

    // Update the camera internal parameters following a camera rotate event
    // yaw - camera rotation around the y axis
    // pitch - camera rotation around the x axis
    void Camera::rotate(float pitch, float yaw) {
        // Rotation around the Y axis (Yaw - left/right)
        glm::mat4 yawMatrix = glm::rotate(glm::mat4(1.0f), glm::radians(-yaw), glm::vec3(0.0f, 1.0f, 0.0f));
        glm::vec4 rotatedFront = yawMatrix * glm::vec4(cameraFrontDirection, 0.0f);
        cameraFrontDirection = glm::normalize(glm::vec3(rotatedFront));

        // Rotation around the Right axis (Pitch - up/down)
        glm::mat4 pitchMatrix = glm::rotate(glm::mat4(1.0f), glm::radians(-pitch), cameraRightDirection);
        rotatedFront = pitchMatrix * glm::vec4(cameraFrontDirection, 0.0f);

        glm::vec3 newFront = glm::normalize(glm::vec3(rotatedFront));

        // Prevent camera flip (looking too far up or down)
        if (abs(glm::dot(newFront, glm::vec3(0.0f, 1.0f, 0.0f))) < 0.99f) {
            cameraFrontDirection = newFront;
        }

        // Recalculate Right and Up vectors
        cameraRightDirection = glm::normalize(glm::cross(cameraFrontDirection, glm::vec3(0.0f, 1.0f, 0.0f)));
        cameraUpDirection = glm::normalize(glm::cross(cameraRightDirection, cameraFrontDirection));
    }
}