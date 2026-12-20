// Isolated PS 2.0 probe vertex shader.
// Forwards POSITION0 and COLOR0 without constants, lighting, or texture inputs.
struct VS_INPUT
{
    float4 Position : POSITION0;
    float4 Color    : COLOR0;
};

struct VS_OUTPUT
{
    float4 Position : POSITION0;
    float4 Color    : COLOR0;
};

VS_OUTPUT VSMain(VS_INPUT input)
{
    VS_OUTPUT output;
    output.Position = input.Position;
    output.Color = input.Color;
    return output;
}
