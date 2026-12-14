#if defined (__APPLE__)
#define GLFW_INCLUDE_GLCOREARB
#define GL_SILENCE_DEPRECATION
#else
#define GLEW_STATIC
#include <GL/glew.h>
#endif

#include <GLFW/glfw3.h>

#include <glm/glm.hpp> // Core glm functionality
#include <glm/gtc/matrix_transform.hpp> // glm extension for generating common transformation matrices
#include <glm/gtc/matrix_inverse.hpp> // glm extension for computing inverse matrices
#include <glm/gtc/type_ptr.hpp> // glm extension for accessing the internal data structure of glm types
#include <glm/gtx/quaternion.hpp>

#include "Window.h"
#include "Shader.hpp"
#include "Camera.hpp"
#include "Model3D.hpp"

#include <iostream>
#include <cmath>
#include <unordered_map>
#include <vector>

// Window instance
gps::Window myWindow;

// Transformation matrices
glm::mat4 model;
glm::mat4 view;
glm::mat4 projection;
glm::mat3 normalMatrix;

// Light parameters
glm::vec3 lightDir;
glm::vec3 lightColor;
float lightIntensity = 1.0f;

glm::vec3 pointLightPos(0.0f, 0.0f, 0.0f);
glm::vec3 pointLightColor(1.0f, 0.45f, 0.15f);
float pointLightIntensity = 2.0f;
bool pointLightEnabled = true;

GLenum displayMode = GL_FILL;
bool flatShading = false;

const glm::vec3 initialSceneOffset(0.0f, 0.0f, -12.0f);
const float initialSceneScale = 0.8f;
glm::vec3 sceneOffset = initialSceneOffset;
float sceneRotation = 0.0f;
float sceneScale = initialSceneScale;

// Shader uniform locations
GLint modelLoc;
GLint viewLoc;
GLint projectionLoc;
GLint normalMatrixLoc;
GLint lightDirLoc;
GLint lightColorLoc;
GLint lightIntensityLoc;
GLint pointLightPosLoc;
GLint pointLightColorLoc;
GLint pointLightIntensityLoc;
GLint flatShadingLoc;

// Camera setup
const glm::vec3 initialCameraPosition(0.0f, 2.0f, 5.0f);
const glm::vec3 initialCameraTarget(2.0f, 8.0f, -12.0f);
const glm::vec3 cameraWorldUp(0.0f, 1.0f, 0.0f);
const float cameraFieldOfView = 60.0f;
gps::Camera myCamera(
    initialCameraPosition, initialCameraTarget, cameraWorldUp);

GLfloat cameraSpeed = 0.1f;
GLboolean pressedKeys[1024];

// Models
gps::Model3D dragon;
gps::Model3D dragonPoses[9];
gps::Model3D torch;
gps::Model3D grass;
gps::Model3D castleDoorLeaf;
gps::Model3D courtyardFloor;
gps::Model3D entranceFrame;
gps::Model3D entranceWalkway;
gps::Model3D towerFloors;
gps::Model3D towerRims;
float doorOpening = 0.0f;
bool doorsOpening = false;
double doorUpdateTime = 0.0;
GLfloat angle = 0.0f;

// Shaders
gps::Shader myBasicShader;
gps::Shader depthShader;
gps::Shader pointDepthShader;
gps::Shader fireShader;
gps::Shader skyShader;
gps::Shader rainShader;

GLuint weatherVAO = 0;
bool rainEnabled = true;
bool fogEnabled = true;
bool windEnabled = false;

GLuint fireVAO = 0;
bool dragonFireEnabled = false;
double dragonFireStartTime = 0.0;

const unsigned int SHADOW_WIDTH = 2048;
const unsigned int SHADOW_HEIGHT = 2048;

GLuint shadowFBO = 0;
GLuint depthTexture = 0;

const unsigned int POINT_SHADOW_SIZE = 1024;
const float POINT_SHADOW_FAR = 35.0f;

GLuint pointShadowFBO = 0;
GLuint pointDepthCubemap = 0;
GLuint entranceStoneTexture = 0;

// Mouse control variables
float lastX = 512.0f;
float lastY = 384.0f;
bool firstMouse = true;

bool isCinematicPlaying = false;
double cinematicStartTime = 0.0;
glm::vec3 cinematicStartPosition;
glm::vec3 cinematicStartDirection;
bool cinematicTorchActivated = false;
bool cinematicFireActivated = false;

glm::mat4 sceneTransform() {
    const glm::vec3 center(2.7f, 0.0f, -12.7f);
    glm::mat4 transform = glm::translate(glm::mat4(1.0f), sceneOffset);
    transform = glm::translate(transform, center);
    transform = glm::rotate(transform, glm::radians(sceneRotation), glm::vec3(0.0f, 1.0f, 0.0f));
    transform = glm::scale(transform, glm::vec3(sceneScale));
    return glm::translate(transform, -center);
}

glm::mat4 torchLocalTransform() {
    glm::mat4 transform = glm::translate(glm::mat4(1.0f), glm::vec3(2.0f, 6.0f, 11.9f));
    return glm::scale(transform, glm::vec3(4.0f));
}

const int courtyardTorchCount = 2;
glm::mat4 courtyardTorchTransform(int index) {
    const glm::vec3 positions[courtyardTorchCount] = {
        glm::vec3(-12.0f, 3.8f, 8.55f),
        glm::vec3(15.0f, 3.8f, 8.55f)
    };
    glm::mat4 transform = glm::translate(glm::mat4(1.0f), positions[index]);
    transform = glm::rotate(transform, glm::radians(180.0f), glm::vec3(0, 1, 0));
    return glm::scale(transform, glm::vec3(3.0f));
}

glm::mat4 doorLocalTransform(int index, float opening) {
    float hingeX = index == 0 ? 1.3f : 4.7f;
    float angle = index == 0 ? 66.3f * opening : 180.0f - 66.3f * opening;
    glm::mat4 transform = glm::translate(glm::mat4(1.0f), glm::vec3(hingeX, 0.49f, 11.55f));
    return glm::rotate(transform, glm::radians(angle), glm::vec3(0, 1, 0));
}

glm::mat4 dragonLocalTransform() {
    glm::mat4 transform = glm::translate(glm::mat4(1.0f), glm::vec3(2.2f, 43.83f, -10.0f));
    return glm::scale(transform, glm::vec3(0.35f));
}

struct CollisionTriangle {
    glm::vec3 a, b, c;
    glm::vec3 minBounds, maxBounds;
};

struct CollisionCell {
    int x, y, z;
    bool operator==(const CollisionCell& other) const {
        return x == other.x && y == other.y && z == other.z;
    }
};

struct CollisionCellHash {
    size_t operator()(const CollisionCell& cell) const {
        size_t h = std::hash<int>{}(cell.x);
        h ^= std::hash<int>{}(cell.y) + 0x9e3779b9u + (h << 6) + (h >> 2);
        h ^= std::hash<int>{}(cell.z) + 0x9e3779b9u + (h << 6) + (h >> 2);
        return h;
    }
};

const float cameraCollisionRadius = 0.35f;
const float collisionCellSize = 4.0f;
// Meshes and grid cells are stored in scene-local coordinates
std::vector<CollisionTriangle> collisionTriangles;
std::unordered_map<CollisionCell, std::vector<size_t>, CollisionCellHash> collisionCells;

CollisionCell collisionCell(const glm::vec3& point) {
    return { static_cast<int>(std::floor(point.x / collisionCellSize)),
             static_cast<int>(std::floor(point.y / collisionCellSize)),
             static_cast<int>(std::floor(point.z / collisionCellSize)) };
}

