static const float2 c_Pos[3] = { float2(0.0, 0.6), float2(0.6, -0.6), float2(-0.6, -0.6) };
static const float3 c_Col[3] = { float3(1, 0, 0), float3(0, 1, 0), float3(0, 0, 1) };

struct VSOut
{
    float4 pos : SV_Position;
    float3 col : COLOR;
};

VSOut vs(uint id : SV_VertexID)
{
    VSOut o;
    o.pos = float4(c_Pos[id], 0, 1);
    o.col = c_Col[id];
    return o;
}

float4 ps(VSOut i) : SV_Target
{
    return float4(i.col, 1);
}
