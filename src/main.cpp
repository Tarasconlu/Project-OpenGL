#if defined(__APPLE__)
    #define GLFW_INCLUDE_GLCOREARB
    #define GL_SILENCE_DEPRECATION
#else
    #define GLEW_STATIC
    #include <GL/glew.h>
#endif

#include <GLFW/glfw3.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/matrix_inverse.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtc/type_ptr.hpp>

#include "Shader.hpp"
#include "Mesh.hpp"
#include "Camera.hpp"
#include "RubiksCube.hpp"
#include "SceneEnvironment.hpp"
#include "DustSystem.hpp"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <memory>
#include <vector>

// Window state
int glWindowWidth = 1280;
int glWindowHeight = 720;
int retinaWidth = 0;
int retinaHeight = 0;
GLFWwindow* glWindow = nullptr;

// Shadow map resolution (2048x2048 gives crisp edges on the desk mat and table)
const unsigned int SHADOW_WIDTH = 2048;
const unsigned int SHADOW_HEIGHT = 2048;
const float LIGHT_NEAR_PLANE = 0.25f;
const float LIGHT_FAR_PLANE = 6.0f;

// Rendering modes required by rubric 3.3
enum RenderMode {
    RENDER_SOLID = 0,
    RENDER_WIREFRAME = 1,
    RENDER_FLAT = 2,
    RENDER_SMOOTH = 3
};
RenderMode currentRenderMode = RENDER_SOLID;

// Camera modes:
// - HUMAN (default): fixed observer position in front of the table; mouse looks around, right-click inspects cube
// - FREE (toggle with C): full ZQSD + Space/Shift free flight around the room
enum CameraMode {
    CAMERA_HUMAN = 0,
    CAMERA_FREE = 1
};
CameraMode currentCameraMode = CAMERA_HUMAN;
const glm::vec3 humanStandPos(0.0f, 1.05f, 1.90f);

// Timing (frame-rate independent movement and smooth transitions)
float deltaTime = 0.0f;
float lastFrameTime = 0.0f;

// Camera starting in Human Observer mode looking directly at the Rubik's Cube
gps::Camera myCamera(
    humanStandPos,
    glm::vec3(0.0f, 0.22f, 0.0f),
    glm::vec3(0.0f, 1.0f, 0.0f)
);
float cameraMoveSpeed = 2.6f;
float mouseSensitivity = 0.12f;
float inspectRotSensitivity = 0.25f;
bool firstMouse = true;
bool cursorCaptured = true;
double lastMouseX = 640.0;
double lastMouseY = 360.0;

// Input state
bool pressedKeys[1024] = {false};

// Rubik's Cube resting & Resident Evil-style inspection state
glm::vec3 tableCubeXZ(0.0f, 0.0f, 0.0f);
float tableCubeYaw = 28.0f;
float cubeScale = 0.135f;
bool autoRotateCube = false;

bool isInspecting = false;
float inspectDistance = 1.25f;
glm::vec3 currentCubePos(0.0f, 0.22f, 0.0f);
float currentCubeScale = 0.135f;
glm::quat currentCubeQuat = glm::angleAxis(glm::radians(28.0f), glm::vec3(0.0f, 1.0f, 0.0f));
glm::quat inspectCubeQuat = currentCubeQuat;

// Multi-light setup (rubric 3.2 + 3.7):
// 1. Zenithal spotlight hanging above the desk mat (casts shadows + keeps room in black darkness)
glm::vec3 zenithSpotPos(0.0f, 2.35f, 0.0f);
glm::vec3 zenithSpotDir(0.0f, -1.0f, 0.0f);
glm::vec3 zenithSpotColor(0.76f, 0.72f, 0.64f);

// 2. Local point light just beneath the bulb to illuminate the inner lamp shade
glm::vec3 bulbPointPos(0.0f, 2.30f, 0.0f);
glm::vec3 bulbPointColor(0.76f, 0.67f, 0.50f);

// 3. Global directional light (very faint night fill, toggleable with G)
glm::vec3 dirLightDir(0.4f, 1.0f, 0.3f);
glm::vec3 dirLightColor(0.06f, 0.07f, 0.10f);
bool dirLightEnabled = false;

// 4. Optional player flashlight (toggleable with F)
bool flashlightEnabled = false;

// Black distance fog (toggleable with B) & illuminated floating dust (toggleable with T)
bool fogEnabled = true;
float fogDensity = 0.16f;
bool dustEnabled = true;

// Shadow mapping resources & debug toggle (M)
GLuint shadowMapFBO = 0;
GLuint depthMapTexture = 0;
bool showDepthMap = false;

// Scene objects & shaders
std::unique_ptr<gps::RubiksCube> rubiksCube;
std::unique_ptr<gps::SceneEnvironment> sceneEnv;
std::unique_ptr<gps::DustSystem> dustSystem;
std::unique_ptr<gps::Mesh> screenQuadMesh;
gps::Shader mainShader;
gps::Shader depthMapShader;
gps::Shader screenQuadShader;
gps::Shader dustShader;

// Cached uniform locations (mainShader)
glm::mat4 projection;
GLint modelLoc = -1;
GLint viewLoc = -1;
GLint projectionLoc = -1;
GLint normalMatrixLoc = -1;
GLint lightSpaceTrLoc = -1;
GLint shadowMapLoc = -1;

