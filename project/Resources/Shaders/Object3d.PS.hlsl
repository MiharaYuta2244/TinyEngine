#include "Object3d.hlsli"

struct Material
{
    float4 color;
    float4x4 uvTransform;
    int enableLighting;
    int enableFoging;
    float shininess;
    float envScale;
    float time;
    int enableNoise;
    int enableLaser;
    float shotProgress;
    int enableWallPattern;
    int useTintedChargeWarning;
    float hitFlash;
    float woundCount;
    float4 woundOriginYaw;
    int silhouette;
    float3 laserVector;
    float4 laserOriginRadius;
};

struct DirectionalLight
{
    float4 color; //!< ライトの色
    float3 direction; //!< ライトの向き
    float intensity; //!< 輝度
};

struct Camera
{
    float3 worldPosition;
};

struct FogParam
{
    float3 fogCenter;
    float radius;
    float3 fogColor;
    float fogIntensity;
};

struct TimeParam
{
    float time;
};

struct PixelShaderOutput
{
    float4 color : SV_TARGET0;
};

struct PointLight
{
    float4 color; //ライトの色
    float3 position; //ライトの位置
    float intensity; //輝度
    float radius; //ライトの届く最大距離
    float decay; //減衰率
};

struct SpotLight
{
    float4 color; //ライトの色
    float3 position; //ライトの位置
    float intensity; //輝度
    float3 direction; //スポットライトの方向
    float distance; //ライトの届く最大距離
    float decay; //減衰率
    float cosAngle; //スポットライトの余弦
};

ConstantBuffer<Material> gMaterial : register(b0);
Texture2D<float4> gTexture : register(t0);
TextureCube<float4> gEnviromentTexture : register(t1);
SamplerState gSampler : register(s0);
ConstantBuffer<DirectionalLight> gDirectionalLight : register(b1);
ConstantBuffer<Camera> gCamera : register(b2);
ConstantBuffer<FogParam> gFogParam : register(b3);
ConstantBuffer<TimeParam> gTimeParam : register(b4);
ConstantBuffer<PointLight> gPointLight : register(b5);
ConstantBuffer<SpotLight> gSpotLight : register(b6);

// ノイズ生成関数
float random(float2 p)
{
    return frac(sin(dot(p, float2(12.9898, 78.233))) * 43758.5453);
}

// 符号付き距離でパネルの境界をアンチエイリアスする
float WallPatternMask(float distance, float pixelWidth)
{
    return 1.0f - smoothstep(-pixelWidth, pixelWidth, distance);
}

float3 DrawWallPattern(float3 position, float3 normal, float3 baseColor)
{
    // 側面に沿った横方向と高さを使用し、壁の拡縮で模様が伸びないようにする
    float3 horizontal = cross(float3(0.0f, 1.0f, 0.0f), normal);
    float sideWeight = saturate(length(horizontal));
    horizontal /= max(sideWeight, 0.001f);
    float2 wallUV = float2(dot(position, horizontal), position.y);
    if (sideWeight < 0.001f)
    {
        wallUV = position.xz;
    }

    const float2 panelSize = float2(5.0f, 3.0f);
    float2 pixelSize = fwidth(wallUV) * 0.5f;
    float pixelWidth = max(max(pixelSize.x, pixelSize.y), 0.001f);
    float row = floor(wallUV.y / panelSize.y);
    wallUV.x += frac(row * 0.5f) * panelSize.x;
    float column = floor(wallUV.x / panelSize.x);
    float2 panel = frac(wallUV / panelSize) * panelSize;
    float2 edge = min(panel, panelSize - panel);
    float inset = min(edge.x, edge.y);
    float seam = WallPatternMask(inset - 0.045f, pixelWidth);
    float bevel = WallPatternMask(inset - 0.14f, pixelWidth) - seam;
    float detail = 1.0f - smoothstep(0.08f, 0.3f, pixelWidth);

    float panelVariation = 0.9f + 0.20f * frac(column * 0.37f + row * 0.19f);
    float3 metal = baseColor * panelVariation * (0.93f + 0.14f * panel.y / panelSize.y);
    metal = lerp(metal, baseColor * 0.32f, seam * detail);
    return metal + float3(0.015f, 0.024f, 0.041f) * bevel * detail;
}

