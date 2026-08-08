#version 100
precision mediump float;
varying vec3 v_color;
void main()
{
  vec2 p = gl_PointCoord - vec2(0.5);
  float d = length(p) * 2.0;
  if (d > 1.0) discard;
  float core = smoothstep(0.28, 0.0, d);
  float halo = (1.0 - d) * 0.55;
  gl_FragColor = vec4(v_color * (0.8 + core * 1.8), core + halo);
}
