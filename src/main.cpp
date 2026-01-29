#include <cstdio>
#include <string>
#include <memory>
#include <algorithm>

#include <glad/glad.h>
#include <GLFW/glfw3.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include "terrain/field/multilayer_field.h"
#include "terrain/field/tunnel_field.h"

#include "terrain/grid/grid_sampler.h"
#include "terrain/grid/grid_log.h"

#include "terrain/meshing/surface_nets_mesher.h"
#include "terrain/meshing/meshing_log.h"

#include "render/terrain_renderer.h"
#include "render/mesh_gpu.h"


// ------------------------ minimal camera ------------------------
struct SimpleCam {
    glm::vec3 pos{ -10.f, 8.f, -10.f };
    float yaw = -135.f;
    float pitch = -20.f;

    glm::mat4 view() const {
        float cy = cosf(glm::radians(yaw)), sy = sinf(glm::radians(yaw));
        float cp = cosf(glm::radians(pitch)), sp = sinf(glm::radians(pitch));
        glm::vec3 fwd = glm::normalize(glm::vec3(cy * cp, sp, sy * cp));
        return glm::lookAt(pos, pos + fwd, glm::vec3(0, 1, 0));
    }
    glm::mat4 proj(float aspect) const {
        return glm::perspective(glm::radians(60.0f), aspect, 0.05f, 500.0f);
    }
    glm::vec3 forward() const {
        float cy = cosf(glm::radians(yaw)), sy = sinf(glm::radians(yaw));
        float cp = cosf(glm::radians(pitch)), sp = sinf(glm::radians(pitch));
        return glm::normalize(glm::vec3(cy * cp, sp, sy * cp));
    }
    glm::vec3 right() const {
        return glm::normalize(glm::cross(forward(), glm::vec3(0, 1, 0)));
    }
};

static bool gRMB = false;
static double gLastMX = 0, gLastMY = 0;

static void cursorPosCB(GLFWwindow* w, double x, double y) {
    if (!gRMB) { gLastMX = x; gLastMY = y; return; }
    double dx = x - gLastMX;
    double dy = y - gLastMY;
    gLastMX = x; gLastMY = y;

    auto* cam = reinterpret_cast<SimpleCam*>(glfwGetWindowUserPointer(w));
    cam->yaw += float(dx) * 0.15f;
    cam->pitch -= float(dy) * 0.15f;
    cam->pitch = std::clamp(cam->pitch, -89.0f, 89.0f);
}

static void mouseBtnCB(GLFWwindow* w, int button, int action, int mods) {
    (void)mods;
    if (button == GLFW_MOUSE_BUTTON_RIGHT) {
        gRMB = (action == GLFW_PRESS);
        glfwSetInputMode(w, GLFW_CURSOR, gRMB ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL);
        glfwGetCursorPos(w, &gLastMX, &gLastMY);
    }
}

// ------------------------ pipeline state ------------------------
enum class FieldMode { MultiLayer = 1, Tunnel = 2 };

static std::unique_ptr<IDensityField> makeField(FieldMode mode) {
    if (mode == FieldMode::MultiLayer) {
        MultiLayerField::Params p;
        p.baseHeight = 16.0f;
        p.mountainAmp = 12.0f;
        p.terraces = 0.35f;
        p.enableCaves = true;
        p.cavesAmp = 0.70f;
        p.isoBias = 0.0f;
        return std::make_unique<MultiLayerField>(p);
    }
    else {
        TunnelField::Params p;
        p.groundY = 0.0f;
        p.tunnelY = 6.0f;
        p.tunnelRadius = 1.8f;
        p.tunnelHalfLen = 55.0f;
        p.enableTunnelX = true;
        p.enableTunnelZ = false; // 需要十字隧道就开
        p.isoBias = 0.0f;
        return std::make_unique<TunnelField>(p);
    }
}

static bool buildPipeline(
    FieldMode mode,
    ScalarGrid3D& outGrid,
    IsoMesh& outMesh,
    MeshGPU& outGPU,
    float& outMinY,
    float& outMaxY
) {
    GridLogger slog;
    MeshingLogger mlog;
    std::string err;

    auto field = makeField(mode);

    // GridSpec：你后续做 chunk 时，这里会变成每个 chunk 的 spec
    GridSpec spec;
    spec.nx = 80;
    spec.ny = 48;
    spec.nz = 80;
    spec.cell = 0.6f;
    spec.origin = glm::vec3(-0.5f * spec.nx * spec.cell, 0.0f, -0.5f * spec.nz * spec.cell);

    // Sampling
    SampleOptions sopt;
    sopt.useCache = true; // 建议默认开启，复现实验/重复 meshing 很有用
    sopt.writeCache = true;
    sopt.cachePath = (mode == FieldMode::MultiLayer) ? "cache_S_multilayer.bin" : "cache_S_tunnel.bin";
    sopt.logEnabled = true;
    sopt.logFieldDescribe = true;
    sopt.logGridSamples = true;

    if (!sampleFieldToGrid3D(*field, spec, outGrid, sopt, &slog, &err)) {
        std::fprintf(stderr, "Sampling failed: %s\n", err.c_str());
        return false;
    }

    // Meshing
    SurfaceNetsOptions mopt;
    mopt.iso = 0.0f;
    mopt.logEnabled = true;
    mopt.logInput = true;
    mopt.logOutput = true;

    if (!SurfaceNetsMesher::build(outGrid, outMesh, mopt, &mlog, &err)) {
        std::fprintf(stderr, "Meshing failed: %s\n", err.c_str());
        return false;
    }

    // Compute mesh y range for shader
    MeshStats mst = computeMeshStats(outMesh);
    outMinY = mst.minY;
    outMaxY = mst.maxY;

    // Upload to GPU
    if (!outGPU.upload(outMesh, &err)) {
        std::fprintf(stderr, "GPU upload failed: %s\n", err.c_str());
        return false;
    }

    std::printf("[Pipeline] OK. Field=%s\n", field->describe().c_str());
    return true;
}

