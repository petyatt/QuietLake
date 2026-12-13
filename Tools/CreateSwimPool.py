"""Rebuild the small pool materials for SwimLab using the Unreal Python commandlet."""
import unreal as u

lib = u.MaterialEditingLibrary
assets = u.EditorAssetLibrary
folder = '/Game/SwimLab/Pool'

# World units are cm. Inner dimensions and levels match FSwimPool.
COMMON = """
float3 p = (float3)Pos;
float3 eye = (float3)CameraPos;
float3 view = normalize(eye-p);
float2 edge = float2(400,200)-abs(p.xy);
float wall = min(edge.x,edge.y);
float depth = 40-p.z;
"""
WAVES = """
// Project rays obliquely so caustics also drift down the vertical walls.
float2 surfaceXY = p.xy + depth * float2(.39,.31);
float2 q = surfaceXY + 4.5*sin(surfaceXY.yx*float2(.038,.023)+T*float2(.67,-.48));
float4 dx = float4(.96,-.35,.60,.12);
float4 dy = float4(.28,.94,.80,-.99);
float4 phase = (q.x*dx+q.y*dy)*float4(.14,.103,.225,.29) - T*float4(1.44,1.11,1.88,2.21);
"""
TILE = COMMON + WAVES + """
bool bed = p.z < -109.95;
float2 tile = bed ? p.xy : float2(edge.x<edge.y ? p.y : p.x,depth);
float2 cell = tile/20.;
float2 gap = abs(frac(cell+.5)-.5)*20.;
float aa = max(.045,max(fwidth(tile.x),fwidth(tile.y))*.45);
float joint = 1.-smoothstep(.12-aa,.12+aa,min(gap.x,gap.y));
float2 hash = frac(floor(cell)*float2(.1031,.0973));
hash += dot(hash,hash.yx+19.19);
float tint = frac((hash.x+hash.y)*hash.x);
float3 ceramic = lerp(float3(.115,.55,.63),float3(.23,.67,.74),tint*.65);
float2 a = abs(p.xy);
bool lineMark = bed ? ((a.y<9. && a.x<340.) || (abs(a.x-340.)<8. && a.y<47.))
                    : (edge.x<edge.y && (a.y<8. || (abs(depth-75.)<7. && a.y<42.)) && depth>22.);
if(lineMark) ceramic=float3(.012,.105,.19);
if(!bed && depth<0.) ceramic=float3(.78,.82,.81);
if(!bed && depth<13. && depth>-5.) ceramic=float3(.018,.175,.31);
if(!bed && abs(depth-16.)<1.5) ceramic=float3(.08,.38,.55);
ceramic=lerp(ceramic,float3(.45,.74,.76),joint*.55);
// Focused light moving over the tiles, with antialiasing at long distances.
float4 bend=cos(phase)*float4(.82,.76,.42,.37);
float shear=dot(bend,dx*dy);
float jac=(1.-dot(bend,dx*dx))*(1.-dot(bend,dy*dy))-shear*shear;
float width=.13+min(.55,fwidth(jac)*.5);
float caustic=exp2(-jac*jac/(width*width))*.145/width;
float falloff = bed ? wall : min(150.-depth,max(edge.x,edge.y));
float light=(.44+.56*smoothstep(0.,26.,falloff))*(bed ? .82 : .69+.19*sign(p.y));
light*=1.+(.84*caustic+.06*cos(phase.x+phase.w))*smoothstep(0.,24.,depth);
if(bed){
    float height = max(0.,Fish.z+110.);
    float2 d = p.xy-Fish.xy-height*float2(.19,-.14);
    float2 localXY = float2(dot(d,Heading.xy),dot(d,float2(-Heading.y,Heading.x)));
    float2 s = localXY / (float2(15.,4.)+.119*height);
    light *= 1.-.70*exp2(-dot(s,s)-.021*height);
}
float3 c=ceramic*light;
float path=distance(eye,p);
if(eye.z>40.) path*=saturate(depth/max(.1,eye.z-p.z));
float3 trans=exp(-max(0.,path)*float3(.0068,.0035,.0026));
return lerp(float3(.011,.206,.307),c,trans);
"""
WATER = COMMON + WAVES + """
float4 wave=sin(phase)*float4(.026,.021,.014,.009);
float2 slope=float2(dot(wave,dx),dot(wave,dy));
float2 delta=p.xy-Fish.xy;
float radius=length(delta);
float wake=saturate(1.-abs(Fish.z-40.)/28.)*exp2(-radius*.032);
slope += wake*delta/max(1.,radius)*sin(radius*.69-T*5.8)*.11;
slope += .007*sin(q.yx*.53+T*1.72)+.009*sin(p.xy*.34-T*1.93);
float3 n=normalize(float3(slope,1));
float3 refl=reflect(-view,n);
float facing=saturate(abs(dot(n,view)));
float glint=pow(saturate(dot(refl,normalize(float3(.4,.54,.75)))),650.);
float3 sky=lerp(float3(.69,.88,.98),float3(.17,.52,.79),abs(refl.z));
float fresnel=pow(1.-facing,4.);
float rim=1.-smoothstep(0.,1.15,wall);
float spark=smoothstep(.043,.078,slope.x+.63*slope.y);
float3 c=lerp(float3(.025,.43,.54),sky,.55+3.*slope.y)+glint*3.+.28*spark+rim*.55;
float opacity=.145+.55*fresnel+glint*.45+rim*.38+spark*.16;
if(eye.z<40.){
    float window=smoothstep(.62,.73,facing);
    c=lerp(float3(.035,.31,.39)*(1.+slope.y*6.),sky,window)+spark*.18;
    opacity=.96;
}
return float4(c,saturate(opacity)*smoothstep(1.,6.,abs(eye.z-40.)));
"""
DECK = COMMON + """
float d=-wall;
float t=edge.x<edge.y?p.y:p.x;
float aa=max(.08,fwidth(t)*.54);
float3 c=float3(.55,.53,.47);
if(d<24.){
    float joint=1.-smoothstep(.14-aa,.14+aa,abs(frac(t/40.+.5)-.5)*40.);
    c=float3(.84,.825,.75)*(1.-.23*joint);
    if(d<2.) c=float3(.22,.42,.49);
} else if(d<36.){
    float grate=smoothstep(.19-aa*.27,.19+aa*.27,abs(frac(t/2.6)-.5));
    c=lerp(float3(.13,.19,.2),float3(.68,.72,.7),grate);
} else {
    float2 seams=abs(frac(p.xy/60.+.5)-.5)*60.;
    c*=.97-.20*(1.-smoothstep(.24-aa,.24+aa,min(seams.x,seams.y)));
}
return c*(.78+.09*sin(.006*p.x-.004*p.y)) * (1.-.58*smoothstep(550.,1600.,length(p.xy)));
"""
SKY = COMMON + """
return lerp(float3(.70,.87,.94),float3(.095,.36,.61),smoothstep(0.,.92,-view.z));
"""

