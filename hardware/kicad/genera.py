"""Genera il progetto KiCad 10 del tester joystick e mouse (PCB e schema). Uso: con il python di KiCad
   "C:/Program Files/KiCad/10.0/bin/python.exe" genera.py"""
import heapq, json, os, random, re, sys, uuid
import numpy as np
import pcbnew
HERE = os.path.dirname(os.path.abspath(__file__))
SH = 'C:/Program Files/KiCad/10.0/share/kicad'
NAME = 'tester-joystick-mouse'
W, H, CX = 45.0, 60.0, 22.5
mm = pcbnew.FromMM
V = lambda x, y: pcbnew.VECTOR2I(mm(x), mm(y))
U = lambda s: str(uuid.uuid5(uuid.NAMESPACE_URL, 'rfjoy/' + s))
R08 = ('Resistor_SMD', 'R_0805_2012Metric_Pad1.20x1.40mm_HandSolder')
R12 = ('Resistor_SMD', 'R_1206_3216Metric_Pad1.30x1.75mm_HandSolder')
C08 = ('Capacitor_SMD', 'C_0805_2012Metric_Pad1.18x1.45mm_HandSolder')
TO = ('Package_TO_SOT_THT', 'TO-92_Inline_Wide')
DS = ('Connector_Dsub', 'DSUB-9_Pins_Horizontal_P2.77x2.84mm_EdgePinOffset7.70mm_Housed_MountingHolesOffset9.12mm')
LED = ('LED_THT', 'LED_D5.0mm-4_RGB_Staggered_Pins')
MH = ('MountingHole', 'MountingHole_3.2mm_M3')
Y0, LX, RX = 28.26, CX - 7.62, CX + 7.62
LEFT = ['10', '16', '14', '15', 'A0', 'A1', 'A2', 'A3', 'VCC', 'RST', 'GND', 'RAW']
RIGHT = ['9', '8', '7', '6', '5', '4', '3', '2', 'GND', 'GND', 'RX', 'TX']
# numeri dei pin del modulo: 1-12 la fila di destra partendo dalla USB (TX), 13-24 quella di sinistra partendo in alto (10)
MOD = [(str(12 - i), RIGHT[i], RX, Y0 + 2.54 * i) for i in range(12)] + [(str(13 + i), LEFT[i], LX, Y0 + 2.54 * i) for i in range(12)]
ry = lambda n: Y0 + 2.54 * n
PINNAME = {n: s for n, s, x, y in MOD}
P = {}   # ref -> (impronta, valore, x, y, rot, {pin: net})
jn = lambda n: 'DB9_%d' % n      # piedino n del DB9
def add(ref, fp, val, x, y, rot, **nets): P[ref] = (fp, val, x, y, rot, nets)
add('J1', DS, 'DB9 maschio', CX + 5.54, 10.54, 180, **{**{str(n): jn(n) for n in range(1, 10)}, 'SH': 'GND'})
for ref, n, x, c, b, e, v in (('Q2', 0, 7.1, 'DB9_5', 'B2', 'VE', 'BC327'), ('Q4', 0, 15.7, 'DB9_9', 'B4', 'GND', 'BC337'),
                              ('Q3', 0, 24.3, 'DB9_8', 'B3', 'GND', 'BC337'), ('Q1', 0, 32.9, 'DB9_7', 'B1', 'VE', 'BC327')):
    add(ref, TO, v, x, 17.6, 0, **{'1': c, '2': b, '3': e})
add('R14', R12, '10', 24.2, 23.2, 0, **{'1': '+5V', '2': 'VE'})
add('C3', C08, '100n', 17.4, 23.2, 180, **{'1': '+5V', '2': 'GND'})
add('R16', R08, '10k', 11.0, 23.2, 180, **{'1': '+5V', '2': 'B2'})
add('R15', R08, '10k', 34.6, 23.2, 0, **{'1': '+5V', '2': 'B1'})
for ref, row, sig, net, val in (('R4', 0, 'D_9', 'DB9_4', '470'), ('R3', 1, 'D_8', 'DB9_3', '470'), ('R13', 2, 'D_7', 'B4', '1k'), ('R2', 3, 'D_6', 'DB9_2', '470'),
                                ('R12', 4, 'D_5', 'B3', '1k'), ('R1', 5, 'D_4', 'DB9_1', '470'), ('R11', 6, 'D_3', 'B2', '1k'), ('R10', 7, 'D_2', 'B1', '1k')):
    add(ref, R08, val, 35.0, ry(row) - (.25 if row == 7 else 0), 0, **{'1': sig, '2': net})
