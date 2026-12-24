#pragma once
#include <citro3d.h>

struct ColorVertex { float x, y, z, u, v; u8 color[4]; };

// The only custom shader: position, texture and color. Shared by the bar and the drunk effect.
class Shader {
public:
    static Shader& get();
    void use(const ColorVertex* vertices, const C3D_Mtx& matrix) const;

private:
    Shader();
    shaderProgram_s program_{};
    int transform_ = 0;
};