GLint spotPosLoc = -1;
GLint spotDirLoc = -1;
GLint spotColorLoc = -1;
GLint spotCutOffLoc = -1;
GLint spotOuterCutOffLoc = -1;

GLint pointPosLoc = -1;
GLint pointColorLoc = -1;

GLint dirLightDirLoc = -1;
GLint dirLightColorLoc = -1;
GLint dirLightEnabledLoc = -1;

GLint flashlightEnabledLoc = -1;
GLint flashCutOffLoc = -1;
GLint flashOuterCutOffLoc = -1;

GLint fogEnabledLoc = -1;
GLint fogDensityLoc = -1;

GLint useDiffuseTexLoc = -1;
GLint useSpecularTexLoc = -1;
GLint baseColorLoc = -1;
GLint specStrengthLoc = -1;
GLint shininessLoc = -1;
GLint flatShadingLoc = -1;
GLint isEmissiveLoc = -1;

// Cached uniform locations (depthMapShader)
GLint depthModelLoc = -1;
GLint depthLightSpaceLoc = -1;

// Cached uniform locations (dustShader)
GLint dustViewLoc = -1;
GLint dustProjLoc = -1;
GLint dustLightSpaceLoc = -1;
GLint dustViewportHeightLoc = -1;
GLint dustShadowMapLoc = -1;
GLint dustSpotPosLoc = -1;
GLint dustSpotDirLoc = -1;
GLint dustSpotColorLoc = -1;
GLint dustSpotCutOffLoc = -1;
GLint dustSpotOuterCutOffLoc = -1;
GLint dustFlashEnabledLoc = -1;
GLint dustFlashCutOffLoc = -1;
GLint dustFlashOuterCutOffLoc = -1;
GLint dustDirLightEnabledLoc = -1;
GLint dustFogEnabledLoc = -1;
GLint dustFogDensityLoc = -1;

void applyRenderMode(RenderMode mode) {
    currentRenderMode = mode;
}

void toggleCameraMode() {
    if (currentCameraMode == CAMERA_HUMAN) {
        currentCameraMode = CAMERA_FREE;
        std::cout << "[Camera] Mode LIBRE (ZQSD + Espace/Shift actifs)\n";
    } else {
        currentCameraMode = CAMERA_HUMAN;
        myCamera.setPosition(humanStandPos);
        std::cout << "[Camera] Mode HUMAINE (Position fixe devant la table, souris pour regarder)\n";
    }
}

void toggleInspectMode() {
    isInspecting = !isInspecting;
    if (isInspecting) {
        inspectCubeQuat = currentCubeQuat;
        inspectDistance = 1.25f;
        std::cout << "[Inspection] Rubik's Cube pris en main (Souris = tourner, Molette = distance, Clic droit = reposer)\n";
    } else {
        std::cout << "[Exploration] Rubik's Cube repose sur le tapis\n";
    }
}

void windowResizeCallback(GLFWwindow* /*window*/, int width, int height) {
    if (width <= 0 || height <= 0) {
        return;
    }
    glWindowWidth = width;
    glWindowHeight = height;
    glfwGetFramebufferSize(glWindow, &retinaWidth, &retinaHeight);
    glViewport(0, 0, retinaWidth, retinaHeight);

    mainShader.useShaderProgram();
    projection = glm::perspective(
        glm::radians(45.0f),
        static_cast<float>(retinaWidth) / static_cast<float>(retinaHeight),
        0.1f,
        100.0f
    );
    glUniformMatrix4fv(projectionLoc, 1, GL_FALSE, glm::value_ptr(projection));

    dustShader.useShaderProgram();
    glUniformMatrix4fv(dustProjLoc, 1, GL_FALSE, glm::value_ptr(projection));
    glUniform1f(dustViewportHeightLoc, static_cast<float>(retinaHeight));
}

