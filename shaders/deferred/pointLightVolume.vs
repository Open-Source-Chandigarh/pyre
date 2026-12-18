#version 430 core

layout (location = 0) in vec3 aPos;
layout (location = 4) in mat4 aInstanceMatrix;

#include "../includes/globalUbos.glsl"

// flat prevents the gpu from trying to interpolate the int
flat out int vLightIndex;

uniform bool isInstanced;

void main()
{
    vLightIndex = gl_InstanceID;
    vec3 worldPos = vec3(aInstanceMatrix * vec4(aPos, 1.0));
    gl_Position = proj * view * vec4(worldPos, 1.0);
}