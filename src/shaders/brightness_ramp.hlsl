// Maps each channel of the finished frame through a 256 entry ramp, the way the
// Xbox releases' hardware gamma ramp does at scanout.
//
// Both samplers use point filtering. The frame read lands on a texel centre, so
// every channel comes back as exactly n / 255, and the scale and offset below put
// that on the centre of ramp entry n.
//
// Compiled with:
//   fxc /T ps_2_0 /E main /Vn BrightnessRampPS /Fh brightness_ramp_ps.h brightness_ramp.hlsl

sampler2D Frame : register(s0);
sampler2D Ramp : register(s1);

float4 main(float2 uv : TEXCOORD0) : COLOR0
{
	float4 c = tex2D(Frame, uv);
	float3 u = c.rgb * (255.0 / 256.0) + (0.5 / 256.0);

	float r = tex2D(Ramp, float2(u.r, 0.5)).r;
	float g = tex2D(Ramp, float2(u.g, 0.5)).g;
	float b = tex2D(Ramp, float2(u.b, 0.5)).b;

	return float4(r, g, b, c.a);
}