void keyboardCallback(GLFWwindow* window, int key, int /*scancode*/, int action, int mods) {
    if (key == GLFW_KEY_ESCAPE && action == GLFW_PRESS) {
        if (isInspecting) {
            toggleInspectMode();
        } else {
            glfwSetWindowShouldClose(window, GL_TRUE);
        }
    }

    if (action == GLFW_PRESS) {
        if (key == GLFW_KEY_1) applyRenderMode(RENDER_SOLID);
        if (key == GLFW_KEY_2) applyRenderMode(RENDER_WIREFRAME);
        if (key == GLFW_KEY_3) applyRenderMode(RENDER_FLAT);
        if (key == GLFW_KEY_4) applyRenderMode(RENDER_SMOOTH);
        if (key == GLFW_KEY_C) toggleCameraMode();
        if (key == GLFW_KEY_P) autoRotateCube = !autoRotateCube;
        if (key == GLFW_KEY_M) {
            showDepthMap = !showDepthMap;
            std::cout << "[Debug] Vue Depth Map : " << (showDepthMap ? "ON" : "OFF") << "\n";
        }
        if (key == GLFW_KEY_F) {
            flashlightEnabled = !flashlightEnabled;
            std::cout << "[Lumiere] Lampe torche : " << (flashlightEnabled ? "ON" : "OFF") << "\n";
        }
        if (key == GLFW_KEY_G) {
            dirLightEnabled = !dirLightEnabled;
            std::cout << "[Lumiere] Lueur ambiante globale : " << (dirLightEnabled ? "ON" : "OFF") << "\n";
        }
        if (key == GLFW_KEY_B) {
            fogEnabled = !fogEnabled;
            std::cout << "[Atmosphere] Brouillard noir : " << (fogEnabled ? "ON" : "OFF") << "\n";
        }
        if (key == GLFW_KEY_T) {
            dustEnabled = !dustEnabled;
            std::cout << "[Atmosphere] Poussieres lumineuses : " << (dustEnabled ? "ON" : "OFF") << "\n";
        }

        // Rubik's Cube slice rotations (Shift reverses direction) and Scramble / Solve
        bool clockwise = (mods & GLFW_MOD_SHIFT) == 0;
        if (rubiksCube) {
            if (key == GLFW_KEY_5) rubiksCube->queueMove(gps::FACE_UP, clockwise);
            if (key == GLFW_KEY_6) rubiksCube->queueMove(gps::FACE_DOWN, clockwise);
            if (key == GLFW_KEY_7) rubiksCube->queueMove(gps::FACE_LEFT, clockwise);
            if (key == GLFW_KEY_8) rubiksCube->queueMove(gps::FACE_RIGHT, clockwise);
            if (key == GLFW_KEY_9) rubiksCube->queueMove(gps::FACE_FRONT, clockwise);
            if (key == GLFW_KEY_0) rubiksCube->queueMove(gps::FACE_BACK, clockwise);
            if (key == GLFW_KEY_R) {
                rubiksCube->scramble(20);
                std::cout << "[Rubik's] Melange aleatoire (20 mouvements)...\n";
            }
            if (key == GLFW_KEY_V) {
                rubiksCube->solve();
                std::cout << "[Rubik's] Resolution inverse en cours...\n";
            }
        }

        if (key == GLFW_KEY_TAB) {
            cursorCaptured = !cursorCaptured;
            glfwSetInputMode(
                window,
                GLFW_CURSOR,
                cursorCaptured ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL
            );
            firstMouse = true;
        }
    }

    if (key >= 0 && key < 1024) {
        if (action == GLFW_PRESS) {
            pressedKeys[key] = true;
        } else if (action == GLFW_RELEASE) {
            pressedKeys[key] = false;
        }
    }
}

void mouseButtonCallback(GLFWwindow* /*window*/, int button, int action, int /*mods*/) {
    if (button == GLFW_MOUSE_BUTTON_RIGHT && action == GLFW_PRESS) {
        toggleInspectMode();
    }
}

void scrollCallback(GLFWwindow* /*window*/, double /*xoffset*/, double yoffset) {
    if (isInspecting) {
        inspectDistance = std::clamp(inspectDistance - static_cast<float>(yoffset) * 0.10f, 0.80f, 1.85f);
    }
}

void mouseCallback(GLFWwindow* /*window*/, double xpos, double ypos) {
    if (!cursorCaptured) {
        return;
    }

    if (firstMouse) {
        lastMouseX = xpos;
        lastMouseY = ypos;
        firstMouse = false;
        return;
    }

    double xOffset = xpos - lastMouseX;
    double yOffset = lastMouseY - ypos;
    lastMouseX = xpos;
    lastMouseY = ypos;

    if (isInspecting) {
        // Inspection mode (Resident Evil style): rotate cube around camera's up/right axes via quaternions
        float yawAngle = glm::radians(static_cast<float>(xOffset) * inspectRotSensitivity);
        float pitchAngle = glm::radians(static_cast<float>(-yOffset) * inspectRotSensitivity);

        glm::quat dqYaw = glm::angleAxis(yawAngle, myCamera.getUpDirection());
        glm::quat dqPitch = glm::angleAxis(pitchAngle, myCamera.getRightDirection());
        inspectCubeQuat = glm::normalize(dqYaw * dqPitch * inspectCubeQuat);
    } else {
        // Both Human and Free camera modes allow looking around smoothly with the mouse
        myCamera.rotate(
            static_cast<float>(yOffset) * mouseSensitivity,
            static_cast<float>(xOffset) * mouseSensitivity
        );
    }
}

