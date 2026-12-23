"""Original wildlife additions. Run with Python 3 and Pillow.

Hand-drawn east, northeast and southeast poses. The other three views use
bilateral symmetry. All motion is measured from the ground anchor (32,48).
"""
from pathlib import Path
from math import sin, cos, pi
from PIL import Image, ImageDraw

OUT = Path(__file__).resolve().parents[1] / 'data/RTTR/assets/base'
NAMES = 'swan moose badger squir wolf pheas bison lynx hedge pea'.split()
FUR, MIST, SNOW, RUST = (
    "30201e 462a22 61382a 80482b a35f35 bf8151 d8a465 f1d399 fff2cc",
    "262430 393746 545560 72747a 959699 b2b5b5 d2d6d5 e7ece8 fffdf3",
    "302632 4e464a 6a717d 929da6 afbcca cbd5dc e1e9ec f3f4ed fffef9",
    "352122 552520 813522 ac4921 ce6325 e48939 f6a961 f4cd87 ffeac3"
)
PALETTES = [SNOW, FUR, MIST, RUST, MIST, RUST, FUR, FUR, FUR, MIST]
ACCENTS = {4: dict(zip('4567', '806f60 a49b88 cabfa8 efdbb9'.split())),
           5: {'g':'297659','e':'164848'},
           9: {'b':'339ad0','g':'195461','5':'95794b','6':'c5a366'}}
