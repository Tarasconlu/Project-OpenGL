#ifndef DustSystem_hpp
#define DustSystem_hpp

#if defined(__APPLE__)
    #define GLFW_INCLUDE_GLCOREARB
    #include <OpenGL/gl3.h>
#else
    #define GLEW_STATIC
    #include <GL/glew.h>
#endif

#include "Shader.hpp"

#include <glm/glm.hpp>
#include <cstddef>
#include <vector>

namespace gps {

    // GPU-packed vertex layout uploaded each frame for one dust mote
    struct DustVertex {
        glm::vec3 position;
        float size;
        float alpha;
    };

    // CPU simulation state for an individual floating dust particle
    struct DustParticle {
        glm::vec3 basePos;
        glm::vec3 velocity;
        float phase;
        float freq;
        float amp;
        float size;
        float baseAlpha;
    };

    class DustSystem {
    public:
        explicit DustSystem(std::size_t count = 420);
        ~DustSystem();

        // Advance slow air currents, boundary wrapping, and shimmer
        void update(float deltaTime, float elapsedTime);

        // Render particles as soft additive point sprites inside the spotlight cone
        void Draw(gps::Shader& shader) const;

    private:
        std::vector<DustParticle> particles;
        std::vector<DustVertex> gpuVertices;

        GLuint vao = 0;
        GLuint vbo = 0;

        static constexpr float minY = 0.05f;
        static constexpr float maxY = 2.22f;
        static constexpr float lampY = 2.35f;
        static constexpr float coneTan = 0.62f; // Slightly wider than 30 deg so specks drift across the cone boundary
    };
}

#endif /* DustSystem_hpp */