for ref, row, sig, net in (('R5', 0, 'D_10', 'DB9_7'), ('R6', 4, 'D_A0', 'DB9_5'), ('R7', 5, 'D_A1', 'DB9_6'), ('R8', 6, 'D_A2', 'DB9_8'), ('R9', 7, 'D_A3', 'DB9_9')):
    add(ref, R08, '470', 10.0, ry(row), 180, **{'1': sig, '2': net})
add('C2', C08, '1n', 10.0, ry(2), 180, **{'1': 'GND', '2': 'DB9_5'})
add('C1', C08, '1n', 10.0, ry(8) + .4, 180, **{'1': 'GND', '2': 'DB9_9'})
add('R18', R08, '1k', 34.9, 56.2, 0, **{'1': 'D_14', '2': 'LED_R'})
add('R17', R08, '1k', 10.0, ry(1), 180, **{'1': 'D_16', '2': 'LED_B'})
add('R19', R08, '1k', 10.0, ry(3), 180, **{'1': 'D_15', '2': 'LED_G'})
# LED RGB 5 mm catodo comune, centrato in LEDX, LEDY (foro nel coperchio della custodia); piedini R K G B
LEDX, LEDY = 35.45, 50.15
add('D1', LED, 'RGB CC', LEDX - 2.413, LEDY - .762, 0, **{'1': 'LED_R', '2': 'GND', '3': 'LED_G', '4': 'LED_B'})
for i, (x, y) in enumerate(((3.0, 8.5), (W - 3.0, 8.5), (3.9, H - 3.9), (W - 3.9, H - 3.9))):
    add('H%d' % (i + 1), MH, 'M3', x, y, 0)
NETOF = {'VCC': '+5V', 'GND': 'GND', **{s: 'D_' + s for s in ('10', 'A0', 'A1', 'A2', 'A3', '2', '3', '4', '5', '6', '7', '8', '9', '14', '15', '16')}}
add('U1', None, 'Pro Micro 5V', 0, 0, 0, **{n: NETOF[s] for n, s, x, y in MOD if s in NETOF})
POWER = {'GND', 'DB9_5', 'DB9_7', 'DB9_8', 'DB9_9', '+5V', 'VE'}
NETS = sorted({n for p in P.values() for n in p[5].values()})

def text(b, s, x, y, size=1.0, layer=pcbnew.F_SilkS, rot=0, just=0, mirror=False):
    t = pcbnew.PCB_TEXT(b); t.SetText(s); t.SetPosition(V(x, y)); t.SetLayer(layer); t.SetTextSize(V(size, size)); t.SetTextThickness(mm(max(.12, size * .15)))
    t.SetTextAngleDegrees(rot); t.SetHorizJustify({-1: pcbnew.GR_TEXT_H_ALIGN_LEFT, 0: pcbnew.GR_TEXT_H_ALIGN_CENTER, 1: pcbnew.GR_TEXT_H_ALIGN_RIGHT}[just])
    if mirror: t.SetMirrored(True)
    b.Add(t)

def line(parent, x0, y0, x1, y1, layer, w=.15):
    s = pcbnew.PCB_SHAPE(parent); s.SetShape(pcbnew.SHAPE_T_SEGMENT); s.SetStart(V(x0, y0)); s.SetEnd(V(x1, y1)); s.SetLayer(layer); s.SetWidth(mm(w)); parent.Add(s)

