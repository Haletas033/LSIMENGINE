
#version 450

layout(set = 0, binding = 0) uniform CameraUBO {
        mat4 view;
        mat4 proj;
        mat4 invView;
        mat4 invProj;
        vec3 cameraPos;
} ubo;

layout(push_constant) uniform PushConstants {
        mat4 model_;
} pc;

layout(location = 0) in vec3 inPosition;
layout(location = 1) in vec3 inNormal;
layout(location = 2) in vec4 inTangent;
layout(location = 3) in vec2 inUV;

layout(location = 0) out vec3 fragNormal;
layout(location = 1) out vec2 fragUV;
layout(location = 2) out vec4 fragTangent;

void main() {
        vec4 worldPosition = pc.model_ * vec4(inPosition, 1.0);

        gl_Position = ubo.proj * ubo.view * worldPosition;

        mat3 modelMatrix = mat3(pc.model_);
        mat3 normalMatrix = transpose(inverse(modelMatrix));

        vec3 N = normalize(normalMatrix * inNormal);
        vec3 T = normalize(modelMatrix * inTangent.xyz);

        // Keep tangent orthogonal to normal
        T = normalize(T - N * dot(N, T));

        // Account for mirrored model transforms
        float handedness = inTangent.w *
        sign(determinant(modelMatrix));

        fragNormal = N;
        fragTangent = vec4(T, handedness);
        fragUV = inUV;
}