// 銃口からの距離で光を流し、視線とビームの両方に垂直な方向で芯の幅を測る
float4 DrawLaser(float3 worldPosition)
{
    float beamLength = max(length(gMaterial.laserVector), 0.0001f);
    float3 axis = gMaterial.laserVector / beamLength;
    float3 offset = worldPosition - gMaterial.laserOriginRadius.xyz;
    float along = clamp(dot(offset, axis), 0.0f, beamLength);
    float3 radial = (offset - axis * along) / max(gMaterial.laserOriginRadius.w, 0.0001f);
    float3 side = cross(axis, normalize(gCamera.worldPosition - worldPosition));
    float sideLength = length(side);
    float width = abs(dot(radial, side)) / max(sideLength, 0.0001f);
    
    // 正面から見たときは円形の光に切り替える
    width = lerp(length(radial), width, smoothstep(0.02f, 0.16f, sideLength));

    float phase = frac(along / 4.0f - gMaterial.time * 6.0f);
    float pulse = smoothstep(0.52f, 0.94f, phase) * (1.0f - smoothstep(0.94f, 1.0f, phase));
    float tip = 1.0f - smoothstep(0.0f, 0.65f, beamLength - along);
    float flash = 1.0f - smoothstep(0.0f, 0.09f, gMaterial.time);
    float energy = saturate(pulse + tip + flash);
    float core = 1.0f - smoothstep(0.16f, 0.42f + energy * 0.32f, width);
    float glow = 1.0f - smoothstep(0.22f, 0.91f, width);
    float3 color = lerp(gMaterial.color.rgb, float3(0.02f, 0.78f, 1.0f), glow);
    color = lerp(color, float3(0.90f, 1.0f, 1.0f), core);
    color += energy * float3(0.18f, 0.48f, 0.65f);
    float alpha = 1.0f - 0.65f * smoothstep(0.72f, 1.0f, width);
    
    return float4(color, alpha * gMaterial.color.a);
}

