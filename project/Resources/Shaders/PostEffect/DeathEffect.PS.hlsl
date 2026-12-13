#include "FullScreen.hlsli"

Texture2D<float4> gTexture : register(t0);
SamplerState gSampler : register(s0);

cbuffer DeathEffectParam : register(b0)
{
    float intensity; // エフェクトの適用強度
    float3 padding;
};

float4 main(VertexShaderOutput input) : SV_TARGET
{
    float4 texColor = gTexture.Sample(gSampler, input.texcoord);
    if (intensity <= 0.0)
    {
        return texColor;
    }

    // sRGBテクスチャのサンプル値はリニア。壁と床の基本輝度は約0.027と0.039。
    float luminance = saturate(dot(texColor.rgb, float3(0.2126, 0.7152, 0.0722)));

    // 暗部に階調を多く割り当て、境界だけをぼかしてカメラ移動時のちらつきを抑える。
    float3 tone = float3(0.008, 0.006, 0.010);
    tone = lerp(tone, float3(0.12, 0.016, 0.024), smoothstep(0.002, 0.009, luminance));
    tone = lerp(tone, float3(0.50, 0.042, 0.040), smoothstep(0.012, 0.028, luminance));
    tone = lerp(tone, float3(0.95, 0.200, 0.145), smoothstep(0.032, 0.068, luminance));
    tone = lerp(tone, float3(1.00, 0.950, 0.910), smoothstep(0.110, 0.260, luminance));

    // 階調内にも元の明暗を残し、壁の継ぎ目やキャラクターの陰影を保つ。
    float3 effectColor = lerp(tone, sqrt(luminance).xxx, 0.18);
    float3 finalColor = lerp(texColor.rgb, effectColor, saturate(intensity));
    return float4(finalColor, texColor.a);
}
