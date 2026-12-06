#include "Particle.hlsli"

struct Material
{
    float4 color;
    float4x4 uvTransform;
    float alphaCutoff;
    int replaceRgb;
    float2 padding;
};

struct PixelShaderOutput
{
    float4 color : SV_TARGET0;
};

ConstantBuffer<Material> gMaterial : register(b0);
Texture2D<float4> gTexture : register(t0);
SamplerState gSampler : register(s0);

PixelShaderOutput main(VertexShaderOutput input)
{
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
