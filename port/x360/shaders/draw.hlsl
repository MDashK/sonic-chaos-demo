// Sprites: positions in pixels of the picture being drawn, a texture, and a colour that only carries the alpha. fxc: build_shaders.cmd
float4 size : register(c0);                    // 2 / width, -2 / height
struct V { float4 p : POSITION; float2 t : TEXCOORD0; float4 c : COLOR0; };
V drawVS(float2 p : POSITION, float2 t : TEXCOORD0, float4 c : COLOR0) { V o; o.p = float4(p * size.xy + float2(-1, 1), 0, 1); o.t = t; o.c = c; return o; }
sampler2D pic : register(s0);
float4 drawPS(float2 t : TEXCOORD0, float4 c : COLOR0) : COLOR0 { return tex2D(pic, t) * c; }
