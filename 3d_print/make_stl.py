#!/usr/bin/env python3
# 產生 3D 列印用的 STL 檔：試孔板、套筒、馬達軸的試配片、捲收軸。
# 用法：python3 make_stl.py          （需要先 pip install manifold3d numpy matplotlib）
# 所有尺寸的單位都是 mm。要改尺寸，改下面「可以改的數字」這一段，再重新執行。

import struct
import numpy as np
from manifold3d import Manifold, CrossSection, OpType, JoinType
from matplotlib.textpath import TextPath
from matplotlib.font_manager import FontProperties

# ---------------- 可以改的數字 ----------------

# 量到的尺寸（12/10 量的）
ROD_THREAD_D = 3.0      # 電磁鐵推桿螺紋端的外徑
NAIL_D       = 2.7      # 鐵釘釘身的直徑

# 套筒的外形
SLEEVE_OD    = 7.0      # 外徑
ROD_DEPTH    = 6.0      # 推桿那一端的孔深
NAIL_DEPTH   = 8.0      # 釘子那一端的孔深
CHAMFER      = 0.4      # 孔口的倒角，方便插入，也避開第一層被壓寬的部分

# 套筒組：每一種的 (推桿端孔徑, 釘子端孔徑)，刻痕數就是第幾種
SLEEVE_SET = [
    (2.8, 2.7),         # 1 條刻痕
    (2.9, 2.8),         # 2 條刻痕
    (3.0, 2.9),         # 3 條刻痕
    (3.1, 3.0),         # 4 條刻痕
    (3.2, 3.1),         # 5 條刻痕
]
COPIES = 2              # 每一種印幾個

# 試孔板
PLATE_HOLES  = [2.4, 2.5, 2.6, 2.7, 2.8, 2.9, 3.0,
                3.1, 3.2, 3.3, 3.4, 3.5, 3.6]
PLATE_T      = 8.0      # 板厚，和釘子端的孔深一樣
PER_ROW      = 7        # 一排幾個孔

# 試出來合用的孔徑（12/10 實際印出來試過：兩道刻痕的那一種旋得上推桿，釘子也塞得進去）
FINAL_ROD_HOLE  = 2.9
FINAL_NAIL_HOLE = 2.8

# 馬達軸的試配片（捲收軸要直接套在 28BYJ-48 的軸上，先用這一片試出軸孔要畫多大）
# 這顆馬達的軸是圓的削掉兩側，下面兩個數字是一般規格書上的值，還沒有用卡尺量過
SHAFT_D      = 5.0      # 軸的直徑
SHAFT_FLAT   = 3.0      # 兩個削平面之間的寬度
SHAFT_HOLES  = [5.0, 5.1, 5.2, 5.3, 5.4, 5.5, 5.6]    # 每個孔的直徑；削平面的寬度跟著放大一樣的量
SHAFT_PLATE_T = 6.0     # 板厚，和軸上削平那一段的長度一樣

# 捲收軸（取代原本的紙管和兩個軟木塞）。列印時釘子端貼著平台，馬達端的頸部朝上
SPOOL_OD          = 32.0    # 捲紙帶那一段的外徑。和原本的紙管一樣，所以每格 223 個半步不用改
SPOOL_LEN         = 86.0    # 捲紙帶那一段的長度，和原本的紙管一樣（紙帶寬 80，兩邊各多 3）
NECK_OD           = 14.0    # 馬達端頸部的外徑
NECK_LEN          = 8.0     # 頸部的長度。馬達板離捲紙帶那一段 10，所以頸部的端面離馬達板 2
SPOOL_SHAFT_HOLE  = 5.2     # 馬達軸孔的直徑。這是先猜的，shaft_test.stl 試出來是幾就改成幾
SPOOL_SHAFT_DEPTH = 9.0     # 馬達軸孔的深度。比軸露出來的長度深，軸不會頂到底，捲收軸可以前後挪位置
SPOOL_NAIL_HOLE   = 2.8     # 釘子孔靠外面那一段的直徑（塞緊用，和套筒試出來的一樣）
SPOOL_NAIL_GRIP   = 12.0    # 塞緊的那一段有多長
SPOOL_NAIL_CLEAR  = 3.4     # 釘子孔比較裡面那一段的直徑（放鬆，釘子才推得進去）
SPOOL_NAIL_DEPTH  = 36.0    # 釘子孔的總深度。5 公分的釘子插到底會露出 14

SEG = 96                # 圓用幾段直線來近似

# ---------------- 以下是畫圖的程式 ----------------


def revolve(points):
    # points 是 (半徑, 高度) 的多邊形，繞中心軸轉一圈
    return CrossSection.even_odd([np.array(points, dtype=float)]).revolve(SEG)