bool loadCollisionModel(const char* path, const char* basePath, const glm::mat4& transform) {
    tinyobj::attrib_t attrib;
    std::vector<tinyobj::shape_t> shapes;
    std::vector<tinyobj::material_t> materials;
    std::string error;
    if (!tinyobj::LoadObj(&attrib, &shapes, &materials, &error, path, basePath, true)) {
        std::cerr << "Failed to load collision mesh " << path << ": " << error << std::endl;
        return false;
    }
    if (!error.empty())
        std::cerr << error << std::endl;

    size_t initialCount = collisionTriangles.size();
    for (const auto& shape : shapes) {
        size_t offset = 0;
        for (unsigned char count : shape.mesh.num_face_vertices) {
            if (count != 3) {
                std::cerr << "Non-triangular collision face in " << path << std::endl;
                return false;
            }
            glm::vec3 vertices[3];
            for (int i = 0; i < 3; ++i) {
                int index = shape.mesh.indices[offset + i].vertex_index;
                if (index < 0 || static_cast<size_t>(index) * 3 + 2 >= attrib.vertices.size()) {
                    std::cerr << "Invalid collision vertex in " << path << std::endl;
                    return false;
                }
                vertices[i] = glm::vec3(transform * glm::vec4(
                    attrib.vertices[index * 3], attrib.vertices[index * 3 + 1],
                    attrib.vertices[index * 3 + 2], 1.0f));
            }
            offset += count;
            glm::vec3 normal = glm::cross(vertices[1] - vertices[0], vertices[2] - vertices[0]);
            if (glm::dot(normal, normal) < 1e-12f)
                continue;
            CollisionTriangle triangle = { vertices[0], vertices[1], vertices[2],
                glm::min(vertices[0], glm::min(vertices[1], vertices[2])),
                glm::max(vertices[0], glm::max(vertices[1], vertices[2])) };
            size_t index = collisionTriangles.size();
            collisionTriangles.push_back(triangle);
            // Index each triangle in every grid cell touched by its bounds
            CollisionCell low = collisionCell(triangle.minBounds);
            CollisionCell high = collisionCell(triangle.maxBounds);
            for (int x = low.x; x <= high.x; ++x)
                for (int y = low.y; y <= high.y; ++y)
                    for (int z = low.z; z <= high.z; ++z)
                        collisionCells[{x, y, z}].push_back(index);
        }
    }
    if (collisionTriangles.size() == initialCount) {
        std::cerr << "No collision triangles found in " << path << std::endl;
        return false;
    }
    return true;
}

glm::vec3 closestPointOnTriangle(const glm::vec3& p, const CollisionTriangle& triangle) {
    const glm::vec3& a = triangle.a;
    const glm::vec3& b = triangle.b;
    const glm::vec3& c = triangle.c;
    glm::vec3 ab = b - a, ac = c - a, ap = p - a;
    float d1 = glm::dot(ab, ap), d2 = glm::dot(ac, ap);
    if (d1 <= 0.0f && d2 <= 0.0f) return a;
    glm::vec3 bp = p - b;
    float d3 = glm::dot(ab, bp), d4 = glm::dot(ac, bp);
    if (d3 >= 0.0f && d4 <= d3) return b;
    float vc = d1 * d4 - d3 * d2;
    if (vc <= 0.0f && d1 >= 0.0f && d3 <= 0.0f)
        return a + (d1 / (d1 - d3)) * ab;
    glm::vec3 cp = p - c;
    float d5 = glm::dot(ab, cp), d6 = glm::dot(ac, cp);
    if (d6 >= 0.0f && d5 <= d6) return c;
    float vb = d5 * d2 - d1 * d6;
    if (vb <= 0.0f && d2 >= 0.0f && d6 <= 0.0f)
        return a + (d2 / (d2 - d6)) * ac;
    float va = d3 * d6 - d5 * d4;
    if (va <= 0.0f && d4 - d3 >= 0.0f && d5 - d6 >= 0.0f)
        return b + ((d4 - d3) / ((d4 - d3) + (d5 - d6))) * (c - b);
    float inverse = 1.0f / (va + vb + vc);
    return a + ab * (vb * inverse) + ac * (vc * inverse);
}

glm::vec3 closestPointOnDoor(glm::vec3 point) {
    return glm::vec3(glm::clamp(point.x, 0.0f, 1.7f),
                     glm::clamp(point.y, 0.0f, 4.21f), 0.0f);
}

bool collisionNormal(const glm::vec3& from, const glm::vec3& to, float radius,
                     glm::vec3& normal) {
    // Test the moving door leaves in their hinge-local coordinates
    for (int i = 0; i < 2; ++i) {
        glm::mat4 door = doorLocalTransform(i, doorOpening);
        glm::mat4 inverseDoor = glm::inverse(door);
        glm::vec3 localFrom(inverseDoor * glm::vec4(from, 1.0f));
        glm::vec3 localTo(inverseDoor * glm::vec4(to, 1.0f));
        glm::vec3 separation = localTo - closestPointOnDoor(localTo);
        glm::vec3 previous = localFrom - closestPointOnDoor(localFrom);
        float distanceSquared = glm::dot(separation, separation);
        float previousSquared = glm::dot(previous, previous);
        float doorRadius = radius + 0.042f;
        if (distanceSquared >= doorRadius * doorRadius ||
            (previousSquared < doorRadius * doorRadius && distanceSquared > previousSquared + 1e-8f))
            continue;
        glm::vec3 localNormal = previousSquared > 1e-12f
            ? previous / std::sqrt(previousSquared) : glm::vec3(0, 0, 1);
        normal = glm::normalize(glm::vec3(door * glm::vec4(localNormal, 0.0f)));
        if (glm::dot(normal, to - from) > 0.0f)
            normal = -normal;
        return true;
    }
    CollisionCell low = collisionCell(to - glm::vec3(radius));
    CollisionCell high = collisionCell(to + glm::vec3(radius));
    float radiusSquared = radius * radius;
    for (int x = low.x; x <= high.x; ++x)
        for (int y = low.y; y <= high.y; ++y)
            for (int z = low.z; z <= high.z; ++z) {
                auto cell = collisionCells.find({x, y, z});
                if (cell == collisionCells.end()) continue;
                for (size_t index : cell->second) {
                    const CollisionTriangle& tri = collisionTriangles[index];
                    if (to.x + radius < tri.minBounds.x || to.x - radius > tri.maxBounds.x ||
                        to.y + radius < tri.minBounds.y || to.y - radius > tri.maxBounds.y ||
                        to.z + radius < tri.minBounds.z || to.z - radius > tri.maxBounds.z)
                        continue;
                    glm::vec3 separation = to - closestPointOnTriangle(to, tri);
                    float distanceSquared = glm::dot(separation, separation);
                    if (distanceSquared >= radiusSquared) continue;
                    glm::vec3 previous = from - closestPointOnTriangle(from, tri);
                    float previousSquared = glm::dot(previous, previous);
                    // Allow an overlapping camera to move out, but not deeper into geometry
                    if (previousSquared < radiusSquared && distanceSquared > previousSquared + 1e-8f)
                        continue;
                    if (previousSquared > 1e-12f)
                        normal = previous / std::sqrt(previousSquared);
                    else
                        normal = glm::normalize(glm::cross(tri.b - tri.a, tri.c - tri.a));
                    if (glm::dot(normal, to - from) > 0.0f)
                        normal = -normal;
                    return true;
                }
            }
    return false;
}

