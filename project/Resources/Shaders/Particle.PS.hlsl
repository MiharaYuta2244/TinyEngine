#include "Particle.hlsli"

struct Material
{
    float4 color;
    float4x4 uvTransform;
    float alphaCutoff;
    int replaceRgb;
    int areaShape;
    float areaRemaining;
};

struct PixelShaderOutput
{
    float4 color : SV_TARGET0;
};

ConstantBuffer<Material> gMaterial : register(b0);
Texture2D<float4> gTexture : register(t0);
SamplerState gSampler : register(s0);

float4 DrawArea(float2 uv, float3 tint)
{
    float2 p = uv * 2 - 1;
    float d = gMaterial.areaShape == 1 ? length(p) : max(abs(p.x), abs(p.y));
    float aa = clamp(fwidth(d), 0.002, 0.04);
    float rim = smoothstep(0.963 - aa, 0.963 + aa, d);
    float inner = 1 - smoothstep(0.007, 0.007 + aa, abs(d - 0.935));
    float phase = frac(atan2(p.x, p.y + 0.00001) / 6.2831853 + 1);
    float tick = step(0.22, frac(phase * 32)) * step(phase, gMaterial.areaRemaining);
    tick *= 1 - smoothstep(0.023, 0.023 + aa, abs(d - 0.877));
    float edge = max(rim, max(inner * 0.68, tick));
    float glow = pow(saturate(d), 6);
    float3 color = lerp(tint * 0.65, tint, glow);
    color = lerp(color, lerp(tint, float3(1, 1, 1), 0.45), edge);
    float alpha = (0.20 + 0.23 * glow + 0.56 * edge) * (1 - smoothstep(1 - aa, 1 + aa, d));
    return float4(color, alpha);
}

PixelShaderOutput main(VertexShaderOutput input)
{
    if (gMaterial.areaShape != 0)
    {
        PixelShaderOutput area;
        area.color = DrawArea(input.texcoord, input.color.rgb);
        return area;
    }
    float4 transformedUV = mul(float4(input.texcoord, 0.0f, 1.0f), gMaterial.uvTransform);
    float4 textureColor = gTexture.Sample(gSampler, transformedUV.xy);
    
    if (textureColor.a <= gMaterial.alphaCutoff)
    {
        discard;
    }
    
    PixelShaderOutput output;
    output.color = gMaterial.color * textureColor * input.color;
    if (gMaterial.replaceRgb != 0)
    {
        // 元の発光の強さを保ち、選択した色で描画する
        float textureIntensity = max(textureColor.r, max(textureColor.g, textureColor.b));
        float particleIntensity = max(input.color.r, max(input.color.g, input.color.b));
        output.color.rgb = gMaterial.color.rgb * textureIntensity * particleIntensity;
    }
    
    return output;
}
