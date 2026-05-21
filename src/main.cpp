#define GLM_ENABLE_EXPERIMENTAL
#define STB_IMAGE_IMPLEMENTATION
#define GLFW_INCLUDE_NONE

#include <GLFW/glfw3.h>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <glm/gtx/transform.hpp>

#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

#include "j3a.hpp"
#include "shader.h"
#include "stb_image.h"
#include "triMesh.hpp"

using namespace glm;

namespace {
constexpr int kShadowMapSize = 1024;

GLuint programID = 0;
GLuint shadowProgram = 0;
GLuint textureID = 0;
GLuint bumpTexID = 0;
GLuint shadowTex = 0;
GLuint shadowDepth = 0;
GLuint shadowFBO = 0;

mat4 viewMat;
mat4 projMat;

float camDist = 4.0f;
float phi = 0.25f;
float theta = -0.5f;
float fov = 1.04719755f;

double lastX = 0.0;
double lastY = 0.0;

vec3 lightPos = vec3(10.0f, 20.0f, 10.0f);
vec3 lightColor = vec3(1.0f);

TriMesh model;
TriMesh floorModel;
std::filesystem::path resourceRoot;
} // namespace

std::filesystem::path resourcePath(const std::string& relativePath) {
    return resourceRoot / relativePath;
}

GLuint loadTexture(const std::filesystem::path& filename) {
    int w = 0;
    int h = 0;
    int n = 0;

    stbi_set_flip_vertically_on_load(true);
    void* buf = stbi_load(filename.string().c_str(), &w, &h, &n, 4);
    if (!buf) {
        std::cerr << "Failed to load texture: " << filename << '\n';
        return 0;
    }

    GLuint id = 0;
    glGenTextures(1, &id);
    glBindTexture(GL_TEXTURE_2D, id);

    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_SRGB8_ALPHA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, buf);
    glGenerateMipmap(GL_TEXTURE_2D);

    stbi_image_free(buf);
    return id;
}

void cursorCallback(GLFWwindow* window, double xpos, double ypos) {
    if (glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS) {
        int width = 1;
        int height = 1;
        glfwGetFramebufferSize(window, &width, &height);

        theta += static_cast<float>(-(xpos - lastX) / static_cast<double>(width) * pi<double>());
        phi += static_cast<float>(-(ypos - lastY) / static_cast<double>(height) * pi<double>());
        lastX = xpos;
        lastY = ypos;
    }
}

void buttonCallback(GLFWwindow* window, int button, int action, int mods) {
    (void)mods;
    if (button == GLFW_MOUSE_BUTTON_LEFT && action == GLFW_PRESS) {
        glfwGetCursorPos(window, &lastX, &lastY);
    }
}

void scrollCallback(GLFWwindow* window, double xoffset, double yoffset) {
    (void)window;
    (void)xoffset;

    fov -= static_cast<float>(yoffset * 0.005);
    const float eps = 0.01f;
    const float fovMax = pi<float>() - eps;
    fov = clamp(fov, eps, fovMax);
}

bool initializeScene() {
    const std::string vertexShader = resourcePath("shaders/shader.vs").string();
    const std::string fragmentShader = resourcePath("shaders/shader.fs").string();
    const std::string shadowVertexShader = resourcePath("shaders/shadow.vs").string();
    const std::string shadowFragmentShader = resourcePath("shaders/shadow.fs").string();

    programID = loadShaders(vertexShader.c_str(), fragmentShader.c_str());
    shadowProgram = loadShaders(shadowVertexShader.c_str(), shadowFragmentShader.c_str());
    if (programID == 0 || shadowProgram == 0) return false;

    const std::string modelPath = resourcePath("assets/dwarf.j3a").string();
    if (!loadJ3A(modelPath.c_str()) || nObjects == 0) return false;

    model.create(nVertices[0], vertices[0], normals[0], texCoords[0], nTriangles[0], triangles[0]);
    floorModel.create(
        {{-100, -1, -100}, {100, -1, -100}, {-100, -1, 100}, {100, -1, 100}},
        {{0, 1, 0}, {0, 1, 0}, {0, 1, 0}, {0, 1, 0}},
        {{0, 0}, {1, 0}, {0, 1}, {1, 1}},
        {{0, 1, 2}, {1, 2, 3}});

    textureID = loadTexture(resourcePath("assets/" + diffuseMap[0]));
    bumpTexID = loadTexture(resourcePath("assets/" + bumpMap[0]));
    if (textureID == 0 || bumpTexID == 0) return false;

    glGenTextures(1, &shadowTex);
    glBindTexture(GL_TEXTURE_2D, shadowTex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB32F, kShadowMapSize, kShadowMapSize, 0, GL_RGB, GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    glGenTextures(1, &shadowDepth);
    glBindTexture(GL_TEXTURE_2D, shadowDepth);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT32F, kShadowMapSize, kShadowMapSize, 0,
                 GL_DEPTH_COMPONENT, GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    glGenFramebuffers(1, &shadowFBO);
    glBindFramebuffer(GL_FRAMEBUFFER, shadowFBO);
    glFramebufferTexture(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, shadowTex, 0);
    glFramebufferTexture(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, shadowDepth, 0);
    GLenum drawBuffers[] = {GL_COLOR_ATTACHMENT0};
    glDrawBuffers(1, drawBuffers);

    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        std::cerr << "Shadow framebuffer is incomplete\n";
        return false;
    }

    glBindFramebuffer(GL_FRAMEBUFFER, GL_NONE);
    glEnable(GL_DEPTH_TEST);
    return true;
}