void updateDoors() {
    double now = glfwGetTime();
    float elapsed = static_cast<float>(glm::clamp(now - doorUpdateTime, 0.0, 1.5));
    doorUpdateTime = now;
    float target = doorsOpening ? 1.0f : 0.0f;
    float next = doorOpening + glm::clamp(target - doorOpening, -elapsed / 1.5f, elapsed / 1.5f);
    if (next != doorOpening) {
        glm::vec3 cameraWorld(glm::inverse(myCamera.getViewMatrix())[3]);
        glm::vec3 cameraLocal(glm::inverse(sceneTransform()) * glm::vec4(cameraWorld, 1.0f));
        float radius = cameraCollisionRadius / sceneScale + 0.042f;
        // Sample the swept door arc so a large frame interval cannot pass through the camera
        int samples = glm::max(1, static_cast<int>(std::ceil(std::abs(doorOpening - next) * 66.3f)));
        float previousDistance[2];
        for (int i = 0; i < 2; ++i) {
            glm::vec3 local(glm::inverse(doorLocalTransform(i, doorOpening)) * glm::vec4(cameraLocal, 1.0f));
            previousDistance[i] = glm::distance(local, closestPointOnDoor(local));
        }
        for (int sample = 1; sample <= samples; ++sample) {
            float opening = glm::mix(doorOpening, next, static_cast<float>(sample) / samples);
            for (int i = 0; i < 2; ++i) {
                glm::vec3 local(glm::inverse(doorLocalTransform(i, opening)) * glm::vec4(cameraLocal, 1.0f));
                float distance = glm::distance(local, closestPointOnDoor(local));
                if (distance < radius && distance < previousDistance[i] - 1e-6f) {
                    doorsOpening = !doorsOpening;
                    std::cerr << "Door movement stopped: camera is in the doorway.\n";
                    return;
                }
                previousDistance[i] = distance;
            }
        }
    }
    doorOpening = next;
}

glm::vec3 constrainToTerrain(const glm::vec3& from, glm::vec3 to, float radius) {
    const glm::vec2 terrainCorners[] = {
        {-41.511078f, -57.564819f}, {40.267590f, -59.010368f},
        {46.967918f, 25.351551f}, {-41.159630f, 28.103745f}
    };
    // Keep the camera inside the outer ground polygon, while allowing re-entry
    for (int pass = 0; pass < 4; ++pass) {
        for (int i = 0; i < 4; ++i) {
            glm::vec2 a = terrainCorners[i];
            glm::vec2 edge = terrainCorners[(i + 1) % 4] - a;
            glm::vec2 inward = glm::normalize(glm::vec2(-edge.y, edge.x));
            float previousDistance = glm::dot(glm::vec2(from.x, from.z) - a, inward);
            float minimumDistance = glm::min(radius, previousDistance);
            float distance = glm::dot(glm::vec2(to.x, to.z) - a, inward);
            if (distance < minimumDistance) {
                glm::vec2 correction = inward * (minimumDistance - distance);
                to.x += correction.x;
                to.z += correction.y;
            }
        }
    }
    return to;
}

glm::vec3 resolveCameraMovement(const glm::vec3& worldFrom, const glm::vec3& worldTo) {
    glm::mat4 scene = sceneTransform();
    glm::mat4 inverseScene = glm::inverse(scene);
    glm::vec3 from = glm::vec3(inverseScene * glm::vec4(worldFrom, 1.0f));
    glm::vec3 to = glm::vec3(inverseScene * glm::vec4(worldTo, 1.0f));
    float radius = cameraCollisionRadius / sceneScale;
    to = constrainToTerrain(from, to, radius);
    glm::vec3 delta = to - from;
    // Short steps prevent tunneling; projecting blocked motion enables sliding
    int steps = glm::max(1, static_cast<int>(std::ceil(glm::length(delta) / (radius * 0.4f))));
    glm::vec3 step = delta / static_cast<float>(steps);
    for (int i = 0; i < steps; ++i) {
        glm::vec3 remaining = step;
        for (int attempt = 0; attempt < 3; ++attempt) {
            remaining = constrainToTerrain(from, from + remaining, radius) - from;
            if (glm::dot(remaining, remaining) < 1e-12f) break;
            glm::vec3 normal;
            if (!collisionNormal(from, from + remaining, radius, normal)) {
                from += remaining;
                break;
            }
            remaining -= normal * glm::min(glm::dot(remaining, normal), 0.0f);
        }
    }
    return glm::vec3(scene * glm::vec4(from, 1.0f));
}

