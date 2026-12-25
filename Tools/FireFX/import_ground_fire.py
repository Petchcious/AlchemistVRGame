"""Creates or updates M_GroundFire, the six drawn blasts of a normal snap hit.
Run with Unreal's PythonScript commandlet. Safe to run again."""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from toon_fire import TOON, make, uv, u

# UV.x runs up from the floor, UV.y across. Kind picks one of six drawn blasts.
CODE = TOON + """
float t=max(0,Clock-Born);
float age=saturate(t/Life);
// Moves on every frame. Held drawings like the film's read as a low frame rate next to a smooth game.
float d=t;
F.Boil=t*3;
float side=frac(Seed*7.3)>.5?1:-1;
float2 p=float2((UV.y-.5)*5.2*side,UV.x*4.8);
// Nothing is drawn out here, so do not spend time on it.
float edge=1-smoothstep(.66,.99,length((p-float2(0,1.2))/float2(2.6,3.6)));
[branch] if(edge<=0) return 0;
int kind=int(Kind+.5);
// Half width, height, ball size, how long it stays white, how much red body shows, how yellow it cools.
float wide=1.05, tall=2.3, ball=.80, white=.34, red=.55, gold=.2;
if(kind==1) { wide=1.10; tall=2.7; ball=.72; white=.22; red=.15; gold=1; }
if(kind==2) { wide=1.30; tall=1.8; ball=.84; white=.40; red=.80; gold=0; }
if(kind==3) { wide=.75; tall=1.9; ball=1.02; white=.55; red=.35; gold=.3; }
if(kind==4) { wide=1.30; tall=2.2; ball=.78; white=.26; red=1; gold=0; }
if(kind==5) { wide=1.45; tall=1.7; ball=.68; white=.30; red=.45; gold=.7; }
float die=smoothstep(.42,1,age);
float2 focus=float2(.22*wide,tall*.60+.12*d);
// body: the whole mass. hot: what still burns white. bite: shadows cut into it, which leaves horns.
float4 body=-9, hot=-9, bite=-9, soot=-9;
[loop] for(int i=0;i<12;++i)
{
  float4 k=F.Rand(i,Seed);
  float a=3.14159*(.03+.94*frac(k.x+i*.382));
  float ring=i<3?.25:.95;
  float late=kind==5?.22*(cos(a)*.5+.5):.05*k.z;
  float u=max(0,d-late), g=1-exp(-u*13);
  float2 c=float2(cos(a)*wide,sin(a)*tall)*ring*(.72+.28*k.y)*g*(1+.10*u);
  c+=float2((k.w-.5)*.10,.20+.16*k.y)*u;
  c.y=max(c.y,ball*.35);
  float r=ball*(.62+.45*k.z)*g*(1+.10*u);
  float gone=.40*saturate(die*1.35-.35*k.w);
  F.Ball(p,c,r*(1-gone),k.w,body);
  // The hot part shrinks up and forward out of its ball.
  // Only balls around one focus stay white, so it remains one shape.
  float far=length((c-focus)/float2(wide,tall*.8));
  float cool=smoothstep(white,white+.75,u);
  float rh=r*(1.02-cool*(.05+.80*far)-1.1*smoothstep(1.2,1.8,u));
  rh*=smoothstep(.08,.42,rh); // Small leftovers melt instead of popping.
  F.Ball(p,c+float2(.08,.14)*r*cool,rh,frac(k.w*3),hot);
  if(i<6)
  {
    // One bank of shadow climbs through the white from below. Its round tops leave horns hanging.
    float rise=smoothstep(white*.7,white+1.15,d);
    float rb=ball*(.42+.30*k.w);
    float2 cb=float2((i-2.5)*.44*wide+.3*(k.x-.5),focus.y+tall*lerp(-.95,.42,rise)+.45*ball*(k.y-.5)-rb-.18*(i-2.5)*rise);
    F.Ball(p,cb,rb,k.z,bite);
    bite.x=max(bite.x,min(rb*2.2-abs(p.x-cb.x),cb.y-.3*rb-p.y));
    // Smoke gathers in one bank low on the dark side and climbs over the fire as it cools.
    float in2=smoothstep(white+.05,white+.9,u-.08*i);
    float2 bank=float2(-wide*(1.05-.17*i),.10+.13*tall*k.y+.05*i)+float2(.45*die+.10*k.z,.30+tall*(.35+.5*k.x)*die)*u*.6;
    F.Ball(p,bank-float2(.3,.4)*(1-in2),ball*(.52+.30*k.w)*(.4+.6*in2+.35*die)-.4*(1-in2),k.y,soot);
  }
}
// A second burst breaks through while the first one reddens.
float v=d-.46;
if(v>0)
{
  [loop] for(int n=0;n<5;++n)
  {
    float4 k=F.Rand(n+70,Seed);
    float g=1-exp(-v*14), cool=smoothstep(.12,.75,v+.2*k.x);
    float2 c=float2(.45*wide+(k.x*2-1)*wide*.55,tall*(.35+.5*k.y))*(.5+.5*g)+float2(0,.35)*v;
    float r=ball*(.55+.40*k.z)*g*(1-saturate(die*1.2-.2*k.w));
    F.Ball(p,c,r*1.12,k.w,body);
    F.Ball(p,c+float2(.1,.12)*cool,r*(1-cool)*(1+.2*cool),k.z,hot);
  }
}
float core=min(min(hot.x,body.x-.02),-bite.x);
// First drawings: a white star that stabs out of the floor.
float hit=smoothstep(0,.02,t)*(1-smoothstep(.10,.17,t));
if(hit>0)
{
  float2 o=p-float2(0,.25);
  float q=atan2(o.y,o.x)*(kind==3?1.45:1.15)+Seed*40;
  float spike=1-abs(frac(q+.18*sin(q*2.1))-.5)*2;
  float z=((.60+2.5*pow(1-spike,1.9)*(.18+.82*F.Hash(float2(floor(q+.5),3))))*(.5+.5*smoothstep(0,.06,t))-length(o))-4*(1-hit);
  z=min(z*.5,p.y);
  body.x=max(body.x,z); core=max(core,z);
}
if((kind==1||kind==4)&&t<.30)
{
  // One beam shoots out at an angle.
  float2 e=normalize(float2(.42,1));
  float along=dot(p,e), off=abs(dot(p,float2(e.y,-e.x)));
  float z=min(.20*(1-smoothstep(.10,.30,t))*(1-along*.12)-off,min(along,t*70-along));
  body.x=max(body.x,z); core=max(core,z);
}
// Everything stands on the floor in a shallow curve, not on a ruled line.
float base=.05+.10*pow(abs(p.x)/1.7,2)+.05*F.Value(float2(p.x*3,Seed*9+F.Boil*.3));
float ground=smoothstep(-.03,.05,p.y-base);
// Paint: the body in one flat tone, soft creases between its balls, then the white part and its glow.
float tone=lerp(lerp(.80,lerp(.43,.35,smoothstep(.8,1.5,d)),smoothstep(white,white+.45,d)),.80,gold*(1-smoothstep(.9,1.7,d)));
// Burnt out: round dark smoke, lighter toward the crown of each ball.
tone=lerp(tone,.13+.08*smoothstep(0,.5,body.z-body.w)*saturate(.35+p.y/tall)*(1-.6*die),smoothstep(.38,.66,age));
float crease=1-smoothstep(0,.42,body.z-body.w+.22*(F.Value(p*3.1+Seed*17)-.4));
tone-=crease*lerp(.04,.10,gold)*smoothstep(.22,.55,tone)+.07*(1-smoothstep(0,.16,body.x));
// Smoke lumps catch the fire on top and stay dark in their creases.
float dark=smoothstep(-.03,.10,soot.x)*smoothstep(white+.1,white+.6,d);
float lump=.10+.13*smoothstep(.02,.30,soot.z-soot.w)*(1-die)+.05*smoothstep(.30,0,soot.x);
tone=lerp(tone,lump,dark*(.65+.35*max(red,die)));
float glow=F.Bleed(core,.10);
glow*=smoothstep(-.35,-.02,core);
float heat=max(tone,lerp(tone,.80,glow));
heat=lerp(heat,1.0,smoothstep(-.015,.075,core));
// The end tears open from below and thins out.
float rag=F.Value(p*float2(1.5,.95)+float2(Seed*31,-t*1.1))*.65+F.Value(p*float2(3.4,2.2)+float2(5,-t*1.7))*.35;
float all=max(body.x,soot.x)-1.15*smoothstep(.52,1,age)*(rag+.25*smoothstep(1.6,0,p.y));
float solid=smoothstep(-.01,lerp(.035,.22,smoothstep(.45,.8,age)),all)*(1-.55*smoothstep(.55,.9,age));
float3 color=F.Ramp(min(heat,.2+.9*edge));
// Light spills into the air: yellow at the edge, orange, then red.
float fire=max(body.x,core);
float power=(1-smoothstep(.34,.72,age))*smoothstep(0,.04,t);
float spill=F.Bleed(fire,.10)*.75+F.Bleed(fire,.42)*.38;
float3 air=F.Ramp(lerp(.30,min(.66,tone+.02),F.Bleed(fire,.14)));
spill=saturate(spill)*power;
// Sparks fly off in arcs. Bright dot, soft glow.
float spark=0;
[loop] for(int s=0;s<11;++s)
{
  float4 k=F.Rand(s+120,Seed);
  float u=t-.05-.5*k.z*step(.5,k.w);
  if(u<0||u>.5+k.x) continue;
  float a=3.14159*(.08+.84*k.x);
  float2 c=float2(cos(a),sin(a))*(1.0+3.2*k.y)*(1-exp(-u*2.6))+float2(.12*sin(u*7+k.z*6),.5-1.1*u*u*.4);
  float m=length(p-c), z=.030*(.5+k.w)*(1-smoothstep(.3+.6*k.x,.5+k.x,u));
  spark=max(spark,max(smoothstep(z,z*.4,m),.45*exp(-m/(z*2.2+.001))*step(.004,z)));
}
spark*=1-solid*smoothstep(.74,.9,heat);
float total=solid+spill*(1-solid);
color=(color*solid+air*spill*(1-solid))/max(total,.001);
color=lerp(color,F.Ramp(lerp(.50,.95,smoothstep(.30,.9,spark))),smoothstep(0,.45,spark)); total=max(total,spark);
return float4(color,total*edge*ground*(1-smoothstep(.93,1,age)));
"""

make('M_GroundFire', CODE, [('Born', 0.), ('Life', 3.), ('Ice', 0.), ('Seed', 0.), ('Kind', 0.), ('Heap', 0.)], uv, False, 30.)
u.log('GROUNDFIRE_READY')
