#pragma once
#include <glad/glad.h>

class ShaderStorageBuffer
{
  public:
    ShaderStorageBuffer(size_t size, unsigned int bindingPoint);
    ~ShaderStorageBuffer();

    ShaderStorageBuffer(const ShaderStorageBuffer &) = delete;
    ShaderStorageBuffer &operator=(const ShaderStorageBuffer &) = delete;

    void UploadData(const void *data, size_t size, size_t offset = 0);
    void Bind();
    void Unbind();

  private:
    GLuint ssboID = 0;
    size_t bufferSize = 0;
};