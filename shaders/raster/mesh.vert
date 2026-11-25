#version 450

layout(location = 0) in vec2 inPosition;
layout(location = 1) in vec3 inColor;
layout(location = 2) in vec2 inUV;

layout(location = 0) out vec3 outColor;
layout(location = 1) out vec2 outUV;

layout(push_constant) uniform MeshPushConstants
{
    mat4 model;
    mat4 viewProjection;
} pushConstants;

void main()
{
    vec4 position =
    vec4(
        inPosition,
         0.0,
         1.0
    );

    gl_Position =
    pushConstants.viewProjection *
    pushConstants.model *
    position;

    outColor = inColor;
    outUV = inUV;
}