float cinematicBlend(float time, float start, float end) {
    float t = glm::clamp((time - start) / (end - start), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

void clearMovementKeys() {
    pressedKeys[GLFW_KEY_W] = false;
    pressedKeys[GLFW_KEY_S] = false;
    pressedKeys[GLFW_KEY_A] = false;
    pressedKeys[GLFW_KEY_D] = false;
}

void updateCinematic() {
    float t = static_cast<float>(glfwGetTime() - cinematicStartTime);
    glm::mat4 scene = sceneTransform();
    glm::vec3 torchTarget = glm::vec3(scene * torchLocalTransform() *
        glm::vec4(-0.006f, 0.273f, 0.047f, 1.0f));
    glm::vec3 gateTarget = glm::vec3(scene * glm::vec4(3.0f, 2.5f, 8.0f, 1.0f));
    glm::vec3 courtTarget = glm::vec3(scene * glm::vec4(15.0f, 3.0f, 4.0f, 1.0f));
    glm::vec3 sideTarget = glm::vec3(scene * glm::vec4(19.0f, 3.0f, -4.0f, 1.0f));
    glm::vec3 towerTarget = glm::vec3(scene * glm::vec4(2.7f, 9.0f, -10.0f, 1.0f));
    glm::vec3 dragonTarget = glm::vec3(scene * glm::vec4(2.6725f, 44.46f, -8.705f, 1.0f));
    glm::vec3 position;
    glm::vec3 target;
    float walkingBlend = 0.0f;

    // The local waypoints follow scene transformations; movement remains collision-aware
    if (t < 3.0f) {
        position = cinematicStartPosition;
        target = torchTarget;
    }
    else if (t < 8.0f) {
        float blend = cinematicBlend(t, 3.0f, 8.0f);
        walkingBlend = blend;
        glm::vec3 destination = glm::vec3(scene * glm::vec4(3.0f, 2.0f, 18.0f, 1.0f));
        position = glm::mix(cinematicStartPosition, destination, blend);
        target = glm::mix(torchTarget, gateTarget, blend);
    }
    else if (t < 17.0f) {
        float blend = cinematicBlend(t, 8.0f, 17.0f);
        walkingBlend = blend;
        glm::vec3 localPosition = glm::mix(glm::vec3(3.0f, 2.0f, 18.0f), glm::vec3(3.0f, 2.0f, 5.0f), blend);
        position = glm::vec3(scene * glm::vec4(localPosition, 1.0f));
        target = glm::mix(gateTarget, courtTarget, blend);
    }
    else if (t < 24.0f) {
        float blend = cinematicBlend(t, 17.0f, 24.0f);
        walkingBlend = blend;
        glm::vec3 localPosition = glm::mix(glm::vec3(3.0f, 2.0f, 5.0f), glm::vec3(15.0f, 2.0f, 4.0f), blend);
        position = glm::vec3(scene * glm::vec4(localPosition, 1.0f));
        target = glm::mix(courtTarget, sideTarget, blend);
    }
    else if (t < 31.0f) {
        float blend = cinematicBlend(t, 24.0f, 31.0f);
        walkingBlend = blend;
        glm::vec3 localPosition = glm::mix(glm::vec3(15.0f, 2.0f, 4.0f), glm::vec3(15.0f, 2.0f, -6.0f), blend);
        position = glm::vec3(scene * glm::vec4(localPosition, 1.0f));
        target = glm::mix(sideTarget, towerTarget, blend);
    }
    else if (t < 42.0f) {
        float blend = cinematicBlend(t, 31.0f, 42.0f);
        glm::vec3 localPosition = glm::mix(glm::vec3(15.0f, 2.0f, -6.0f), glm::vec3(15.0f, 49.0f, -6.0f), blend);
        position = glm::vec3(scene * glm::vec4(localPosition, 1.0f));
        target = glm::mix(towerTarget, dragonTarget, blend);
    }
    else {
        float blend = cinematicBlend(t, 42.0f, 49.0f);
        glm::vec3 localPosition = glm::mix(glm::vec3(15.0f, 49.0f, -6.0f), glm::vec3(5.0f, 47.0f, -3.0f), blend);
        position = glm::vec3(scene * glm::vec4(localPosition, 1.0f));
        target = dragonTarget;
    }

    if (t >= 3.0f && t < 31.0f) {
        position.y += 0.035f * sceneScale * std::sin(3.14159265f * walkingBlend)
                      * std::sin(t * 10.0f);
    }

    glm::vec3 previousPosition = glm::vec3(glm::inverse(myCamera.getViewMatrix())[3]);
    position = resolveCameraMovement(previousPosition, position);
    glm::vec3 toTarget = target - position;
    glm::vec3 direction = glm::dot(toTarget, toTarget) > 0.000001f
        ? glm::normalize(toTarget) : cinematicStartDirection;
    if (t < 3.0f) {
        glm::quat turn = glm::rotation(cinematicStartDirection, direction);
        direction = glm::slerp(glm::quat(1.0f, 0.0f, 0.0f, 0.0f), turn,
                               cinematicBlend(t, 0.0f, 3.0f)) * cinematicStartDirection;
    }
    glm::vec3 up = std::abs(direction.y) > 0.99999f
        ? glm::vec3(0.0f, 0.0f, 1.0f) : glm::vec3(0.0f, 1.0f, 0.0f);
    myCamera = gps::Camera(position, position + direction, up);

    if (!cinematicTorchActivated && t >= 2.0f) {
        pointLightEnabled = true;
        cinematicTorchActivated = true;
    }
    if (!cinematicFireActivated && t >= 42.0f) {
        if (!dragonFireEnabled) {
            dragonFireEnabled = true;
            dragonFireStartTime = glfwGetTime();
        }
        cinematicFireActivated = true;
    }
    if (t >= 53.0f) {
        isCinematicPlaying = false;
        clearMovementKeys();
        firstMouse = true;
    }
}

GLenum glCheckError_(const char* file, int line) {
    GLenum errorCode;
    while ((errorCode = glGetError()) != GL_NO_ERROR) {
        std::string error;
        switch (errorCode) {
        case GL_INVALID_ENUM: error = "INVALID_ENUM"; break;
        case GL_INVALID_VALUE: error = "INVALID_VALUE"; break;
        case GL_INVALID_OPERATION: error = "INVALID_OPERATION"; break;
        case GL_OUT_OF_MEMORY: error = "OUT_OF_MEMORY"; break;
        case GL_INVALID_FRAMEBUFFER_OPERATION: error = "INVALID_FRAMEBUFFER_OPERATION"; break;
        }
        std::cout << error << " | " << file << " (" << line << ")" << std::endl;
    }
    return errorCode;
}
#define glCheckError() glCheckError_(__FILE__, __LINE__)

void windowResizeCallback(GLFWwindow* window, int width, int height) {
    if (width <= 0 || height <= 0)
        return;
    glViewport(0, 0, width, height);
    projection = glm::perspective(glm::radians(cameraFieldOfView),
        static_cast<float>(width) / static_cast<float>(height), 0.1f, 100.0f);
    myBasicShader.useShaderProgram();
    glUniformMatrix4fv(projectionLoc, 1, GL_FALSE, glm::value_ptr(projection));
}

void keyboardCallback(GLFWwindow* window, int key, int scancode, int action, int mode) {
    if (key == GLFW_KEY_ESCAPE && action == GLFW_PRESS) {
        glfwSetWindowShouldClose(window, GL_TRUE);
    }

    if (key == GLFW_KEY_T && action == GLFW_PRESS) {
        pointLightEnabled = !pointLightEnabled;
    }

    if (key == GLFW_KEY_F && action == GLFW_PRESS) {
        dragonFireEnabled = !dragonFireEnabled;

        if (dragonFireEnabled) {
            dragonFireStartTime = glfwGetTime();
        }
    }

    if (key == GLFW_KEY_C && action == GLFW_PRESS) {
        rainEnabled = !rainEnabled;
    }

    if (key == GLFW_KEY_V && action == GLFW_PRESS) {
        fogEnabled = !fogEnabled;
    }

    if (key == GLFW_KEY_B && action == GLFW_PRESS) {
        windEnabled = !windEnabled;
    }

    if (key == GLFW_KEY_G && action == GLFW_PRESS && !isCinematicPlaying) {
        doorsOpening = !doorsOpening;
    }

    if (action == GLFW_PRESS) {
        if (key == GLFW_KEY_3)
            displayMode = GL_FILL;

        if (key == GLFW_KEY_4)
            displayMode = GL_LINE;

        if (key == GLFW_KEY_5)
            displayMode = GL_POINT;

        if (key == GLFW_KEY_6)
            flatShading = true;

        if (key == GLFW_KEY_7)
            flatShading = false;
    }

    if (key == GLFW_KEY_P && action == GLFW_PRESS && !isCinematicPlaying) {
        // Restart from the initial camera pose
        myCamera = gps::Camera(initialCameraPosition, initialCameraTarget, cameraWorldUp);
        cinematicStartPosition = initialCameraPosition;
        cinematicStartDirection = glm::normalize(initialCameraTarget - initialCameraPosition);
        isCinematicPlaying = true;
        cinematicStartTime = glfwGetTime();
        cinematicTorchActivated = false;
        cinematicFireActivated = false;
        doorsOpening = true;
        doorUpdateTime = glfwGetTime();
        clearMovementKeys();
    }

    if (action == GLFW_PRESS || action == GLFW_REPEAT) {
        if (key == GLFW_KEY_Q || key == GLFW_KEY_E) {
            float angle = key == GLFW_KEY_Q ? 10.0f : -10.0f;
            glm::mat4 rotation = glm::rotate(
                glm::mat4(1.0f), glm::radians(angle), glm::vec3(0.0f, 1.0f, 0.0f)
            );
            lightDir = glm::vec3(rotation * glm::vec4(lightDir, 0.0f));
        }

        if (key == GLFW_KEY_UP)
            lightIntensity = glm::clamp(lightIntensity + 0.1f, 0.0f, 2.0f);

        if (key == GLFW_KEY_DOWN)
            lightIntensity = glm::clamp(lightIntensity - 0.1f, 0.0f, 2.0f);

        if (key == GLFW_KEY_1)
            lightColor = glm::vec3(1.0f, 0.95f, 0.9f);

        if (key == GLFW_KEY_2)
            lightColor = glm::vec3(1.0f, 0.55f, 0.25f);
        if (key == GLFW_KEY_J) sceneOffset.x -= 1.0f;
        if (key == GLFW_KEY_L) sceneOffset.x += 1.0f;
        if (key == GLFW_KEY_I) sceneOffset.z -= 1.0f;
        if (key == GLFW_KEY_K) sceneOffset.z += 1.0f;

        if (key == GLFW_KEY_U) sceneRotation -= 5.0f;
        if (key == GLFW_KEY_O) sceneRotation += 5.0f;

        if (key == GLFW_KEY_Z)
            sceneScale = glm::clamp(sceneScale - 0.1f, 0.7f, 1.3f);

        if (key == GLFW_KEY_X)
            sceneScale = glm::clamp(sceneScale + 0.1f, 0.7f, 1.3f);

        if (key == GLFW_KEY_R) {
            sceneOffset = initialSceneOffset;
            sceneRotation = 0.0f;
            sceneScale = initialSceneScale;
        }
    }

    if (key >= 0 && key < 1024) {
        if (action == GLFW_PRESS) {
            pressedKeys[key] = true;
        }
        else if (action == GLFW_RELEASE) {
            pressedKeys[key] = false;
        }
    }
}

void mouseCallback(GLFWwindow* window, double xpos, double ypos) {
    if (isCinematicPlaying) {
        firstMouse = true;
        return;
    }
    if (firstMouse) {
        lastX = (float)xpos;
        lastY = (float)ypos;
        firstMouse = false;
    }

    float xoffset = (float)xpos - lastX;
    float yoffset = (float)ypos - lastY;
    lastX = (float)xpos;
    lastY = (float)ypos;

    float sensitivity = 0.1f;
    xoffset *= sensitivity;
    yoffset *= sensitivity;

    // Rotate camera
    myCamera.rotate(yoffset, xoffset);

    // Update view matrix
    view = myCamera.getViewMatrix();
    myBasicShader.useShaderProgram();
    glUniformMatrix4fv(viewLoc, 1, GL_FALSE, glm::value_ptr(view));

    // Update normal matrix
    normalMatrix = glm::mat3(glm::inverseTranspose(view * model));
    glUniformMatrix3fv(normalMatrixLoc, 1, GL_FALSE, glm::value_ptr(normalMatrix));
}

void processMovement() {
    if (!isCinematicPlaying) {
        glm::mat4 inverseView = glm::inverse(myCamera.getViewMatrix());
        glm::vec3 previousPosition(inverseView[3]);
        gps::Camera desiredCamera = myCamera;
        if (pressedKeys[GLFW_KEY_W]) desiredCamera.move(gps::MOVE_FORWARD, cameraSpeed);
        if (pressedKeys[GLFW_KEY_S]) desiredCamera.move(gps::MOVE_BACKWARD, cameraSpeed);
        if (pressedKeys[GLFW_KEY_A]) desiredCamera.move(gps::MOVE_LEFT, cameraSpeed);
        if (pressedKeys[GLFW_KEY_D]) desiredCamera.move(gps::MOVE_RIGHT, cameraSpeed);
        glm::vec3 desiredPosition(glm::inverse(desiredCamera.getViewMatrix())[3]);
        if (glm::distance(previousPosition, desiredPosition) > 1e-6f) {
            glm::vec3 position = resolveCameraMovement(previousPosition, desiredPosition);
            glm::vec3 direction = -glm::vec3(inverseView[2]);
            myCamera = gps::Camera(position, position + direction, glm::vec3(inverseView[1]));
        }
    }

    // Update view matrix after movement
    view = myCamera.getViewMatrix();
    myBasicShader.useShaderProgram();
    glUniformMatrix4fv(viewLoc, 1, GL_FALSE, glm::value_ptr(view));
    normalMatrix = glm::mat3(glm::inverseTranspose(view * model));
    glUniformMatrix3fv(normalMatrixLoc, 1, GL_FALSE, glm::value_ptr(normalMatrix));
}

void initOpenGLWindow() {
    myWindow.Create(1024, 768, "OpenGL Exterior Scene");
    // Capture and hide the mouse cursor for smooth FPS-style movement
    glfwSetInputMode(myWindow.getWindow(), GLFW_CURSOR, GLFW_CURSOR_DISABLED);
}

void setWindowCallbacks() {
    glfwSetFramebufferSizeCallback(myWindow.getWindow(), windowResizeCallback);
    glfwSetKeyCallback(myWindow.getWindow(), keyboardCallback);
    glfwSetCursorPosCallback(myWindow.getWindow(), mouseCallback);
}

void initOpenGLState() {
    glClearColor(0.5f, 0.7f, 0.9f, 1.0f); // Light blue sky color
    glViewport(0, 0, myWindow.getWindowDimensions().width, myWindow.getWindowDimensions().height);
    glEnable(GL_FRAMEBUFFER_SRGB);
    glEnable(GL_DEPTH_TEST); // Enable depth-testing
    glDepthFunc(GL_LESS); // Depth-testing interprets a smaller value as "closer"
    glEnable(GL_CULL_FACE); // Cull face
    glCullFace(GL_BACK); // Cull back face
    glFrontFace(GL_CCW); // GL_CCW for counter clock-wise
}

void initModels() {
    grass.LoadModel("models/castle/Castle.obj");
    castleDoorLeaf.LoadModel("models/city/CastleDoorLeaf.obj");
    courtyardFloor.LoadModel("models/city/CourtyardFloor.obj");
    entranceFrame.LoadModel("models/city/EntranceFrame.obj");
    entranceWalkway.LoadModel("models/city/EntranceWalkway.obj");
    towerFloors.LoadModel("models/city/TowerFloors.obj");
    towerRims.LoadModel("models/castle/TowerRims.obj");
    torch.LoadModel("models/torch/Torch.obj");
    dragon.LoadModel("models/dragon/Dragon.obj");

    for (int i = 0; i < 9; i++) {
        std::string path = "models/dragon/Dragon_pose_" +
            std::to_string(i) + ".obj";

        dragonPoses[i].LoadModel(path);
    }
}

void initShaders() {
    myBasicShader.loadShader(
        "shaders/basic.vert",
        "shaders/basic.frag");
    depthShader.loadShader("shaders/depth.vert", "shaders/depth.frag");

    fireShader.loadShader("shaders/fire.vert", "shaders/fire.frag");

    pointDepthShader.loadShader(
        "shaders/pointDepth.vert",
        "shaders/pointDepth.frag"
    );

    skyShader.loadShader("shaders/sky.vert", "shaders/sky.frag");
    rainShader.loadShader("shaders/rain.vert", "shaders/rain.frag");

}

bool initPointShadowMap() {
    glGenFramebuffers(1, &pointShadowFBO);
    glGenTextures(1, &pointDepthCubemap);

    glBindTexture(GL_TEXTURE_CUBE_MAP, pointDepthCubemap);

    for (unsigned int i = 0; i < 6; i++) {
        glTexImage2D(
            GL_TEXTURE_CUBE_MAP_POSITIVE_X + i,
            0, GL_DEPTH_COMPONENT24,
            POINT_SHADOW_SIZE, POINT_SHADOW_SIZE,
            0, GL_DEPTH_COMPONENT, GL_FLOAT, nullptr
        );
    }

    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_NEAREST);

    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);

    glBindFramebuffer(GL_FRAMEBUFFER, pointShadowFBO);

    glFramebufferTexture2D(
        GL_FRAMEBUFFER,
        GL_DEPTH_ATTACHMENT,
        GL_TEXTURE_CUBE_MAP_POSITIVE_X,
        pointDepthCubemap,
        0
    );

    glDrawBuffer(GL_NONE);
    glReadBuffer(GL_NONE);

    bool complete =
        glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;

    if (!complete) {
        std::cerr << "Framebuffer for torch shadow is incomplet.\n";
    }

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glBindTexture(GL_TEXTURE_CUBE_MAP, 0);

    return complete;
}