def module(b):
    f = pcbnew.FOOTPRINT(b)
    f.SetFPID(pcbnew.LIB_ID('tester', 'ProMicro'))
    f.SetAttributes(pcbnew.FP_THROUGH_HOLE); f.SetReference('REF**'); f.SetValue('ProMicro')
    for n, s, x, y in MOD:
        p = pcbnew.PAD(f); p.SetNumber(n); p.SetAttribute(pcbnew.PAD_ATTRIB_PTH); p.SetShape(pcbnew.PAD_SHAPE_RECT if n == '1' else pcbnew.PAD_SHAPE_CIRCLE)
        p.SetSize(V(1.7, 1.7)); p.SetDrillSize(V(1.0, 1.0)); p.SetLayerSet(pcbnew.PAD.PTHMask()); p.SetPosition(V(x, y)); f.Add(p)
    x0, x1, y0, y1 = CX - 9.15, CX + 9.15, Y0 - 1.27, H
    for lay, w, m, yb in ((pcbnew.F_SilkS, .15, 0, y1 - .4), (pcbnew.F_Fab, .1, 0, y1), (pcbnew.F_CrtYd, .05, .25, y1 + 1.4)):
        a0, a1, b0 = x0 - m, x1 + m, y0 - m
        line(f, a0, b0, a1, b0, lay, w); line(f, a0, b0, a0, yb, lay, w); line(f, a1, b0, a1, yb, lay, w)
        if lay != pcbnew.F_SilkS: line(f, a0, yb, a1, yb, lay, w)
    return f

def build():
    b = pcbnew.CreateEmptyBoard()
    ds = b.GetDesignSettings(); ds.m_TrackMinWidth = mm(.2); ds.m_ViasMinSize = mm(.6); ds.m_MinClearance = mm(.2); ds.SetCopperLayerCount(2); ds.m_CopperEdgeClearance = mm(.4)
    nets = {}
    for n in NETS:
        ni = pcbnew.NETINFO_ITEM(b, ('GND' if n == 'GND' else '+5V' if n == '+5V' else '/' + n)); b.Add(ni); nets[n] = ni
    fps = {}
    for ref, (fp, val, x, y, rot, pn) in P.items():
        f = module(b) if fp is None else pcbnew.FootprintLoad(SH + '/footprints/' + fp[0] + '.pretty', fp[1])
        if fp is not None:
            f.SetFPID(pcbnew.LIB_ID(*fp)); f.SetPosition(V(x, y)); f.SetOrientationDegrees(rot)
        f.SetReference(ref); f.SetValue(val); b.Add(f); fps[ref] = f
        f.SetPath(pcbnew.KIID_PATH('/' + U('sym' + ref)))
        f.Reference().SetVisible(False); f.Value().SetVisible(False)
        for p in f.Pads():
            if p.GetNumber() in pn: p.SetNet(nets[pn[p.GetNumber()]])
            elif ref == 'U1':
                ni = pcbnew.NETINFO_ITEM(b, 'unconnected-(U1-%s-Pad%s)' % (PINNAME[p.GetNumber()], p.GetNumber())); b.Add(ni); p.SetNet(ni)
            if ref in ('Q3', 'Q4') and p.GetNumber() == '3': p.SetLocalZoneConnection(pcbnew.ZONE_CONNECTION_FULL)
    for a in ((0, 0, W, 0), (W, 0, W, H), (W, H, 0, H), (0, H, 0, 0)): line(b, *a, pcbnew.Edge_Cuts, .1)
    # scritte
    for ref, (fp, val, x, y, rot, pn) in P.items():
        if ref == 'R18': text(b, 'R18 1k', x, y + 1.75, .8)
        elif fp in (R08, C08) and 33 < x < 37 and y > 26: text(b, '%s %s' % (ref, val), x + 2.2, y, .8, just=-1)
        elif fp in (R08, C08) and x < 12 and y > 26: text(b, '%s %s' % (ref, val), x - 2.2, y, .8, just=1)
        elif fp in (R08, R12, C08): text(b, '%s %s' % (ref, val), x, y + 1.75, .8)
        elif fp == TO: text(b, '%s %s' % (ref, val), x + 2.54, 20.5, .8)
    text(b, 'D1 RGB', LEDX + 3.7, LEDY - .7, .8, just=-1); text(b, 'R K G B', LEDX + 3.7, LEDY + .9, .8, just=-1)
    for n, s, x, y in MOD: text(b, s, x + (1.15 if x < CX else -1.15), y, .8, just=-1 if x < CX else 1)
    text(b, 'PRO MICRO', CX, 36, .9); text(b, '5V 16MHz', CX, 38.2, 1.0)
    text(b, 'TESTER', CX, 42.5, 1.0); text(b, 'JOYSTICK', CX, 44.3, 1.0); text(b, 'E MOUSE', CX, 46.1, 1.0); text(b, 'v1.1', CX, 47.9, 1.0); text(b, 'RetroFixer', CX, 52.4, .8); text(b, 'USB', CX, 58.4, 1.0)
    text(b, 'J1 DB9 MASCHIO', CX, 3.5, 1.0)
    text(b, 'RetroFixer.it - Tester joystick e mouse', CX, 2.2, 1.0, pcbnew.B_SilkS, mirror=True)
    text(b, 'firmware RFJOY 1.7', CX, 4.2, 1.0, pcbnew.B_SilkS, mirror=True)
    return b, nets, fps