void resolveCameraCollisions(glm::vec3& camPos) {
    const float camRadius = 0.18f;

    std::vector<gps::AABB> obstacles = sceneEnv->getCollisionBoxes();
    // Add the Rubik's Cube bounding box only while it rests on the table (not held in front of the lens)
    if (!isInspecting && rubiksCube) {
        float halfH = currentCubeScale * rubiksCube->getLocalHalfExtent();
        float yawRad = glm::radians(tableCubeYaw);
        float halfXZ = halfH * (std::abs(std::cos(yawRad)) + std::abs(std::sin(yawRad)));
        obstacles.push_back({
            currentCubePos - glm::vec3(halfXZ, halfH, halfXZ),
            currentCubePos + glm::vec3(halfXZ, halfH, halfXZ)
        });
    }

    // Two resolution passes ensure clean corner sliding between adjacent boxes (e.g. table & cube)
    for (int iter = 0; iter < 2; ++iter) {
        for (const auto& box : obstacles) {
            glm::vec3 closest = glm::clamp(camPos, box.min, box.max);
            glm::vec3 diff = camPos - closest;
            float distSq = glm::dot(diff, diff);

            if (distSq >= camRadius * camRadius) {
                continue;
            }

            if (distSq > 1e-8f) {
                float dist = std::sqrt(distSq);
                camPos += (diff / dist) * (camRadius - dist);
            } else {
                // Camera center landed inside the AABB: push out through the closest face
                float dxMin = camPos.x - box.min.x;
                float dxMax = box.max.x - camPos.x;
                float dyMin = camPos.y - box.min.y;
                float dyMax = box.max.y - camPos.y;
                float dzMin = camPos.z - box.min.z;
                float dzMax = box.max.z - camPos.z;

                float minPen = dxMin;
                int axis = 0;
                float dir = -1.0f;
                if (dxMax < minPen) { minPen = dxMax; axis = 0; dir =  1.0f; }
                if (dyMin < minPen) { minPen = dyMin; axis = 1; dir = -1.0f; }
                if (dyMax < minPen) { minPen = dyMax; axis = 1; dir =  1.0f; }
                if (dzMin < minPen) { minPen = dzMin; axis = 2; dir = -1.0f; }
                if (dzMax < minPen) { minPen = dzMax; axis = 2; dir =  1.0f; }

                if (axis == 0) camPos.x = (dir < 0.0f ? box.min.x : box.max.x) + dir * camRadius;
                if (axis == 1) camPos.y = (dir < 0.0f ? box.min.y : box.max.y) + dir * camRadius;
                if (axis == 2) camPos.z = (dir < 0.0f ? box.min.z : box.max.z) + dir * camRadius;
            }
        }
    }

    // Clamp inside the room floor (-1.20m), ceiling, and outer dark perimeter
    camPos.y = std::clamp(camPos.y, -1.20f + camRadius, 3.20f);
    camPos.x = std::clamp(camPos.x, -6.50f, 6.50f);
    camPos.z = std::clamp(camPos.z, -6.50f, 6.50f);
}

void processMovement() {
    float step = cameraMoveSpeed * deltaTime;

    // ZQSD / Space / Shift movement is enabled only in Free Camera mode (disabled in default Human mode)
    if (currentCameraMode == CAMERA_FREE) {
        if (pressedKeys[GLFW_KEY_Z] || pressedKeys[GLFW_KEY_W] || pressedKeys[GLFW_KEY_UP]) {
            myCamera.move(gps::MOVE_FORWARD, step);
        }
        if (pressedKeys[GLFW_KEY_S] || pressedKeys[GLFW_KEY_DOWN]) {
            myCamera.move(gps::MOVE_BACKWARD, step);
        }
        if (pressedKeys[GLFW_KEY_Q] || pressedKeys[GLFW_KEY_A] || pressedKeys[GLFW_KEY_LEFT]) {
            myCamera.move(gps::MOVE_LEFT, step);
        }
        if (pressedKeys[GLFW_KEY_D] || pressedKeys[GLFW_KEY_RIGHT]) {
            myCamera.move(gps::MOVE_RIGHT, step);
        }
        if (pressedKeys[GLFW_KEY_SPACE]) {
            myCamera.move(gps::MOVE_UP, step);
        }
        if (pressedKeys[GLFW_KEY_LEFT_SHIFT]) {
            myCamera.move(gps::MOVE_DOWN, step);
        }

        // Resolve Sphere-vs-AABB collisions against floor, table, legs, lamp, and Rubik's Cube
        glm::vec3 camPos = myCamera.getPosition();
        resolveCameraCollisions(camPos);
        myCamera.setPosition(camPos);
    }

    if (!isInspecting) {
        if (pressedKeys[GLFW_KEY_J]) tableCubeYaw -= 90.0f * deltaTime;
        if (pressedKeys[GLFW_KEY_L]) tableCubeYaw += 90.0f * deltaTime;
        if (pressedKeys[GLFW_KEY_I]) tableCubeXZ.z = std::max(-0.90f, tableCubeXZ.z - 1.2f * deltaTime);
        if (pressedKeys[GLFW_KEY_K]) tableCubeXZ.z = std::min( 0.90f, tableCubeXZ.z + 1.2f * deltaTime);
        if (pressedKeys[GLFW_KEY_U]) cubeScale = std::max(0.08f, cubeScale - 0.15f * deltaTime);
        if (pressedKeys[GLFW_KEY_O]) cubeScale = std::min(0.28f, cubeScale + 0.15f * deltaTime);

        if (autoRotateCube) {
            tableCubeYaw += 35.0f * deltaTime;
        }
    }

    // Frame-rate independent exponential smoothing for fluid pick-up and put-down animation
    float interpFactor = 1.0f - std::exp(-10.0f * deltaTime);

    glm::vec3 targetPos;
    float targetScale = cubeScale;
    glm::quat targetQuat;

    if (isInspecting) {
        targetPos = myCamera.getPosition() + myCamera.getFrontDirection() * inspectDistance;
        targetQuat = inspectCubeQuat;
    } else {
        float halfHeight = cubeScale * rubiksCube->getLocalHalfExtent();
        targetPos = glm::vec3(tableCubeXZ.x, sceneEnv->getSurfaceTopY() + halfHeight, tableCubeXZ.z);
        targetQuat = glm::angleAxis(glm::radians(tableCubeYaw), glm::vec3(0.0f, 1.0f, 0.0f));
    }

    currentCubePos = glm::mix(currentCubePos, targetPos, interpFactor);
    currentCubeScale = glm::mix(currentCubeScale, targetScale, interpFactor);
    currentCubeQuat = glm::normalize(glm::slerp(currentCubeQuat, targetQuat, interpFactor));

    if (rubiksCube) {
        rubiksCube->update(deltaTime);
    }
    if (dustEnabled && dustSystem) {
        dustSystem->update(deltaTime, static_cast<float>(glfwGetTime()));
    }
}

