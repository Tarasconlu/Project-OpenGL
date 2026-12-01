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
#include <glm/gtc/type_ptr.hpp>

#include "Shader.hpp"
#include "Model3D.hpp"
#include "Camera.hpp"

#include <algorithm>
#include <iostream>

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

// Timing (frame-rate independent movement)
float deltaTime = 0.0f;
float lastFrameTime = 0.0f;

// Camera positioned like a player looking at the cube on the table
gps::Camera myCamera(
    glm::vec3(0.0f, 1.35f, 3.0f),
    glm::vec3(0.0f, 0.35f, 0.0f),
    glm::vec3(0.0f, 1.0f, 0.0f)
);
float cameraMoveSpeed = 2.6f;
float mouseSensitivity = 0.12f;
bool firstMouse = true;
bool cursorCaptured = true;
double lastMouseX = 640.0;
double lastMouseY = 360.0;

// Input state
bool pressedKeys[1024] = {false};

// Temporary test cube transform state (Jalon 1.1)
glm::vec3 cubePosition(0.0f, 0.35f, 0.0f);
float cubeYaw = 25.0f;
float cubeScale = 0.35f;
bool autoRotateCube = false;

// Zenithal spotlight above the table (world space)
glm::vec3 zenithSpotPos(0.0f, 4.2f, 0.0f);
glm::vec3 zenithSpotDir(0.0f, -1.0f, 0.0f);
glm::vec3 zenithSpotColor(1.0f, 0.96f, 0.88f);

// Scene objects & shader
gps::Model3D testCube;
gps::Model3D tableSurface;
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
GLint useTextureLoc = -1;
GLint baseColorLoc = -1;
GLint flatShadingLoc = -1;

