# 畫 preview.png 用的程式。用法：在這個資料夾裡執行 python3 make_preview.py preview.png
# 需要 Noto Sans CJK 字型（路徑寫在下面），沒有的話請改成電腦裡有的中文字型。
import sys, numpy as np, struct
sys.path.insert(0,'.')
import matplotlib; matplotlib.use('Agg')
import matplotlib.pyplot as plt
from matplotlib import font_manager as fm
from matplotlib.patches import Polygon, PathPatch
from matplotlib.path import Path
from mpl_toolkits.mplot3d.art3d import Poly3DCollection
import make_stl as M
fm.fontManager.addfont('/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc')
plt.rcParams['font.family']=fm.FontProperties(fname='/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc').get_name()
fig=plt.figure(figsize=(15,11),dpi=110)
# --- 1 上視圖
ax=fig.add_axes([0.04,0.50,0.56,0.46])
plate=M.test_plate()
def draw_cs(ax,cs,dx=0,dy=0,fc='#d9c9a8'):
    verts=[];codes=[]
    for p in cs.to_polygons():
        p=np.array(p)+[dx,dy]
        verts+=list(p)+[p[0]]; codes+=[Path.MOVETO]+[Path.LINETO]*(len(p)-1)+[Path.CLOSEPOLY]
    ax.add_patch(PathPatch(Path(verts,codes),fc=fc,ec='#333',lw=0.6))
draw_cs(ax,plate.slice(7.7))
b=plate.bounding_box(); oy=b[4]+6+3.5
for i,(a,c) in enumerate(M.SLEEVE_SET):
    for j in range(M.COPIES):
        s=M.sleeve(a,c,i+1)
        draw_cs(ax,s.slice(13.0),3.5+12*i,oy+12*j,fc='#a8c4d9')
    ax.text(3.5+12*i,oy+12*M.COPIES-1.5,'第 %d 種\n%d 條刻痕'%(i+1,i+1),ha='center',va='bottom',fontsize=9)
ax.annotate('',xy=(0,-3),xytext=(72,-3),arrowprops=dict(arrowstyle='<->',lw=0.8)); ax.text(36,-3.6,'72',ha='center',va='top',fontsize=10)
ax.annotate('',xy=(75,0),xytext=(75,28),arrowprops=dict(arrowstyle='<->',lw=0.8)); ax.text(76,14,'28',va='center',fontsize=10)
ax.text(64,oy+6,'套筒組\n五種孔徑各 2 個',fontsize=11,va='center')
ax.text(36,30.2,'試孔板（厚 8 mm）　刻的數字是那個孔的設計直徑',ha='center',fontsize=10)
ax.set_xlim(-6,96);ax.set_ylim(-8,66);ax.set_aspect('equal');ax.axis('off')
ax.set_title('all_in_one.stl 從上面看（單位 mm）',fontsize=13,loc='left')
# --- 2 套筒剖面
ax=fig.add_axes([0.62,0.50,0.36,0.46])
r=M.SLEEVE_OD/2; h=14; rr=1.5; rn=1.45; c=M.CHAMFER; S=1
def half(sign):
    pts=[(rr+c,0),(r-0.3,0),(r,0.3)]
    for i in range(3):
        z=h-1.6-1.2*(2-i); pts+=[(r,z-0.4),(r-0.4,z),(r,z+0.4)]
    pts+=[(r,h-0.3),(r-0.3,h),(rn+c,h),(rn,h-c),(rn,6),(rr,6),(rr,c)]
    return [(sign*x,z) for x,z in pts]
for sg in (1,-1): ax.add_patch(Polygon(half(sg),fc='#a8c4d9',ec='#333',lw=0.8,hatch='///'))
ax.add_patch(Polygon([(-1.35,6),(1.35,6),(1.35,19),(0,22.5),(-1.35,19)],fc='#888',ec='#222',lw=0.8))
ax.add_patch(Polygon([(-1.45,6),(1.45,6),(1.45,-6),(-1.45,-6)],fc='#c9a64a',ec='#222',lw=0.8))
for z in np.arange(-5.5,6,0.5): ax.plot([-1.45,1.45],[z-0.2,z+0.05],color='#6b5518',lw=0.6)
ax.text(2.2,20,'鐵釘（直徑 2.7）',fontsize=10,va='center')
ax.text(2.2,-4,'推桿的螺紋端（直徑 3）',fontsize=10,va='center')
ax.annotate('釘子的平頭直接\n頂在推桿端面上',xy=(0,6),xytext=(-13.5,6),fontsize=10,va='center',arrowprops=dict(arrowstyle='->',lw=0.8))
ax.annotate('刻痕：幾條就是第幾種\n有刻痕的這端插釘子',xy=(3.3,11.2),xytext=(5,17.5),fontsize=10,va='center',arrowprops=dict(arrowstyle='->',lw=0.8))
def dim(x,z0,z1,t):
    ax.annotate('',xy=(x,z0),xytext=(x,z1),arrowprops=dict(arrowstyle='<->',lw=0.8)); ax.text(x+0.3,(z0+z1)/2,t,fontsize=10,va='center')
