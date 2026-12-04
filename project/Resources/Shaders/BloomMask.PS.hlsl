#include "Object3d.hlsli"

cbuffer Material : register(b0)
{
    float4 color;
    float4x4 uvTransform;
}

Texture2D<float4> gTexture : register(t0);
SamplerState gSampler : register(s0);

float4 main(VertexShaderOutput input) : SV_TARGET0
{
    float2 uv = mul(float4(input.texcoord, 0.0f, 1.0f), uvTransform).xy;
    clip(gTexture.Sample(gSampler, uv).a - 0.5f);
    return 1.0f;
}