void initDragonFire() {
    glGenVertexArrays(1, &fireVAO);
}

bool initEntranceStoneTexture() {
    int width, height, channels;
    unsigned char* pixels = stbi_load("models/castle/Wall_Stone_003_COLOR.jpg",
                                      &width, &height, &channels, 4);
    if (!pixels) {
        std::cerr << "Failed to load entrance stone texture.\n";
        return false;
    }
    glGenTextures(1, &entranceStoneTexture);
    glBindTexture(GL_TEXTURE_2D, entranceStoneTexture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_SRGB8_ALPHA8, width, height, 0,
                 GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    stbi_image_free(pixels);
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glBindTexture(GL_TEXTURE_2D, 0);
    return true;
}

bool initShadowMap() {
    glGenFramebuffers(1, &shadowFBO);
    glGenTextures(1, &depthTexture);

    glBindTexture(GL_TEXTURE_2D, depthTexture);
    glTexImage2D(
        GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24,
        SHADOW_WIDTH, SHADOW_HEIGHT, 0,
        GL_DEPTH_COMPONENT, GL_FLOAT, nullptr
    );

    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);

    GLfloat borderColor[] = { 1.0f, 1.0f, 1.0f, 1.0f };
    glTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR, borderColor);

    glBindFramebuffer(GL_FRAMEBUFFER, shadowFBO);
    glFramebufferTexture2D(
        GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT,
        GL_TEXTURE_2D, depthTexture, 0
    );

    glDrawBuffer(GL_NONE);
    glReadBuffer(GL_NONE);

    bool complete = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    if (!complete)
        std::cerr << "Framebuffer for shadow is not complete.\n";

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glBindTexture(GL_TEXTURE_2D, 0);
    return complete;
}

