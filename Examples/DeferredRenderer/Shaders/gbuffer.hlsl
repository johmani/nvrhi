cbuffer FrameCB : register(b0)
{
    row_major float4x4 viewProj;
    row_major float4x4 world;
    float4 material;          // xyz = albedo, w = roughness
};

struct VSIn
{
    float3 pos : POSITION;
    float3 nrm : NORMAL;
};

struct VSOut
{
    float4 pos  : SV_Position;
    float3 nrm  : NORMAL;
    float3 wpos : TEXCOORD0;
};

VSOut vs(VSIn i)
{
    VSOut o;
    float4 wp = mul(float4(i.pos, 1), world);
    o.wpos = wp.xyz;
    o.pos  = mul(wp, viewProj);
    o.nrm  = mul(i.nrm, (float3x3)world);
    return o;
}

struct PSOut
{
    float4 albedo : SV_Target0;   // RGB = albedo, A = roughness
    float4 normal : SV_Target1;   // RGB = normal encoded 0-1
    float4 wpos   : SV_Target2;   // RGB = world position
};

PSOut ps(VSOut i)
{
    PSOut o;
    float3 n = normalize(i.nrm);
    o.albedo = float4(material.xyz, material.w);
    o.normal = float4(n * 0.5 + 0.5, 1);
    o.wpos   = float4(i.wpos, 1);
    return o;
}
