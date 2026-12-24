"""Creates or updates M_GroundFire, the six drawn blasts of a normal snap hit.
Run with Unreal's PythonScript commandlet. Safe to run again."""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from toon_fire import TOON, make, uv, u

# UV.x runs up from the floor, UV.y across. Kind picks one of six drawn blasts.
CODE = TOON + """
float t=max(0,Clock-Born);
float age=saturate(t/Life);
float side=frac(Seed*7.3)>.5?1:-1;
float2 p=float2((UV.y-.5)*5.2*side,UV.x*4.8);
int kind=int(Kind+.5);
// Half width, height, ball size, starting heat, how fast it cools, crescents.
float wide=1.25, tall=3.1, ball=.80, hot=1.12, cool=.62, lick=0;
if(kind==1) { wide=1.75; tall=2.4; ball=.84; hot=1.16; cool=.66; lick=.35; }
if(kind==2) { wide=1.75; tall=1.9; ball=.86; hot=.98; cool=.60; lick=.6; }
if(kind==3) { wide=1.35; tall=2.4; ball=1.12; hot=1.20; cool=.58; lick=.25; F.Rough=.35; }
if(kind==4) { wide=1.85; tall=2.7; ball=.90; hot=.90; cool=.62; lick=1; }
if(kind==5) { wide=1.70; tall=2.4; ball=.74; hot=1.14; cool=.60; lick=.4; }
// The heat bends the drawing a little and climbs through it.
float2 w=float2(F.Value(p*1.1+float2(Seed*31,-t*1.9)),F.Value(p*1.1+float2(9-Seed*17,-t*1.7)))-.5;
float2 s=p+w*(.22+.30*age)*smoothstep(0,.8,p.y);
float gone=smoothstep(.50,1,age);
F.Glint=lerp(.95,.45,smoothstep(.3,.75,age));
// Fire of the hit before still glows behind this one.
[loop] for(int j=0;j<6;++j)
{
  float4 k=F.Rand(j+40,Seed);
  F.Puff(s,float2((k.x*2-1)*1.7,.5+k.y*2.1+t*.5),(.75+.45*k.z)*Heap,.42-.30*t,k.w,saturate(t*.75),0);
}
[loop] for(int i=0;i<16;++i)
{
  float4 k=F.Rand(i,Seed);
  // Later balls lie nearer the middle and in front.
  float ring=1-i/15.0;
  float a=3.14159*(.04+.92*frac(k.x+i*.382));
  float2 to=float2(cos(a)*wide,sin(a)*tall)*(.25+.75*ring)*(.7+.3*k.y);
  float late=.16*k.z*ring;
  if(kind==5)
  {
    // Rolls along the floor from one side to the other.
    float x=i/15.0;
    to=float2((x*2-1)*wide,.30+tall*k.y*(.35+.65*x));
    late=.30*x;
  }
  float u=t-late;
  float g=1-exp(-max(0,u)*9);
  float2 c=to*g+float2(k.w-.5,1)*(.10+.26*k.y)*max(0,u);
  c.y=max(c.y,.10);
  float r=ball*(.55+.62*k.z)*g*(1+.20*t);
  float h=hot-cool*max(0,u)*(.75+.5*k.w)-.26*ring*smoothstep(.05,.35,t);
  F.Puff(s,c,r,h,k.w,saturate(gone*(.55+.75*k.y)),lick*smoothstep(.10,.35,u)*step(.30,k.x));
}
// Fresh balls keep breaking through while the first ones cool.
[loop] for(int n=0;n<7;++n)
{
  float4 k=F.Rand(n+70,Seed);
  float u=t-(.38+.15*n);
  float g=1-exp(-max(0,u)*8);
  float2 c=float2((k.x*2-1)*wide*.75,.45+k.y*tall*.62)+float2(0,.35)*max(0,u);
  F.Puff(s,c,ball*(.50+.45*k.z)*g,1.15-.85*max(0,u),k.w,saturate(gone*1.2),max(lick,.4)*smoothstep(.2,.4,u));
}
// The first instant: spikes, forks or a beam.
float hit=smoothstep(0,.03,t)*(1-smoothstep(.09,.24,t));
if(hit>0)
{
  if(kind==0||kind==5||kind==3)
  {
    float2 o=p-float2(0,.35);
    float q=atan2(o.y,o.x)*(kind==3?4.5:3.2)+Seed*40;
    float spike=abs(frac(q)-.5)*2;
    float reach=(.75+1.7*pow(spike,3)*(.55+.45*F.Hash(float2(floor(q),3))))*(.35+.65*smoothstep(0,.07,t));
    float z=(reach-length(o))*hit;
    float body=smoothstep(0,.04,z);
    F.Heat=lerp(F.Heat,.62+.45*saturate(z*2),body); F.Cover=max(F.Cover,body); F.Near=max(F.Near,z);
  }
  if(kind==2||kind==5)
  {
    F.Streak(p,float2(.1,.15),float2(1.55,2.7),.30,hit);
    F.Streak(p,float2(.1,.15),float2(2.3,1.0),.22,hit);
    F.Streak(p,float2(-.1,.15),float2(-1.2,2.3),.20,hit);
  }
  if(kind==1||kind==4) F.Streak(p,float2(-.2,.2),float2(1.7,4.6),.34,hit);
}
// White cracks through the cooling ball.
if(kind==2||kind==1)
{
  float v=1-abs(2*F.Value(s*1.3+w*2.2+Seed*13-float2(0,t*.5))-1);
  float crack=smoothstep(.945,.965,v)*smoothstep(.20,.34,t)*(1-smoothstep(.42,.62,age))*smoothstep(.10,.3,F.Near);
  F.Heat=lerp(F.Heat,.95,crack);
}
// Fire runs out along the floor.
float run=1-exp(-t*5);
float low=.05+.20*F.Value(float2(p.x*2.6+Seed*9,t*3));
float sweep=min(low-p.y,(.6+1.8*run-abs(p.x))*.4)-.35*smoothstep(.25,.8,age);
float skirt=smoothstep(0,.03,sweep);
F.Heat=lerp(F.Heat,.86-.7*age,skirt*(1-F.Cover)); F.Cover=max(F.Cover,skirt); F.Near=max(F.Near,sweep);
float3 color=F.Ramp(F.Heat);
float frame=(1-smoothstep(2.25,2.58,abs(p.x)))*(1-smoothstep(4.25,4.75,p.y));
// Burnt-out parts turn to thin soot instead of vanishing.
float cover=F.Cover*lerp(1,.45,smoothstep(.16,.02,F.Heat));
float haze=.55*exp(min(0,F.Near)*2.6)*(1-smoothstep(.30,.85,age))*smoothstep(0,.05,t)*(1-smoothstep(1.5,2.5,abs(p.x)))*(1-smoothstep(3.2,4.7,p.y));
// Embers.
float2 q=float2(p.x*1.9+Seed*8,p.y*1.9-t*2.6);
q.x+=.5*sin(q.y*.8+t*2);
float r=F.Hash(floor(q));
float2 d=frac(q)-.5+float2(r-.5,frac(r*17)-.5)*.6;
float ember=step(.60,r)*(1-smoothstep(.3,1,length(d*float2(13,8))))*smoothstep(.12,.3,t)*(1-smoothstep(.85,1,age));
float solid=saturate(max(cover,ember));
color=lerp(color,F.Ramp(.6),ember*(1-step(.5,F.Heat)));
float total=solid+haze*(1-solid);
float fade=frame*(1-smoothstep(.90,1,age));
return float4((color*solid+F.Ramp(.40)*.55*haze*(1-solid))/max(total,.001),total*fade);
"""

make('M_GroundFire', CODE, [('Born', 0.), ('Life', 3.), ('Ice', 0.), ('Seed', 0.), ('Kind', 0.), ('Heap', 0.)], uv, False)
u.log('GROUNDFIRE_READY')