static void glfwErrorCallback(int error, const char* description) {
    std::cerr << "GLFW Error (" << error << "): " << description << "\n";
}

bool initOpenGLWindow() {
    glfwSetErrorCallback(glfwErrorCallback);
    if (!glfwInit()) {
        std::cerr << "ERROR: could not start GLFW3\n";
        return false;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 1);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_SCALE_TO_MONITOR, GLFW_TRUE);
    glfwWindowHint(GLFW_SRGB_CAPABLE, GLFW_TRUE);
    glfwWindowHint(GLFW_SAMPLES, 4);

    glWindow = glfwCreateWindow(glWindowWidth, glWindowHeight, "Rubik's Cube 3D - Interactive OpenGL Scene", nullptr, nullptr);
    if (!glWindow) {
        std::cerr << "ERROR: could not open window with GLFW3\n";
        glfwTerminate();
        return false;
    }

    glfwMakeContextCurrent(glWindow);
    glfwSwapInterval(1);

    glfwSetWindowSizeCallback(glWindow, windowResizeCallback);
    glfwSetKeyCallback(glWindow, keyboardCallback);
    glfwSetCursorPosCallback(glWindow, mouseCallback);
    glfwSetMouseButtonCallback(glWindow, mouseButtonCallback);
    glfwSetScrollCallback(glWindow, scrollCallback);
    glfwSetInputMode(glWindow, GLFW_CURSOR, GLFW_CURSOR_DISABLED);

#if !defined(__APPLE__)
    glewExperimental = GL_TRUE;
    GLenum glewErr = glewInit();
    if (glewErr != GLEW_OK && glewErr != GLEW_ERROR_NO_GLX_DISPLAY) {
        std::cerr << "ERROR: could not initialize GLEW: "
                  << glewGetErrorString(glewErr) << "\n";
        return false;
    }
#endif

    std::cout << "Renderer: " << glGetString(GL_RENDERER) << "\n";
    std::cout << "OpenGL:   " << glGetString(GL_VERSION) << "\n";

    glfwGetFramebufferSize(glWindow, &retinaWidth, &retinaHeight);
    return true;
}

void initOpenGLState() {
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glViewport(0, 0, retinaWidth, retinaHeight);

    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glFrontFace(GL_CCW);
    glEnable(GL_FRAMEBUFFER_SRGB);
}

void initFBO() {
    // Create an off-screen Framebuffer Object (FBO) that stores only depth values from the lamp's perspective
    glGenFramebuffers(1, &shadowMapFBO);

    glGenTextures(1, &depthMapTexture);
    glBindTexture(GL_TEXTURE_2D, depthMapTexture);
    glTexImage2D(
        GL_TEXTURE_2D,
        0,
        GL_DEPTH_COMPONENT,
        SHADOW_WIDTH,
        SHADOW_HEIGHT,
        0,
        GL_DEPTH_COMPONENT,
        GL_FLOAT,
        nullptr
    );

    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);

    // Clamp outside the shadow map to 1.0 (maximum depth = lit, no artificial shadows outside the cone)
    float borderColor[] = {1.0f, 1.0f, 1.0f, 1.0f};
    glTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR, borderColor);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);

    glBindFramebuffer(GL_FRAMEBUFFER, shadowMapFBO);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, depthMapTexture, 0);
    // Tell OpenGL no color buffer is attached to this depth-only FBO
    glDrawBuffer(GL_NONE);
    glReadBuffer(GL_NONE);

    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        std::cerr << "ERROR: Shadow Map FBO is not complete!\n";
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

glm::mat4 computeLightSpaceTrMatrix() {
    // Perspective projection matches the zenithal spotlight cone (64 deg covers the full 30-deg half-angle)
    glm::mat4 lightProjection = glm::perspective(
        glm::radians(64.0f),
        1.0f,
        LIGHT_NEAR_PLANE,
        LIGHT_FAR_PLANE
    );

    // Up vector cannot be (0, 1, 0) because the spotlight looks straight down (0, -1, 0); use (0, 0, -1) instead
    glm::mat4 lightView = glm::lookAt(
        zenithSpotPos,
        glm::vec3(0.0f, 0.0f, 0.0f),
        glm::vec3(0.0f, 0.0f, -1.0f)
    );
    return lightProjection * lightView;
}

void initObjects() {
    sceneEnv = std::make_unique<gps::SceneEnvironment>(zenithSpotPos);
    rubiksCube = std::make_unique<gps::RubiksCube>();
    dustSystem = std::make_unique<gps::DustSystem>(420);
    currentCubePos = glm::vec3(
        tableCubeXZ.x,
        sceneEnv->getSurfaceTopY() + cubeScale * rubiksCube->getLocalHalfExtent(),
        tableCubeXZ.z
    );

    // Full-screen quad used to preview the shadow depth map when pressing M
    std::vector<gps::Vertex> quadVerts = {
        {{-1.0f,  1.0f, 0.0f}, {0.0f, 0.0f, 1.0f}, {0.0f, 1.0f}},
        {{-1.0f, -1.0f, 0.0f}, {0.0f, 0.0f, 1.0f}, {0.0f, 0.0f}},
        {{ 1.0f, -1.0f, 0.0f}, {0.0f, 0.0f, 1.0f}, {1.0f, 0.0f}},
        {{ 1.0f,  1.0f, 0.0f}, {0.0f, 0.0f, 1.0f}, {1.0f, 1.0f}}
    };
    std::vector<GLuint> quadIdx = {0, 1, 2, 0, 2, 3};
    screenQuadMesh = std::make_unique<gps::Mesh>(quadVerts, quadIdx, std::vector<gps::Texture>{});
}