// ------------------------ main ------------------------
int main() {
    if (!glfwInit()) return -1;
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 5);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    int winW = 1280, winH = 720;
    GLFWwindow* w = glfwCreateWindow(winW, winH, "TerrainEngine (Field->Grid->Meshing->Render)", nullptr, nullptr);
    if (!w) { glfwTerminate(); return -1; }
    glfwMakeContextCurrent(w);
    glfwSwapInterval(1);

    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
        std::fprintf(stderr, "Failed to init GLAD\n");
        glfwDestroyWindow(w);
        glfwTerminate();
        return -1;
    }

    glEnable(GL_DEPTH_TEST);

    SimpleCam cam;
    glfwSetWindowUserPointer(w, &cam);
    glfwSetCursorPosCallback(w, cursorPosCB);
    glfwSetMouseButtonCallback(w, mouseBtnCB);

    TerrainRenderer renderer;
    std::string err;
    if (!renderer.init(&err)) {
        std::fprintf(stderr, "Renderer init failed: %s\n", err.c_str());
        glfwDestroyWindow(w);
        glfwTerminate();
        return -1;
    }

    ScalarGrid3D grid;
    IsoMesh mesh;
    MeshGPU gpu;
    float minY = 0.0f, maxY = 1.0f;

    FieldMode mode = FieldMode::MultiLayer;
    if (!buildPipeline(mode, grid, mesh, gpu, minY, maxY)) {
        // still run to let you see window; but mesh may be empty
    }

    double last = glfwGetTime();
    bool prev1 = false, prev2 = false;

    while (!glfwWindowShouldClose(w)) {
        glfwPollEvents();

        if (glfwGetKey(w, GLFW_KEY_ESCAPE) == GLFW_PRESS)
            glfwSetWindowShouldClose(w, GLFW_TRUE);

        // Switch field + rebuild
        bool k1 = glfwGetKey(w, GLFW_KEY_1) == GLFW_PRESS;
        bool k2 = glfwGetKey(w, GLFW_KEY_2) == GLFW_PRESS;
        if (k1 && !prev1) {
            mode = FieldMode::MultiLayer;
            gpu.destroy();
            buildPipeline(mode, grid, mesh, gpu, minY, maxY);
        }
        if (k2 && !prev2) {
            mode = FieldMode::Tunnel;
            gpu.destroy();
            buildPipeline(mode, grid, mesh, gpu, minY, maxY);
        }
        prev1 = k1; prev2 = k2;

        // Camera move
        double now = glfwGetTime();
        float dt = float(now - last);
        last = now;
        dt = std::clamp(dt, 0.0f, 0.033f);

        float spd = (glfwGetKey(w, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS) ? 18.0f : 9.0f;
        glm::vec3 f = cam.forward();
        glm::vec3 r = cam.right();
        glm::vec3 up(0, 1, 0);

        if (glfwGetKey(w, GLFW_KEY_W) == GLFW_PRESS) cam.pos += f * spd * dt;
        if (glfwGetKey(w, GLFW_KEY_S) == GLFW_PRESS) cam.pos -= f * spd * dt;
        if (glfwGetKey(w, GLFW_KEY_A) == GLFW_PRESS) cam.pos -= r * spd * dt;
        if (glfwGetKey(w, GLFW_KEY_D) == GLFW_PRESS) cam.pos += r * spd * dt;
        if (glfwGetKey(w, GLFW_KEY_Q) == GLFW_PRESS) cam.pos -= up * spd * dt;
        if (glfwGetKey(w, GLFW_KEY_E) == GLFW_PRESS) cam.pos += up * spd * dt;

        // Render
        glfwGetFramebufferSize(w, &winW, &winH);
        glViewport(0, 0, winW, winH);
        glClearColor(0.08f, 0.10f, 0.12f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        float aspect = (winW > 0 && winH > 0) ? float(winW) / float(winH) : (16.f / 9.f);
        glm::mat4 V = cam.view();
        glm::mat4 P = cam.proj(aspect);
        glm::mat4 M(1.0f);
        glm::mat4 MVP = P * V * M;

        renderer.drawMesh(gpu, MVP, M, minY, maxY);

        glfwSwapBuffers(w);
    }

    gpu.destroy();
    renderer.shutdown();

    glfwDestroyWindow(w);
    glfwTerminate();
    return 0;
}