# ---- sbroglio: A* su griglia da 0,25 mm, due facce ----
G = .25; NX, NY = int(W / G) + 1, int(H / G) + 1
YY, XX = np.mgrid[0:NY, 0:NX] * G
CLR = .23
def route(b, nets, fps, seed):
    rnd = random.Random(seed)
    items = []    # (net, strati, tipo, dati)
    pads = {n: [] for n in NETS}
    for ref, f in fps.items():
        for p in f.Pads():
            x, y = pcbnew.ToMM(p.GetPosition().x), pcbnew.ToMM(p.GetPosition().y)
            bb = p.GetBoundingBox(); hw, hh = pcbnew.ToMM(bb.GetWidth()) / 2, pcbnew.ToMM(bb.GetHeight()) / 2
            lay = (0, 1) if p.GetAttribute() != pcbnew.PAD_ATTRIB_SMD else (0,)
            net = P[ref][5].get(p.GetNumber())
            if p.GetAttribute() == pcbnew.PAD_ATTRIB_NPTH: hw = hh = 3.0      # testa della vite
            circ = p.GetShape() == pcbnew.PAD_SHAPE_CIRCLE
            items.append((net, lay, 'c' if circ else 'r', (x, y, hw, hh)))
            if net and (net != 'GND' or ref in ('Q3', 'Q4', 'C1', 'C2', 'C3', 'D1') or (ref == 'U1' and p.GetNumber() in ('3', '4', '23'))): pads[net].append((x, y, lay, hw, hh))
    # saldature: distanza da ogni oggetto, calcolata una volta
    def dist(kind, d):
        if kind == 'c': return np.hypot(XX - d[0], YY - d[1]) - d[2]
        if kind == 'r': return np.hypot(np.maximum(np.abs(XX - d[0]) - d[2], 0), np.maximum(np.abs(YY - d[1]) - d[3], 0))
        x0, y0, x1, y1, r = d; dx, dy = x1 - x0, y1 - y0; L = dx * dx + dy * dy or 1e-9
        t = np.clip(((XX - x0) * dx + (YY - y0) * dy) / L, 0, 1)
        return np.hypot(XX - x0 - t * dx, YY - y0 - t * dy) - r
    BIG = np.full((NY, NX), 9.0)
    edge = np.minimum(np.minimum(XX, W - XX), np.minimum(YY, H - YY)) - .2
    D = [{}, {}]
    def stamp(net, lays, kind, d):
        q = dist(kind, d)
        for l in lays:
            D[l][net] = np.minimum(D[l].get(net, BIG), q)
    for it in items: stamp(*it)
    segs, vias = [], []
    order = [n for n in NETS if len(pads[n]) > 1]
    span = {n: max(abs(a[0] - c[0]) + abs(a[1] - c[1]) for a in pads[n] for c in pads[n]) for n in order}
    order.sort(key=lambda n: span[n] * rnd.uniform(.6, 1.4) - (40 if n in prio else 0))
    nv = 0
    for net in order:
        done = False
        for w in ((.5, .3) if net in POWER else (.3,)):
            free = []
            for l in (0, 1):
                m = edge.copy()
                for k, a in D[l].items():
                    if k != net: m = np.minimum(m, a)
                free.append(m)
            ok = [free[l] >= w / 2 + CLR for l in (0, 1)]
            vok = np.minimum(free[0], free[1]) >= .4 + CLR
            # niente via sulle piazzole
            pd = BIG
            for it in items: 
                if it[0] == net: pd = np.minimum(pd, dist(it[2], it[3]))
            vok &= pd > .45
            S, Vv = [], []
            # cresce un albero dalla prima piazzola
            rem = list(pads[net]); cur = rem.pop(0)
            cell = lambda p: (int(round(p[1] / G)), int(round(p[0] / G)))
            tree = {(l,) + cell(cur) for l in cur[2]}
            fail = False
            while rem:
                goals = {}
                for p in rem:
                    for l in p[2]: goals[(l,) + cell(p)] = p
                gl = list(goals)
                h = lambda s: min(abs(s[1] - g[1]) + abs(s[2] - g[2]) for g in gl) * .7
                pq = [(h(s), 0, s, None) for s in tree]; heapq.heapify(pq); came = {}; best = {s: 0 for s in tree}; hit = None
                while pq:
                    f_, g_, s, pr = heapq.heappop(pq)
                    if s in came: continue
                    came[s] = pr
                    if s in goals: hit = s; break
                    l, y, x = s
                    for dy, dx, c in ((0, 1, 1), (0, -1, 1), (1, 0, 1), (-1, 0, 1), (1, 1, 1.42), (1, -1, 1.42), (-1, 1, 1.42), (-1, -1, 1.42)):
                        yy, xx = y + dy, x + dx
                        if not (0 <= yy < NY and 0 <= xx < NX) or not ok[l][yy, xx]: continue
                        n2 = (l, yy, xx)
                        c2 = g_ + c * (1.0 if l == 0 else 1.15)
                        if pr and (pr[1] - y, pr[2] - x) != (-dy, -dx): c2 += .25
                        if c2 < best.get(n2, 1e9): best[n2] = c2; heapq.heappush(pq, (c2 + h(n2), c2, n2, s))
                    n2 = (1 - l, y, x)
                    if vok[y, x] and ok[1 - l][y, x]:
                        c2 = g_ + 14
                        if c2 < best.get(n2, 1e9): best[n2] = c2; heapq.heappush(pq, (c2 + h(n2), c2, n2, s))
                if hit is None: fail = True; break
                path = [hit]
                while came[path[-1]] is not None: path.append(came[path[-1]])
                p = goals[hit]; rem.remove(p)
                path.reverse(); tree |= set(path)
                tree |= {(l,) + cell(p) for l in p[2]}
                # segmenti
                i = 0
                pts = path
                while i < len(pts) - 1:
                    if pts[i][0] != pts[i + 1][0]: Vv.append((pts[i][2] * G, pts[i][1] * G)); i += 1; continue
                    d0 = (pts[i + 1][1] - pts[i][1], pts[i + 1][2] - pts[i][2]); j = i + 1
                    while j < len(pts) - 1 and pts[j + 1][0] == pts[j][0] and (pts[j + 1][1] - pts[j][1], pts[j + 1][2] - pts[j][2]) == d0: j += 1
                    S.append((pts[i][0], pts[i][2] * G, pts[i][1] * G, pts[j][2] * G, pts[j][1] * G)); i = j
                S.append((hit[0], hit[2] * G, hit[1] * G, p[0], p[1]))
                if path[0][1:] == cell(cur): S.append((path[0][0], path[0][2] * G, path[0][1] * G, cur[0], cur[1]))
                for q in pads[net]:
                    if path[0][1:] == cell(q) and q is not cur: S.append((path[0][0], path[0][2] * G, path[0][1] * G, q[0], q[1]))
            if not fail: done = True; break
        if not done: return net, None, None
        for s in S:
            segs.append((net, w) + s); stamp(net, (s[0],), 's', s[1:] + (w / 2,))
        for v in Vv: vias.append((net,) + v); stamp(net, (0, 1), 'c', (v[0], v[1], .4))
    return None, segs, vias