POSES = [
    # S2 Whooper swan
    ("""............787
...........786k6
...........755llt
...........74..tt
...........75
...........75
...........754
...........764
.7..........75
.67667876...75
..7888888767764
..5677788887764
...455666777653
....3455555543
......233332""",
     """........76
.......786k
.......755ll
.......74.tt
.......75
.......74
......664
....67765
...788875
..78888875
..67888875
..55677765
..44566654
..7344554
.7623332""",
     """.......787
......786k6
......754llt
.......75.t
.......75
.76....75
.6876..764
.788776764
.678888775
.567777865
.456666775
..34555664
...233333"""),
    # L1 Bull moose
    ("""...........7..7.......7..7
...........67.76..7..76.76
............77767.6.77676
............56666.677665
.............4556.66554
..............4.6565
.............53..54.54
.......4544..443443343
...445544443334344443
..5444443332333333k443
.4433333322223233334432
.3333223222122222234331
.32322222111212221.2321
..3222121111122121..11
..332211....12321
..332.12.....2321
.332..12.....2321
.42....2.....32.2
.65....4.....54.3
..5....4.....65.4
..5....4.....55.4
..4....1.....45..1
..11.........11""",
     """.....7..7.....7.7
.....6776.7..6766
......77676.7665
......566655665
.......45.5654
.......53.454
.......43334443
.......34443343
....44555433233
...45554443223
..454444333222
.445444333221
.44434333222
..4333332221
..333232211
..332222112
...322211
...32.22""",
     """.4554......7...7.....7.7
544444.....67.76..7.676
4444333.....77767667765
43333333....5666666655
3332233443...45.5654
32222334444...534454
2222233444433443343
221122333333333443
21..12222332232k443
.....122222212233432
......12211112234321
......132211.212321
.......2321....111
.......22"""),
    # B Badger
    (""".....655665
...655555544...4
..65554444334576
.5444433333372176
43233222222267k147
...222111112116661k
...11.1.....1121
..11..11....11.1""",
     """........4.4
......57676
...6655444576
..66555433476
..65554433
.554444332
.43333222
.3322211
43""",
     """.65566
65555554
554444543.4
43333334576
322222267176
.22222267k147
...111116661k"""),
    # C Red squirrel
    ("""..5665
.654445..4.4
.653.34..434
.542....54k45
..432..5445w
..543.5447l33
...43444476
....344337
....343327
....23213
.....22333""",
     """..5665...4.4
.654445.4434
.653.3445444
.542.344433
..43244433
..54354332
...4344322
...344332
...34332""",
     """.565
65444
653.34
542.32.4.4
.432...434
.543..54k45
..4345445w
...34447l33
...343376
...23237"""),
    # D Grey wolf
    (""".................4..4
...............454434
......566555445565443
....55554444344554k654
...5444333333444556761
..44343322223334566
.44333321111123345
443.332.2.....233
32.332..2.....43.2
2..43....2....53..2
....5....2....54..3
....4....3....4....3
....33...22...33...22""",
     """...........4..4
...........4544
.........5555444k6
........655543476
.....56555444333
...55655443332
..555544333221
.55544333222
.4443332221
.43333221
.433211
433
32""",
     """..565555
.55544444
.544433344
4433333344.4..4
432222334454434
32.111233455544
2......33454k654
........34456671
.........23345
.........223"""),
    # E Pheasant
    ("""..............gge
.............ggrk6
.............eggl
........45654ww3
.....35556554432
...345343434431
.3443..3222221
33.......2.2
........3..3
........33.33""",
     """..........gge
..........egg
.........eggl
........5ww3
......56554
.....554443
....453433
...343331
..341
.34
33""",
     """.344
..34435
....3544
.....35455.gge
......3544ggrk6
.......354eggl
.......234ww3
........2221"""),
    # F European bison
    (""".........45544
.......455443333..w
...55554433332333l3
..54444333222223232
.4433323222122222k2
.3333222221112122232
23322222111111122221
2.32221111111111211
1.33221...12111221
..32.12....122111
.32...2.....32.1
.32...2.....32.1
.11...11....11.11""",
     """.........w..w
........34443
......45544332
....4554433322
..555443333223
.555443323222
4544433222221
.44333221111
.433322211
.33222211
2322211
2""",
     """..55544
.54444334
.4433345544
433333454443
322223343333.w
2.1122322233l3
1....322212232
.....2221112k2
.....2211112232
.....1211112221
.......111121
...........1"""),
    # G Lynx
    (""".............1..1
.............2..2
.............43.4
...65666565655454
..565245645265k65
.46556452556776w1
13543543434567l
..443333333452
..43.2.....43.2
.54..3.....54.3
.65..4.....65.4
.44..33....44.33""",
     """..........1..1
..........2..2
.........54344
........565554
.......6544544
.....56524543
....65455233
...56525433
..45434333
.13443331
..43221""",
     """..6566
.565455..1..1
46552455.2..2
1343454544344
..43343455554
....333456k65
.....2345676w1
......2345"""),
    # I Hedgehog
    ("""...5654
..5745654
.653643456
.435333345k6
.323222223331
..11....11""",
     """......56
....56454
...564345
..6536434
..435333
..32322""",
     """.5654
5745654
65364345
435333456
.3232234k6
..122223331"""),
    # J Peacock
    ("""................b.b
.................3
................bb4
................gkww
................bg
.............gggbg
...........g655bbg
........ggbb544bg
.....gbglgg333gg
..gbblgbgg..3.3
gggg........4.4
............44.44""",
     """...........b.b
............3
...........bb4
...........ggg
...........bg
.........g5bg
........g655g
......ggb543
.....gblgg3
....gbgggg
...gbblgg
..ggglgg
.gbbgg
ggg""",
     """ggg
.gblg
..gbggg
....gbglg..b.b
.....gbbg...3
......gbg5.bb4
.......g655gkww
........g54bg
.........33bg
.........33g"""),
]

# Foot line and leg roots, back to front, in each view. Trailing and
# leading legs move in diagonal pairs. Birds have one pair.
RIG = [
    [(15,), (15,), (13,)],
    [(23,3,7,14,16), (23,4,7,8,11), (19,2,5,7,10)],
    [(8,4,6,12,14), (10,2,5,7,9), (8,2,4,6,9)],
    [(11,6,8), (11,4,7), (11,4,7)],
    [(13,5,8,15,16), (15,4,7,10,12), (12,2,5,9,11)],
    [(10,9,11), (10,7,9), (10,9,11)],
    [(13,3,6,12,14), (15,3,6,8,10), (13,3,5,8,10)],
    [(12,3,5,11,13), (14,4,6,9,11), (11,3,5,7,9)],
    [(6,3,4,8,9), (7,3,4,6,7), (7,2,4,6,8)],
    [(12,12,14), (12,8,10), (12,10,12)]
]
# Top of each movable leg group. Where a head or tail hangs below the belly
# the associated pixels remain attached to the body.
BELLY = [(15,15,13),(15,14,10),(6,7,6),(9,8,9),(7,8,6),
         (7,7,7),(9,9,8),(8,8,6),(5,5,5),(9,8,9)]