void initShaders() {
    mainShader.loadShader("shaders/shaderStart.vert", "shaders/shaderStart.frag");
    depthMapShader.loadShader("shaders/depthMap.vert", "shaders/depthMap.frag");
    screenQuadShader.loadShader("shaders/screenQuad.vert", "shaders/screenQuad.frag");
    dustShader.loadShader("shaders/dust.vert", "shaders/dust.frag");
}

void initUniforms() {
    mainShader.useShaderProgram();

    modelLoc = glGetUniformLocation(mainShader.shaderProgram, "model");
    viewLoc = glGetUniformLocation(mainShader.shaderProgram, "view");
    projectionLoc = glGetUniformLocation(mainShader.shaderProgram, "projection");
    normalMatrixLoc = glGetUniformLocation(mainShader.shaderProgram, "normalMatrix");
    lightSpaceTrLoc = glGetUniformLocation(mainShader.shaderProgram, "lightSpaceTrMatrix");
    shadowMapLoc = glGetUniformLocation(mainShader.shaderProgram, "shadowMap");

    spotPosLoc = glGetUniformLocation(mainShader.shaderProgram, "spotLightPosEye");
    spotDirLoc = glGetUniformLocation(mainShader.shaderProgram, "spotLightDirEye");
    spotColorLoc = glGetUniformLocation(mainShader.shaderProgram, "spotLightColor");
    spotCutOffLoc = glGetUniformLocation(mainShader.shaderProgram, "spotCutOff");
    spotOuterCutOffLoc = glGetUniformLocation(mainShader.shaderProgram, "spotOuterCutOff");

    pointPosLoc = glGetUniformLocation(mainShader.shaderProgram, "pointLightPosEye");
    pointColorLoc = glGetUniformLocation(mainShader.shaderProgram, "pointLightColor");

    dirLightDirLoc = glGetUniformLocation(mainShader.shaderProgram, "dirLightDirEye");
    dirLightColorLoc = glGetUniformLocation(mainShader.shaderProgram, "dirLightColor");
    dirLightEnabledLoc = glGetUniformLocation(mainShader.shaderProgram, "dirLightEnabled");

    flashlightEnabledLoc = glGetUniformLocation(mainShader.shaderProgram, "flashlightEnabled");
    flashCutOffLoc = glGetUniformLocation(mainShader.shaderProgram, "flashCutOff");
    flashOuterCutOffLoc = glGetUniformLocation(mainShader.shaderProgram, "flashOuterCutOff");

    fogEnabledLoc = glGetUniformLocation(mainShader.shaderProgram, "fogEnabled");
    fogDensityLoc = glGetUniformLocation(mainShader.shaderProgram, "fogDensity");

    useDiffuseTexLoc = glGetUniformLocation(mainShader.shaderProgram, "useDiffuseTex");
    useSpecularTexLoc = glGetUniformLocation(mainShader.shaderProgram, "useSpecularTex");
    baseColorLoc = glGetUniformLocation(mainShader.shaderProgram, "baseColor");
    specStrengthLoc = glGetUniformLocation(mainShader.shaderProgram, "specularStrength");
    shininessLoc = glGetUniformLocation(mainShader.shaderProgram, "shininess");
    flatShadingLoc = glGetUniformLocation(mainShader.shaderProgram, "flatShading");
    isEmissiveLoc = glGetUniformLocation(mainShader.shaderProgram, "isEmissive");

    projection = glm::perspective(
        glm::radians(45.0f),
        static_cast<float>(retinaWidth) / static_cast<float>(retinaHeight),
        0.1f,
        100.0f
    );
    glUniformMatrix4fv(projectionLoc, 1, GL_FALSE, glm::value_ptr(projection));

    glUniform3fv(spotColorLoc, 1, glm::value_ptr(zenithSpotColor));
    glUniform1f(spotCutOffLoc, glm::cos(glm::radians(17.0f)));
    glUniform1f(spotOuterCutOffLoc, glm::cos(glm::radians(30.0f)));

    glUniform3fv(pointColorLoc, 1, glm::value_ptr(bulbPointColor));
    glUniform3fv(dirLightColorLoc, 1, glm::value_ptr(dirLightColor));

    glUniform1f(flashCutOffLoc, glm::cos(glm::radians(12.0f)));
    glUniform1f(flashOuterCutOffLoc, glm::cos(glm::radians(22.0f)));
    glUniform1f(fogDensityLoc, fogDensity);

    depthMapShader.useShaderProgram();
    depthModelLoc = glGetUniformLocation(depthMapShader.shaderProgram, "model");
    depthLightSpaceLoc = glGetUniformLocation(depthMapShader.shaderProgram, "lightSpaceTrMatrix");

    screenQuadShader.useShaderProgram();
    glUniform1f(glGetUniformLocation(screenQuadShader.shaderProgram, "nearPlane"), LIGHT_NEAR_PLANE);
    glUniform1f(glGetUniformLocation(screenQuadShader.shaderProgram, "farPlane"), LIGHT_FAR_PLANE);

    dustShader.useShaderProgram();
    dustViewLoc = glGetUniformLocation(dustShader.shaderProgram, "view");
    dustProjLoc = glGetUniformLocation(dustShader.shaderProgram, "projection");
    dustLightSpaceLoc = glGetUniformLocation(dustShader.shaderProgram, "lightSpaceTrMatrix");
    dustViewportHeightLoc = glGetUniformLocation(dustShader.shaderProgram, "viewportHeight");
    dustShadowMapLoc = glGetUniformLocation(dustShader.shaderProgram, "shadowMap");
    dustSpotPosLoc = glGetUniformLocation(dustShader.shaderProgram, "spotLightPosEye");
    dustSpotDirLoc = glGetUniformLocation(dustShader.shaderProgram, "spotLightDirEye");
    dustSpotColorLoc = glGetUniformLocation(dustShader.shaderProgram, "spotLightColor");
    dustSpotCutOffLoc = glGetUniformLocation(dustShader.shaderProgram, "spotCutOff");
    dustSpotOuterCutOffLoc = glGetUniformLocation(dustShader.shaderProgram, "spotOuterCutOff");
    dustFlashEnabledLoc = glGetUniformLocation(dustShader.shaderProgram, "flashlightEnabled");
    dustFlashCutOffLoc = glGetUniformLocation(dustShader.shaderProgram, "flashCutOff");
    dustFlashOuterCutOffLoc = glGetUniformLocation(dustShader.shaderProgram, "flashOuterCutOff");
    dustDirLightEnabledLoc = glGetUniformLocation(dustShader.shaderProgram, "dirLightEnabled");
    dustFogEnabledLoc = glGetUniformLocation(dustShader.shaderProgram, "fogEnabled");
    dustFogDensityLoc = glGetUniformLocation(dustShader.shaderProgram, "fogDensity");

    glUniformMatrix4fv(dustProjLoc, 1, GL_FALSE, glm::value_ptr(projection));
    glUniform1f(dustViewportHeightLoc, static_cast<float>(retinaHeight));
    glUniform3fv(dustSpotColorLoc, 1, glm::value_ptr(zenithSpotColor));
    glUniform1f(dustSpotCutOffLoc, glm::cos(glm::radians(17.0f)));
    glUniform1f(dustSpotOuterCutOffLoc, glm::cos(glm::radians(30.0f)));
    glUniform1f(dustFlashCutOffLoc, glm::cos(glm::radians(12.0f)));
    glUniform1f(dustFlashOuterCutOffLoc, glm::cos(glm::radians(22.0f)));
    glUniform1f(dustFogDensityLoc, fogDensity);
}

