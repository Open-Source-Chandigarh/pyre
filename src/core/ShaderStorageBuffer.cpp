#include "core/ShaderStorageBuffer.h"

ShaderStorageBuffer::ShaderStorageBuffer(size_t size, unsigned int bindingPoint) : bufferSize(size)
{
    glGenBuffers(1, &ssboID);
    glBindBuffer(GL_SHADER_STORAGE_BUFFER, ssboID);

    // allocate memory on gpu 
    glBufferData(GL_SHADER_STORAGE_BUFFER, size, nullptr, GL_DYNAMIC_DRAW);

    // bind the buffer to the specific binding point index
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, bindingPoint, ssboID);

    glBindBuffer(GL_SHADER_STORAGE_BUFFER, 0);
}

ShaderStorageBuffer::~ShaderStorageBuffer()
{
    if (ssboID)
    {
        glDeleteBuffers(1, &ssboID);
    }
}

void ShaderStorageBuffer::UploadData(const void *data, size_t size, size_t offset)
{
    glBindBuffer(GL_SHADER_STORAGE_BUFFER, ssboID);
    glBufferSubData(GL_SHADER_STORAGE_BUFFER, offset, size, data);
    glBindBuffer(GL_SHADER_STORAGE_BUFFER, 0);
}

void ShaderStorageBuffer::Bind()
{
    glBindBuffer(GL_SHADER_STORAGE_BUFFER, ssboID);
}

void ShaderStorageBuffer::Unbind()
{
    glBindBuffer(GL_SHADER_STORAGE_BUFFER, 0);
}