void render(GLFWwindow* window) {
    glBindFramebuffer(GL_FRAMEBUFFER, shadowFBO);
    glViewport(0, 0, kShadowMapSize, kShadowMapSize);
    glClearColor(0.2f, 0.7f, 0.2f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    mat4 shadowProjMat = ortho(-2.0f, 2.0f, -2.0f, 2.0f, 10.0f, 50.0f);
    mat4 shadowViewMat = lookAt(lightPos, vec3(0.0f), vec3(0.0f, 1.0f, 0.0f));

    glUseProgram(shadowProgram);
    mat4 shadowMVP = shadowProjMat * shadowViewMat;
    glUniformMatrix4fv(glGetUniformLocation(shadowProgram, "shadowMVP"), 1, GL_FALSE, value_ptr(shadowMVP));

    model.draw();
    floorModel.draw();

    glBindFramebuffer(GL_FRAMEBUFFER, GL_NONE);

    int width = 1;
    int height = 1;
    glfwGetFramebufferSize(window, &width, &height);
    glViewport(0, 0, width, height);
    glClearColor(0.2f, 0.7f, 0.2f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glUseProgram(programID);

    mat4 biasMatrix = translate(vec3(0.5f)) * scale(vec3(0.5f));
    mat4 shadowBiasMVP = biasMatrix * shadowMVP;
    glUniformMatrix4fv(glGetUniformLocation(programID, "shadowBiasMVP"), 1, GL_FALSE, value_ptr(shadowBiasMVP));

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, textureID);
    glUniform1i(glGetUniformLocation(programID, "diffTex"), 0);

    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, bumpTexID);
    glUniform1i(glGetUniformLocation(programID, "bumpTex"), 1);

    glActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_2D, shadowTex);
    glUniform1i(glGetUniformLocation(programID, "shadowTex"), 2);

    vec4 cam = vec4(0.0f, 0.0f, camDist, 1.0f);
    vec3 cameraPos = vec3(rotate(mat4(1.0f), phi, vec3(1, 0, 0)) *
                          rotate(mat4(1.0f), theta, vec3(0, 1, 0)) * cam);

    viewMat = lookAt(cameraPos, vec3(0.0f), vec3(0.0f, 1.0f, 0.0f));
    float aspect = height > 0 ? width / static_cast<float>(height) : 1.0f;
    projMat = perspective(fov, aspect, 0.01f, 100.0f);

    glUniformMatrix4fv(glGetUniformLocation(programID, "viewMat"), 1, GL_FALSE, value_ptr(viewMat));
    glUniformMatrix4fv(glGetUniformLocation(programID, "projMat"), 1, GL_FALSE, value_ptr(projMat));
    glUniformMatrix4fv(glGetUniformLocation(programID, "shadowProjMat"), 1, GL_FALSE, value_ptr(shadowProjMat));
    glUniformMatrix4fv(glGetUniformLocation(programID, "shadowViewMat"), 1, GL_FALSE, value_ptr(shadowViewMat));
    glUniform3fv(glGetUniformLocation(programID, "lightPos"), 1, &lightPos[0]);
    glUniform3fv(glGetUniformLocation(programID, "lightColor"), 1, &lightColor[0]);
    glUniform1f(glGetUniformLocation(programID, "shininess"), shininess[0]);
    glUniform3fv(glGetUniformLocation(programID, "cameraPos"), 1, &cameraPos[0]);

    GLint diffTexEnabled = glGetUniformLocation(programID, "diffTexEnabled");
    GLint bumpTexEnabled = glGetUniformLocation(programID, "bumpTexEnabled");
    GLint color = glGetUniformLocation(programID, "color");

    glUniform1i(diffTexEnabled, 1);
    glUniform1i(bumpTexEnabled, 1);
    glUniform3fv(color, 1, &diffuseColor[0].x);
    model.draw();

    vec3 floorColor = vec3(0.85f);
    glUniform1i(diffTexEnabled, 0);
    glUniform1i(bumpTexEnabled, 0);
    glUniform3fv(color, 1, &floorColor[0]);
    floorModel.draw();

    glfwSwapBuffers(window);
}

int main(int argc, char** argv) {
    std::filesystem::path executablePath = argc > 0 ? std::filesystem::absolute(argv[0]) : std::filesystem::current_path();
    resourceRoot = executablePath.parent_path();

    if (!glfwInit()) return 1;

#ifdef __APPLE__
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 1);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
#endif

    GLFWwindow* window = glfwCreateWindow(800, 600, "Soft Shadow Renderer", nullptr, nullptr);
    if (!window) {
        glfwTerminate();
        return 1;
    }

    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);

#ifdef _MSC_VER
    glewInit();
#endif

    glfwSetMouseButtonCallback(window, buttonCallback);
    glfwSetCursorPosCallback(window, cursorCallback);
    glfwSetScrollCallback(window, scrollCallback);

    if (!initializeScene()) {
        glfwDestroyWindow(window);
        glfwTerminate();
        return 1;
    }

    while (!glfwWindowShouldClose(window)) {
        render(window);
        glfwPollEvents();
    }

    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
