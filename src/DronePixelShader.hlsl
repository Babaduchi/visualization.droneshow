float4 main(float4 pos : SV_POSITION, float2 local : TEXCOORD0,
            float4 color : COLOR0) : SV_TARGET
{
  float distanceFromCenter = length(local);
  if (distanceFromCenter > 1.0)
    discard;
  float core = saturate(1.0 - distanceFromCenter * 3.2);
  float halo = saturate(1.0 - distanceFromCenter) * 0.55;
  return float4(color.rgb * (0.8 + core * 1.8), color.a * (core + halo));
}
