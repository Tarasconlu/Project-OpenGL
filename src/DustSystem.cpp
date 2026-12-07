#include "DustSystem.hpp"

#include <algorithm>
#include <cmath>
#include <random>

namespace gps {

    DustSystem::DustSystem(std::size_t count) {
        particles.reserve(count);
        gpuVertices.resize(count);

        std::mt19937 rng(std::random_device{}());
        std::uniform_real_distribution<float> unitDist(0.0f, 1.0f);
        std::uniform_real_distribution<float> angleDist(0.0f, 6.2831853f);
        std::uniform_real_distribution<float> yDist(minY, maxY);
        std::uniform_real_distribution<float> driftXZ(-0.016f, 0.016f);
        std::uniform_real_distribution<float> driftY(-0.008f, 0.012f); // Mixed slow updrafts and settling, not snowfall
        std::uniform_real_distribution<float> freqDist(0.22f, 0.85f);
        std::uniform_real_distribution<float> ampDist(0.015f, 0.055f);

        // Create a few loose atmospheric pockets inside the spotlight cone (mostly near the table/cube view)
        std::vector<glm::vec3> pockets;
        for (int k = 0; k < 6; ++k) {
            float py = (k < 4) ? (0.12f + unitDist(rng) * 0.93f) : (1.10f + unitDist(rng) * 0.85f);
            float coneR = (lampY - py) * coneTan * 0.72f;
            float pr = coneR * std::sqrt(unitDist(rng));
            float pa = angleDist(rng);
            pockets.emplace_back(pr * std::cos(pa), py, pr * std::sin(pa));
        }

        for (std::size_t i = 0; i < count; ++i) {
            glm::vec3 pos;
            if (unitDist(rng) < 0.45f) {
                // Cluster loosely around one of the air pockets
                const glm::vec3& center = pockets[i % pockets.size()];
                float offsetR = 0.08f + 0.32f * std::pow(unitDist(rng), 1.4f);
                float phi = angleDist(rng);
                float dy = (unitDist(rng) - 0.5f) * 0.45f;
                pos = glm::vec3(center.x + offsetR * std::cos(phi),
                                std::clamp(center.y + dy, minY, maxY),
                                center.z + offsetR * std::sin(phi));
            } else {
                // Bias height toward the table/cube viewing zone (0.06..1.15m) while still populating up to the bulb
                float uY = unitDist(rng);
                float y = (uY < 0.70f)
                              ? (minY + (uY / 0.70f) * 1.10f)
                              : (1.15f + ((uY - 0.70f) / 0.30f) * (maxY - 1.15f));
                float coneR = (lampY - y) * coneTan;
                float r = coneR * std::pow(unitDist(rng), 0.70f);
                float theta = angleDist(rng);
                pos = glm::vec3(r * std::cos(theta), y, r * std::sin(theta));
            }

            // Size & brightness disparity: mostly tiny pinpoint motes, occasional faint out-of-focus specks
            bool isLargerMote = (unitDist(rng) < 0.18f);
            float size = isLargerMote
                             ? (0.0052f + unitDist(rng) * 0.0020f)
                             : (0.0030f + unitDist(rng) * 0.0018f);
            float alpha = isLargerMote
                              ? (0.14f + unitDist(rng) * 0.10f)
                              : (0.24f + unitDist(rng) * 0.26f);

            DustParticle p;
            p.basePos = pos;
            p.velocity = glm::vec3(driftXZ(rng), driftY(rng), driftXZ(rng));
            p.phase = angleDist(rng);
            p.freq = freqDist(rng);
            p.amp = ampDist(rng);
            p.size = size;
            p.baseAlpha = alpha;
            particles.push_back(p);
        }

        // Allocate dynamic GPU buffer for streaming particle positions every frame
        glGenVertexArrays(1, &vao);
        glGenBuffers(1, &vbo);

        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBufferData(GL_ARRAY_BUFFER,
                     static_cast<GLsizeiptr>(gpuVertices.size() * sizeof(DustVertex)),
                     nullptr,
                     GL_DYNAMIC_DRAW);

        // Location 0: world-space position (vec3)
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(DustVertex),
                              reinterpret_cast<void*>(offsetof(DustVertex, position)));
        // Location 1: perspective size scale (float)
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 1, GL_FLOAT, GL_FALSE, sizeof(DustVertex),
                              reinterpret_cast<void*>(offsetof(DustVertex, size)));
        // Location 2: modulated alpha (float)
        glEnableVertexAttribArray(2);
        glVertexAttribPointer(2, 1, GL_FLOAT, GL_FALSE, sizeof(DustVertex),
                              reinterpret_cast<void*>(offsetof(DustVertex, alpha)));

        glBindVertexArray(0);
    }

    DustSystem::~DustSystem() {
        if (vbo != 0) glDeleteBuffers(1, &vbo);
        if (vao != 0) glDeleteVertexArrays(1, &vao);
    }

    void DustSystem::update(float deltaTime, float elapsedTime) {
        const float heightSpan = maxY - minY;

        for (std::size_t i = 0; i < particles.size(); ++i) {
            DustParticle& p = particles[i];
            p.basePos += p.velocity * deltaTime;

            // Wrap seamlessly inside the conical volume beneath the overhead lamp
            if (p.basePos.y < minY) p.basePos.y += heightSpan;
            if (p.basePos.y > maxY) p.basePos.y -= heightSpan;

            float coneR = std::max((lampY - p.basePos.y) * coneTan, 0.25f);
            if (p.basePos.x < -coneR) p.basePos.x += 2.0f * coneR;
            if (p.basePos.x >  coneR) p.basePos.x -= 2.0f * coneR;
            if (p.basePos.z < -coneR) p.basePos.z += 2.0f * coneR;
            if (p.basePos.z >  coneR) p.basePos.z -= 2.0f * coneR;

            // Multi-frequency organic turbulence so motes wander erratically instead of falling like snow
            float t = elapsedTime * p.freq + p.phase;
            glm::vec3 livePos = p.basePos;
            livePos.x += (std::sin(t) + 0.45f * std::cos(t * 2.3f + 1.1f)) * p.amp;
            livePos.y += (std::cos(t * 0.8f + 0.7f) + 0.40f * std::sin(t * 1.9f)) * (p.amp * 0.55f);
            livePos.z += (std::cos(t * 1.1f) + 0.45f * std::sin(t * 2.1f + 2.3f)) * p.amp;

            // Fade smoothly near vertical and radial bounds so wrapping is invisible
            float yNorm = (livePos.y - minY) / heightSpan;
            float yFade = std::clamp(std::min(yNorm, 1.0f - yNorm) * 5.0f, 0.0f, 1.0f);
            float liveConeR = std::max((lampY - livePos.y) * coneTan, 0.25f);
            float radialDist = std::sqrt(livePos.x * livePos.x + livePos.z * livePos.z);
            float rFade = std::clamp((liveConeR - radialDist) / 0.22f, 0.0f, 1.0f);

            // Smooth tumbling glint: motes vary asynchronously without vanishing completely
            float wave = 0.5f + 0.5f * std::sin(elapsedTime * (0.65f + p.freq * 0.9f) + p.phase * 3.1f);
            float glint = 0.35f + 0.65f * (wave * wave);

            gpuVertices[i].position = livePos;
            gpuVertices[i].size = p.size;
            gpuVertices[i].alpha = p.baseAlpha * yFade * rFade * glint;
        }

        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBufferSubData(GL_ARRAY_BUFFER,
                        0,
                        static_cast<GLsizeiptr>(gpuVertices.size() * sizeof(DustVertex)),
                        gpuVertices.data());
        glBindBuffer(GL_ARRAY_BUFFER, 0);
    }

    void DustSystem::Draw(gps::Shader& shader) const {
        shader.useShaderProgram();

        glEnable(GL_PROGRAM_POINT_SIZE);
        glEnable(GL_BLEND);
        // Additive blending lets dust motes glow in light beams without darkening objects behind them
        glBlendFunc(GL_SRC_ALPHA, GL_ONE);
        // Read scene depth so dust behind the cube or lamp shade is hidden, without blocking other dust
        glDepthMask(GL_FALSE);

        glBindVertexArray(vao);
        glDrawArrays(GL_POINTS, 0, static_cast<GLsizei>(gpuVertices.size()));
        glBindVertexArray(0);

        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
        glDisable(GL_PROGRAM_POINT_SIZE);
    }
}