dim(5,0,6,'6　推桿端孔深'); dim(5,6,14,'8　釘子端孔深')
ax.plot([4.2,5.4],[14,14],color='#333',lw=0.5); ax.plot([4.2,5.4],[0,0],color='#333',lw=0.5); ax.plot([4.2,5.4],[6,6],color='#333',lw=0.5)
ax.annotate('',xy=(-3.5,-8),xytext=(3.5,-8),arrowprops=dict(arrowstyle='<->',lw=0.8)); ax.text(0,-8.6,'外徑 7',ha='center',va='top',fontsize=10)
ax.plot([-3.5,-3.5],[0,-8.5],color='#333',lw=0.5); ax.plot([3.5,3.5],[0,-8.5],color='#333',lw=0.5)
ax.annotate('',xy=(-12,0),xytext=(-12,14),arrowprops=dict(arrowstyle='<->',lw=0.8)); ax.text(-12.4,10,'總長 14',fontsize=10,ha='right',va='center')
ax.plot([-12.5,-3.5],[0,0],color='#333',lw=0.5); ax.plot([-12.5,-3.5],[14,14],color='#333',lw=0.5)
ax.set_xlim(-17,19);ax.set_ylim(-11,24);ax.set_aspect('equal');ax.axis('off')
ax.set_title('套筒的剖面（列印時就是這樣直立）',fontsize=13,loc='left')
# --- 3 立體（自己做深度緩衝，避免面的前後順序畫錯）
ax=fig.add_axes([0.02,0.02,0.58,0.46])
d=open('all_in_one.stl','rb').read(); n=struct.unpack('<I',d[80:84])[0]
a=np.frombuffer(d[84:],dtype=np.dtype([('n','<f4',3),('v','<f4',(3,3)),('a','<u2')]),count=n)
az,el=np.radians(-58),np.radians(42)
right=np.array([np.cos(az),np.sin(az),0]); fwd=np.array([-np.sin(az)*np.cos(el),np.cos(az)*np.cos(el),-np.sin(el)]); up=np.cross(right,fwd)
P=a['v'].reshape(-1,3).astype(float)
X=P@right; Y=P@up; Z=P@fwd
W,H=1500,1150; sc=min((W-40)/(X.max()-X.min()),(H-40)/(Y.max()-Y.min()))
X=(X-X.min())*sc+20; Y=(Y.max()-Y)*sc+20
X=X.reshape(-1,3);Y=Y.reshape(-1,3);Z=Z.reshape(-1,3)
L=np.array([0.35,-0.45,0.82]); L/=np.linalg.norm(L)
sh=0.30+0.70*np.clip(a['n']@L,0,1)
img=np.ones((H,W,3)); zb=np.full((H,W),1e9)
base=np.array([0.86,0.80,0.66])
for i in range(len(X)):
    x,y,z=X[i],Y[i],Z[i]
    x0,x1=int(max(np.floor(x.min()),0)),int(min(np.ceil(x.max()),W-1)); y0,y1=int(max(np.floor(y.min()),0)),int(min(np.ceil(y.max()),H-1))
    if x1<x0 or y1<y0: continue
    den=(y[1]-y[2])*(x[0]-x[2])+(x[2]-x[1])*(y[0]-y[2])
    if abs(den)<1e-9: continue
    gx,gy=np.meshgrid(np.arange(x0,x1+1)+0.5,np.arange(y0,y1+1)+0.5)
    w0=((y[1]-y[2])*(gx-x[2])+(x[2]-x[1])*(gy-y[2]))/den
    w1=((y[2]-y[0])*(gx-x[2])+(x[0]-x[2])*(gy-y[2]))/den
    w2=1-w0-w1
    zz=w0*z[0]+w1*z[1]+w2*z[2]
    sub=zb[y0:y1+1,x0:x1+1]
    m=(w0>=-1e-6)&(w1>=-1e-6)&(w2>=-1e-6)&(zz<sub)
    sub[m]=zz[m]; img[y0:y1+1,x0:x1+1][m]=base*sh[i]
ax.imshow(img,interpolation='lanczos');ax.axis('off')
ax.set_title('立體預覽（由 all_in_one.stl 直接畫出來）',fontsize=13,loc='left')
# --- 4 表
ax=fig.add_axes([0.62,0.04,0.36,0.40]);ax.axis('off')
rows=[['第 %d 種'%(i+1),'%d 條'%(i+1),'%.1f'%a_,'%.1f'%c_] for i,(a_,c_) in enumerate(M.SLEEVE_SET)]
t=ax.table(cellText=rows,colLabels=['套筒','刻痕','推桿端孔徑','釘子端孔徑'],loc='upper center',cellLoc='center')
t.auto_set_font_size(False);t.set_fontsize(11);t.scale(1,1.7)
ax.set_title('套筒組的孔徑（設計值，mm）',fontsize=13,loc='left')
ax.text(0,0.42,'印出來的孔通常比設計值小 0.2 到 0.4 mm，\n所以表裡的數字比量到的直徑大是正常的。',fontsize=10,transform=ax.transAxes,va='top')
fig.savefig(sys.argv[1],facecolor='white')
