# Draws the mouse pointer, a plate gauntlet with a pointing finger, into port/assets/prompts.png: cells 24-63 of the atlas
# (128x128 each, port/host/prompts.c). Our own 3D model, built and rendered here with Blender; nothing comes from the disc.
# Styles (the Cursor setting): steel, gilded, blackened, painted. Colours: none yet (steel), yellow, blue, red, green.
# Each style has 5 colours simplified for small sizes (bigger rivets and edges), then 5 in full detail.
# usage: python gen_cursor_art.py <prompts.png>      (needs bpy, numpy and Pillow; about 5 minutes; the rest is kept)
# One picture: python gen_cursor_art.py <style> <colour> <out.png> <size> <samples> [small]
import sys
STYLES, COLOURS = ("steel", "gilded", "black", "painted"), ("steel", "yellow", "blue", "red", "green")
N, POINT, FIRST = 128, 6, 24   # cell size, where the fingertip goes in the cell, the first cell


def cell(path):
    """the rendered hand on a dark outline, reduced to N x N with the fingertip at POINT, POINT"""
    from PIL import Image, ImageFilter
    import numpy as np
    a = Image.open(path).convert("RGBA")
    k = a.width / N
    edge = a.getchannel("A").filter(ImageFilter.GaussianBlur(1.3 * k)).point(lambda x: min(255, max(0, x - 20) * 6))
    out = Image.new("RGBA", a.size, (8, 7, 9, 0))
    out.putalpha(edge)
    out.alpha_composite(a)
    ys, xs = np.nonzero(np.asarray(edge) > 128)
    i = np.argmin(xs + ys)
    w = (max(xs.max() - xs[i], ys.max() - ys[i]) + 1) * N / (N - POINT - 2)
    x0, y0 = xs[i] - POINT * w / N, ys[i] - POINT * w / N
    return out.convert("RGBa").transform((N * 4, N * 4), Image.EXTENT, (x0, y0, x0 + w, y0 + w), Image.BICUBIC) \
              .resize((N, N), Image.LANCZOS).convert("RGBA")


