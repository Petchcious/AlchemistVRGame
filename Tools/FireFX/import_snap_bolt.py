"""Run in Unreal's PythonScript commandlet. Draws M_SnapBolt, the broken fire bolt that flies
from the hand to the target.

It lights up three times and is fully dark in between. Each time is a new drawing, more broken than the last.
At most three lights per snap keeps clear of the limit for photosensitive viewers. Do not add more.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from toon_fire import make, u, uv

CODE = """
struct FBolt
{
  float S, Aa;
  float Body, Core, Halo;
  float H(float n) { return frac(sin(n * 12.9898 + S * 78.233) * 43758.5453); }
  // Straight runs with sharp corners, like a drawn bolt.
  float N(float x, float k) { float i = floor(x); return lerp(H(i + k), H(i + 1. + k), x - i); }
  float Jag(float x, float k) { return (N(x, k) - .5) * 1.1 + (N(x * 2.7 + .4, k + 57.) - .5) * .42; }
  // d is the distance to the middle of a stroke, w its half width there. No width, no stroke.
  void Add(float d, float w, float glow)
  {
    float on = smoothstep(0., Aa * .8, w);
    Body = max(Body, on * saturate((w - d) / Aa + .5));
    Core = max(Core, on * saturate((w * .5 - d) / Aa + .5) * saturate(w / Aa - .5));
    Halo = max(Halo, smoothstep(0., glow * .3, w) * exp(-max(d - w, 0.) / glow));
  }
  // A loose splinter, pointed at both ends.
  void Chip(float2 p, float angle, float len, float w, float glow)
  {
    float s = sin(angle), c = cos(angle);
    float2 l = float2(c * p.x + s * p.y, c * p.y - s * p.x);
    float t = l.x / len;
    float d = length(float2(max(abs(l.x) - len, 0.), l.y));
    Add(d, w * saturate(1. - t * t), glow);
    Halo = max(Halo, .8 * exp(-d / glow));
  }
  float4 Paint(float Ice, float hot, float power, float alpha)
  {
    float3 rim = lerp(float3(3.7, .92, .10), float3(.12, .80, 3.7), Ice);
    float3 mid = lerp(float3(4.1, 2.45, .50), float3(.75, 2.3, 4.1), Ice);
    float3 white = lerp(float3(4.3, 3.9, 2.5), float3(2.8, 3.9, 4.3), Ice);
    float3 col = lerp(rim, mid, Body * hot);
    col = lerp(col, white, Core * hot);
    return float4(col * power, saturate(max(Body, Halo * Halo * .55) * alpha));
  }
};
FBolt B; B.S = Seed; B.Aa = .001; B.Body = 0; B.Core = 0; B.Halo = 0;
float age = Clock - Born;
// Three lights with darkness in between. The last one waits for the shot to land.
float last = max(.31, End + .09);
int lit = age < .07 ? 0 : age < .115 ? -1 : age < .185 ? 1 : age < .23 ? -1 : 2;
[branch] if (lit < 0 || age < 0. || age > last) return float4(0, 0, 0, 0);
float k = lit == 0 ? age / .07 : lit == 1 ? (age - .115) / .07 : saturate((age - .23) / .08);
B.S = Seed + lit * 3.7;
"""

PATH = CODE + """
// Measured in view angle from the eye, so the bolt keeps its drawn shape from the hand to a far target.
float x = UV.x * Len, y = (UV.y - .5) * Wide;
float s = sqrt((x + Near) * (x + Near) + Off * Off);
float v = y / s;
B.Aa = clamp(fwidth(v) * 1.2, .0006, .006);
float from = atan2(Off, Near);
float q = from - atan2(Off, x + Near), Q = from - atan2(Off, Len + Near), h = Q - q;
[branch] if (abs(v) > .17) return float4(0, 0, 0, 0);
float landed = End > 5. ? 0. : saturate((age - End) / max(.02, last - End));
#define TRUNK(a) (smoothstep(0., .07, a) * smoothstep(0., .06, Q - (a)) * (B.Jag((a) / .085 - .25 * k, 11.) * .075 + .006 * sin((a) * 30. + age * 40.)))
float c = TRUNK(q), slope = (TRUNK(q + .002) - c) / .002;
float gap = lit == 0 ? .16 : lit == 1 ? .34 : .44;
float whole = smoothstep(gap, gap + .26, B.N(q / .045 + 3.3, 211.) + .55 * exp(-h * h / .0025) * (1. - landed));
float w = (.0032 + .0155 * exp(-pow((h - .085) / .06, 2.)) + .0035 * B.N(q / .06, 97.)) * (lit == 2 ? .62 : 1.) * (1. - .45 * k * k);
// The bolt lets go of the hand, then runs out at the target.
w *= smoothstep(-.03, .05, q - Q * (lit == 2 ? .25 + .3 * k : 0.) - Q * landed * .8) * smoothstep(-.002, .03, h);
B.Add(abs(v - c) / sqrt(1. + slope * slope), w * whole, .011);
[loop] for (int j = 0; j < 5; j++)
{
  float r = B.H(j + 301.), way = B.H(j + 311.) > .3 ? 1. : -1.;
  float q0 = Q * (.06 + .17 * (j + r)), len = .06 + .13 * B.H(j + 321.);
  float t = (q - q0) * way / len;
  [branch] if (t > 0. && t < 1. && h > 0.)
  {
    float side = B.H(j + 331.) > .5 ? 1. : -1., lean = .25 + .5 * B.H(j + 341.);
    float f = TRUNK(q0) + side * (lean * t * len + B.Jag(t * 3.1, 400. + j * 17.) * .035 * smoothstep(0., .3, t));
    float there = smoothstep(gap, gap + .2, B.N(t * 4. + r * 5., 500. + j * 13.) + .25 * (1. - t));
    B.Add(abs(v - f) / sqrt(1. + lean * lean), .0058 * (1. - t) * there * (1. - .5 * k) * smoothstep(-.03, .05, q - Q * landed), .007);
  }
}
[loop] for (int i = 0; i < 8; i++)
{
  float q1 = Q * (.05 + .125 * (i + .8 * B.H(i + 601.)));
  float away = (B.H(i + 611.) - .5) * .17;
  float2 p = float2(q - q1 - .02 * k, v - TRUNK(q1) - away * (1. + .35 * k));
  B.Chip(p, (B.H(i + 621.) - .5) * 1.5, .008 + .02 * B.H(i + 631.), (.0014 + .0026 * B.H(i + 641.)) * (1. - .5 * k) * step(Q * landed, q1), .006);
}
float edge = 1. - smoothstep(.12, .165, abs(v));
return B.Paint(Ice, lit == 2 ? .75 : 1., lit == 2 ? .7 : 1., edge);
"""

make('M_SnapBolt', PATH, [('Born', 0.), ('End', 9.), ('Ice', 0.), ('Seed', 0.), ('Len', 100.), ('Wide', 100.), ('Near', 45.), ('Off', 25.)], uv, False)
u.log('SNAPBOLT_READY')