void initUniforms() {
    myBasicShader.useShaderProgram();

    // Create model matrix
    model = glm::mat4(1.0f);
    modelLoc = glGetUniformLocation(myBasicShader.shaderProgram, "model");
    glUniformMatrix4fv(modelLoc, 1, GL_FALSE, glm::value_ptr(model));

    // Get view matrix for current camera
    view = myCamera.getViewMatrix();
    viewLoc = glGetUniformLocation(myBasicShader.shaderProgram, "view");
    glUniformMatrix4fv(viewLoc, 1, GL_FALSE, glm::value_ptr(view));

    // Compute normal matrix
    normalMatrix = glm::mat3(glm::inverseTranspose(view * model));
    normalMatrixLoc = glGetUniformLocation(myBasicShader.shaderProgram, "normalMatrix");
    glUniformMatrix3fv(normalMatrixLoc, 1, GL_FALSE, glm::value_ptr(normalMatrix));

    // Create projection matrix (increased far plane to 100.0f for outdoor scene)
    projection = glm::perspective(glm::radians(cameraFieldOfView),
        (float)myWindow.getWindowDimensions().width / (float)myWindow.getWindowDimensions().height,
        0.1f, 100.0f);
    projectionLoc = glGetUniformLocation(myBasicShader.shaderProgram, "projection");
    glUniformMatrix4fv(projectionLoc, 1, GL_FALSE, glm::value_ptr(projection));

    // Set light direction
    lightDir = glm::vec3(1.0f, 2.0f, 1.0f);
    lightDirLoc = glGetUniformLocation(myBasicShader.shaderProgram, "lightDir");
    glUniform3fv(lightDirLoc, 1, glm::value_ptr(lightDir));

    // Set light color
    lightColor = glm::vec3(1.0f, 0.95f, 0.9f); // Warm white light
    lightColorLoc = glGetUniformLocation(myBasicShader.shaderProgram, "lightColor");
    glUniform3fv(lightColorLoc, 1, glm::value_ptr(lightColor));

    lightIntensityLoc = glGetUniformLocation(myBasicShader.shaderProgram, "lightIntensity");

    pointLightPosLoc = glGetUniformLocation(myBasicShader.shaderProgram, "pointLightPos");
    pointLightColorLoc = glGetUniformLocation(myBasicShader.shaderProgram, "pointLightColor");
    pointLightIntensityLoc = glGetUniformLocation(myBasicShader.shaderProgram, "pointLightIntensity");
    flatShadingLoc = glGetUniformLocation(myBasicShader.shaderProgram, "flatShading");

}

