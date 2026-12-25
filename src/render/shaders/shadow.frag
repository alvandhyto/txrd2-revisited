#version 450
layout(location = 0) in vec2 in_local;
layout(location = 0) out vec4 frag;
void main()
{
    const float e = length(in_local);
    if (e >= 1.0) discard;
    const float a = 0.55 * (1.0 - e * e) * (1.0 - e * e);
    frag = vec4(0.0, 0.0, 0.0, a); // black over what's there: rgb × (1 − a), alpha a + (1 − a) × alpha
}
