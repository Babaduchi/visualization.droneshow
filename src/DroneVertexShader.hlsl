struct VS_OUT
{
  float4 pos : SV_POSITION;
  float2 local : TEXCOORD0;
  float4 color : COLOR0;
};

VS_OUT main(float2 pos : POSITION, float2 local : TEXCOORD0, float4 color : COLOR0)
{
  VS_OUT output;
  output.pos = float4(pos, 0.0, 1.0);
  output.local = local;
  output.color = color;
  return output;
}
