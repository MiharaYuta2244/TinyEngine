#include "Particle.hlsli"

struct Material
{
    float4 color;
    float4x4 uvTransform;
    float alphaCutoff;
    int replaceRgb;
    int style;
    float areaRemaining;
};

struct PixelShaderOutput
{
    float4 color : SV_TARGET0;
};

ConstantBuffer<Material> gMaterial : register(b0);
Texture2D<float4> gTexture : register(t0);
SamplerState gSampler : register(s0);

float4 DrawArea(float2 p, float4 tint)
{
    float d = gMaterial.style == 2 ? max(abs(p.x), abs(p.y)) : length(p);
    float aa = clamp(fwidth(d), 0.002, 0.05);
    float coverage = 1 - smoothstep(1 - aa, 1 + aa, d);
    float rim = smoothstep(0.953 - aa, 0.953 + aa, d);
    float phase = frac(atan2(p.x, p.y + 0.00001) / 6.2831853 + 1);
    float live = gMaterial.style == 6 ? 1 : step(phase, gMaterial.areaRemaining);
    float3 edge = lerp(tint.rgb, float3(1, 1, 1), 0.52 * live);
    float3 base = tint.rgb * lerp(0.55, 0.92, d * d);
    
    return float4(lerp(base, edge, rim), coverage * lerp(0.24, 0.95, rim) * tint.a);
}

float4 ShadeVolume(VertexShaderOutput input)
{
    float h = saturate(input.texcoord.y);
    float4 color = input.color;
    if (gMaterial.style == 3)
    {
        float y = 2 * h - 1;
        float a = 6.2831853 * input.texcoord.x;
        float r = sqrt(saturate(1 - y * y));
        float3 n = float3(r * cos(a), y, r * sin(a));
        float glint = smoothstep(0.945, 0.977, dot(n, normalize(float3(-0.48, 0.74, 0.46))));
        float rim = 1 - smoothstep(0.13, 0.56, abs(y));
        color.rgb = lerp(color.rgb, 1, max(glint, 0.45 * rim));
        color.a *= max(glint, 0.28 + rim * 0.66);
    }
    else if (gMaterial.style == 4)
    {
        float heat = smoothstep(0.33, 0.83, h);
        color.rgb = lerp(color.rgb, float3(1, 0.84, 0.22), heat);
    }
    else
    {
        float crest = 1 - smoothstep(0.12, 0.34, h);
        float flash = smoothstep(0.78, 1, color.a);
        color.rgb = lerp(color.rgb, float3(1, 0.88, 0.46), max(crest, flash));
        color.a *= lerp(0.42, 0.88, max(crest, flash));
    }
    return color;
}

PixelShaderOutput main(VertexShaderOutput input, bool frontFace : SV_IsFrontFace)
{
    PixelShaderOutput fx;
    if (gMaterial.style == 1 || gMaterial.style == 2 || gMaterial.style == 6)
    {
        fx.color = DrawArea(input.texcoord * 2 - 1, input.color);
        return fx;
    }
    
    if (gMaterial.style >= 3 && gMaterial.style <= 5)
    {
        if (!frontFace)
        {
            discard;
        }
        
        fx.color = ShadeVolume(input);
        return fx;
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
