# 畫 spool_preview.png 用的程式。用法：在這個資料夾裡執行 python3 make_spool_preview.py
# 需要 Noto Sans CJK 字型（路徑寫在下面），沒有的話請改成電腦裡有的中文字型。
# 圖是把捲收軸沿著中心線剖開、橫著放：左邊是釘子端，右邊是馬達端。
import numpy as np
import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt
from matplotlib import font_manager as fm
from matplotlib.patches import PathPatch, Rectangle, Polygon
from matplotlib.path import Path
import make_stl as M

FONT = '/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc'
fm.fontManager.addfont(FONT)
plt.rcParams['font.family'] = fm.FontProperties(fname=FONT).get_name()
plt.rcParams['hatch.color'] = '#86a9c2'
plt.rcParams['hatch.linewidth'] = 0.5
BOX = dict(fc='white', ec='none', pad=1.5)      # 壓在剖面線上的字要有白底才看得清楚

L = M.SPOOL_LEN
TOP = L + M.NECK_LEN
R = M.SPOOL_OD / 2
GAP_MOTOR = 10.0        # 捲紙帶那一段的端面到馬達板
GAP_SUPPORT = 3.0       # 釘子端的端面到支撐片
PLATE_T = 3.0           # 兩片木片的厚度
SHAFT_OUT = 7.0         # 馬達軸從馬達板露出來的長度（估的）
NAIL_LEN = 50.0

fig = plt.figure(figsize=(15, 8.6), dpi=110)
ax = fig.add_axes([0.02, 0.02, 0.96, 0.92])

# 剖面：把模型轉成橫的，再從中間切開
sec = M.spool().rotate((0, 0, 90)).rotate((0, 90, 0)).slice(0)
verts = []
codes = []
for p in sec.to_polygons():
    p = np.array(p)
    verts += list(p) + [p[0]]
    codes += [Path.MOVETO] + [Path.LINETO] * (len(p) - 1) + [Path.CLOSEPOLY]
ax.add_patch(PathPatch(Path(verts, codes), fc='#cfe0ec', ec='#86a9c2', lw=0, hatch='///'))
ax.add_patch(PathPatch(Path(verts, codes), fc='none', ec='#333', lw=0.9))

# 釘子
n0 = M.SPOOL_NAIL_DEPTH - NAIL_LEN
ax.add_patch(Polygon([(M.SPOOL_NAIL_DEPTH, -1.35), (n0 + 3, -1.35), (n0, 0), (n0 + 3, 1.35), (M.SPOOL_NAIL_DEPTH, 1.35)],
                     fc='#888', ec='#222', lw=0.8))
# 支撐片、馬達板、馬達
ax.add_patch(Rectangle((-GAP_SUPPORT - PLATE_T, -17), PLATE_T, 17 - 1.4, fc='#d9c9a8', ec='#333', lw=0.8))
ax.add_patch(Rectangle((-GAP_SUPPORT - PLATE_T, 1.4), PLATE_T, 10, fc='#f1e9d6', ec='#999', lw=0.6, ls='--'))
m0 = L + GAP_MOTOR
ax.add_patch(Rectangle((m0, -16), PLATE_T, 16 - 4.5, fc='#d9c9a8', ec='#333', lw=0.8))
ax.add_patch(Rectangle((m0, 4.5), PLATE_T, 40 - 4.5, fc='#d9c9a8', ec='#333', lw=0.8))
ax.add_patch(Rectangle((m0 + PLATE_T, -6), 19, 28, fc='#c8c8c8', ec='#333', lw=0.8))
ax.add_patch(Rectangle((m0 - SHAFT_OUT, -2.5), SHAFT_OUT + PLATE_T, 5, fc='#c9a64a', ec='#222', lw=0.8))
ax.plot([-18, m0 + 26], [0, 0], color='#555', lw=0.5, ls='-.')


def hdim(x0, x1, y, t, above=True):
    ax.annotate('', xy=(x0, y), xytext=(x1, y), arrowprops=dict(arrowstyle='<->', lw=0.8))
    ax.text((x0 + x1) / 2, y + (0.5 if above else -0.5), t, ha='center', va='bottom' if above else 'top', fontsize=10)


def ext(x, y0, y1):
    ax.plot([x, x], [y0, y1], color='#333', lw=0.5)


# 上面的尺寸
ext(0, R, 23); ext(L, R, 23); ext(TOP, 7, 23)
hdim(0, L, 22, '捲紙帶的一段 %g' % L)
hdim(L, TOP, 22, '頸部 %g' % M.NECK_LEN)
ax.annotate('間隙 %g（頸部的端面到馬達板）' % (m0 - TOP), xy=(TOP + 1, -8.5), xytext=(TOP + 1, -30), fontsize=10, ha='center', va='top',
            arrowprops=dict(arrowstyle='->', lw=0.7))