def finish(b, nets, segs, vias):
    for net, w, l, x0, y0, x1, y1 in segs:
        if abs(x0 - x1) + abs(y0 - y1) < 1e-4: continue
        t = pcbnew.PCB_TRACK(b); t.SetStart(V(x0, y0)); t.SetEnd(V(x1, y1)); t.SetWidth(mm(w)); t.SetLayer(pcbnew.B_Cu if l else pcbnew.F_Cu); t.SetNet(nets[net]); b.Add(t)
    for net, x, y in vias:
        v = pcbnew.PCB_VIA(b); v.SetPosition(V(x, y)); v.SetWidth(mm(.8)); v.SetDrill(mm(.4)); v.SetNet(nets[net]); b.Add(v)
    for lay in (pcbnew.F_Cu, pcbnew.B_Cu):
        z = pcbnew.ZONE(b); z.SetLayer(lay); z.SetNet(nets['GND']); o = z.Outline(); o.NewOutline()
        for x, y in ((.5, .5), (W - .5, .5), (W - .5, H - .5), (.5, H - .5)): o.Append(mm(x), mm(y))
        z.SetLocalClearance(mm(.3)); z.SetMinThickness(mm(.25)); z.SetThermalReliefGap(mm(.3)); z.SetThermalReliefSpokeWidth(mm(.4)); z.SetIslandRemovalMode(pcbnew.ISLAND_REMOVAL_MODE_ALWAYS); b.Add(z)
    pcbnew.ZONE_FILLER(b).Fill(b.Zones())

