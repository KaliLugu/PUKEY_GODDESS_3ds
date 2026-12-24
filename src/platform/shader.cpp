#include "shader.hpp"
#include "color_shader.h"

Shader& Shader::get() {
    static Shader shader; // lives until the program ends
    return shader;
}

Shader::Shader() {
    DVLB_s* code = DVLB_ParseFile(reinterpret_cast<u32*>(const_cast<unsigned char*>(color_shbin)), color_shbin_len);
    shaderProgramInit(&program_);
    shaderProgramSetVsh(&program_, &code->DVLE[0]);
    transform_ = shaderInstanceGetUniformLocation(program_.vertexShader, "transform");
}

void Shader::use(const ColorVertex* vertices, const C3D_Mtx& matrix) const {
    C3D_BindProgram(const_cast<shaderProgram_s*>(&program_));
    C3D_AttrInfo* attributes = C3D_GetAttrInfo();
    AttrInfo_Init(attributes);
    AttrInfo_AddLoader(attributes, 0, GPU_FLOAT, 3);
    AttrInfo_AddLoader(attributes, 1, GPU_FLOAT, 2);
    AttrInfo_AddLoader(attributes, 2, GPU_UNSIGNED_BYTE, 4);
    C3D_BufInfo* buffers = C3D_GetBufInfo();
    BufInfo_Init(buffers);
    BufInfo_Add(buffers, vertices, sizeof(ColorVertex), 3, 0x210);
    C3D_CullFace(GPU_CULL_NONE);
    C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, transform_, &matrix);
    for (int i = 0; i < 6; ++i) C3D_TexEnvInit(C3D_GetTexEnv(i));
}