ext(0, R, 29); ext(TOP, 23, 29)
hdim(0, TOP, 28, '總長 %g（列印時的高度）' % TOP)
# 下面的尺寸
ext(0, -R, -21); ext(M.SPOOL_NAIL_GRIP, -1.5, -21); ext(M.SPOOL_NAIL_DEPTH, -1.8, -26)
hdim(0, M.SPOOL_NAIL_GRIP, -20, '塞緊 %g\n孔徑 %g' % (M.SPOOL_NAIL_GRIP, M.SPOOL_NAIL_HOLE), above=False)
ext(0, -21, -26)
hdim(0, M.SPOOL_NAIL_DEPTH, -25.5, '釘子孔總深 %g（裡面這一段孔徑 %g，放鬆）' % (M.SPOOL_NAIL_DEPTH, M.SPOOL_NAIL_CLEAR), above=False)
ext(n0, -1, -21); ext(-GAP_SUPPORT, -17, -31)
hdim(n0, 0, -20, '', above=False)
ax.text(n0 - 0.5, -20, '釘子露出 %g' % -n0, ha='right', va='center', fontsize=10)
ax.text(-GAP_SUPPORT / 2, -31.3, '間隙 %g' % GAP_SUPPORT, ha='center', va='top', fontsize=9.5)
ext(TOP - M.SPOOL_SHAFT_DEPTH, -3, -21); ext(TOP, -7, -21)
hdim(TOP - M.SPOOL_SHAFT_DEPTH, TOP, -20, '軸孔深 %g' % M.SPOOL_SHAFT_DEPTH, above=False)
# 直徑
ax.annotate('', xy=(46, -R), xytext=(46, R), arrowprops=dict(arrowstyle='<->', lw=0.8))
ax.text(47, 6, '外徑 %g' % M.SPOOL_OD, va='center', fontsize=10, bbox=BOX)
ax.annotate('頸部外徑 %g' % M.NECK_OD, xy=(L + 5, 7), xytext=(L - 18, 12.5), fontsize=10, bbox=BOX,
            arrowprops=dict(arrowstyle='->', lw=0.7))
# 說明
ax.annotate('馬達軸孔：圓的削掉兩側\n直徑 %.1f、削平面之間 %.1f\n（先猜的，等試配片的結果）' % (M.SPOOL_SHAFT_HOLE, M.SHAFT_FLAT + M.SPOOL_SHAFT_HOLE - M.SHAFT_D),
            xy=(TOP - 5, -2.6), xytext=(L - 36, -11.5), fontsize=10, va='center', bbox=BOX, linespacing=1.4,
            arrowprops=dict(arrowstyle='->', lw=0.7))
ax.annotate('馬達軸\n（估計從馬達板\n露出 %g）' % SHAFT_OUT, xy=(m0 + 2, -2.6), xytext=(m0 + 6, -11), fontsize=10, va='top', linespacing=1.4,
            arrowprops=dict(arrowstyle='->', lw=0.7))
ax.text(m0 + PLATE_T + 9.5, 8, '捲收\n馬達', ha='center', va='center', fontsize=11)
ax.text(m0 + PLATE_T / 2, 41, '馬達板', ha='center', va='bottom', fontsize=10)
ax.text(-GAP_SUPPORT - PLATE_T / 2, 12.5, '支撐片\n（V 形缺口\n托住釘子）', ha='center', va='bottom', fontsize=10, linespacing=1.4)
ax.text(18, 10, '實心（切片時用 15% 填充）', fontsize=10, va='center', bbox=BOX)
ax.annotate('5 公分的鐵釘', xy=(20, 1.35), xytext=(22, 4.6), fontsize=10, bbox=BOX, arrowprops=dict(arrowstyle='->', lw=0.7))
ax.text(-28, 43, 'spool.stl：捲收軸沿著中心線剖開（單位 mm）　左邊是釘子端，右邊是馬達端', fontsize=13.5, va='center')
ax.text(-28, -37, '列印時直立：釘子端貼著平台，頸部朝上，不需要支撐。淺褐色的木片、馬達和釘子是現有的零件，不用印。',
        fontsize=11, va='center')

ax.set_xlim(-30, m0 + 27)
ax.set_ylim(-41, 46)
ax.set_aspect('equal')
ax.axis('off')
fig.savefig('spool_preview.png')
print('spool_preview.png')