void drawSceneGeometry(gps::Shader& shader, const glm::mat4& view, bool depthPass) {
    GLint activeModelLoc = depthPass ? depthModelLoc : modelLoc;

    sceneEnv->Draw(
        shader,
        view,
        activeModelLoc,
        normalMatrixLoc,
        baseColorLoc,
        useDiffuseTexLoc,
        useSpecularTexLoc,
        specStrengthLoc,
        shininessLoc,
        isEmissiveLoc,
        depthPass
    );

    glm::mat4 cubeRootModel = glm::translate(glm::mat4(1.0f), currentCubePos);
    cubeRootModel *= glm::mat4_cast(currentCubeQuat);
    cubeRootModel = glm::scale(cubeRootModel, glm::vec3(currentCubeScale));

    if (!depthPass) {
        glUniform1i(isEmissiveLoc, 0);
    }
    rubiksCube->Draw(
        shader,
        cubeRootModel,
        view,
        activeModelLoc,
        normalMatrixLoc,
        baseColorLoc,
        useDiffuseTexLoc,
        useSpecularTexLoc,
        specStrengthLoc,
        shininessLoc,
        depthPass
    );
}

void renderScene() {
    glm::mat4 lightSpaceTrMatrix = computeLightSpaceTrMatrix();

    // PASS 1: Render scene depth from the overhead spotlight into our off-screen FBO (always solid fill)
    glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
    depthMapShader.useShaderProgram();
    glUniformMatrix4fv(depthLightSpaceLoc, 1, GL_FALSE, glm::value_ptr(lightSpaceTrMatrix));

    glViewport(0, 0, SHADOW_WIDTH, SHADOW_HEIGHT);
    glBindFramebuffer(GL_FRAMEBUFFER, shadowMapFBO);
    glClear(GL_DEPTH_BUFFER_BIT);
    drawSceneGeometry(depthMapShader, glm::mat4(1.0f), true);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);

    // Optional debug view (M): display the lamp's depth map directly on screen
    if (showDepthMap) {
        glViewport(0, 0, retinaWidth, retinaHeight);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        screenQuadShader.useShaderProgram();
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, depthMapTexture);
        glUniform1i(glGetUniformLocation(screenQuadShader.shaderProgram, "depthMap"), 0);

        glDisable(GL_DEPTH_TEST);
        screenQuadMesh->Draw(screenQuadShader);
        glEnable(GL_DEPTH_TEST);
        return;
    }

    // PASS 2: Final camera pass with PCF cast shadows and multi-lighting
    glPolygonMode(GL_FRONT_AND_BACK, currentRenderMode == RENDER_WIREFRAME ? GL_LINE : GL_FILL);
    glViewport(0, 0, retinaWidth, retinaHeight);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    mainShader.useShaderProgram();

    glm::mat4 view = myCamera.getViewMatrix();
    glUniformMatrix4fv(viewLoc, 1, GL_FALSE, glm::value_ptr(view));
    glUniformMatrix4fv(lightSpaceTrLoc, 1, GL_FALSE, glm::value_ptr(lightSpaceTrMatrix));

    // Bind shadow map on texture unit 2 (units 0 and 1 are reserved for diffuseTexture & specularTexture)
    glActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_2D, depthMapTexture);
    glUniform1i(shadowMapLoc, 2);

    glm::vec3 spotPosEye = glm::vec3(view * glm::vec4(zenithSpotPos, 1.0f));
    glm::vec3 spotDirEye = glm::normalize(glm::mat3(view) * zenithSpotDir);
    glUniform3fv(spotPosLoc, 1, glm::value_ptr(spotPosEye));
    glUniform3fv(spotDirLoc, 1, glm::value_ptr(spotDirEye));

    glm::vec3 pointPosEye = glm::vec3(view * glm::vec4(bulbPointPos, 1.0f));
    glUniform3fv(pointPosLoc, 1, glm::value_ptr(pointPosEye));

    glm::vec3 dirLightDirEye = glm::normalize(glm::mat3(view) * dirLightDir);
    glUniform3fv(dirLightDirLoc, 1, glm::value_ptr(dirLightDirEye));

    glUniform1i(dirLightEnabledLoc, dirLightEnabled ? 1 : 0);
    glUniform1i(flashlightEnabledLoc, flashlightEnabled ? 1 : 0);
    glUniform1i(fogEnabledLoc, fogEnabled ? 1 : 0);
    glUniform1i(flatShadingLoc, currentRenderMode == RENDER_FLAT ? 1 : 0);

    drawSceneGeometry(mainShader, view, false);

    // Render illuminated dust motes after opaque geometry so depth occlusion and additive blending work cleanly
    if (dustEnabled && dustSystem) {
        glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
        dustShader.useShaderProgram();
        glUniformMatrix4fv(dustViewLoc, 1, GL_FALSE, glm::value_ptr(view));
        glUniformMatrix4fv(dustLightSpaceLoc, 1, GL_FALSE, glm::value_ptr(lightSpaceTrMatrix));

        glActiveTexture(GL_TEXTURE2);
        glBindTexture(GL_TEXTURE_2D, depthMapTexture);
        glUniform1i(dustShadowMapLoc, 2);

        glUniform3fv(dustSpotPosLoc, 1, glm::value_ptr(spotPosEye));
        glUniform3fv(dustSpotDirLoc, 1, glm::value_ptr(spotDirEye));
        glUniform1i(dustFlashEnabledLoc, flashlightEnabled ? 1 : 0);
        glUniform1i(dustDirLightEnabledLoc, dirLightEnabled ? 1 : 0);
        glUniform1i(dustFogEnabledLoc, fogEnabled ? 1 : 0);

        dustSystem->Draw(dustShader);
    }
}

