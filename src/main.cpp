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
#include "Camera.hpp"
#include "RubiksCube.hpp"
#include "SceneEnvironment.hpp"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <memory>

// Window state
int glWindowWidth = 1280;
int glWindowHeight = 720;
int retinaWidth = 0;
int retinaHeight = 0;
GLFWwindow* glWindow = nullptr;

// Rendering modes required by rubric 3.3
enum RenderMode {
    RENDER_SOLID = 0,
    RENDER_WIREFRAME = 1,
    RENDER_FLAT = 2,
    RENDER_SMOOTH = 3
};
RenderMode currentRenderMode = RENDER_SOLID;

// Timing (frame-rate independent movement and smooth transitions)
float deltaTime = 0.0f;
float lastFrameTime = 0.0f;

// Camera positioned like a player standing in front of the table
gps::Camera myCamera(
    glm::vec3(0.0f, 1.15f, 2.15f),
    glm::vec3(0.0f, 0.20f, 0.0f),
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
float inspectDistance = 1.45f;
glm::vec3 currentCubePos(0.0f, 0.22f, 0.0f);
float currentCubeScale = 0.135f;
glm::quat currentCubeQuat = glm::angleAxis(glm::radians(28.0f), glm::vec3(0.0f, 1.0f, 0.0f));
glm::quat inspectCubeQuat = currentCubeQuat;

// Multi-light setup (rubric 3.2 + 3.7):
// 1. Zenithal spotlight hanging above the desk mat (tight cone keeps surroundings in black shadow)
glm::vec3 zenithSpotPos(0.0f, 2.35f, 0.0f);
glm::vec3 zenithSpotDir(0.0f, -1.0f, 0.0f);
glm::vec3 zenithSpotColor(1.0f, 0.94f, 0.84f);

// 2. Local point light just beneath the bulb to illuminate the inner shade
glm::vec3 bulbPointPos(0.0f, 2.30f, 0.0f);
glm::vec3 bulbPointColor(1.0f, 0.88f, 0.65f);

// 3. Global directional light (very dim cool moonlight fill, toggleable with G)
glm::vec3 dirLightDir(0.4f, 1.0f, 0.3f);
glm::vec3 dirLightColor(0.06f, 0.07f, 0.10f);
bool dirLightEnabled = false; // Off by default so the room stays pitch black around the table

// 4. Optional player flashlight (toggleable with F)
bool flashlightEnabled = false;

// Black distance fog (toggleable with B) to deepen the darkness around the room
bool fogEnabled = true;
float fogDensity = 0.16f;

// Scene objects & shader
std::unique_ptr<gps::RubiksCube> rubiksCube;
std::unique_ptr<gps::SceneEnvironment> sceneEnv;
gps::Shader mainShader;

// Cached uniform locations
glm::mat4 projection;
GLint modelLoc = -1;
GLint viewLoc = -1;
GLint projectionLoc = -1;
GLint normalMatrixLoc = -1;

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

void applyRenderMode(RenderMode mode) {
    currentRenderMode = mode;
    if (mode == RENDER_WIREFRAME) {
        glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
    } else {
        glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
    }
}

void toggleInspectMode() {
    isInspecting = !isInspecting;
    if (isInspecting) {
        inspectCubeQuat = currentCubeQuat;
        inspectDistance = 1.45f;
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
}

void keyboardCallback(GLFWwindow* window, int key, int /*scancode*/, int action, int /*mode*/) {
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
        if (key == GLFW_KEY_P) autoRotateCube = !autoRotateCube;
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
        inspectDistance = std::clamp(inspectDistance - static_cast<float>(yoffset) * 0.10f, 0.90f, 2.10f);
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
        // Inspection mode (Resident Evil style): rotate the cube around the camera's current up/right axes.
        // Quaternions avoid axis lock ("gimbal lock") during free 3D object rotation.
        float yawAngle = glm::radians(static_cast<float>(xOffset) * inspectRotSensitivity);
        float pitchAngle = glm::radians(static_cast<float>(-yOffset) * inspectRotSensitivity);

        glm::quat dqYaw = glm::angleAxis(yawAngle, myCamera.getUpDirection());
        glm::quat dqPitch = glm::angleAxis(pitchAngle, myCamera.getRightDirection());
        inspectCubeQuat = glm::normalize(dqYaw * dqPitch * inspectCubeQuat);
    } else {
        // Exploration mode: mouse rotates the player's camera view
        myCamera.rotate(
            static_cast<float>(yOffset) * mouseSensitivity,
            static_cast<float>(xOffset) * mouseSensitivity
        );
    }
}

void processMovement() {
    float step = cameraMoveSpeed * deltaTime;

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

    // Keep camera above floor level (full table/cube collision comes in Phase 4)
    glm::vec3 camPos = myCamera.getPosition();
    if (camPos.y < -0.95f) {
        camPos.y = -0.95f;
        myCamera.setPosition(camPos);
    }

    if (!isInspecting) {
        if (pressedKeys[GLFW_KEY_J]) tableCubeYaw -= 90.0f * deltaTime;
        if (pressedKeys[GLFW_KEY_L]) tableCubeYaw += 90.0f * deltaTime;
        if (pressedKeys[GLFW_KEY_I]) tableCubeXZ.z -= 1.2f * deltaTime;
        if (pressedKeys[GLFW_KEY_K]) tableCubeXZ.z += 1.2f * deltaTime;
        if (pressedKeys[GLFW_KEY_U]) cubeScale = std::max(0.08f, cubeScale - 0.15f * deltaTime);
        if (pressedKeys[GLFW_KEY_O]) cubeScale = std::min(0.28f, cubeScale + 0.15f * deltaTime);

        if (autoRotateCube) {
            tableCubeYaw += 35.0f * deltaTime;
        }
    }

    // Frame-rate independent exponential smoothing: starts fast and eases gently to the target
    float interpFactor = 1.0f - std::exp(-10.0f * deltaTime);

    glm::vec3 targetPos;
    float targetScale = cubeScale;
    glm::quat targetQuat;

    if (isInspecting) {
        // Target = directly in front of the player's camera at the scroll-chosen distance
        targetPos = myCamera.getPosition() + myCamera.getFrontDirection() * inspectDistance;
        targetQuat = inspectCubeQuat;
    } else {
        // Target = resting flat on the desk mat
        float halfHeight = cubeScale * rubiksCube->getLocalHalfExtent();
        targetPos = glm::vec3(tableCubeXZ.x, sceneEnv->getSurfaceTopY() + halfHeight, tableCubeXZ.z);
        targetQuat = glm::angleAxis(glm::radians(tableCubeYaw), glm::vec3(0.0f, 1.0f, 0.0f));
    }

    // mix = linear interpolation (position/scale), slerp = spherical interpolation for 3D quaternion rotations
    currentCubePos = glm::mix(currentCubePos, targetPos, interpFactor);
    currentCubeScale = glm::mix(currentCubeScale, targetScale, interpFactor);
    currentCubeQuat = glm::normalize(glm::slerp(currentCubeQuat, targetQuat, interpFactor));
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

    glWindow = glfwCreateWindow(glWindowWidth, glWindowHeight, "Rubik's Cube 3D - Phase 3 (Jalon 3.1)", nullptr, nullptr);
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
    // Pure black clear color (0.0 stays true black even with GL_FRAMEBUFFER_SRGB gamma encoding)
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glViewport(0, 0, retinaWidth, retinaHeight);

    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glFrontFace(GL_CCW);
    glEnable(GL_FRAMEBUFFER_SRGB);
}

void initObjects() {
    sceneEnv = std::make_unique<gps::SceneEnvironment>(zenithSpotPos);
    rubiksCube = std::make_unique<gps::RubiksCube>();
    currentCubePos = glm::vec3(
        tableCubeXZ.x,
        sceneEnv->getSurfaceTopY() + cubeScale * rubiksCube->getLocalHalfExtent(),
        tableCubeXZ.z
    );
}

void initShaders() {
    mainShader.loadShader("shaders/shaderStart.vert", "shaders/shaderStart.frag");
}

void initUniforms() {
    mainShader.useShaderProgram();

    modelLoc = glGetUniformLocation(mainShader.shaderProgram, "model");
    viewLoc = glGetUniformLocation(mainShader.shaderProgram, "view");
    projectionLoc = glGetUniformLocation(mainShader.shaderProgram, "projection");
    normalMatrixLoc = glGetUniformLocation(mainShader.shaderProgram, "normalMatrix");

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

    // Tighter zenithal cone (16..29 deg) illuminates the Rubik's Cube and center of the table, leaving edges in darkness
    glUniform3fv(spotColorLoc, 1, glm::value_ptr(zenithSpotColor));
    glUniform1f(spotCutOffLoc, glm::cos(glm::radians(16.0f)));
    glUniform1f(spotOuterCutOffLoc, glm::cos(glm::radians(29.0f)));

    glUniform3fv(pointColorLoc, 1, glm::value_ptr(bulbPointColor));
    glUniform3fv(dirLightColorLoc, 1, glm::value_ptr(dirLightColor));

    glUniform1f(flashCutOffLoc, glm::cos(glm::radians(12.0f)));
    glUniform1f(flashOuterCutOffLoc, glm::cos(glm::radians(22.0f)));
    glUniform1f(fogDensityLoc, fogDensity);
}

void renderScene() {
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    mainShader.useShaderProgram();

    glm::mat4 view = myCamera.getViewMatrix();
    glUniformMatrix4fv(viewLoc, 1, GL_FALSE, glm::value_ptr(view));

    // Transform world-space light positions and directions into eye space for the Fragment Shader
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

    // 1. Wooden table, stitched desk mat, dark floor, and hanging zenithal lamp
    sceneEnv->Draw(
        mainShader,
        view,
        modelLoc,
        normalMatrixLoc,
        baseColorLoc,
        useDiffuseTexLoc,
        useSpecularTexLoc,
        specStrengthLoc,
        shininessLoc,
        isEmissiveLoc,
        false
    );

    // 2. Procedural 3x3x3 Rubik's Cube with textured vinyl stickers
    glm::mat4 cubeRootModel = glm::translate(glm::mat4(1.0f), currentCubePos);
    cubeRootModel *= glm::mat4_cast(currentCubeQuat);
    cubeRootModel = glm::scale(cubeRootModel, glm::vec3(currentCubeScale));

    glUniform1i(isEmissiveLoc, 0);
    rubiksCube->Draw(
        mainShader,
        cubeRootModel,
        view,
        modelLoc,
        normalMatrixLoc,
        baseColorLoc,
        useDiffuseTexLoc,
        useSpecularTexLoc,
        specStrengthLoc,
        shininessLoc,
        false
    );
}

void cleanup() {
    rubiksCube.reset();
    sceneEnv.reset();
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
    initUniforms();

    std::cout << "\n=== Controles Phase 3 (Jalon 3.1) ===\n"
              << "ZQSD / WASD   : Deplacer la camera\n"
              << "Souris        : Regarder autour (en mode normal)\n"
              << "Clic droit    : Prendre/Reposer le Rubik's Cube\n"
              << "  -> En inspection : Souris = tourner le cube, Molette = rapprocher/eloigner\n"
              << "F / G / B     : Lampe torche / Lueur globale / Brouillard noir\n"
              << "TAB           : Liberer / Recapturer le curseur\n"
              << "1/2/3/4       : Solid / Wireframe / Flat / Smooth\n"
              << "J/L, I/K, U/O : Tourner / Translater / Redimensionner (sur table)\n"
              << "P             : Auto-rotation\n"
              << "ESC           : Quitter l'inspection ou le programme\n\n";

    lastFrameTime = static_cast<float>(glfwGetTime());

    while (!glfwWindowShouldClose(glWindow)) {
        float currentTime = static_cast<float>(glfwGetTime());
        deltaTime = currentTime - lastFrameTime;
        lastFrameTime = currentTime;

        processMovement();
        renderScene();

        glfwPollEvents();
        glfwSwapBuffers(glWindow);
    }

    cleanup();
    return 0;
}