void renderScene() {
    int width, height;
    glfwGetFramebufferSize(myWindow.getWindow(), &width, &height);
    if (width <= 0 || height <= 0)
        return;

    const glm::vec3 wind = windEnabled ? glm::vec3(5.0f, 0.0f, 2.0f) : glm::vec3(0.0f);

    glm::vec3 sceneCenterLocal(2.7f, 16.4f, -12.7f);

    model = sceneTransform();

    normalMatrix = glm::mat3(glm::inverseTranspose(view * model));

    glm::mat4 torchModel = model * torchLocalTransform();
    glm::mat4 dragonModel = model * dragonLocalTransform();

    float animationTime = dragonFireEnabled
        ? static_cast<float>(glfwGetTime() - dragonFireStartTime)
        : 0.0f;

    int dragonFrame = 4;

    // Use the same discrete pose for the visible model, fire anchor, and both shadow passes
    if (dragonFireEnabled) {
        dragonFrame = static_cast<int>(
            4.0f + 4.0f * std::sin(animationTime * 2.0f) + 0.5f
            );
        dragonFrame = glm::clamp(dragonFrame, 0, 8);
    }

    glm::vec3 flameLocal(-0.006f, 0.273f, 0.047f);
    pointLightPos = glm::vec3(torchModel * glm::vec4(flameLocal, 1.0f));
    pointLightPos += glm::vec3(model * glm::vec4(0.0f, 0.0f, 2.0f, 0.0f));

    glm::vec3 sceneCenter = glm::vec3(model * glm::vec4(sceneCenterLocal, 1.0f));
    glm::vec3 lightPosition = sceneCenter + glm::normalize(lightDir) * (180.0f * sceneScale);
    glm::mat4 lightView = glm::lookAt(
        lightPosition, sceneCenter, glm::vec3(0.0f, 1.0f, 0.0f)
    );

    float shadowSize = 90.0f * sceneScale;
    glm::mat4 lightProjection = glm::ortho(
        -shadowSize, shadowSize, -shadowSize, shadowSize,
        0.1f, 360.0f * sceneScale
    );
    glm::mat4 lightSpaceMatrix = lightProjection * lightView;

    float pointFarPlane = POINT_SHADOW_FAR * sceneScale;

    if (pointLightEnabled) {
        glm::mat4 pointProjection = glm::perspective(
            glm::radians(90.0f),
            1.0f,
            0.05f * sceneScale,
            pointFarPlane
        );

        // A point light needs one depth view for each cubemap face
        glm::mat4 pointViews[6] = {
            glm::lookAt(pointLightPos, pointLightPos + glm::vec3(1, 0, 0),
                        glm::vec3(0, -1, 0)),
            glm::lookAt(pointLightPos, pointLightPos + glm::vec3(-1, 0, 0),
                        glm::vec3(0, -1, 0)),
            glm::lookAt(pointLightPos, pointLightPos + glm::vec3(0,  1, 0),
                        glm::vec3(0, 0,  1)),
            glm::lookAt(pointLightPos, pointLightPos + glm::vec3(0, -1, 0),
                        glm::vec3(0, 0, -1)),
            glm::lookAt(pointLightPos, pointLightPos + glm::vec3(0, 0,  1),
                        glm::vec3(0, -1, 0)),
            glm::lookAt(pointLightPos, pointLightPos + glm::vec3(0, 0, -1),
                        glm::vec3(0, -1, 0))
        };

        // Unbind the cubemap before writing its depth faces
        glActiveTexture(GL_TEXTURE6);
        glBindTexture(GL_TEXTURE_CUBE_MAP, 0);

        glViewport(0, 0, POINT_SHADOW_SIZE, POINT_SHADOW_SIZE);
        glBindFramebuffer(GL_FRAMEBUFFER, pointShadowFBO);

        glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
        glDisable(GL_CULL_FACE);

        pointDepthShader.useShaderProgram();

        glUniform3fv(
            glGetUniformLocation(pointDepthShader.shaderProgram, "pointLightPos"),
            1, glm::value_ptr(pointLightPos)
        );

        glUniform1f(
            glGetUniformLocation(pointDepthShader.shaderProgram, "farPlane"),
            pointFarPlane
        );

        GLint pointModelLoc =
            glGetUniformLocation(pointDepthShader.shaderProgram, "model");

        GLint pointMatrixLoc =
            glGetUniformLocation(pointDepthShader.shaderProgram, "shadowMatrix");

        for (unsigned int i = 0; i < 6; i++) {
            glFramebufferTexture2D(
                GL_FRAMEBUFFER,
                GL_DEPTH_ATTACHMENT,
                GL_TEXTURE_CUBE_MAP_POSITIVE_X + i,
                pointDepthCubemap,
                0
            );

            glClear(GL_DEPTH_BUFFER_BIT);

            glm::mat4 shadowMatrix = pointProjection * pointViews[i];

            glUniformMatrix4fv(
                pointMatrixLoc, 1, GL_FALSE, glm::value_ptr(shadowMatrix)
            );

            glUniformMatrix4fv(
                pointModelLoc, 1, GL_FALSE, glm::value_ptr(model)
            );
            grass.Draw(pointDepthShader);
            courtyardFloor.Draw(pointDepthShader);
            entranceFrame.Draw(pointDepthShader);
            entranceWalkway.Draw(pointDepthShader);
            towerFloors.Draw(pointDepthShader);
            towerRims.Draw(pointDepthShader);
            for (int door = 0; door < 2; ++door) {
                glm::mat4 doorModel = model * doorLocalTransform(door, doorOpening);
                glUniformMatrix4fv(pointModelLoc, 1, GL_FALSE, glm::value_ptr(doorModel));
                castleDoorLeaf.Draw(pointDepthShader);
            }

            glUniformMatrix4fv(
                pointModelLoc, 1, GL_FALSE, glm::value_ptr(torchModel)
            );
            torch.Draw(pointDepthShader);
            for (int i = 0; i < courtyardTorchCount; ++i) {
                glm::mat4 courtyardTorch = model * courtyardTorchTransform(i);
                glUniformMatrix4fv(pointModelLoc, 1, GL_FALSE, glm::value_ptr(courtyardTorch));
                torch.Draw(pointDepthShader);
            }

            glUniformMatrix4fv(
                pointModelLoc, 1, GL_FALSE, glm::value_ptr(dragonModel)
            );

            if (dragonFireEnabled)
                dragonPoses[dragonFrame].Draw(pointDepthShader);
            else
                dragon.Draw(pointDepthShader);
        }

        glEnable(GL_CULL_FACE);
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
    }
    // Render directional-light depth after the point-light cubemap pass
    glActiveTexture(GL_TEXTURE5);
    glBindTexture(GL_TEXTURE_2D, 0);

    glViewport(0, 0, SHADOW_WIDTH, SHADOW_HEIGHT);
    glBindFramebuffer(GL_FRAMEBUFFER, shadowFBO);
    glClear(GL_DEPTH_BUFFER_BIT);

    depthShader.useShaderProgram();
    glUniformMatrix4fv(
        glGetUniformLocation(depthShader.shaderProgram, "lightSpaceMatrix"),
        1, GL_FALSE, glm::value_ptr(lightSpaceMatrix)
    );

    GLint depthModelLoc = glGetUniformLocation(depthShader.shaderProgram, "model");
    glUniformMatrix4fv(depthModelLoc, 1, GL_FALSE, glm::value_ptr(model));
    grass.Draw(depthShader);
    courtyardFloor.Draw(depthShader);
    entranceFrame.Draw(depthShader);
    entranceWalkway.Draw(depthShader);
    towerFloors.Draw(depthShader);
    towerRims.Draw(depthShader);
    for (int door = 0; door < 2; ++door) {
        glm::mat4 doorModel = model * doorLocalTransform(door, doorOpening);
        glUniformMatrix4fv(depthModelLoc, 1, GL_FALSE, glm::value_ptr(doorModel));
        castleDoorLeaf.Draw(depthShader);
    }

    glUniformMatrix4fv(depthModelLoc, 1, GL_FALSE, glm::value_ptr(torchModel));
    torch.Draw(depthShader);
    for (int i = 0; i < courtyardTorchCount; ++i) {
        glm::mat4 courtyardTorch = model * courtyardTorchTransform(i);
        glUniformMatrix4fv(depthModelLoc, 1, GL_FALSE, glm::value_ptr(courtyardTorch));
        torch.Draw(depthShader);
    }

    glUniformMatrix4fv(depthModelLoc, 1, GL_FALSE, glm::value_ptr(dragonModel));
    
    if (dragonFireEnabled)
        dragonPoses[dragonFrame].Draw(depthShader);
    else
        dragon.Draw(depthShader);

    // Render the sky and the lit scene from the camera using both shadow maps
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, width, height);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDepthMask(GL_FALSE);

    skyShader.useShaderProgram();

    glm::mat4 inverseProjection = glm::inverse(projection);
    glm::mat4 inverseView = glm::inverse(view);

    glUniformMatrix4fv(
        glGetUniformLocation(skyShader.shaderProgram, "inverseProjection"),
        1, GL_FALSE, glm::value_ptr(inverseProjection)
    );

    glUniformMatrix4fv(
        glGetUniformLocation(skyShader.shaderProgram, "inverseView"),
        1, GL_FALSE, glm::value_ptr(inverseView)
    );

    glUniform1f(
        glGetUniformLocation(skyShader.shaderProgram, "time"),
        static_cast<float>(glfwGetTime())
    );

    glBindVertexArray(weatherVAO);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glBindVertexArray(0);

    glDepthMask(GL_TRUE);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);

    myBasicShader.useShaderProgram();

    glUniform1i(
        glGetUniformLocation(myBasicShader.shaderProgram, "fogEnabled"),
        fogEnabled ? GL_TRUE : GL_FALSE
    );

    glPolygonMode(GL_FRONT_AND_BACK, displayMode);
    glPointSize(3.0f);

    glUniform1i(
        flatShadingLoc,
        flatShading && displayMode == GL_FILL ? GL_TRUE : GL_FALSE
    );

    glUniformMatrix4fv(
        glGetUniformLocation(myBasicShader.shaderProgram, "lightSpaceMatrix"),
        1, GL_FALSE, glm::value_ptr(lightSpaceMatrix)
    );

    glActiveTexture(GL_TEXTURE5);
    glBindTexture(GL_TEXTURE_2D, depthTexture);
    glUniform1i(glGetUniformLocation(myBasicShader.shaderProgram, "shadowMap"), 5);

    glActiveTexture(GL_TEXTURE6);
    glBindTexture(GL_TEXTURE_CUBE_MAP, pointDepthCubemap);

    glUniform1i(
        glGetUniformLocation(myBasicShader.shaderProgram, "pointShadowMap"),
        6
    );

    glUniform1f(
        glGetUniformLocation(myBasicShader.shaderProgram, "pointFarPlane"),
        pointFarPlane
    );

    glUniform1f(
        glGetUniformLocation(myBasicShader.shaderProgram, "pointShadowBias"),
        0.025f * sceneScale
    );

    glUniform3fv(pointLightPosLoc, 1, glm::value_ptr(pointLightPos));
    glUniform3fv(pointLightColorLoc, 1, glm::value_ptr(pointLightColor));
    glUniform1f(pointLightIntensityLoc, pointLightEnabled ? pointLightIntensity : 0.0f);
    glm::vec3 courtyardLights[courtyardTorchCount];
    for (int i = 0; i < courtyardTorchCount; ++i) {
        courtyardLights[i] = glm::vec3(model * courtyardTorchTransform(i) * glm::vec4(flameLocal, 1.0f));
        courtyardLights[i] += glm::vec3(model * glm::vec4(0.0f, 0.0f, -0.5f, 0.0f));
    }
    glUniform3fv(glGetUniformLocation(myBasicShader.shaderProgram, "courtyardLightPos"),
                 courtyardTorchCount, glm::value_ptr(courtyardLights[0]));
    glUniform1f(glGetUniformLocation(myBasicShader.shaderProgram, "courtyardLightRange"),
                7.0f * sceneScale);
    glActiveTexture(GL_TEXTURE7);
    glBindTexture(GL_TEXTURE_2D, entranceStoneTexture);
    glUniform1i(glGetUniformLocation(myBasicShader.shaderProgram, "entranceStoneTexture"), 7);

    glUniform3fv(lightDirLoc, 1, glm::value_ptr(lightDir));
    glUniform3fv(lightColorLoc, 1, glm::value_ptr(lightColor));
    glUniform1f(lightIntensityLoc, lightIntensity);

    glUniformMatrix4fv(modelLoc, 1, GL_FALSE, glm::value_ptr(model));
    glUniformMatrix3fv(normalMatrixLoc, 1, GL_FALSE, glm::value_ptr(normalMatrix));
    GLint repairEntranceLoc = glGetUniformLocation(myBasicShader.shaderProgram, "repairEntranceStone");
    glUniform1i(repairEntranceLoc, GL_TRUE);
    grass.Draw(myBasicShader);
    glUniform1i(repairEntranceLoc, GL_FALSE);
    courtyardFloor.Draw(myBasicShader);
    entranceFrame.Draw(myBasicShader);
    entranceWalkway.Draw(myBasicShader);
    towerFloors.Draw(myBasicShader);
    towerRims.Draw(myBasicShader);
    for (int door = 0; door < 2; ++door) {
        glm::mat4 doorModel = model * doorLocalTransform(door, doorOpening);
        glm::mat3 doorNormal = glm::mat3(glm::inverseTranspose(view * doorModel));
        glUniformMatrix4fv(modelLoc, 1, GL_FALSE, glm::value_ptr(doorModel));
        glUniformMatrix3fv(normalMatrixLoc, 1, GL_FALSE, glm::value_ptr(doorNormal));
        castleDoorLeaf.Draw(myBasicShader);
    }

    glm::mat3 torchNormalMatrix = glm::mat3(glm::inverseTranspose(view * torchModel));
    glUniformMatrix4fv(modelLoc, 1, GL_FALSE, glm::value_ptr(torchModel));
    glUniformMatrix3fv(normalMatrixLoc, 1, GL_FALSE, glm::value_ptr(torchNormalMatrix));
    torch.Draw(myBasicShader);
    for (int i = 0; i < courtyardTorchCount; ++i) {
        glm::mat4 courtyardTorch = model * courtyardTorchTransform(i);
        glm::mat3 courtyardNormal = glm::mat3(glm::inverseTranspose(view * courtyardTorch));
        glUniformMatrix4fv(modelLoc, 1, GL_FALSE, glm::value_ptr(courtyardTorch));
        glUniformMatrix3fv(normalMatrixLoc, 1, GL_FALSE, glm::value_ptr(courtyardNormal));
        torch.Draw(myBasicShader);
    }

    glm::mat3 dragonNormalMatrix = glm::mat3(glm::inverseTranspose(view * dragonModel));
    glUniformMatrix4fv(modelLoc, 1, GL_FALSE, glm::value_ptr(dragonModel));
    glUniformMatrix3fv(normalMatrixLoc, 1, GL_FALSE, glm::value_ptr(dragonNormalMatrix));
    
    if (dragonFireEnabled)
        dragonPoses[dragonFrame].Draw(myBasicShader);
    else
        dragon.Draw(myBasicShader);

    if (dragonFireEnabled) {
        fireShader.useShaderProgram();

        // Match the fire transform to the selected head pose
        float headDegrees = (dragonFrame - 4) * 3.0f;
        glm::vec3 headPivot(0.98f, 2.10f, 3.46f);

        glm::mat4 fireModel = glm::translate(dragonModel, headPivot);
        fireModel = glm::rotate(
            fireModel, glm::radians(headDegrees), glm::vec3(0.0f, 1.0f, 0.0f)
        );
        fireModel = glm::translate(fireModel, -headPivot);

        glUniformMatrix4fv(
            glGetUniformLocation(fireShader.shaderProgram, "dragonModel"),
            1, GL_FALSE, glm::value_ptr(fireModel)
        );

        glUniformMatrix4fv(
            glGetUniformLocation(fireShader.shaderProgram, "view"),
            1, GL_FALSE, glm::value_ptr(view)
        );

        glUniformMatrix4fv(
            glGetUniformLocation(fireShader.shaderProgram, "projection"),
            1, GL_FALSE, glm::value_ptr(projection)
        );

        float fireTime = static_cast<float>(glfwGetTime() - dragonFireStartTime);

        glUniform1f(
            glGetUniformLocation(fireShader.shaderProgram, "time"),
            fireTime
        );

        glUniform3fv(
            glGetUniformLocation(fireShader.shaderProgram, "wind"),
            1, glm::value_ptr(wind)
        );

        glUniform1f(
            glGetUniformLocation(fireShader.shaderProgram, "viewportHeight"),
            static_cast<float>(height)
        );

        glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
        glEnable(GL_PROGRAM_POINT_SIZE);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE);
        glDepthMask(GL_FALSE);

        glBindVertexArray(fireVAO);
        glDrawArrays(GL_POINTS, 0, 40);
        glBindVertexArray(0);

        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
        glDisable(GL_PROGRAM_POINT_SIZE);
    }

    if (rainEnabled) {
        rainShader.useShaderProgram();

        glm::vec3 cameraPosition = glm::vec3(glm::inverse(view)[3]);

        glUniformMatrix4fv(
            glGetUniformLocation(rainShader.shaderProgram, "view"),
            1, GL_FALSE, glm::value_ptr(view)
        );

        glUniformMatrix4fv(
            glGetUniformLocation(rainShader.shaderProgram, "projection"),
            1, GL_FALSE, glm::value_ptr(projection)
        );

        glUniform3fv(
            glGetUniformLocation(rainShader.shaderProgram, "cameraPosition"),
            1, glm::value_ptr(cameraPosition)
        );

        glUniform1f(
            glGetUniformLocation(rainShader.shaderProgram, "time"),
            static_cast<float>(glfwGetTime())
        );

        glUniform3fv(
            glGetUniformLocation(rainShader.shaderProgram, "wind"),
            1, glm::value_ptr(wind)
        );

        glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glDepthMask(GL_FALSE);

        glBindVertexArray(weatherVAO);
        glDrawArrays(GL_LINES, 0, 3000);
        glBindVertexArray(0);

        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
    }

    glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
}