HEAD = [(10,6,6),(15,9,15),(12,8,7),(8,7,6),(15,10,9),
        (13,9,10),(14,9,10),(12,9,8),(8,6,6),(15,10,10)]


def frame(a, view, step):
    rows = POSES[a][view].splitlines()
    width = max(map(len,rows))
    floor, *hips = RIG[a][view]
    belly = BELLY[a][view]
    head = HEAD[a][view]
    phi = (step % 8)*pi/4
    fall = 0 if step < 8 else (.16,.46,.78,1)[step-8]
    direction = (0,-1,1)[view]
    bird = a in (5,9)
    ink = dict(zip('012345678', PALETTES[a].split()))
    ink.update(k='20191c',w='f5ecd4',l='d1b582',t='20191c',r='a13d1f')
    ink.update(ACCENTS.get(a,{}))
    ink = {k:tuple(bytes.fromhex(c))+(255,) for k,c in ink.items()}
    img = Image.new('RGBA',(64,64))
    pen = ImageDraw.Draw(img)
    ox,oy = 32-width//2,48-floor
    span = width*.39
    # Swimming birds use a small contact shadow instead of the land ellipse.
    if a:
        pen.ellipse((32-span,46-abs(direction)*2,32+span,49+abs(direction)*2),
                    fill=(33,29,25,88))
    bounce = (0,0,-1,0,0,0,-1,0)[step] if not fall else 0
    if a in (0,3):
        bounce = round(-sin(phi)*(1 if not fall else 0))
    if a in (2,8):
        bounce = -int(step in (1,5))
    def legs(near):
        for j,h in enumerate(hips):
            if (j%2 == 0) != near:
                continue
            # Attach to the visible belly after bobbing or falling.
            px,origin = max((pos for (x,y),pos in painted.items() if x==h),key=lambda p:p[1])
            gait = phi+((0,pi,pi,0)[j] if a!=3 else j*.48)
            stride = min(3.2,max(1.05,(floor-belly)*.48))
            advance = sin(gait)*stride*(1-fall)
            lift = max(0,cos(gait))*stride*.62*(1-fall)
            foot = 48+round((h-sum(hips)/len(hips))*direction*.45)-(not near)
            tx=ox+h+round(advance*(.72 if direction else 1)+fall*(2 if j>=2 or bird else -2))
            ty=foot+round(direction*advance*.35-lift)
            if fall:
                ty=round(ty*(1-fall)+(48+(1 if near else -1))*fall)
            knee=round((tx+px)*.5)+(1 if j<2 and not bird else -1)*int(lift>.6)
            mid=round((origin+ty)*.5)
            shade='3' if near else '2'
            if a==2:shade='2' if near else '1'
            if bird:shade='4' if near else '3'
            if a==1:shade='5' if near else '4'
            pen.line([(px,origin),(knee,mid),(tx,ty)],ink[shade])
            if near and a in (1,4,6,7):
                pen.line([(px-1,origin),(knee-1,mid)],ink['3'])
            pen.line((tx,ty,tx+1,ty),ink['1' if a in (1,6,8,2) else shade])
    painted={}
    bridges=[]
    for y,row in enumerate(rows):
        for x,key in enumerate(row):
            if key=='.':
                continue
            if view==0 and y>=belly and a:
                if not ((a in (5,4,6) and x<3 or a==9 and x<10) or (a==6 and x>=16 and y==9) or (a==4 and x==3 and y<9)):
                    continue
            u,v=ox+x,oy+y+bounce
            if fall:
                # Fold the legs, then tip the shoulders and neck towards the ground.
                pivot=floor-1
                height=pivot-y
                shoulder=max(0,min(1,(x-head+4)/6))
                height=height*(1-fall)+fall*(max(0,height-(floor-belly)*.68)*.83)
                v=oy+pivot-round(height)+round(fall*shoulder*2)
                u+=round(fall*max(0,belly-y)*(.42*shoulder-.08))
                if a==0:
                    # Bend the neck below the skull, leaving the two gold
                    # bill pixels and the dark tip intact as it folds.
                    reach=max(0,9-max(3,y))
                    u=ox+x+round(fall*reach*.94)
                    v=oy+y+round(fall*(reach+1)*.78)
                if key=='k':key='2'
            else:
                # The eye, muzzle and surrounding markings move as a single piece.
                on_head = y < 6 if a == 0 else x >= head
                if on_head:
                    v+=round(.68*sin(phi+.12))
                if x<width*.29 and a in (3,4,5,7,9):
                    v+=round(cos(phi+.25)*(1.4 if a in (3,5,9) else .85)*(1-x/(width*.32)))
                if a==0 and y<8:
                    u+=round(sin(phi + .7)*.81*min(1,(8-y)/5))
            # Keep each adjacent pair of feathers, antler tips or fur pixels joined.
            for prev in ((x-1,y),(x,y-1),(x-1,y-1),(x+1,y-1)):
                if prev in painted:
                    px,py=painted[prev]
                    if max(abs(px-u),abs(py-v))>1:
                        bridges.append((px,py,u,v,key))
            painted[x,y]=(u,v)
            img.putpixel((u,v),ink[key])
    # Only bridge empty space. A line through the endpoints can erase a
    # one-pixel eye or spread it over a neighbouring cheek.
    for px,py,u,v,key in bridges:
        distance=max(abs(px-u),abs(py-v))
        for n in range(1,distance):
            point=(px+round((u-px)*n/distance),py+round((v-py)*n/distance))
            if img.getpixel(point)[3] != 255:
                img.putpixel(point,ink['3' if key in 'ktl' else key])
    legs(False)
    legs(True)
    # Receding views can hide the eye. Check the actual reference markings
    # rather than imposing a fixed eye count on every direction.
    markers = 'ktl' if a == 0 else 'k'
    expected = {painted[x, y]: ink[key] for y, row in enumerate(rows)
                for x, key in enumerate(row) if key in markers and not (fall and key == 'k')}
    colors = {ink[key] for key in markers}
    actual = {(x, y): img.getpixel((x, y)) for y in range(64) for x in range(64)
              if img.getpixel((x, y)) in colors}
    assert actual == expected, (NAMES[a], view, step, 'Lost or duplicated marking')
    if a == 0:
        assert list(actual.values()).count(ink['l']) == 2, (view, step, 'Swan bill')
    return img


