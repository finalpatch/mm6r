$input v_color0, v_texcoord0

#include <bgfx_shader.sh>

SAMPLER2D(s_texture, 0);

void main()
{
    // Multiplying both gradients by 2^(-0.5) biases the mip level by -0.5.
    vec2 dx = dFdx(v_texcoord0) * 0.70710678;
    vec2 dy = dFdy(v_texcoord0) * 0.70710678;
    float coverage = texture2DGrad(s_texture, v_texcoord0, dx, dy).r;
    gl_FragColor = vec4(v_color0.rgb, v_color0.a * coverage);
}