PixelShaderOutput main(VertexShaderOutput input)
{
    if (gMaterial.enableLaser && !gMaterial.silhouette)
    {
        PixelShaderOutput laser;
        laser.color = DrawLaser(input.worldPosition);
        return laser;
    }

    float4 transformedUV = mul(float4(input.texcoord, 0.0f, 1.0f), gMaterial.uvTransform);
    float4 textureColor = gTexture.Sample(gSampler, transformedUV.xy);
    
    // textureのa値が0のときにPixelを棄却
    if (textureColor.a < 0.5)
    {
        discard;
    }

    if (gMaterial.enableWallPattern)
    {
        PixelShaderOutput wall;
        wall.color = float4(DrawWallPattern(input.worldPosition, normalize(input.normal), gMaterial.color.rgb),
                            gMaterial.color.a * textureColor.a);
        return wall;
    }
    
    // Cameraへの方向を算出
    float3 toEye = normalize(gCamera.worldPosition - input.worldPosition);
    
    float3 halfVector = normalize(-gDirectionalLight.direction + toEye);
    float NDotH = dot(normalize(input.normal), halfVector);
    float specularPow = pow(saturate(NDotH), gMaterial.shininess); // 反射強度
    
    PixelShaderOutput output;
    // DirectionalLight計算
    float NdotL = dot(normalize(input.normal), -gDirectionalLight.direction);
    float cos = pow(NdotL * 0.5f + 0.5f, 2.0f);
        
    float3 baseColor = (gMaterial.color.rgb * textureColor.rgb);
    
    // 拡散反射 directional
    float3 diffuseDirectionalLight = baseColor * gDirectionalLight.color.rgb * cos * gDirectionalLight.intensity;
    // 鏡面反射 directional
    float3 specularDirectionalLight = gDirectionalLight.color.rgb * gDirectionalLight.intensity * specularPow;
        
    // ポイントライト計算
    float3 pointLightDirection = normalize(gPointLight.position - input.worldPosition);
    float pointNdotL = dot(normalize(input.normal), pointLightDirection);
    float pointCos = saturate(pointNdotL);
        
    // ポイントライトからの距離
    float distance = length(gPointLight.position - input.worldPosition);
    // 距離減衰（二乗則）
    float attenuation = pow(saturate(-distance / gPointLight.radius + 1.0), gPointLight.decay);
        
    // 拡散反射 point
    float3 diffusePointLight = baseColor * gPointLight.color.rgb * pointCos * 1.0f * attenuation;
        
    // PointLightの半ベクトル
    float3 pointHalfVector = normalize(pointLightDirection + toEye);
    float pointNDotH = dot(normalize(input.normal), pointHalfVector);
    float pointSpecularPow = pow(saturate(pointNDotH), gMaterial.shininess);
   
    // 鏡面反射 point
    float3 specularPointLight = baseColor * gPointLight.intensity * pointSpecularPow * attenuation;
        
    // スポットライト計算
    float3 spotLightDirection = normalize(gSpotLight.position - input.worldPosition);
    float spotNdotL = dot(normalize(input.normal), spotLightDirection);
    float spotCos = saturate(spotNdotL);
    
    // スポットライトからの距離
    float spotDistance = length(gSpotLight.position - input.worldPosition);
    // スポットライトの減衰
    float spotAttenuation = pow(saturate(1.0 - spotDistance / gSpotLight.distance), gSpotLight.decay);

    // スポットライトの角度減衰
    float spotDirectionCos = dot(-spotLightDirection, normalize(gSpotLight.direction));
    // cosAngleが0.707の場合、45度のコーンを形成
    float angleAttenuation = smoothstep(gSpotLight.cosAngle - 0.1, gSpotLight.cosAngle, spotDirectionCos);
 
    // 拡散反射 spot
    float3 diffuseSpotLight = gMaterial.color.rgb * textureColor.rgb * gSpotLight.color.rgb * spotCos * gSpotLight.intensity * spotAttenuation * angleAttenuation;
        
    // スポットライトの半ベクトル
    float3 spotHalfVector = normalize(spotLightDirection + toEye);
    float spotNDotH = dot(normalize(input.normal), spotHalfVector);
    float spotSpecularPow = pow(saturate(spotNDotH), gMaterial.shininess);
      
    // 鏡面反射 spot
    float3 specularSpotLight = gSpotLight.color.rgb * gSpotLight.intensity * spotSpecularPow * spotAttenuation * angleAttenuation;

    // Directionalの色
    float3 dirLightColor = diffuseDirectionalLight + specularDirectionalLight;
    
    // PointLightの色
    float3 pLightColor = diffusePointLight + specularPointLight;
    
    // SpotLightの色
    float3 sLightColor = diffuseSpotLight + specularSpotLight;

    // 最終色
    float3 lightFinalColor = dirLightColor + pLightColor + sLightColor;
    
    if (gMaterial.enableLighting)
    {
    // 拡散反射+鏡面反射
        output.color.rgb = lightFinalColor;
    // アルファ
        output.color.a = gMaterial.color.a * textureColor.a;
    }
    else
    {
        output.color = gMaterial.color * textureColor;
    }
    
    // ノイズ処理の追加
    if (gMaterial.enableNoise)
    {
        // ノイズの細かさ
        float fineness = 10.0f;
        
        // ワールド座標のX, Zと時間を使ってノイズを生成
        float2 noiseCoord = input.worldPosition.xz * fineness;
        float noise = random(noiseCoord + gMaterial.time);
        
        // ノイズの濃さ
        float strength = 0.8f;
        
        // 元の色に対して、ノイズの分だけ少し暗くする
        output.color.rgb -= noise * strength;
        
        // 色がマイナスにならないようにサチュレート
        output.color.rgb = saturate(output.color.rgb);
    }
    
    // 環境マップ
    float3 cameraToPosition = normalize(input.worldPosition - gCamera.worldPosition);
    float3 reflectedVector = reflect(cameraToPosition, normalize(input.normal));
    float4 enviromentColor = gEnviromentTexture.Sample(gSampler, reflectedVector);
    
    // 環境光の追加
    output.color.rgb += enviromentColor.rgb * gMaterial.envScale;
    
    if (gMaterial.shotProgress > 0.0f)
    {
        if (input.texcoord.y < gMaterial.shotProgress)
        {
            // 警告色
            float3 warningRgb = gMaterial.useTintedChargeWarning != 0 ? lerp(gMaterial.color.rgb, float3(1.0f, 1.0f, 1.0f), 0.3f) : float3(1.0f, 0.8f, 0.0f);
            float4 warningColor = float4(warningRgb, saturate(output.color.a * 1.5f));
            
            // 元の色と警告色をブレンド
            output.color = lerp(output.color, warningColor, 0.8f);
        }
    }
    
    if (gMaterial.silhouette)
    {
        output.color = gMaterial.color;
        return output;
    }
    
    if (gMaterial.woundCount > 0)
    {
        float3 p = input.worldPosition - gMaterial.woundOriginYaw.xyz;
        float s, c;
        sincos(gMaterial.woundOriginYaw.w, s, c);
        float2 q = float2(dot(p.xz, float2(c, -s)), dot(p.xz, float2(s, c)));
        q.y += 0.24 * (p.y - 2.5);
        float glow = 0;
        [unroll]
        for (int i = 0; i < 3; ++i)
        {
            float2 d = q - float2((i - 1) * 0.34, -0.14 + i * 0.14);
            float t = dot(d, float2(0.56, 0.83));
            float width = saturate(1.0 - abs(t) / 0.83);
            float dist = abs(dot(d, float2(0.83, -0.56)) + 0.1 * t * t);
            float mark = exp2(-dist * 17) + 2 * (1 - smoothstep(0.01, 0.06, dist));
            glow += mark * width * saturate(gMaterial.woundCount - i);
        }
        output.color.rgb += float3(1.6, 0.31, 0.055) * glow;
    }
    
    output.color.rgb = lerp(output.color.rgb, float3(1, 1, 1), saturate(gMaterial.hitFlash));
    return output;
}
