#version 450
#extension GL_EXT_nonuniform_qualifier : enable

layout(set = 1, binding = 0) uniform sampler2D textures[];

layout(push_constant) uniform PushConstants {
        mat4 model;
        uint albedoIndex;
        uint normalIndex;
        uint specularIndex;
        uint useAlbedo;
        uint useNormal;
        uint useSpecular;
        vec4 albedoColor;
        float roughness;
        float metallic;
} pc;

layout(location = 0) in vec3 fragNormal;
layout(location = 1) in vec2 fragUV;

layout(location = 0) out vec4 outAlbedo;
layout(location = 1) out vec4 outNormal;
layout(location = 2) out vec4 outEmissive;

void main() {
        vec3 albedo = pc.useAlbedo == 1
        ? texture(textures[nonuniformEXT(pc.albedoIndex)], fragUV).rgb
        : pc.albedoColor.rgb;

        vec3 normal = normalize(fragNormal);
        if (pc.useNormal == 1) {
                // normal map unpacking goes here later
        }

        float roughness = pc.useSpecular == 1
        ? texture(textures[nonuniformEXT(pc.specularIndex)], fragUV).r
        : pc.roughness;

        outAlbedo = vec4(1.0, 1.0, 1.0, 0.0);
        outNormal = vec4(normal * 0.5 + 0.5, 0.5);
        outEmissive = vec4(0.0, 0.0, 0.0, 1.0);
}