def atlas(path, renders=None):
    from PIL import Image
    import os, subprocess, tempfile
    folder = renders or tempfile.mkdtemp()
    old = Image.open(path).convert("RGBA").crop((0, 0, N * 8, N * 3))
    new = Image.new("RGBA", (N * 8, N * 8), (0, 0, 0, 0))
    new.paste(old, (0, 0))
    at = FIRST
    for style in STYLES:
        for size in ("small", "big"):
            for colour in COLOURS:
                f = os.path.join(folder, "%s_%s_%s.png" % (style, colour, size))
                if not os.path.exists(f):
                    subprocess.check_call([sys.executable, __file__, style, colour, f, "512", "20", size])
                new.paste(cell(f), (at % 8 * N, at // 8 * N))
                at += 1
    new.save(path, optimize=True)


if len(sys.argv) < 6:
    atlas(*sys.argv[1:3])
    sys.exit()

# ---- one picture ----
import bpy, math, random
from mathutils import Vector as V, Matrix
FIN, COL, OUT = sys.argv[1:4]; RES=int(sys.argv[4]); SAM=int(sys.argv[5]); SMALL='small' in sys.argv
random.seed(4)
bpy.ops.wm.read_factory_settings(use_empty=True); sc=bpy.context.scene
HERO={'steel':(.36,.40,.46),'yellow':(1.,.52,.02),'blue':(.012,.10,.95),'red':(.80,.010,.008),'green':(.012,.45,.05)}[COL]
def mat(name,base,rough,metal=1.,dirt=.6,scr=.5,coat=0,dark=.6,emit=0):
    m=bpy.data.materials.new(name); m.use_nodes=True; n=m.node_tree.nodes; l=m.node_tree.links; b=n['Principled BSDF']
    b.inputs['Metallic'].default_value=metal; b.inputs['Coat Weight'].default_value=coat; b.inputs['Coat Roughness'].default_value=.12
    b.inputs['Emission Color'].default_value=(*base,1); b.inputs['Emission Strength'].default_value=emit
    tc=n.new('ShaderNodeTexCoord'); no=n.new('ShaderNodeTexNoise'); no.inputs['Scale'].default_value=5; no.inputs['Detail'].default_value=8; no.inputs['Roughness'].default_value=.65
    l.new(tc.outputs['Object'],no.inputs['Vector'])
    r=n.new('ShaderNodeValToRGB'); r.color_ramp.elements[0].position=.36; r.color_ramp.elements[1].position=.56
    r.color_ramp.elements[0].color=(*[c*dark for c in base],1); r.color_ramp.elements[1].color=(*base,1); l.new(no.outputs[0],r.inputs[0])
    ao=n.new('ShaderNodeAmbientOcclusion'); ao.inputs['Distance'].default_value=.16; ao.samples=8
    ar=n.new('ShaderNodeValToRGB'); ar.color_ramp.elements[0].position=.3; ar.color_ramp.elements[1].position=.85; ar.color_ramp.elements[0].color=(1-dirt,)*3+(1,)
    l.new(ao.outputs['AO'],ar.inputs[0]); mx=n.new('ShaderNodeMix'); mx.data_type='RGBA'; mx.blend_type='MULTIPLY'; mx.inputs[0].default_value=1
    l.new(r.outputs[0],mx.inputs[6]); l.new(ar.outputs[0],mx.inputs[7]); l.new(mx.outputs[2],b.inputs['Base Color'])
    rr=n.new('ShaderNodeMapRange'); rr.inputs[1].default_value=.35; rr.inputs[2].default_value=.65; rr.inputs[3].default_value=rough+.16; rr.inputs[4].default_value=rough; l.new(no.outputs[0],rr.inputs[0]); l.new(rr.outputs[0],b.inputs['Roughness'])
    if scr:   # fine scratches: noise stretched one way
        mp=n.new('ShaderNodeMapping'); mp.inputs['Scale'].default_value=(3,60,30); mp.inputs['Rotation'].default_value=(.3,.5,.4); s2=n.new('ShaderNodeTexNoise'); s2.inputs['Scale'].default_value=1.5; s2.inputs['Detail'].default_value=3
        l.new(tc.outputs['Object'],mp.inputs[0]); l.new(mp.outputs[0],s2.inputs['Vector'])
        ad=n.new('ShaderNodeMath'); ad.operation='ADD'; l.new(s2.outputs[0],ad.inputs[0]); l.new(no.outputs[0],ad.inputs[1])
        bp=n.new('ShaderNodeBump'); bp.inputs['Strength'].default_value=scr*.35; bp.inputs['Distance'].default_value=.02; l.new(ad.outputs[0],bp.inputs['Height']); l.new(bp.outputs[0],b.inputs['Normal'])
    return m
steel=mat('steel',(.56,.57,.60),.21,dirt=.8,dark=.5); gold=mat('gold',(.95,.58,.17),.26,dirt=.75); black=mat('black',(.075,.078,.09),.30,scr=.7)
hero=mat('hero',HERO,.26,metal=.92,coat=.6,dirt=.7,dark=.55,emit=.035 if COL!='steel' else 0)
leather=mat('leather',(.10,.045,.022),.6,metal=0,dirt=.8); dark=mat('dark',(.03,.03,.034),.45,metal=.8,dirt=.8)
# plate, edge band, cuff panel, cuff band, rope, rivets, back-of-hand band
P={'steel':(steel,steel,hero,steel,steel,steel,hero),'gilded':(steel,gold,hero,gold,gold,gold,hero),
   'black':(black,hero,black,hero,steel,steel,hero),'painted':(hero,steel,hero,steel,steel,steel,steel)}[FIN]
PLATE,EDGE,PANEL,CBAND,ROPE,RIVET,HBAND=P
root=bpy.data.objects.new('root',None); sc.collection.objects.link(root)
def surf(f,nu,nv,mats,mf=None,th=.03,split=35):
    vs=[f(i/nu*2-1,j/nv) for j in range(nv+1) for i in range(nu+1)]; W=nu+1
    fs=[(j*W+i,j*W+i+1,j*W+W+i+1,j*W+W+i) for j in range(nv) for i in range(nu)]
    me=bpy.data.meshes.new('p'); me.from_pydata(vs,[],fs); me.update()
    for m in mats: me.materials.append(m)
    if mf:
        for k,p in enumerate(me.polygons): p.material_index=mf(((k%nu)+.5)/nu*2-1,(k//nu+.5)/nv)
    me.shade_smooth(); o=bpy.data.objects.new('p',me); sc.collection.objects.link(o); o.parent=root
    s=o.modifiers.new('s','SOLIDIFY'); s.thickness=th; s.offset=1
    b=o.modifiers.new('b','BEVEL'); b.width=.010; b.segments=2; b.limit_method='ANGLE'; b.angle_limit=.9
    e=o.modifiers.new('e','EDGE_SPLIT'); e.split_angle=math.radians(split); return o
def ell(p,r,m,n=None,q=None):
    bpy.ops.mesh.primitive_uv_sphere_add(segments=16,ring_count=10,radius=1,location=p); o=bpy.context.object; o.scale=r; o.data.materials.append(m); o.parent=root; o.data.shade_smooth()
    if q: o.rotation_mode='QUATERNION'; o.rotation_quaternion=q
    elif n: o.rotation_mode='QUATERNION'; o.rotation_quaternion=V(n).to_track_quat('Z','Y')
    return o
RV=1.5 if SMALL else 1
def rivet(p,n,r=.048): ell(V(p)+V(n).normalized()*.028,(r*RV,r*RV,r*.75*RV),RIVET,n=n)
def bar(a,b,ra,rb,m):
    a=V(a);b=V(b); k=10
    for i in range(k+1): ell(a+(b-a)*(i/k),(ra+(rb-ra)*i/k,)*3,m)
def fplate(p,d,up,L,r0,r1,arc=118,scoop=.10,lip=.034,tip=False,rv=True,band=.10):
    """a finger plate: an arch of radius r0..r1 along d; its front edge is scooped, with a rolled lip"""
    p=V(p); d=V(d).normalized(); up=V(up); up=(up-d*up.dot(d)).normalized(); s=d.cross(up); A=math.radians(arc)
    def f(u,v):
        a=u*A
        if tip:
            t=v*math.pi/2; r=r0*max(.02,math.cos(t)**.62); return p+d*(L*math.sin(t)**1.0)+s*(r*math.sin(a))+up*(r*math.cos(a)*.95-.06*v*v)
        r=r0+(r1-r0)*v+.020*math.sin(v*math.pi); y=v*L-scoop*v*(1-math.cos(a))*.5
        r+=lip*max(0,1-(1-v)*L/.05)
        return p+d*y+s*(r*math.sin(a))+up*(r*math.cos(a))
    bw=band*(1.5 if SMALL else 1)
    surf(f,44,28,[PLATE,EDGE],(lambda u,v:1 if (not tip and (1-v)*L<bw) else 0) if EDGE is not PLATE else None,th=.022)
    if rv:
        for sg in (-1,1):
            a=sg*math.radians(66); n=s*math.sin(a)+up*math.cos(a); rivet(p+d*(L*.24)+n*(r0+.012),n,.040)
# --- the hand's own axes: F to the fingertips, N out of the back of the hand, S from the first finger to the last
F=V((-1,0,0)); th=math.radians(50); N=V((0,math.cos(th),math.sin(th))); S=V((0,-math.sin(th),math.cos(th)))
H=lambda f,s,n: F*f+S*s+N*n
# --- pointing finger
ix=-.74; d=(F+N*.05).normalized()
bar(H(.4,ix,0),H(2.25,ix,.07),.19,.14,leather)
q=H(.32,ix,-.05)
fplate(q+d*1.62,d,N,.52,.205,.05,tip=True,arc=125,rv=False)
fplate(q+d*1.20,d,N,.50,.238,.215)
fplate(q+d*.74,d,N,.54,.262,.240)
fplate(q+d*.04,d,N,.76,.262,.262)
# --- the other three fingers, folded into the palm: knuckle, first joint down, second joint back under, tip hidden
for i,(s,f,k) in enumerate(((-.23,.44,1.0),(.27,.36,.97),(.73,.20,.88))):
    d1=(F*.60-N*.80).normalized(); u1=F*.80+N*.60; d2=(-F*.84-N*.54).normalized(); u2=F*.54-N*.84; d3=(-F*.70+N*.71).normalized()
    a=H(f,s,-.04); b=a+d1*(.74*k); c=b+d2*(.52*k)
    bar(a,b,.20*k,.19*k,leather); bar(b,c,.19*k,.17*k,leather); bar(c,c+d3*(.30*k),.16*k,.14*k,leather)
    fplate(c-d2*(.10*k),d3,-F*.4-N,.40*k,.200*k,.175*k,rv=False)
    fplate(b+d2*(.10*k),d2,u2,.46*k,.232*k,.215*k,rv=False)
    fplate(b-d1*(.14*k)+d2*(-.02),(d1+d2).normalized(),(u1+u2),.34*k,.262*k,.240*k,rv=False,scoop=.04)   # the bent joint
    fplate(a+d1*(.30*k),d1,u1,.42*k,.262*k,.255*k)
    fplate(a-d1*(.10*k),(F*.80-N*.60),N*.85+F*.55,.42*k,.268*k,.270*k,rv=False)
# --- thumb, behind the hand
t0=H(-.35,-.85,-.35); td=(F*.95-N*.45-S*.05).normalized()
bar(t0,t0+td*1.0,.2,.16,leather); fplate(t0+td*.75,td,-S+N*.3,.50,.20,.05,tip=True,rv=False); fplate(t0+td*.28,td,-S+N*.3,.55,.235,.21,rv=False)
# --- back of the hand: knuckle plate, middle plate, wrist plate
kn=[-.74,-.23,.27,.73]
def hand(f0,f1,w0,w1,h0,h1,bump,scal,lift,band,mats,arc=89,off=-.24):
    A=math.radians(arc); L=f1-f0
    def f(u,v):
        a=u*A; w=w0+(w1-w0)*v; h=h0+(h1-h0)*v; s=w*math.sin(a)
        kb=max(math.exp(-((s-k)/.17)**2) for k in kn)
        x=f0+L*v+scal*v*(kb-.35)-.16*v*max(0,s-.1)-.06*v*max(0,-s-.5)
        n=off+h*max(0,math.cos(a))**.55+bump*kb*v**2+lift+.02*max(0,1-(1-v)*L/.05)
        return H(x,s-.0,n)
    surf(f,120,40,mats,(lambda u,v:1 if (1-v)*L<band else 0) if band else None,th=.03)
    return f
bar(H(-.7,-.35,-.25),H(.3,-.4,-.22),.40,.36,leather); bar(H(-.7,.35,-.25),H(.2,.35,-.25),.36,.34,leather)
b=.13*(1.4 if SMALL else 1)
k1=hand(-.10,.62,.99,1.01,.60,.50,.10,.15,.0,b,[PLATE,EDGE])
k2=hand(-.52,.16,.90,1.00,.62,.62,.05,.10,.035,.17*(1.3 if SMALL else 1),[PLATE,HBAND])
k3=hand(-1.00,-.24,.80,.92,.62,.64,.0,.05,.075,b,[PLATE,EDGE])
def rv_on(f,u,v,r=.048):
    e=.01; p=f(u,v); n=(f(u+e,v)-f(u-e,v)).cross(f(u,v+e)-f(u,v-e))
    if n.dot(N)<0 and n.z<0: n=-n
    if n.z<0: n=-n
    rivet(p+n.normalized()*.02,n,r)
for u in ((-.52,-.12,.2,.52) if not SMALL else (-.3,.35)): rv_on(k2,u,.87)
for u in (-.5,-.1,.3,.62): rv_on(k3,u,.86)
for u in (-.45,-.13,.17,.47): rv_on(k1,u,.60,.040)
# --- cuff: a flared bell with a pointed end, a riveted border and a roped edge
A2=math.radians(180); cL=1.22
def cuff(u,v,o=0):
    a=u*A2; t=max(v,0)**1.35; ry=.78+.46*t+o; rn=.62+.40*t+o
    pt=.34*max(0,1-abs(a-.35)/1.5)**1.2
    x=-.86-(cL+pt)*v
    return H(x,ry*math.sin(a),rn*math.cos(a)-.24-.04*v)
cb=.74
surf(cuff,150,60,[PANEL,CBAND],lambda u,v:1 if v>cb+(-.05 if SMALL else 0) else 0,th=.035)
surf(lambda u,v:cuff(u,cb-.02+(1-cb+.02)*v,.030+.012*math.sin(v*math.pi)),150,10,[CBAND],th=.03)
surf(lambda u,v:cuff(u,-.03+.17*v,.105+.02*math.sin(v*math.pi)),120,10,[EDGE if FIN!='painted' else steel],th=.035)
for i in range(18):
    u=-1+2*i/18; rv_on(lambda a,b:cuff(a,b,.05),u,.90,.052)
if not SMALL:
    for i in range(12): rv_on(lambda a,b:cuff(a,b,.13),-1+2*i/12,.055,.045)
n=54 if SMALL else 92
for i in range(n):
    u=-1+2*i/n; p=cuff(u,1.0,.02); q1=cuff(u+.01,1.0,.02); t=(q1-p).normalized(); out=(cuff(u,1,.1)-cuff(u,1,0)).normalized()
    ell(p,(.062 if not SMALL else .075,.062 if not SMALL else .075,.085 if not SMALL else .12),ROPE,n=(t+F*.75+out*.25))
# inside of the cuff
surf(lambda u,v:cuff(u,.05+.93*v,-.05),60,10,[dark],th=.01)
# --- pose: the photo-like side view, turned so the finger points up and to the left
root.matrix_world=Matrix.Rotation(math.radians(-41),4,'Z')@Matrix.Rotation(math.radians(8),4,'Y')
bpy.context.view_layer.update()
cam=bpy.data.objects.new('c',bpy.data.cameras.new('c')); sc.collection.objects.link(cam); cam.data.type='ORTHO'; cam.data.ortho_scale=5.3; cam.location=(-.05,-.1,9); sc.camera=cam
def area(loc,size,e,col,sy=None):
    l=bpy.data.lights.new('l','AREA'); l.size=size; l.energy=e; l.color=col
    if sy: l.shape='RECTANGLE'; l.size_y=sy
    o=bpy.data.objects.new('l',l); o.location=loc; sc.collection.objects.link(o); o.rotation_euler=(-V(loc)).to_track_quat('-Z','Y').to_euler()
area((-3,6,4.5),2.0,900,(1,.97,.92),5); area((6,1,3),1.2,420,(.70,.82,1),4); area((-6,-3,3),1.5,260,(1,.80,.60),3); area((1,-1,9),1.0,110,(1,1,1))
w=bpy.data.worlds.new('w'); sc.world=w; w.use_nodes=True; n=w.node_tree.nodes; l=w.node_tree.links
tc=n.new('ShaderNodeTexCoord'); no=n.new('ShaderNodeTexNoise'); no.inputs['Scale'].default_value=1.7; r=n.new('ShaderNodeValToRGB')
r.color_ramp.elements[0].position=.40; r.color_ramp.elements[1].position=.62; r.color_ramp.elements[0].color=(.02,.022,.026,1); r.color_ramp.elements[1].color=(.80,.84,.88,1)
l.new(tc.outputs['Generated'],no.inputs['Vector']); l.new(no.outputs[0],r.inputs[0]); l.new(r.outputs[0],n['Background'].inputs['Color']); n['Background'].inputs['Strength'].default_value=.55
sc.render.engine='CYCLES'; sc.cycles.samples=SAM; sc.cycles.use_denoising=True; sc.cycles.max_bounces=4; sc.render.film_transparent=True
sc.render.resolution_x=sc.render.resolution_y=RES; sc.view_settings.view_transform='Standard'
sc.render.image_settings.file_format='PNG'; sc.render.image_settings.color_mode='RGBA'; sc.render.filepath=OUT; bpy.ops.render.render(write_still=True)