def validate(pose):
    # Exclude translucent ground shadows from the limb continuity test.
    mask = pose.getchannel('A').point(lambda alpha: 255 if alpha == 255 else 0)
    box = mask.getbbox()
    assert box and min(box[:2]) > 0 and max(box[2:]) < 64
    pending = {(x, y) for y in range(box[1], box[3]) for x in range(box[0], box[2])
               if mask.getpixel((x, y))}
    stack = [pending.pop()]
    while stack:
        x, y = stack.pop()
        for u in range(x-1, x+2):
            for v in range(y-1, y+2):
                if (u, v) in pending:
                    pending.remove((u, v))
                    stack.append((u, v))
    assert not pending, ('Detached sprite pixels', pending)


def swan_shadow(img):
    pen = ImageDraw.Draw(img)
    # Match the original duck's fixed lighting and 0x40 shadow alpha.
    # Tuck the shadow into the lower flank, even when the bird bobs.
    bottom = img.getbbox()[3] - 1
    for y, length in zip(range(bottom-2, bottom+1), (1, 3, 2)):
        edge = max(x for x in range(64) if img.getpixel((x, y))[3])
        pen.line((edge+1, y, edge+length, y), fill=(0, 0, 0, 64))
    assert img.getchannel("A").histogram()[64] == 6


def bake(a):
    sheet=Image.new('RGBA',(768,384))
    for view,(east,west) in enumerate(((3,0),(2,1),(4,5))):
        poses = set()
        for i in range(12):
            im=frame(a,view,i)
            validate(im)
            mirrored = im.transpose(Image.Transpose.FLIP_LEFT_RIGHT)
            if a == 0:
                # The light source stays on the same side when the swan turns.
                swan_shadow(im)
                swan_shadow(mirrored)
            poses.add(im.tobytes())
            sheet.paste(im,(64*i,64*east))
            sheet.paste(mirrored,(64*i,64*west))
        assert len(poses) == 12, (a, view, 'Repeated animation frames')
    sheet.save(OUT/f'wild_{NAMES[a]}.bmp')


if __name__=='__main__':
    for idx in range(len(NAMES)):
        bake(idx)
