"""Creates or updates M_BigBlast (the blast itself), M_CurlSmoke (what it leaves behind)
and M_BlastVeil (what it does to the view).
Run with Unreal's PythonScript commandlet. Safe to run again."""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from toon_fire import TOON, make, uv, mel, u

NOISE = """
struct FNoise
{
  float Hash(float2 p) { return frac(sin(dot(p,float2(41.31,289.17)))*4373.5); }
  float Value(float2 p)
  {
    float2 i=floor(p), f=frac(p);
    f=f*f*(3-2*f);
    return lerp(lerp(Hash(i),Hash(i+float2(1,0)),f.x),lerp(Hash(i+float2(0,1)),Hash(i+1),f.x),f.y);
  }
} N;
float t=max(0,Clock-Born);
float b=t-Boom;
"""
# A camera-facing square, 18 m wide. Times are seconds after Boom.
BLAST = TOON + """
float t=max(0,Clock-Born);
float b=t-Boom;
float side=frac(Seed*7.3)>.5?1:-1;
float2 p=float2((UV.y-.5)*side,UV.x-.5)*18;
float r=length(p);
[branch] if(r>8.9) return 0;
float3 cream=lerp(float3(5.4,4.9,2.9),float3(3.2,4.8,5.6),Ice);
if(b<-.075)
{
  // Straight streaks of fire rush into the centre.
  float k=saturate(t/max(Boom-.075,.01));
  float2 dir=p/max(r,.001);
  float head=lerp(3.4,.3,k*k)+1.8*(F.Value(dir*5+Seed*17)-.5);
  float arc=smoothstep(.56,.64,F.Value(dir*11-Seed*5))*smoothstep(head-.1,head+.3,r)*(1-smoothstep(head+.5,head+2.2,r));
  float glow=exp(-r*r*lerp(.30,1.2,k));
  float alpha=saturate(max(arc*smoothstep(3.6,1.2,r),glow))*smoothstep(0,.03,t);
  return float4(F.Ramp(saturate(.45+.55*max(glow,arc*smoothstep(3.1,.5,r)))),alpha);
}
float y=p.y+Floor;
if(b<0)
{
  // Impact frame: two flat inks, no light at all.
  float2 dir=p/max(r,.001);
  float n=.6*F.Value(p*.62+Seed*13)+.4*F.Value(p*1.5-Seed*7);
  float ink=smoothstep(.485,.50,n+.10*exp(-r*r*.3));
  float3 maroon=lerp(float3(.19,.018,.030),float3(.018,.05,.20),Ice);
  float ragged=7.6+1.3*F.Value(dir*5+Seed*5);
  return float4(lerp(float3(.024,.018,.016),maroon,ink),1-smoothstep(ragged-.15,ragged,r));
}
// Moves on every frame. Held drawings like the film's read as a low frame rate next to a smooth game.
float d=b;
F.Boil=b*3;
float2 g=float2(p.x,y);
int now=d<.70?0:d<1.32?1:2;
float pull=smoothstep(Pillar-.15,Pillar+1.0,b), close=smoothstep(Pillar+.10,Pillar+1.05,b);
float4 body=-9, hot=-9, bite=-9, past=-9;
float u0=d-(now==0?0:now==1?.70:1.32), fresh=smoothstep(0,.09,u0);
int last=b<Pillar+1.2?now*12+12:0;
[loop] for(int j=max(0,now-1)*12;j<last;++j)
{
  int gen=j/12, i=j-gen*12;
  float4 k=F.Rand(j,Seed);
  float start=gen==0?0:gen==1?.70:1.32;
  float a=3.14159*(.03+.94*frac(k.x+i*.382)), ring=i<3?.22:.95;
  float2 dims=gen==0?float2(3.3,5.0):gen==1?float2(4.2,4.3):float2(3.4,5.2);
  float u=max(0,d-start-.06*k.z), grow=1-exp(-u*(gen==0?13:10));
  float2 c=float2(cos(a)*dims.x*(gen==1?-1:1),sin(a)*dims.y)*ring*(.72+.28*k.y)*grow*(1+.07*u)+float2((k.w-.5)*.4,.55)*u;
  c=float2(c.x*(1-.66*pull),c.y+pull*pull*(1.0+1.4*k.y)*smoothstep(.6,2.6,c.y));
  c.y=max(c.y,.7);
  float R=2.35*(.62+.45*k.z)*grow*(1+.08*u)*(1-close);
  F.Ball(g,c,R,k.w,body);
  float2 focus=float2(gen==1?-1.0:.9,dims.y*.55);
  float far=length((c-focus)/dims);
  float cool=smoothstep(.07,gen==1?.45:.58,u);
  float rh=R*(1.02-cool*(.13+.86*far));
  rh*=1-smoothstep(0,.55,pull); // Gives way as the column takes over.
  rh*=smoothstep(.25,.95,rh); // Small leftovers melt instead of popping.
  F.Ball(g,c+float2(.08,.14)*R*cool,rh,frac(k.w*3),hot);
  if(i<5&&(gen==now||fresh<1))
  {
    // One bank of shadow climbs through the white from below. Its round tops leave horns hanging.
    float rise=smoothstep(.06,gen==1?.50:.58,u);
    float rb=2.35*(.42+.30*k.w);
    float2 cb=float2((i-2)*.52*dims.x+.9*(k.x-.5),dims.y*lerp(-.45,gen==1?.95:.72,rise)+1.0*(k.y-.5)-rb+(gen==1?.5:-.5)*(i-2)*rise);
    float4 dark=-9;
    F.Ball(g,cb,rb,k.z,dark);
    dark.x=max(dark.x,min(rb*2.4-abs(g.x-cb.x),cb.y-.3*rb-g.y));
    // The shadow of the burst before draws back while the new one breaks out.
    if(gen==now) bite.x=max(bite.x,dark.x); else past.x=max(past.x,dark.x-9*fresh);
  }
}
float core=min(min(hot.x,body.x-.08),-max(bite.x,past.x));
// Each burst opens as a jagged white star.
float since=b-(now==0?0:now==1?.70:1.32);
float hit=smoothstep(0,.02,since)*(1-smoothstep(.12,.26,since));
if(hit>0)
{
  float2 o=g-float2(0,.9);
  float q=atan2(o.y,o.x)*(now==1?.95:1.27)+Seed*40+now*3.3;
  float spike=abs(frac(q+.18*sin(q*2.1))-.5)*2;
  float z=((1.6+6.2*pow(spike,1.9)*(.18+.82*F.Hash(float2(floor(q),now+3))))*(.4+.6*smoothstep(0,.09,since))-length(o))-16*(1-hit);
  z=min(z*.5,y);
  body.x=max(body.x,z); core=max(core,z);
}
float tone=lerp(.80,now==0?.60:now==1?.43:.56,smoothstep(.10,.42,u0));
tone=lerp(now==1?.60:now==2?.43:tone,tone,fresh);
// Balls of the burst before are already red.
tone-=.16*smoothstep(Pillar+.05,Pillar+.9,b);
float crease=1-smoothstep(0,1.3,body.z-body.w+.7*(F.Value(g*1.1+Seed*17)-.4));
tone-=crease*(now==1?.05:.08)+.07*(1-smoothstep(0,.5,body.x));
// The same fire is drawn up into one smooth column that thins to a thread and goes out.
float v=b-Pillar, column=-9;
if(v>0)
{
  float grow=smoothstep(0,1.0,v), end=smoothstep(1.05,2.15,v);
  float top=lerp(1.0,13,grow*(.35+.65*grow));
  float x=g.x-y*.10;
  float sway=(F.Value(float2(Seed*11,y*.55-b*4.5))-.5)*.34+(F.Value(float2(x*.9,y*1.3-b*7))-.5)*.20;
  float wide=(1.25+1.0*exp(-y*.85))*(.55+.45*grow)*(1-.97*end);
  column=min(wide-abs(x)+sway*(1-.7*end),(top-y)*.45);
  column-=3*smoothstep(2.05,2.35,v);
  body.x=max(body.x,column);
  // It starts as hot as the fire around it, then outshines it.
  core=max(core,column-lerp(.95,.30,smoothstep(.1,.8,v)));
  tone=lerp(tone,.78,smoothstep(-.3,.3,column)*smoothstep(.1,.7,v));
}
float base=.05+.22*pow(abs(p.x)/5,2)+.10*F.Value(float2(p.x*1.3,Seed*9+F.Boil*.3));
float ground=smoothstep(-.05,.10,y-base);
float glow=F.Bleed(core,.30)*smoothstep(-1.1,-.05,core);
float heat=max(tone,lerp(tone,.80,glow));
heat=lerp(heat,1.0,smoothstep(-.04,.24,core));
float solid=smoothstep(-.03,.10,body.x);
float rim=1-smoothstep(6.6,8.8,r);
float3 color=F.Ramp(min(heat,.2+.9*rim));
float fire=max(body.x,core);
float live=1-smoothstep(Pillar+1.2,Pillar+2.3,b);
float spill=saturate(F.Bleed(fire,.32)*.75+F.Bleed(fire,1.3)*.40)*live;
float3 air=F.Ramp(lerp(.30,min(.66,tone+.02),F.Bleed(fire,.40)));
// Sparks fly with every burst and drift up long after the fire is gone.
float spark=0;
[loop] for(int s=0;s<14;++s)
{
  float4 k=F.Rand(s+120,Seed);
  float late=s<5?0:s<9?.70:Pillar+.3;
  float u=b-late-.3*k.z*(s<9?0:3), span=s<9?.7+.7*k.x:1.4+1.4*k.x;
  if(u<0||u>span) continue;
  float a=3.14159*(.08+.84*k.x);
  float2 c=float2(cos(a),sin(a))*(s<9?3+7*k.y:1+4*k.y)*(1-exp(-u*2.4))+float2(.3*sin(u*4+k.z*6),.6+(s<9?1.2*u-1.6*u*u:1.1*u));
  float m=length(g-c), z=.085*(.5+k.w)*(1-smoothstep(.6*span,span,u));
  spark=max(spark,max(smoothstep(z,z*.4,m),.45*exp(-m/(z*2.2+.001))*step(.01,z)));
}
spark*=1-solid*smoothstep(.74,.9,heat);
float total=solid+spill*(1-solid);
color=(color*solid+air*spill*(1-solid))/max(total,.001);
color=lerp(color,F.Ramp(lerp(.50,.95,smoothstep(.30,.9,spark))),smoothstep(0,.45,spark)); total=max(total,spark);
total*=ground*(1-smoothstep(7.4,8.9,r));
return float4(color,total);
"""
# One curling bank of grey smoke, standing on the floor. UV.x up, UV.y across.
SMOKE = TOON + """
float t=max(0,Clock-Born);
float age=saturate(t/Life);
float side=frac(Seed*7.3)>.5?1:-1;
float d=t;
float2 p=float2((UV.y-.5)*2.5*side,UV.x*2);
float2 o=0;
float gone=smoothstep(.45,1,age);
[loop] for(int i=0;i<16;++i)
{
  float4 k=F.Rand(i,Seed);
  float x=i/15.0;
  // Climbs, then leans over and rolls in like a breaking wave.
  float2 c=float2(-.34+.26*sin(x*2.6)+.70*x*x*x*(.6+.7*Seed)+(k.x-.5)*.80*(1-x)*(1-x), .10+1.22*sin(x*2.0)*(.72+.28*k.y));
  float u=d-.14*x, g=1-exp(-max(0,u)*4.6);
  c=float2(c.x*(.5+.5*g),c.y*g)+float2(.07,.12)*d*(k.w+.3);
  F.Curl(p,c,(.46-.22*x)*(.70+.55*k.z)*g*(1+.10*d)*(1-.30*gone),k.w,x>.45?1:-1,o);
}
float3 c=lerp(float3(.40,.38,.35),float3(.155,.143,.132),o.x);
// Lit by the column while it burns.
c+=lerp(float3(.95,.26,.035),float3(.05,.32,.95),Ice)*(1-.8*o.x)*exp(-t*1.4);
float rag=F.Value(p*3.1+float2(Seed*31,-t*.6))*.65+F.Value(p*7+float2(3,-t))*.35;
float left=smoothstep(0,.16,rag+.12-1.15*gone);
float frame=(1-smoothstep(1.10,1.24,abs(p.x)))*(1-smoothstep(1.8,1.97,p.y))*smoothstep(0,.10,p.y);
return float4(c,o.y*.92*left*frame*(1-smoothstep(.85,1,age)));
"""
# A sphere around the eyes. View points away from the eye, Aim at the blast.
VEIL = NOISE + """
float3 v=normalize(-View);
float3 side=normalize(cross(float3(0,0,1),Aim)+float3(.0001,0,0));
float3 up=cross(Aim,side);
float face=dot(v,Aim);
float2 dir=normalize(float2(dot(v,side),dot(v,up))+.00001);
float3 cream=lerp(float3(4.2,3.8,2.5),float3(2.6,3.8,4.4),Ice);
float3 yellow=lerp(float3(3.6,2.1,.35),float3(.45,2.1,3.7),Ice);
float3 orange=lerp(float3(2.2,.50,.03),float3(.05,.62,2.3),Ice);
if(b<0)
{
  // Dark frame with speed lines that point at the blast.
  float on=step(-.075,b);
  float n=N.Value(dir*13+Seed*17);
  float lines=smoothstep(.70,.74,n)*(1-smoothstep(.70,.90,face+.10*N.Value(dir*31)));
  float shade=lerp(.86,.30,smoothstep(.55,.95,face));
  float3 ink=lerp(float3(.016,.008,.010),float3(.007,.010,.018),Ice);
  return float4(lerp(ink,cream*.8,lines),saturate(max(shade,lines))*on*Strength);
}
// A hard white hit, then it cools through yellow and orange while the sphere shows.
float flash=smoothstep(0,.03,b)*(.62*(1-smoothstep(.06,.17,b))+.38*(1-smoothstep(.10,.70,b)));
float toward=lerp(.55,1,smoothstep(-.4,.85,face));
float power=flash*toward;
float3 c=lerp(orange,yellow,smoothstep(.12,.38,power));
c=lerp(c,cream,smoothstep(.45,.80,power));
return float4(c,saturate(power*1.05)*.97*Strength);
"""


def aim(m):
    p = mel.create_material_expression(m, u.MaterialExpressionVectorParameter, -800, 200)
    p.set_editor_property('parameter_name', 'Aim')
    p.set_editor_property('default_value', u.LinearColor(1, 0, 0, 0))
    return {'View': mel.create_material_expression(m, u.MaterialExpressionCameraVectorWS, -800, 0), 'Aim': p}


BASE = [('Born', 0.), ('Boom', .2), ('Ice', 0.), ('Seed', 0.)]
make('M_BigBlast', BLAST, BASE + [('Pillar', 1.75), ('Floor', 1.35)], uv, False, 80.)
make('M_CurlSmoke', SMOKE, [('Born', 0.), ('Life', 3.2), ('Ice', 0.), ('Seed', 0.)], uv, False, 40.)
make('M_BlastVeil', VEIL, BASE + [('Strength', 1.)], aim, True)
u.log('BIGBLAST_READY')
