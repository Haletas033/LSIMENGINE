#version 450

layout(set = 0, binding = 0) uniform CameraUBO {
        mat4 view;
        mat4 proj;
        mat4 invView;
        mat4 invProj;
        vec3 cameraPos;
} ubo;

layout(push_constant) uniform PushConstants {
        mat4 model;
} pc;

layout(location = 0) in vec3 inPosition;
layout(location = 1) in vec3 inNormal;
layout(location = 2) in vec4 inTangent;
layout(location = 3) in vec2 inUV;

layout(location = 0) out vec3 fragNormal;
layout(location = 1) out vec2 fragUV;

void main() {
        vec4 worldPosition = pc.model * vec4(inPosition, 1.0);

        gl_Position = ubo.proj * ubo.view * worldPosition;

        mat3 normalMatrix = transpose(inverse(mat3(pc.model)));
        fragNormal = normalize(normalMatrix * inNormal);
        fragUV = inUV;
}