def libs():
    d = os.path.join(HERE, 'tester.pretty'); os.makedirs(d, exist_ok=True)
    b = pcbnew.CreateEmptyBoard(); pcbnew.PCB_IO_MGR.FindPlugin(pcbnew.PCB_IO_MGR.KICAD_SEXP).FootprintSave(d, module(b))
    open(os.path.join(HERE, 'fp-lib-table'), 'w').write('(fp_lib_table\n  (version 7)\n  (lib (name "tester")(type "KiCad")(uri "${KIPRJMOD}/tester.pretty")(options "")(descr ""))\n)\n')

libs()
prio = []
best = None
for seed in range(int(sys.argv[1]) if len(sys.argv) > 1 else 12):
    if 'bt' not in globals() : bt = build()
    b, nets, fps = bt
    bad, segs, vias = route(b, nets, fps, seed)
    print('prova', seed, 'manca ' + bad if bad else 'ok, via %d, lunghezza %.0f, sottili %s' % (len(vias), sum(abs(s[3] - s[5]) + abs(s[4] - s[6]) for s in segs), sorted({s[0] for s in segs if s[0] in POWER and s[1] < .5})), flush=True)
    if bad: 
        if bad not in prio: prio.append(bad)
        continue
    sc = len(vias) * 3 + sum(abs(s[3] - s[5]) + abs(s[4] - s[6]) for s in segs) / 10 + 10 * len({s[0] for s in segs if s[0] in POWER and s[1] < .5})
    if best is None or sc < best[0]: best = (sc, segs, vias)
if not best: sys.exit('non sbrogliato')
finish(b, nets, best[1], best[2])
pcbnew.SaveBoard(os.path.join(HERE, NAME + '.kicad_pcb'), b)
print('salvato', len(best[2]), 'via')

# ---- schema ----
def sexp_symbol(f, name):
    s = open(SH + '/symbols/' + f, encoding='utf-8').read()
    return re.search(r'\n\t(\(symbol "%s"\n.*?\n\t\))\n' % name, s, re.S).group(1)
def libsym(f, name, new):
    s = sexp_symbol(f, name); s = s.replace('(symbol "%s"' % name, '(symbol "%s"' % new, 1)
    base = new.split(':')[1]
    return re.sub(r'\(symbol "%s_(\d+_\d+)"' % re.escape(name), r'(symbol "%s_\1"' % base, s)
def pins(s):
    out = {}
    for m in re.finditer(r'\(pin \w+ \w+\s+\(at ([-\d.]+) ([-\d.]+) \d+\).*?\(number "([^"]*)"', s, re.S): out[m.group(3)] = (float(m.group(1)), float(m.group(2)))
    return out
