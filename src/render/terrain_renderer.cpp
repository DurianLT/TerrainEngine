#include "terrain_renderer.h"
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

static const char* kVS = R"(
#version 450 core
layout(location=0) in vec3 aPos;
layout(location=1) in vec3 aNrm;

uniform mat4 uMVP;
uniform mat4 uModel;
uniform mat3 uNormalMat;

out VS_OUT {
    vec3 N;
    vec3 WPos;
} vs_out;

void main() {
    vec4 wpos = uModel * vec4(aPos, 1.0);
    vs_out.WPos = wpos.xyz;
    vs_out.N = normalize(uNormalMat * aNrm);
    gl_Position = uMVP * vec4(aPos, 1.0);
}
)";

static const char* kFS = R"(
#version 450 core
in VS_OUT {
    vec3 N;
    vec3 WPos;
} fs_in;

out vec4 FragColor;

uniform float uMinY;
uniform float uMaxY;

vec3 heightTint(float t) {
    t = clamp(t, 0.0, 1.0);
    vec3 a = vec3(0.07, 0.20, 0.10);
    vec3 b = vec3(0.10, 0.35, 0.16);
    vec3 c = vec3(0.45, 0.33, 0.20);
    vec3 d = vec3(0.65, 0.65, 0.65);
    vec3 e = vec3(0.95, 0.95, 0.98);
    if (t < 0.25) return mix(a, b, t/0.25);
    if (t < 0.50) return mix(b, c, (t-0.25)/0.25);
    if (t < 0.75) return mix(c, d, (t-0.50)/0.25);
    return mix(d, e, (t-0.75)/0.25);
}

void main() {
    vec3 N = normalize(fs_in.N);
    vec3 L = normalize(vec3(0.4, 1.0, 0.6));
    float ndl = clamp(dot(N, L), 0.0, 1.0);

    float t = (fs_in.WPos.y - uMinY) / max(1e-5, (uMaxY - uMinY));
    vec3 base = heightTint(t);

    // slope darkening
    float steep = pow(clamp(1.0 - clamp(N.y, 0.0, 1.0), 0.0, 1.0), 1.2);
    base *= mix(1.0, 0.60, steep);

    vec3 col = base * (0.35 + 0.65 * ndl);
    FragColor = vec4(col, 1.0);
}
)";

bool TerrainRenderer::init(std::string* err) {
    if (!prog.buildFromSource(kVS, kFS, err)) return false;

    locMVP = prog.uniform("uMVP");
    locModel = prog.uniform("uModel");
    locNormalMat = prog.uniform("uNormalMat");
    locMinY = prog.uniform("uMinY");
    locMaxY = prog.uniform("uMaxY");
    return true;
}

void TerrainRenderer::shutdown() {
    prog.destroy();
}

void TerrainRenderer::drawMesh(
    const MeshGPU& gpu,
    const glm::mat4& MVP,
    const glm::mat4& M,
    float minY,
    float maxY
) const {
    if (!prog.prog) return;

    glm::mat3 N = glm::transpose(glm::inverse(glm::mat3(M)));

    prog.use();
    glUniformMatrix4fv(locMVP, 1, GL_FALSE, glm::value_ptr(MVP));
    glUniformMatrix4fv(locModel, 1, GL_FALSE, glm::value_ptr(M));
    glUniformMatrix3fv(locNormalMat, 1, GL_FALSE, glm::value_ptr(N));
    glUniform1f(locMinY, minY);
    glUniform1f(locMaxY, maxY);

    gpu.draw();
    glUseProgram(0);
}