def build(label,code,translucent=False):
    name='M_Pool'+label
    path=folder+'/'+name
    m=assets.load_asset(path) if assets.does_asset_exist(path) else u.AssetToolsHelpers.get_asset_tools().create_asset(name,folder,u.Material,u.MaterialFactoryNew())
    lib.delete_all_material_expressions(m)
    m.set_editor_property('shading_model',u.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property('two_sided',translucent or label=='Sky')
    if translucent:m.set_editor_property('blend_mode',u.BlendMode.BLEND_TRANSLUCENT)
    def node(kind,x,y,**props):
        obj=lib.create_material_expression(m,getattr(u,'MaterialExpression'+kind),x,y)
        for k,v in props.items():obj.set_editor_property(k,v)
        return obj
    pins={'Pos':node('WorldPosition',-980,-280),'CameraPos':node('CameraPositionWS',-980,-120)}
    if label in ('Tile','Water'):
        pins['T']=node('Time',-980,0)
        pins['Fish']=node('VectorParameter',-980,140,parameter_name='Fish')
    if label=='Tile':pins['Heading']=node('VectorParameter',-980,360,parameter_name='Heading')
    inputs=[]
    for key in pins:
        pin=u.CustomInput()
        pin.set_editor_property('input_name',key)
        inputs.append(pin)
    typ=u.CustomMaterialOutputType
    shader=node('Custom',-570,0,inputs=inputs,code=code,description='Pool '+label,output_type=typ.CMOT_FLOAT4 if translucent else typ.CMOT_FLOAT3)
    for key,src in pins.items():assert lib.connect_material_expressions(src,'',shader,key)
    rgb=shader
    if translucent:
        rgb=node('ComponentMask',-260,0,r=True,g=True,b=True,a=False)
        alpha=node('ComponentMask',-260,180,r=False,g=False,b=False,a=True)
        for mask in (rgb,alpha):assert lib.connect_material_expressions(shader,'',mask,'')
        assert lib.connect_material_property(alpha,'',u.MaterialProperty.MP_OPACITY)
    assert lib.connect_material_property(rgb,'',u.MaterialProperty.MP_EMISSIVE_COLOR)
    lib.recompile_material(m)
    assert assets.save_loaded_asset(m,False)
    u.log('POOL_READY '+label)

build('Tile',TILE)
build('Deck',DECK)
build('Sky',SKY)
build('Water',WATER,True)