def bore(d_bottom, depth_bottom, d_top, depth_top):
    # 中間的孔：下半段直徑 d_bottom，上半段直徑 d_top，兩端孔口有倒角
    rb = d_bottom / 2
    rt = d_top / 2
    h = depth_bottom + depth_top
    c = CHAMFER
    return revolve([
        (0, -1), (rb + c, -1), (rb + c, 0), (rb, c),
        (rb, depth_bottom), (rt, depth_bottom),
        (rt, h - c), (rt + c, h), (rt + c, h + 1), (0, h + 1),
    ])


def sleeve(d_rod, d_nail, marks):
    # 套筒：推桿端在下面（z = 0），釘子端在上面。marks 是外面的刻痕數。
    r = SLEEVE_OD / 2
    h = ROD_DEPTH + NAIL_DEPTH
    e = 0.3                                 # 外緣的小倒角
    outline = [(0, 0), (r - e, 0), (r, e)]
    for i in range(marks):                  # 刻痕從釘子端往下排
        z = h - 1.6 - 1.2 * (marks - 1 - i)
        outline += [(r, z - 0.4), (r - 0.4, z), (r, z + 0.4)]
    outline += [(r, h - e), (r - e, h), (0, h)]
    return revolve(outline) - bore(d_rod, ROD_DEPTH, d_nail, NAIL_DEPTH)


def text(s, height):
    # 把文字變成平面圖形，左下角在原點，字高 height
    path = TextPath((0, 0), s, size=10,
                    prop=FontProperties(family='DejaVu Sans', weight='bold'))
    polys = [np.array(p) for p in path.to_polygons(closed_only=True)]
    lo = np.min(np.vstack(polys), axis=0)
    hi = np.max(np.vstack(polys), axis=0)
    k = height / (hi[1] - lo[1])
    polys = [(p - lo) * k for p in polys]
    return CrossSection.even_odd(polys), (hi[0] - lo[0]) * k


def test_plate():
    # 試孔板：每個孔旁邊刻著它的設計孔徑
    px, py = 10.0, 13.0                     # 每個孔佔的格子大小
    rows = (len(PLATE_HOLES) + PER_ROW - 1) // PER_ROW
    w = PER_ROW * px + 2
    d = rows * py + 2
    plate = Manifold.cube((w, d, PLATE_T))
    cuts = []
    for i, dia in enumerate(PLATE_HOLES):
        col = i % PER_ROW
        row = i // PER_ROW
        cx = 1 + px * col + px / 2
        cy = d - 1 - py * row - 4.0
        cuts.append(bore(dia, PLATE_T / 2, dia, PLATE_T / 2).translate((cx, cy, 0)))
        label, lw = text('%.1f' % dia, 3.6)
        cuts.append(label.extrude(1.0).translate((cx - lw / 2, cy - 8.4, PLATE_T - 0.6)))
    return plate - Manifold.batch_boolean(cuts, OpType.Add)


def shaft_section(d):
    # 軸孔的形狀：直徑 d 的圓，兩側削平。削平面之間的寬度比 SHAFT_FLAT 多出 (d - SHAFT_D)
    flat = SHAFT_FLAT + (d - SHAFT_D)
    return CrossSection.circle(d / 2, SEG) ^ CrossSection.square((flat, d + 2), center=True)


def shaft_hole(d, depth):
    # 軸孔：上下兩個孔口各有兩層階梯狀的倒角（每層 0.2 mm，和列印的層高一樣）
    sec = shaft_section(d)
    parts = [sec.extrude(depth + 2).translate((0, 0, -1))]
    for k, grow in ((0, 0.4), (1, 0.2)):
        wide = sec.offset(grow, JoinType.Round).extrude(0.2 + (1 if k == 0 else 0))
        parts.append(wide.translate((0, 0, 0.2 * k - (1 if k == 0 else 0))))
        parts.append(wide.translate((0, 0, depth - 0.2 * (k + 1))))
    return Manifold.batch_boolean(parts, OpType.Add)


def shaft_plate():
    # 馬達軸的試配片：一排軸孔，每個孔下面刻著它的直徑
    px, py = 11.0, 14.0                     # 每個孔佔的格子大小
    w = len(SHAFT_HOLES) * px + 2
    d = py + 2
    plate = Manifold.cube((w, d, SHAFT_PLATE_T))
    cuts = []
    for i, dia in enumerate(SHAFT_HOLES):
        cx = 1 + px * i + px / 2
        cy = d - 1 - 4.5
        cuts.append(shaft_hole(dia, SHAFT_PLATE_T).translate((cx, cy, 0)))
        label, lw = text('%.1f' % dia, 3.6)
        cuts.append(label.extrude(1.0).translate((cx - lw / 2, cy - 9.0, SHAFT_PLATE_T - 0.6)))
    return plate - Manifold.batch_boolean(cuts, OpType.Add)