void applyRenderMode(RenderMode mode) {
    currentRenderMode = mode;
    if (mode == RENDER_WIREFRAME) {
        glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
    } else {
        glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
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
        glfwSetWindowShouldClose(window, GL_TRUE);
    }

    if (action == GLFW_PRESS) {
        if (key == GLFW_KEY_1) applyRenderMode(RENDER_SOLID);
        if (key == GLFW_KEY_2) applyRenderMode(RENDER_WIREFRAME);
        if (key == GLFW_KEY_3) applyRenderMode(RENDER_FLAT);
        if (key == GLFW_KEY_4) applyRenderMode(RENDER_SMOOTH);
        if (key == GLFW_KEY_P) autoRotateCube = !autoRotateCube;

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
    double yOffset = lastMouseY - ypos; // reversed since screen y goes top-to-bottom
    lastMouseX = xpos;
    lastMouseY = ypos;

    myCamera.rotate(
        static_cast<float>(yOffset) * mouseSensitivity,
        static_cast<float>(xOffset) * mouseSensitivity
    );
}

void processMovement() {
    float step = cameraMoveSpeed * deltaTime;

    // Support both AZERTY (ZQSD) and QWERTY (WASD) + arrow keys for camera movement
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

    // Keep camera above the table plane
    glm::vec3 camPos = myCamera.getPosition();
    if (camPos.y < 0.35f) {
        camPos.y = 0.35f;
        myCamera.setPosition(camPos);
    }

    // Object transform controls (translate, rotate, scale)
    if (pressedKeys[GLFW_KEY_J]) {
        cubeYaw -= 90.0f * deltaTime;
    }
    if (pressedKeys[GLFW_KEY_L]) {
        cubeYaw += 90.0f * deltaTime;
    }
    if (pressedKeys[GLFW_KEY_I]) {
        cubePosition.z -= 1.2f * deltaTime;
    }
    if (pressedKeys[GLFW_KEY_K]) {
        cubePosition.z += 1.2f * deltaTime;
    }
    if (pressedKeys[GLFW_KEY_U]) {
        cubeScale = std::max(0.15f, cubeScale - 0.5f * deltaTime);
        cubePosition.y = cubeScale;
    }
    if (pressedKeys[GLFW_KEY_O]) {
        cubeScale = std::min(0.80f, cubeScale + 0.5f * deltaTime);
        cubePosition.y = cubeScale;
    }

    if (autoRotateCube) {
        cubeYaw += 35.0f * deltaTime;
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

    glWindow = glfwCreateWindow(glWindowWidth, glWindowHeight, "Rubik's Cube 3D - Phase 1 (Jalon 1.1)", nullptr, nullptr);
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
    glfwSetInputMode(glWindow, GLFW_CURSOR, GLFW_CURSOR_DISABLED);

#if !defined(__APPLE__)
    glewExperimental = GL_TRUE;
    GLenum glewErr = glewInit();
    // Under pure Wayland (EGL without X11), GLEW reports GLEW_ERROR_NO_GLX_DISPLAY (4) after loading GL functions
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
    // Near-black background to keep surroundings in shadow
    glClearColor(0.015f, 0.015f, 0.02f, 1.0f);
    glViewport(0, 0, retinaWidth, retinaHeight);

    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glFrontFace(GL_CCW);
    glEnable(GL_FRAMEBUFFER_SRGB);
}

void initObjects() {
    testCube.LoadModel("objects/cube/cube.obj");
    tableSurface.LoadModel("objects/ground/ground.obj");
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

    useTextureLoc = glGetUniformLocation(mainShader.shaderProgram, "useTexture");
    baseColorLoc = glGetUniformLocation(mainShader.shaderProgram, "baseColor");
    flatShadingLoc = glGetUniformLocation(mainShader.shaderProgram, "flatShading");

    projection = glm::perspective(
        glm::radians(45.0f),
        static_cast<float>(retinaWidth) / static_cast<float>(retinaHeight),
        0.1f,
        100.0f
    );
    glUniformMatrix4fv(projectionLoc, 1, GL_FALSE, glm::value_ptr(projection));

    glUniform3fv(spotColorLoc, 1, glm::value_ptr(zenithSpotColor));
    glUniform1f(spotCutOffLoc, glm::cos(glm::radians(22.0f)));
    glUniform1f(spotOuterCutOffLoc, glm::cos(glm::radians(38.0f)));
}

void renderScene() {
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    mainShader.useShaderProgram();

    glm::mat4 view = myCamera.getViewMatrix();
    glUniformMatrix4fv(viewLoc, 1, GL_FALSE, glm::value_ptr(view));

    // Transform zenithal spotlight into eye space
    glm::vec3 spotPosEye = glm::vec3(view * glm::vec4(zenithSpotPos, 1.0f));
    glm::vec3 spotDirEye = glm::normalize(glm::mat3(view) * zenithSpotDir);
    glUniform3fv(spotPosLoc, 1, glm::value_ptr(spotPosEye));
    glUniform3fv(spotDirLoc, 1, glm::value_ptr(spotDirEye));

    glUniform1i(flatShadingLoc, currentRenderMode == RENDER_FLAT ? 1 : 0);

    // 1. Draw table surface
    glm::mat4 tableModel = glm::scale(glm::mat4(1.0f), glm::vec3(0.45f, 1.0f, 0.45f));
    glm::mat3 tableNormalMat = glm::mat3(glm::inverseTranspose(view * tableModel));
    glUniformMatrix4fv(modelLoc, 1, GL_FALSE, glm::value_ptr(tableModel));
    glUniformMatrix3fv(normalMatrixLoc, 1, GL_FALSE, glm::value_ptr(tableNormalMat));
    glUniform1i(useTextureLoc, 1);
    glUniform3f(baseColorLoc, 0.35f, 0.22f, 0.12f);
    tableSurface.Draw(mainShader);

    // 2. Draw temporary test cube (cube.obj spans y in [0, 2], so shift y by -1 to center it)
    glm::mat4 cubeModel = glm::translate(glm::mat4(1.0f), cubePosition);
    cubeModel = glm::rotate(cubeModel, glm::radians(cubeYaw), glm::vec3(0.0f, 1.0f, 0.0f));
    cubeModel = glm::scale(cubeModel, glm::vec3(cubeScale));
    cubeModel = glm::translate(cubeModel, glm::vec3(0.0f, -1.0f, 0.0f));

    glm::mat3 cubeNormalMat = glm::mat3(glm::inverseTranspose(view * cubeModel));
    glUniformMatrix4fv(modelLoc, 1, GL_FALSE, glm::value_ptr(cubeModel));
    glUniformMatrix3fv(normalMatrixLoc, 1, GL_FALSE, glm::value_ptr(cubeNormalMat));
    glUniform1i(useTextureLoc, 0);
    glUniform3f(baseColorLoc, 0.85f, 0.25f, 0.15f);
    testCube.Draw(mainShader);
}

void cleanup() {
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

    std::cout << "\n=== Controles Jalon 1.1 ===\n"
              << "ZQSD / WASD : Deplacer la camera\n"
              << "Souris      : Regarder autour (TAB pour liberer le curseur)\n"
              << "Space/Shift : Monter / Descendre\n"
              << "J/L, I/K, U/O : Tourner / Translater / Redimensionner le cube\n"
              << "P           : Auto-rotation\n"
              << "1/2/3/4     : Solid / Wireframe / Flat / Smooth\n"
              << "ESC         : Quitter\n\n";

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
