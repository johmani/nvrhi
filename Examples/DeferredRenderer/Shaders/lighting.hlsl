cbuffer LightCB : register(b0)
{
    float4 camPos;
    float4 lightCount_pad;
    float4 lights[16];            // xyz = position, w = radius
    float4 lightColors[16];       // rgb = color * intensity
};

Texture2D g_Albedo : register(t0);
Texture2D g_Normal : register(t1);
Texture2D g_WPos   : register(t2);
SamplerState g_Samp : register(s0);

struct VSOut
{
    float4 pos : SV_Position;
    float2 uv  : TEXCOORD0;
};

VSOut vs(uint id : SV_VertexID)
{
    VSOut o;
    o.uv  = float2((id << 1) & 2, id & 2);
    o.pos = float4(o.uv * float2(2, -2) + float2(-1, 1), 0, 1);
    return o;
}

float4 ps(VSOut i) : SV_Target
{
    float4 albedoR = g_Albedo.Sample(g_Samp, i.uv);
    float3 albedo  = albedoR.rgb;
    float  rough   = max(albedoR.a, 0.04);

    // Sky / background (nothing written)
    if (albedoR.a < 0.001)
    {
        float t = saturate(i.uv.y * 0.55 + 0.2);
        float3 low  = float3(0.008, 0.010, 0.018);
        float3 high = float3(0.04, 0.055, 0.09);
        // subtle horizon glow
        float h = pow(1.0 - abs(i.uv.y - 0.42), 6.0) * 0.08;
        float3 sky = lerp(low, high, t) + float3(0.15, 0.08, 0.04) * h;
        return float4(sky, 1);
    }

    float3 N = normalize(g_Normal.Sample(g_Samp, i.uv).xyz * 2.0 - 1.0);
    float3 worldPos = g_WPos.Sample(g_Samp, i.uv).xyz;

    float3 V = normalize(camPos.xyz - worldPos);
    float3 lighting = albedo * 0.025; // ambient

    int count = (int)lightCount_pad.x;
    for (int li = 0; li < count; ++li)
    {
        float3 Lpos   = lights[li].xyz;
        float  radius = lights[li].w;
        float3 Lcol   = lightColors[li].rgb;

        float3 Lvec = Lpos - worldPos;
        float dist  = length(Lvec);
        float3 L    = Lvec / max(dist, 0.001);

        float atten = saturate(1.0 - dist / radius);
        atten = atten * atten;

        float NdotL = saturate(dot(N, L));
        float3 diffuse = albedo * Lcol * NdotL * atten;

        // Blinn-Phong
        float3 H = normalize(L + V);
        float NdotH = saturate(dot(N, H));
        float specPower = lerp(16.0, 128.0, 1.0 - rough);
        float3 specular = Lcol * pow(NdotH, specPower) * atten * (1.0 - rough) * 0.65;

        lighting += diffuse + specular;
    }

    // Reinhard + slight contrast
    lighting = lighting / (lighting + 0.85);
    lighting = pow(lighting, 0.95);
    return float4(lighting, 1);
}
