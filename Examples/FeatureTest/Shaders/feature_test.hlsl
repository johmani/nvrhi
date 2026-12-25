cbuffer Push : register(b0) { float4 color; float depth; uint factor; float2 pad; };
StructuredBuffer<uint> g_In : register(t0);
RWStructuredBuffer<uint> g_Out : register(u0);

[numthreads(4, 1, 1)]
void cs(uint3 id : SV_DispatchThreadID) { g_Out[id.x] = g_In[id.x] * factor + id.x; }

float4 vsFull(uint id : SV_VertexID) : SV_Position
{
    return float4((id == 1) ? 3.0 : -1.0, (id == 2) ? 3.0 : -1.0, depth, 1);
}
float4 psPush() : SV_Target { return color; }

struct VSOut { float4 pos : SV_Position; float4 col : COLOR; };
VSOut vsInst(uint id : SV_VertexID, uint inst : SV_InstanceID)
{
    static const float2 c[6] = { float2(0,0), float2(0,1), float2(1,0), float2(1,0), float2(0,1), float2(1,1) };
    VSOut o;
    o.pos = float4(c[id].x - 1.0 + inst, c[id].y * 2.0 - 1.0, 0, 1);
    o.col = inst == 0 ? float4(0, 1, 0, 1) : float4(0, 0, 1, 1);
    return o;
}
float4 psInst(VSOut i) : SV_Target { return i.col; }
