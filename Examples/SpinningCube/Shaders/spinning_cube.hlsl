cbuffer Constants : register(b0)
{
    row_major float4x4 mvp;
    row_major float4x4 world;
    float4 lightDir;
};

Texture2D g_Texture : register(t0);
SamplerState g_Sampler : register(s0);

struct VSIn
{
    float3 pos : POSITION;
    float3 nrm : NORMAL;
    float2 uv  : TEXCOORD;
};

struct VSOut
{
    float4 pos : SV_Position;
    float3 nrm : NORMAL;
    float2 uv  : TEXCOORD;
};

VSOut vs(VSIn i)
{
    VSOut o;
    o.pos = mul(float4(i.pos, 1), mvp);
    o.nrm = mul(i.nrm, (float3x3)world);
    o.uv = i.uv;
    return o;
}

float4 ps(VSOut i) : SV_Target
{
    float3 n = normalize(i.nrm);
    float3 l = normalize(-lightDir.xyz);
    float light = 0.25 + 0.75 * saturate(dot(n, l));
    float3 color = g_Texture.Sample(g_Sampler, i.uv).rgb;
    return float4(color * light, 1);
}
