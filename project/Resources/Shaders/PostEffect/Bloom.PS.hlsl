#include "FullScreen.hlsli"

Texture2D<float4> gMask : register(t0);
SamplerState gSampler : register(s0);

cbuffer BloomParam : register(b0)
{
    float4 gColor;
}

float4 main(VertexShaderOutput input) : SV_TARGET0
{
    uint width, height;
    gMask.GetDimensions(width, height);
    float2 texelSize = 1.0f / float2(width, height);
    static const float offsets[5] = {-7.0f, -3.0f, 0.0f, 3.0f, 7.0f};
    static const float weights[5] = {0.07f, 0.24f, 0.38f, 0.24f, 0.07f};
    float glow = 0.0f;
    [unroll]
    for (int y = 0; y < 5; ++y)
    {
        [unroll]
        for (int x = 0; x < 5; ++x)
        {
            float2 uv = input.texcoord + float2(offsets[x], offsets[y]) * texelSize;
            glow += gMask.Sample(gSampler, uv).r * weights[x] * weights[y];
        }
    }

    return float4(gColor.rgb * (glow * gColor.a), 0.0f);
}
