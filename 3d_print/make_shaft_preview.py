# 畫 shaft_test_preview.png 用的程式。用法：在這個資料夾裡執行 python3 make_shaft_preview.py
# 需要 Noto Sans CJK 字型（路徑寫在下面），沒有的話請改成電腦裡有的中文字型。
import numpy as np
import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt
from matplotlib import font_manager as fm
from matplotlib.patches import PathPatch, Rectangle
from matplotlib.path import Path
import make_stl as M

FONT = '/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc'
fm.fontManager.addfont(FONT)
plt.rcParams['font.family'] = fm.FontProperties(fname=FONT).get_name()


def draw(ax, cs, dx=0, dy=0, fc='#d9c9a8'):
    verts = []
    codes = []
    for p in cs.to_polygons():
        p = np.array(p) + [dx, dy]
        verts += list(p) + [p[0]]
        codes += [Path.MOVETO] + [Path.LINETO] * (len(p) - 1) + [Path.CLOSEPOLY]
    ax.add_patch(PathPatch(Path(verts, codes), fc=fc, ec='#333', lw=0.7))


def arrow(ax, a, b):
    ax.annotate('', xy=a, xytext=b, arrowprops=dict(arrowstyle='<->', lw=0.8))


fig = plt.figure(figsize=(14, 7.2), dpi=110)

# 上半：試配片從上面看
ax = fig.add_axes([0.03, 0.47, 0.94, 0.47])
plate = M.shaft_plate()
draw(ax, plate.slice(M.SHAFT_PLATE_T - 0.3))
b = plate.bounding_box()
arrow(ax, (0, -2.5), (b[3], -2.5))
ax.text(b[3] / 2, -3.2, '%g' % b[3], ha='center', va='top', fontsize=11)
arrow(ax, (b[3] + 2.5, 0), (b[3] + 2.5, b[4]))
ax.text(b[3] + 3.3, b[4] / 2, '%g' % b[4], va='center', fontsize=11)
ax.text(b[3] + 8, b[4] / 2 + 3, '厚 %g' % M.SHAFT_PLATE_T, va='center', fontsize=11)
ax.text(0, b[4] + 1.5, 'shaft_test.stl 從上面看（單位 mm）　刻的數字是那個孔的直徑，數字越大孔越鬆',
        fontsize=13, va='bottom')
ax.set_xlim(-4, 104)
ax.set_ylim(-7, 21)
ax.set_aspect('equal')
ax.axis('off')

# 下半左：一個孔放大
ax = fig.add_axes([0.03, 0.03, 0.40, 0.42])
d = 5.2
f = M.SHAFT_FLAT + (d - M.SHAFT_D)
ax.add_patch(Rectangle((-8, -5), 16, 10, fc='#d9c9a8', ec='#333', lw=0.7))
draw(ax, M.shaft_section(d), fc='white')
arrow(ax, (-f / 2, -3.9), (f / 2, -3.9))
ax.plot([-f / 2, -f / 2], [-1.5, -4.2], color='#333', lw=0.5)
ax.plot([f / 2, f / 2], [-1.5, -4.2], color='#333', lw=0.5)
ax.text(f / 2 + 0.4, -3.9, '削平面之間 %.1f' % f, va='center', fontsize=10)
arrow(ax, (9.3, -d / 2), (9.3, d / 2))
ax.plot([0, 9.7], [d / 2, d / 2], color='#333', lw=0.5)
ax.plot([0, 9.7], [-d / 2, -d / 2], color='#333', lw=0.5)
ax.text(9.8, 0, '直徑 %.1f' % d, va='center', fontsize=10)
ax.text(-8, 5.5, '孔的形狀（以刻著 5.2 的孔為例）', fontsize=12, va='bottom')
ax.text(-8, -5.6, '馬達軸的規格是直徑 5、削平面之間 3。\n每個孔的這兩個尺寸都比上一個多 0.1。', fontsize=10.5, va='top', linespacing=1.5)
ax.set_xlim(-9, 15)
ax.set_ylim(-9.5, 7.5)
ax.set_aspect('equal')
ax.axis('off')

# 下半右：怎麼試
ax = fig.add_axes([0.45, 0.03, 0.53, 0.42])
ax.axis('off')
ax.text(0, 0.98, '怎麼試', fontsize=13, va='top')
ax.text(0, 0.84,
        '1. 先把紙管和軟木塞從馬達軸上拿掉，馬達不要通電。\n'
        '2. 刻字的那一面朝外，把孔的削平面對準軸的削平面，一個孔一個孔套上去試。\n'
        '3. 要找的是：用手壓得進去、套到底，轉動試配片時軸跟著轉、沒有晃動的間隙，\n'
        '    而且放手之後不會自己滑下來。\n'
        '4. 記下那個孔旁邊的數字，整支捲收軸的軸孔就用這個數字畫。\n\n'
        '如果兩個相鄰的孔一個太緊、一個太鬆，選緊的那個，套不進去的部分\n'
        '可以用美工刀稍微刮一下孔口。',
        fontsize=11, va='top', linespacing=1.6)

fig.savefig('shaft_test_preview.png')
print('shaft_test_preview.png')