LIB = {'Device:R': libsym('Device.kicad_sym', 'R', 'Device:R'), 'Device:C': libsym('Device.kicad_sym', 'C', 'Device:C'),
       'Transistor_BJT:BC327': libsym('Transistor_BJT.kicad_sym', 'Q_PNP_CBE', 'Transistor_BJT:BC327'), 'Transistor_BJT:BC337': libsym('Transistor_BJT.kicad_sym', 'Q_NPN_CBE', 'Transistor_BJT:BC337'),
       'Connector:DE9_Pins_MountingHoles': libsym('Connector.kicad_sym', 'DE9_Pins_MountingHoles', 'Connector:DE9_Pins_MountingHoles'),
       'Device:LED_RKGB': libsym('Device.kicad_sym', 'LED_RKGB', 'Device:LED_RKGB'),
       'Mechanical:MountingHole': libsym('Mechanical.kicad_sym', 'MountingHole', 'Mechanical:MountingHole')}
def prop(k, v, x, y, hide=False): return '(property "%s" "%s" (at %.2f %.2f 0) (effects (font (size 1.27 1.27))%s))' % (k, v, x, y, ' (hide yes)' if hide else '')
pm = '(symbol "tester:ProMicro" (pin_names (offset 1.016)) (in_bom yes) (on_board yes) ' + prop('Reference', 'U', 0, 19) + prop('Value', 'ProMicro', 0, -19) + prop('Footprint', 'tester:ProMicro', 0, 0, True) + prop('Datasheet', '', 0, 0, True)
pm += '(symbol "ProMicro_0_1" (rectangle (start -10.16 17.78) (end 10.16 -17.78) (stroke (width 0.254) (type default)) (fill (type background))))(symbol "ProMicro_1_1" '
for i in range(12):
    for lst, base, x, a in ((LEFT, lambda i: 13 + i, -12.7, 0), (RIGHT, lambda i: 12 - i, 12.7, 180)):
        pm += '(pin passive line (at %.2f %.2f %d) (length 2.54) (name "%s" (effects (font (size 1.27 1.27)))) (number "%d" (effects (font (size 1.27 1.27)))))' % (x, 13.97 - 2.54 * i, a, lst[i], base(i))