def spool():
    # 捲收軸。z = 0 是釘子端（貼著平台），往上是捲紙帶的那一段，最上面是套馬達軸的頸部
    r = SPOOL_OD / 2
    rn = NECK_OD / 2
    h = SPOOL_LEN
    top = h + NECK_LEN
    e = 0.6                                 # 外緣的倒角
    body = revolve([
        (0, 0), (r - e, 0), (r, e), (r, h - e), (r - e, h),
        (rn + 2, h), (rn, h + 2),           # 頸部的根部做成斜的，比較不容易斷
        (rn, top - 0.4), (rn - 0.4, top), (0, top),
    ])
    # 釘子孔：從底面往上，先是塞緊的一段，再來是放鬆的一段
    c = CHAMFER
    rg = SPOOL_NAIL_HOLE / 2
    rc = SPOOL_NAIL_CLEAR / 2
    nail = revolve([
        (0, -1), (rg + c, -1), (rg + c, 0), (rg, c),
        (rg, SPOOL_NAIL_GRIP), (rc, SPOOL_NAIL_GRIP + 0.3),
        (rc, SPOOL_NAIL_DEPTH), (0, SPOOL_NAIL_DEPTH + rc),     # 孔底做成尖的，列印時不用搭橋
    ])
    # 馬達軸孔：從頂面往下，孔口有兩層階梯狀的倒角
    sec = shaft_section(SPOOL_SHAFT_HOLE)
    shaft = [sec.extrude(SPOOL_SHAFT_DEPTH + 1).translate((0, 0, top - SPOOL_SHAFT_DEPTH))]
    shaft.append(sec.offset(0.4, JoinType.Round).extrude(1.2).translate((0, 0, top - 0.2)))
    shaft.append(sec.offset(0.2, JoinType.Round).extrude(0.2).translate((0, 0, top - 0.4)))
    return body - nail - Manifold.batch_boolean(shaft, OpType.Add)


def sleeve_set():
    parts = []
    for i, (d_rod, d_nail) in enumerate(SLEEVE_SET):
        for j in range(COPIES):
            parts.append(sleeve(d_rod, d_nail, i + 1).translate((12 * i, 12 * j, 0)))
    return parts


def write_stl(name, parts):
    # 寫成二進位 STL。parts 是一個或多個分開的實體。
    if not isinstance(parts, list):
        parts = [parts]
    tris = []
    for p in parts:
        m = p.to_mesh()
        v = np.asarray(m.vert_properties)[:, :3]
        tris.append(v[np.asarray(m.tri_verts)])
    t = np.concatenate(tris).astype(np.float32)
    n = np.cross(t[:, 1] - t[:, 0], t[:, 2] - t[:, 0])
    n /= np.linalg.norm(n, axis=1, keepdims=True)
    with open(name, 'wb') as f:
        f.write(b'paper-tape-compiler'.ljust(80, b' '))
        f.write(struct.pack('<I', len(t)))
        for i in range(len(t)):
            f.write(n[i].astype('<f4').tobytes())
            f.write(t[i].astype('<f4').tobytes())
            f.write(b'\0\0')
    print('%-22s %6d 個三角形' % (name, len(t)))


if __name__ == '__main__':
    plate = test_plate()
    sleeves = sleeve_set()
    write_stl('test_plate.stl', plate)
    write_stl('sleeve_set.stl', sleeves)
    # 每一種套筒各自一個檔案（一個檔案裡只有一個套筒），可以只挑需要的印
    for i, (d_rod, d_nail) in enumerate(SLEEVE_SET):
        write_stl('sleeve_%d.stl' % (i + 1), sleeve(d_rod, d_nail, i + 1))
    # 正式要用的套筒：孔徑是試出來的那一組，外面沒有刻痕，一個檔案只有一個
    write_stl('sleeve_final.stl', sleeve(FINAL_ROD_HOLE, FINAL_NAIL_HOLE, 0))
    # 試孔板和套筒組放在同一個檔案裡，一次印完
    b = plate.bounding_box()
    moved = [s.translate((SLEEVE_OD / 2, b[4] + 6 + SLEEVE_OD / 2, 0)) for s in sleeves]
    write_stl('all_in_one.stl', [plate] + moved)
    # 馬達軸的試配片
    write_stl('shaft_test.stl', shaft_plate())
    # 捲收軸
    write_stl('spool.stl', spool())
