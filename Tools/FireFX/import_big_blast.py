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
float3 cream=lerp(float3(5.2,4.7,3.0),float3(3.2,4.7,5.4),Ice);
float3 orange=F.Ramp(.40), red=F.Ramp(.2);
if(b<-.075)
{
  // Straight streaks of fire rush into the centre.
  float k=saturate(t/max(Boom-.075,.01));
  float2 dir=p/max(r,.001);
  float head=lerp(3.4,.3,k*k)+1.8*(F.Value(dir*5+Seed*17)-.5);
  float arc=smoothstep(.56,.64,F.Value(dir*11-Seed*5))*smoothstep(head-.1,head+.3,r)*(1-smoothstep(head+.5,head+2.2,r));
  float thin=smoothstep(.66,.74,F.Value(dir*27+Seed*3))*smoothstep(head-.5,head-.1,r)*(1-smoothstep(head+.2,head+1.5,r));
  float glow=exp(-r*r*.42);
  float body=saturate(1.25-r/2.7);
  float3 c=lerp(red,orange,saturate(body*1.2))+F.Ramp(.6)*glow*.8;
  c=lerp(c,cream,saturate(arc*smoothstep(3.1,.5,r)+thin*.7*smoothstep(3.4,1,r)));
  float alpha=saturate(smoothstep(0,.45,body)*.9+(arc+thin)*smoothstep(3.6,1.2,r))*smoothstep(0,.03,t);
  return float4(c,alpha);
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
float ground=smoothstep(-.05,.30,y);
float2 g=float2(p.x,y);
// Three blasts burst out of each other, each with its own shape.
float2 w=float2(F.Value(g*.55+float2(Seed*31,-b*1.6)),F.Value(g*.55+float2(9-Seed*17,-b*1.4)))-.5;
float2 s=g+w*(.5+.35*b)*smoothstep(0,1.5,y);
int now=b<.70?0:b<1.32?1:2;
// From Pillar on they are drawn into a rising column and burn away in it.
float close=smoothstep(Pillar+.25,Pillar+1.15,b), pull=smoothstep(Pillar-.15,Pillar+1.0,b);
int last=b<Pillar+1.25?now*12+12:0;
[loop] for(int j=max(0,now-1)*12;j<last;++j)
{
  int gen=j/12, i=j-gen*12;
  float4 k=F.Rand(j,Seed);
  float start=gen==0?0:gen==1?.70:1.32;
  float ring=1-i/11.0;
  float q=3.14159*(.02+.96*frac(k.x+i*.382));
  float2 dims=gen==0?float2(3.7,5.4):gen==1?float2(4.6,4.7):float2(4.0,5.4);
  float2 to=float2(cos(q)*dims.x*(gen==1?-1:1),sin(q)*dims.y)*(.2+.8*ring)*(.75+.25*k.y);
  float u=b-start-.13*k.z*ring;
  float gr=1-exp(-max(0,u)*(gen==0?10:7.5));
  float2 c=to*gr+float2((k.w-.5)*.5,.55)*max(0,u);
  c=float2(c.x*(1-.62*pull),c.y+pull*pull*(1.2+1.6*k.y)*smoothstep(.6,2.6,c.y));
  c.y=max(c.y,.2);
  float size=(gen==1?2.25:1.95)*(.55+.62*k.z)*gr*(1+.16*max(0,u));
  float hot=(gen==0?1.18:gen==1?.98:1.10)-(gen==0?.95:.62)*max(0,u)*(.7+.6*k.w)-.24*ring*smoothstep(.05,.3,u);
  F.Rough=gen==1?.55:1;
  float old=smoothstep(.75,1.45,u);
  F.Puff(s,c,size,hot,k.w,saturate(max(old,close)*(.6+.8*k.y)),(gen==1?1:.55)*smoothstep(.12,.35,u)*(1-smoothstep(.65,1.05,u))*step(.25,k.x));
}
// Each burst opens with bright petals thrown outward.
float since=b-(now==0?0:now==1?.70:1.32);
float hit=smoothstep(0,.03,since)*(1-smoothstep(.08,.32,since))*(now==2?.7:1);
{
  float2 o=g-float2(0,.7);
  float turn=atan2(o.y,o.x)+(now-1)*.02*length(o);
  float f=turn*(now==1?2.2:3.4)+Seed*40+now*3.3;
  float spike=abs(frac(f)-.5)*2;
  float len=length(o);
  float reach=(1.9+5.2*pow(spike,now==1?1.6:3)*(.5+.5*F.Hash(float2(floor(f),now+3))))*(.3+.7*smoothstep(0,.12,since));
  float inner=now==0?0:reach*smoothstep(.02,.26,since);
  float z=min(reach-len,len-inner)-(1-hit)*2;
  float body=smoothstep(0,.06,z);
  F.Heat=lerp(F.Heat,(now==0?.70:.52)+.5*saturate(z*1.2),body); F.Cover=max(F.Cover,body); F.Near=max(F.Near,z);
}
// The same fire climbs into one column: slow at first, rolling upward, open at the top.
float v=b-Pillar;
F.Near-=4*smoothstep(.45,1.2,v);
if(v>0)
{
  float grow=smoothstep(0,1.05,v), end=smoothstep(1.15,2.2,v);
  float top=lerp(.6,12.5,grow*(.35+.65*grow));
  float x=g.x-y*.10-.30*sin(y*.62-b*2.6+Seed*6)*smoothstep(0,3,y);
  // Lumps travel up the edges, big ones slower than small ones.
  float big=F.Value(float2(x*.55+Seed*11,y*.62-v*3.6)), mid=F.Value(float2(x*1.5-Seed*7,y*1.35-v*5.6)), fine=F.Value(float2(x*3.4,y*2.6-v*8));
  float wide=(1.35+1.25*exp(-y*.6)+.07*y)*(.62+.38*smoothstep(0,.9,v))*(1-.40*end);
  float z=wide-abs(x)+(big-.5)*1.15+(mid-.5)*.70+(fine-.5)*.22;
  z=min(z,(top-y)*.55+(big-.5)*1.1);
  // Ends by breaking into rising tongues.
  z-=end*(.15+2.6*F.Value(float2(x*1.5+Seed*30,y*.42-v*2.4)))+smoothstep(1.95,2.35,v)*3;
  float body=smoothstep(0,.06,z);
  float tongue=F.Value(float2(x*1.25+Seed*19+.5*mid,y*.40-v*3.4));
  float h=.28+.50*saturate(z*.62)+.62*(tongue-.5)+.16*(mid-.5)-.30*end-.018*y;
  // At first it only shows where it is hotter than the fire it grows out of.
  h=max(h,F.Heat*F.Cover*(1-smoothstep(.45,1.15,v)));
  F.Heat=lerp(F.Heat,h,body); F.Cover=max(F.Cover,body); F.Near=max(F.Near,z);
}
float3 color=F.Heat>.77?lerp(F.Ramp(F.Heat),cream,saturate((F.Heat-.77)*4)):F.Ramp(F.Heat);
float cover=F.Cover*lerp(1,.35,smoothstep(.16,.02,F.Heat));
float live=1-smoothstep(Pillar+1.2,Pillar+2.3,b);
float haze=lerp(.60,.42,pull)*exp(min(0,F.Near)*1.15)*live;
// Embers rise long after the fire is gone.
float2 q=float2(p.x*1.1+Seed*8,y*1.1-b*1.7);
q.x+=.5*sin(q.y*.8+b*1.4);
float e=F.Hash(floor(q));
float2 d=frac(q)-.5+float2(e-.5,frac(e*17)-.5)*.6;
float ember=step(.52,e)*(1-smoothstep(.3,1,length(d*float2(26,17))))*smoothstep(.2,.5,b)*(1-smoothstep(Pillar+2.2,Pillar+3.5,b+e))*(1-smoothstep(3.5,6.5,abs(p.x)));
float solid=saturate(max(cover,ember));
color=lerp(color,F.Ramp(.62),ember*(1-cover));
float total=solid+haze*(1-solid);
float3 result=(color*solid+orange*.55*haze*(1-solid))/max(total,.001);
total*=ground*(1-smoothstep(7.2,8.9,r));
return float4(result,total);
"""
# One curling bank of grey smoke, standing on the floor. UV.x up, UV.y across.
SMOKE = TOON + """
float t=max(0,Clock-Born);
float age=saturate(t/Life);
float side=frac(Seed*7.3)>.5?1:-1;
float2 p=float2((UV.y-.5)*2.5*side,UV.x*2);
float2 w=float2(F.Value(p*1.7+float2(Seed*31,-t*.5)),F.Value(p*1.7+float2(9-Seed*17,-t*.45)))-.5;
float2 s=p+w*.22;
float gone=smoothstep(.40,1,age);
[loop] for(int i=0;i<17;++i)
{
  float4 k=F.Rand(i,Seed);
  float x=i/16.0;
  // Climbs, then leans over and rolls in like a breaking wave.
  float2 c=float2(-.34+.26*sin(x*2.6)+.70*x*x*x*(.6+.7*Seed)+(k.x-.5)*.95*(1-x)*(1-x), .10+1.22*sin(x*2.0)*(.72+.28*k.y));
  float R=(.42-.20*x)*(.62+.75*k.z);
  float u=t-.16*x;
  float g=1-exp(-max(0,u)*4.2);
  c=float2(c.x*(.55+.45*g),c.y*g)+float2(.06,.10)*t*(k.w+.3);
  F.Curl(s,c,R*g*(1+.10*t),k.w,x>.45?1:-1,saturate(gone*(.6+.7*k.y)));
}
float h=F.Heat;
float3 c=lerp(float3(.120,.110,.103),float3(.185,.172,.160),smoothstep(.28,.36,h));
c=lerp(c,float3(.33,.312,.288),smoothstep(.70,.78,h));
// Lit by the column while it burns.
c+=lerp(float3(.75,.20,.03),float3(.05,.28,.8),Ice)*smoothstep(.50,.70,h)*exp(-t*1.5);
float frame=(1-smoothstep(1.10,1.24,abs(p.x)))*(1-smoothstep(1.8,1.97,p.y))*smoothstep(0,.05,p.y);
return float4(c,F.Cover*lerp(.60,.90,smoothstep(.0,.5,p.y))*frame*(1-smoothstep(.70,1,age)));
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
make('M_BigBlast', BLAST, BASE + [('Pillar', 1.75), ('Floor', 1.35)], uv, False)
make('M_CurlSmoke', SMOKE, [('Born', 0.), ('Life', 3.2), ('Ice', 0.), ('Seed', 0.)], uv, False)
make('M_BlastVeil', VEIL, BASE + [('Strength', 1.)], aim, True)
u.log('BIGBLAST_READY')