void cleanup() {
    glDeleteTextures(1, &depthTexture);
    glDeleteFramebuffers(1, &shadowFBO);
    glDeleteVertexArrays(1, &fireVAO);
    glDeleteTextures(1, &pointDepthCubemap);
    glDeleteTextures(1, &entranceStoneTexture);
    glDeleteFramebuffers(1, &pointShadowFBO);
    glDeleteVertexArrays(1, &weatherVAO);
    myWindow.Delete();
}

int main(int argc, const char* argv[]) {
    try {
        initOpenGLWindow();
    }
    catch (const std::exception& e) {
        std::cerr << e.what() << std::endl;
        return EXIT_FAILURE;
    }

    initOpenGLState();
    initModels();
    // The dragon collider uses its original mesh, not the animated head poses
    if (!loadCollisionModel("models/castle/Castle.obj", "models/castle/", glm::mat4(1.0f)) ||
        !loadCollisionModel("models/city/CourtyardFloor.obj", "models/city/", glm::mat4(1.0f)) ||
        !loadCollisionModel("models/city/EntranceFrame.obj", "models/city/", glm::mat4(1.0f)) ||
        !loadCollisionModel("models/city/EntranceWalkway.obj", "models/city/", glm::mat4(1.0f)) ||
        !loadCollisionModel("models/city/TowerFloors.obj", "models/city/", glm::mat4(1.0f)) ||
        !loadCollisionModel("models/castle/TowerRims.obj", "models/castle/", glm::mat4(1.0f)) ||
        !loadCollisionModel("models/torch/Torch.obj", "models/torch/", torchLocalTransform()) ||
        !loadCollisionModel("models/dragon/Dragon.obj", "models/dragon/", dragonLocalTransform())) {
        myWindow.Delete();
        return EXIT_FAILURE;
    }
    for (int i = 0; i < courtyardTorchCount; ++i) {
        if (!loadCollisionModel("models/torch/Torch.obj", "models/torch/", courtyardTorchTransform(i))) {
            myWindow.Delete();
            return EXIT_FAILURE;
        }
    }
    initShaders();
    initDragonFire();
    glGenVertexArrays(1, &weatherVAO);
    initUniforms();
    if (!initEntranceStoneTexture()) {
        cleanup();
        return EXIT_FAILURE;
    }
    if (!initShadowMap()) {
        cleanup();
        return EXIT_FAILURE;
    }

    if (!initPointShadowMap()) {
        cleanup();
        return EXIT_FAILURE;
    }

    setWindowCallbacks();

    glCheckError();

    while (!glfwWindowShouldClose(myWindow.getWindow())) {
        updateDoors();
        if (isCinematicPlaying)
            updateCinematic();

        processMovement();
        renderScene();

        glfwPollEvents();
        glfwSwapBuffers(myWindow.getWindow());

        glCheckError();
    }

    cleanup();
    return EXIT_SUCCESS;
}