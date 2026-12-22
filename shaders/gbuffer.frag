#version 450
#extension GL_EXT_nonuniform_qualifier : enable

layout(set = 1, binding = 0) uniform sampler2D textures[];

layout(push_constant) uniform PushConstants {
        mat4 model_;
        uint albedoTex;
        uint normalTex;
        uint specularTex;
        uint useAlbedo;
        uint useNormal;
        uint useSpecular;
        vec4 albedoColor;       //@Color
        float roughness;        //@Slider(0.0, 1.0)
        float metallic;         //@Slider(0.0, 1.0)
} pc;

layout(location = 0) in vec3 fragNormal;
layout(location = 1) in vec2 fragUV;
layout(location = 2) in vec4 fragTangent;

layout(location = 0) out vec4 outAlbedo;
layout(location = 1) out vec4 outNormal;
layout(location = 2) out vec4 outEmissive;    

void main() {
        vec3 albedo = pc.useAlbedo == 1 ? texture(textures[pc.albedoTex], fragUV).rgb : pc.albedoColor.rgb;

        vec3 normal = normalize(fragNormal);
        if (pc.useNormal == 1) {
                vec3 tangentNormal =
                texture(textures[nonuniformEXT(pc.normalTex)], fragUV).rgb
                * 2.0 - 1.0;

                vec3 T = normalize(fragTangent.xyz);
                vec3 B = cross(normal, T) * fragTangent.w;

                mat3 TBN = mat3(T, B, normal);

                normal = normalize(TBN * tangentNormal);
        }

        float roughness = pc.useSpecular == 1
        ? texture(textures[nonuniformEXT(pc.specularTex)], fragUV).r
        : pc.roughness;

        outAlbedo = vec4(albedo, pc.metallic);
        outNormal = vec4(normal * 0.5 + 0.5, roughness);
        outEmissive = vec4(0.0, 0.0, 0.0, 1.0);
}