void cleanup() {
    dustSystem.reset();
    rubiksCube.reset();
    sceneEnv.reset();
    screenQuadMesh.reset();
    if (depthMapTexture != 0) glDeleteTextures(1, &depthMapTexture);
    if (shadowMapFBO != 0) glDeleteFramebuffers(1, &shadowMapFBO);
    glfwDestroyWindow(glWindow);
    glfwTerminate();
}

int main() {
    if (!initOpenGLWindow()) {
        return 1;
    }

    initOpenGLState();
    initObjects();
    initShaders();
    initFBO();
    initUniforms();

    std::cout << "\n=== Interactive Controls ===\n"
              << "C                 : Toggle Human Camera (default, fixed) <-> Free Camera (ZQSD)\n"
              << "Mouse             : Look around (normal) / Rotate held cube (inspection)\n"
              << "Right-Click       : Pick up / Put down Rubik's Cube (Scroll = zoom distance)\n"
              << "5/6/7/8/9/0       : Rotate slice U/D/L/R/F/B (+ Shift = counter-clockwise)\n"
              << "R / V             : Scramble (20 moves) / Auto-solve (reverse history)\n"
              << "F / G / B / T / M : Flashlight / Global fill / Fog / Dust / Depth Map debug\n"
              << "1 / 2 / 3 / 4     : Solid / Wireframe / Flat / Smooth shading\n"
              << "J/L, I/K, U/O, P  : Rotate / Translate / Scale cube on table / Auto-rotate\n"
              << "TAB / ESC         : Toggle cursor capture / Exit inspection or quit\n\n";

    lastFrameTime = static_cast<float>(glfwGetTime());

    while (!glfwWindowShouldClose(glWindow)) {
        float currentTime = static_cast<float>(glfwGetTime());
        deltaTime = std::min(currentTime - lastFrameTime, 0.05f);
        lastFrameTime = currentTime;

        processMovement();
        renderScene();

        glfwPollEvents();
        glfwSwapBuffers(glWindow);
    }

    cleanup();
    return 0;
}