LIB['tester:ProMicro'] = pm + '))'
kind = lambda ref, val: ('tester:ProMicro' if ref == 'U1' else 'Connector:DE9_Pins_MountingHoles' if ref == 'J1' else 'Mechanical:MountingHole' if ref[0] == 'H' else 'Transistor_BJT:' + val if ref[0] == 'Q' else 'Device:LED_RKGB' if ref[0] == 'D' else 'Device:' + ref[0])
POS = {'U1': (148.59, 60.96), 'J1': (50.8, 60.96)}
for i, r in enumerate(['R1', 'R2', 'R3', 'R4', 'R5', 'R6', 'R7', 'R8', 'R9']): POS[r] = (30.48 + 15.24 * i, 121.92)
for i, r in enumerate(['R10', 'R11', 'R12', 'R13', 'R14', 'R15', 'R16', 'C1', 'C2', 'C3', 'R17', 'R18', 'R19']): POS[r] = (30.48 + 15.24 * i, 149.86)
for i, r in enumerate(['Q1', 'Q2', 'Q3', 'Q4']): POS[r] = (215.9 + (i % 2) * 33.02, 48.26 + (i // 2) * 33.02)
POS['D1'] = (243.84, 147.32)
for i in range(4): POS['H%d' % (i + 1)] = (210.82 + 12.7 * i, 127.0)
root = U('root')
o = ['(kicad_sch (version 20250114) (generator "eeschema") (generator_version "9.0") (uuid "%s") (paper "A4") (title_block (title "Tester joystick e mouse") (date "2026-12-02") (rev "1.1") (company "RetroFixer"))' % root, '(lib_symbols ' + '\n'.join(LIB.values()) + ')']
for ref, (fp, val, *_r, pn) in P.items():
    k = kind(ref, val); x, y = POS[ref]; x = round(round(x / 1.27) * 1.27, 2); y = round(round(y / 1.27) * 1.27, 2)
    fpn = 'tester:ProMicro' if fp is None else fp[0] + ':' + fp[1]
    dy = 21 if ref == 'U1' else 18 if ref == 'J1' else 0
    dx = 0 if dy else 2.6 if ref[0] in 'RC' else -8 if ref == 'D1' else 8
    dy = 11 if ref == 'D1' else dy
    a, c = ((x, y - dy - 2), (x, y - dy)) if dy else ((x + dx, y - 1.3), (x + dx, y + 1.3))
    if ref[0] == 'H': a, c = (x, y - 5), (x, y + 5)
    bom = 'no' if ref[0] == 'H' else 'yes'
    s = '(symbol (lib_id "%s") (at %.2f %.2f 0) (unit 1) (exclude_from_sim no) (in_bom %s) (on_board yes) (dnp no) (uuid "%s") ' % (k, x, y, bom, U('sym' + ref))
    s += prop('Reference', ref, *a).replace('(size 1.27 1.27))', '(size 1.27 1.27))' + (' (justify left)' if ref[0] in 'RCQ' else ''), 1) + prop('Value', val, *c).replace('(size 1.27 1.27))', '(size 1.27 1.27))' + (' (justify left)' if ref[0] in 'RCQ' else ''), 1) + prop('Footprint', fpn, x, y, True) + prop('Datasheet', '', x, y, True) + prop('Description', '', x, y, True)
    pp = pins(LIB[k])
    for n in pp: s += '(pin "%s" (uuid "%s"))' % (n, U(ref + 'p' + n))
    s += '(instances (project "%s" (path "/%s" (reference "%s") (unit 1)))))' % (NAME, root, ref)
    o.append(s)
    for n, (px, py) in pp.items():
        X, Y = x + px, y - py
        net = pn.get(n)
        num = n if n.isdigit() else ''
        if not net:
            if pn: o.append('(no_connect (at %.2f %.2f) (uuid "%s"))' % (X, Y, U(ref + 'nc' + n)))
            continue
        horiz = abs(px) > abs(py) if ref[0] not in 'UJ' else True
        if ref == 'J1' and n == 'SH': horiz = False
        if ref[0] == 'Q' and n != '2': horiz = False
        dx_, dy_ = ((-3.81 if px < 0 else 3.81), 0) if horiz else (0, (-2.54 if py > 0 else 2.54))
        if ref == 'J1' and n != 'SH': dx_ = -3.81
        o.append('(wire (pts (xy %.2f %.2f) (xy %.2f %.2f)) (stroke (width 0) (type default)) (uuid "%s"))' % (X, Y, X + dx_, Y + dy_, U(ref + 'w' + n)))
        ang = (180 if dx_ < 0 else 0) if horiz else (90 if dy_ < 0 else 270)
        j = 'right' if ang in (180, 270) else 'left'
        g = net in ('GND', '+5V')
        o.append('(%s "%s" %s(at %.2f %.2f %d) (effects (font (size 1.0 1.0)) (justify %s)) (uuid "%s"))' % ('global_label' if g else 'label', net, '(shape input) ' if g else '', X + dx_, Y + dy_, ang, j, U(ref + 'l' + n)))
o.append('(sheet_instances (path "/" (page "1"))))')
open(os.path.join(HERE, NAME + '.kicad_sch'), 'w', encoding='utf-8').write('\n'.join(o))
pro = os.path.join(HERE, NAME + '.kicad_pro')
json.dump({'board': {'design_settings': {'rules': {'min_clearance': 0.2, 'min_track_width': 0.2, 'min_via_diameter': 0.6, 'min_copper_edge_clearance': 0.4}}}, 'meta': {'filename': NAME + '.kicad_pro', 'version': 3}, 'net_settings': {'classes': [{'name': 'Default', 'clearance': 0.2, 'track_width': 0.3, 'via_diameter': 0.8, 'via_drill': 0.4, 'priority': 2147483647}], 'meta': {'version': 4}}, 'sheets': [[root, 'Root']]}, open(pro, 'w'), indent=1)
open(os.path.join(HERE, 'tester.kicad_sym'), 'w', encoding='utf-8').write('(kicad_symbol_lib (version 20241209) (generator "genera")\n' + LIB['tester:ProMicro'].replace('"tester:ProMicro"', '"ProMicro"') + ')\n')
open(os.path.join(HERE, 'sym-lib-table'), 'w').write('(sym_lib_table\n  (version 7)\n  (lib (name "tester")(type "KiCad")(uri "${KIPRJMOD}/tester.kicad_sym")(options "")(descr ""))\n)\n')
